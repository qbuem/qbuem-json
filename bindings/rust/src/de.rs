//! Reading into types with `serde::Deserialize`.

use crate::value::{Node, Value, ARRAY, FALSE, INT, NUMBER, OBJECT, STRING, TRUE};
use crate::{decode, ffi, Error};
use serde::de::{self, DeserializeSeed, IntoDeserializer, Unexpected, Visitor};
use std::borrow::Cow;
use std::cell::RefCell;

/// Reads a value of a type with `#[derive(Deserialize)]`.
///
/// `&str` fields are borrowed from the text; if there may be escapes, use `String` or
/// `Cow<str>`, as with other libraries.
pub fn from_str<'de, T: de::Deserialize<'de>>(json: &'de str) -> Result<T, Error> {
    from_slice(json.as_bytes())
}

/// The same for bytes, which are checked to be UTF-8.
pub fn from_slice<'de, T: de::Deserialize<'de>>(json: &'de [u8]) -> Result<T, Error> {
    const KEPT: usize = 1 << 20; // nodes: 8 MiB
    thread_local!(static TAPE: RefCell<Vec<u64>> = const { RefCell::new(Vec::new()) });
    // Taken out, since T may call this function again.
    let mut tape = TAPE.with(|t| std::mem::take(&mut *t.borrow_mut()));
    let result = ffi::tape(json, &mut tape).and_then(|()| {
        let mut reader = Reader { text: ffi::parsed_str(json), tape: &tape, at: 0 };
        T::deserialize(&mut reader)
    });
    if tape.capacity() <= KEPT {
        TAPE.with(|t| *t.borrow_mut() = tape);
    }
    result
}

impl de::Error for Error {
    fn custom<T: std::fmt::Display>(message: T) -> Self {
        Error::new(message.to_string())
    }
}

impl<'d> Value<'d> {
    /// Reads this part of the document into a type with `#[derive(Deserialize)]`.
    pub fn to<T: de::Deserialize<'d>>(self) -> Result<T, Error> {
        let (text, tape, at) = self.parts();
        T::deserialize(&mut Reader { text, tape, at })
    }
}

/// Goes through the tape. 'de is the text, which outlives the tape.
struct Reader<'de, 'a> {
    text: &'de str,
    tape: &'a [u64],
    at: usize,
}

impl<'de> Reader<'de, '_> {
    fn node(&self) -> Node {
        Node::from(self.tape[self.at])
    }
    fn token(&self, node: Node) -> &'de str {
        &self.text[node.start()..node.start() + node.len()]
    }
    fn skip(&mut self) {
        self.at = Value::new(self.text, self.tape, self.at).behind();
    }
    /// Adds the position to an error of a scalar.
    #[cold]
    fn locate(&self, e: Error, node: Node) -> Error {
        if e.line() != 0 {
            return e;
        }
        let start = node.start() - usize::from(node.tag() == STRING); // with its quote
        let before = &self.text[..start];
        let line = before.bytes().filter(|b| *b == b'\n').count() + 1;
        let column = before.len() - before.rfind('\n').map_or(0, |i| i + 1) + 1;
        Error::at(format!("{e} at line {line}, column {column}"), start, line, column)
    }
    fn number<V: Visitor<'de>>(&self, node: Node, visitor: V) -> Result<V::Value, Error> {
        let token = self.token(node);
        if node.tag() == INT {
            if let Some(v) = small_integer(token.as_bytes()) {
                return if v < 0 { visitor.visit_i64(v) } else { visitor.visit_u64(v as u64) };
            }
            if let Ok(v) = token.parse::<u64>() {
                return visitor.visit_u64(v);
            }
            match token.parse::<i64>() {
                Ok(v) if v != 0 => return visitor.visit_i64(v),
                _ => {} // too large, or -0, which only a real number can be
            }
        }
        match token.parse::<f64>() {
            Ok(v) => visitor.visit_f64(v),
            Err(e) => Err(Error::new(e.to_string())),
        }
    }
    fn container<V: Visitor<'de>>(&mut self, node: Node, visitor: V) -> Result<V::Value, Error> {
        self.at += 1;
        let value = if node.tag() == ARRAY {
            visitor.visit_seq(Items(self))?
        } else {
            visitor.visit_map(Items(self))?
        };
        if !self.node().is_end() {
            let message = "more elements than the type has".to_string();
            return Err(self.locate(Error::new(message), node));
        }
        self.at += 1;
        Ok(value)
    }
}

fn small_integer(token: &[u8]) -> Option<i64> {
    let (negative, digits) = match token {
        [b'-', rest @ ..] => (true, rest),
        _ => (false, token),
    };
    if digits.len() > 18 {
        return None;
    }
    let v = digits.iter().fold(0, |v, d| v * 10 + i64::from(d - b'0'));
    if negative && v == 0 {
        return None; // -0
    }
    Some(if negative { -v } else { v })
}

impl<'de> de::Deserializer<'de> for &mut Reader<'de, '_> {
    type Error = Error;

    fn deserialize_any<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
        let node = self.node();
        if matches!(node.tag(), ARRAY | OBJECT) {
            return self.container(node, visitor);
        }
        self.at += 1;
        match node.tag() {
            TRUE => visitor.visit_bool(true),
            FALSE => visitor.visit_bool(false),
            INT | NUMBER => self.number(node, visitor),
            STRING => match decode(self.token(node)) {
                Cow::Borrowed(s) => visitor.visit_borrowed_str(s),
                Cow::Owned(s) => visitor.visit_string(s),
            },
            _ => visitor.visit_unit(),
        }
        .map_err(|e| self.locate(e, node))
    }

    fn deserialize_option<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
        if self.node().tag() == 0 {
            self.at += 1;
            return visitor.visit_none();
        }
        visitor.visit_some(self)
    }

    fn deserialize_newtype_struct<V: Visitor<'de>>(
        self, _: &'static str, visitor: V,
    ) -> Result<V::Value, Error> {
        visitor.visit_newtype_struct(self)
    }

    fn deserialize_enum<V: Visitor<'de>>(
        self, _: &'static str, _: &'static [&'static str], visitor: V,
    ) -> Result<V::Value, Error> {
        let node = self.node();
        self.at += 1;
        match node.tag() {
            STRING => {
                let name = decode(self.token(node));
                visitor.visit_enum(name.into_deserializer()).map_err(|e| self.locate(e, node))
            }
            OBJECT if !self.node().is_end() => {
                let value = visitor.visit_enum(Variant(self))?;
                if !self.node().is_end() {
                    let message = "an enum is an object with one member".to_string();
                    return Err(self.locate(Error::new(message), node));
                }
                self.at += 1;
                Ok(value)
            }
            _ => {
                let e = de::Error::invalid_type(Unexpected::Other("something else"), &"an enum");
                Err(self.locate(e, node))
            }
        }
    }

    fn deserialize_ignored_any<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
        self.skip();
        visitor.visit_unit()
    }

    fn deserialize_bytes<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
        self.deserialize_any(visitor)
    }

    serde::forward_to_deserialize_any! {
        bool i8 i16 i32 i64 i128 u8 u16 u32 u64 u128 f32 f64 char str string byte_buf
        unit unit_struct seq tuple tuple_struct map struct identifier
    }
}

struct Items<'r, 'de, 'a>(&'r mut Reader<'de, 'a>);

impl<'de> de::SeqAccess<'de> for Items<'_, 'de, '_> {
    type Error = Error;
    fn next_element_seed<T: DeserializeSeed<'de>>(
        &mut self, seed: T,
    ) -> Result<Option<T::Value>, Error> {
        if self.0.node().is_end() {
            return Ok(None);
        }
        seed.deserialize(&mut *self.0).map(Some)
    }
}

impl<'de> de::MapAccess<'de> for Items<'_, 'de, '_> {
    type Error = Error;
    fn next_key_seed<K: DeserializeSeed<'de>>(&mut self, seed: K) -> Result<Option<K::Value>, Error> {
        let node = self.0.node();
        if node.is_end() {
            return Ok(None);
        }
        self.0.at += 1;
        let key = Key(decode(self.0.token(node)));
        seed.deserialize(key).map(Some).map_err(|e| self.0.locate(e, node))
    }
    fn next_value_seed<V: DeserializeSeed<'de>>(&mut self, seed: V) -> Result<V::Value, Error> {
        seed.deserialize(&mut *self.0)
    }
}

/// A key: a string, or a number or boolean in quotes, for maps with such keys.
struct Key<'de>(Cow<'de, str>);

macro_rules! key_parses {
    ($($method:ident $visit:ident $type:ty,)*) => {$(
        fn $method<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
            match self.0.parse::<$type>() {
                Ok(v) => visitor.$visit(v),
                Err(_) => self.deserialize_any(visitor),
            }
        }
    )*};
}

impl<'de> de::Deserializer<'de> for Key<'de> {
    type Error = Error;
    fn deserialize_any<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
        match self.0 {
            Cow::Borrowed(s) => visitor.visit_borrowed_str(s),
            Cow::Owned(s) => visitor.visit_string(s),
        }
    }
    key_parses! {
        deserialize_bool visit_bool bool,
        deserialize_i8 visit_i64 i64, deserialize_i16 visit_i64 i64,
        deserialize_i32 visit_i64 i64, deserialize_i64 visit_i64 i64,
        deserialize_u8 visit_u64 u64, deserialize_u16 visit_u64 u64,
        deserialize_u32 visit_u64 u64, deserialize_u64 visit_u64 u64,
        deserialize_i128 visit_i128 i128, deserialize_u128 visit_u128 u128,
    }
    fn deserialize_option<V: Visitor<'de>>(self, visitor: V) -> Result<V::Value, Error> {
        visitor.visit_some(self)
    }
    fn deserialize_newtype_struct<V: Visitor<'de>>(
        self, _: &'static str, visitor: V,
    ) -> Result<V::Value, Error> {
        visitor.visit_newtype_struct(self)
    }
    fn deserialize_enum<V: Visitor<'de>>(
        self, _: &'static str, _: &'static [&'static str], visitor: V,
    ) -> Result<V::Value, Error> {
        visitor.visit_enum(self.0.into_deserializer())
    }
    serde::forward_to_deserialize_any! {
        f32 f64 char str string bytes byte_buf unit unit_struct seq tuple tuple_struct map
        struct identifier ignored_any
    }
}

/// `{"name": content}`
struct Variant<'r, 'de, 'a>(&'r mut Reader<'de, 'a>);

impl<'de> de::EnumAccess<'de> for Variant<'_, 'de, '_> {
    type Error = Error;
    type Variant = Self;
    fn variant_seed<V: DeserializeSeed<'de>>(self, seed: V) -> Result<(V::Value, Self), Error> {
        let node = self.0.node();
        self.0.at += 1;
        let key = Key(decode(self.0.token(node)));
        let name = seed.deserialize(key).map_err(|e| self.0.locate(e, node))?;
        Ok((name, self))
    }
}

impl<'de> de::VariantAccess<'de> for Variant<'_, 'de, '_> {
    type Error = Error;
    fn unit_variant(self) -> Result<(), Error> {
        de::Deserialize::deserialize(&mut *self.0)
    }
    fn newtype_variant_seed<T: DeserializeSeed<'de>>(self, seed: T) -> Result<T::Value, Error> {
        seed.deserialize(&mut *self.0)
    }
    fn tuple_variant<V: Visitor<'de>>(self, _: usize, visitor: V) -> Result<V::Value, Error> {
        de::Deserializer::deserialize_any(&mut *self.0, visitor)
    }
    fn struct_variant<V: Visitor<'de>>(
        self, _: &'static [&'static str], visitor: V,
    ) -> Result<V::Value, Error> {
        de::Deserializer::deserialize_any(&mut *self.0, visitor)
    }
}
