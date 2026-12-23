use crate::decode;
use std::borrow::Cow;
use std::fmt;

/// What a [`Value`] is.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[allow(missing_docs)]
pub enum Kind {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
}

// QbuemJSONNode
pub(crate) const TRUE: u8 = 1;
pub(crate) const FALSE: u8 = 2;
pub(crate) const INT: u8 = 3;
pub(crate) const STRING: u8 = 5;
pub(crate) const NUMBER: u8 = 6;
pub(crate) const ARRAY: u8 = 7;
pub(crate) const ARRAY_END: u8 = 8;
pub(crate) const OBJECT: u8 = 9;
pub(crate) const OBJECT_END: u8 = 10;

#[derive(Clone, Copy)]
pub(crate) struct Node(u64);

impl From<u64> for Node {
    #[inline]
    fn from(node: u64) -> Self {
        Node(node)
    }
}

impl Node {
    #[inline]
    pub(crate) fn start(self) -> usize {
        (self.0 >> 32) as usize
    }
    #[inline]
    pub(crate) fn tag(self) -> u8 {
        (self.0 >> 28 & 15) as u8
    }
    #[inline]
    pub(crate) fn len(self) -> usize {
        (self.0 & 0x3FF_FFFF) as usize
    }
    #[inline]
    pub(crate) fn is_end(self) -> bool {
        matches!(self.tag(), ARRAY_END | OBJECT_END)
    }
}

/// A value of a [`Document`](crate::Document). It is small: copy it.
#[derive(Clone, Copy)]
pub struct Value<'d> {
    text: &'d str,
    tape: &'d [u64],
    at: usize,
}

impl<'d> Value<'d> {
    #[inline]
    pub(crate) fn new(text: &'d str, tape: &'d [u64], at: usize) -> Self {
        Value { text, tape, at }
    }
    pub(crate) fn go(self, at: usize) -> Self {
        Value { at, ..self }
    }
    #[cfg(feature = "serde")]
    pub(crate) fn parts(self) -> (&'d str, &'d [u64], usize) {
        (self.text, self.tape, self.at)
    }
    #[inline]
    pub(crate) fn node(self) -> Node {
        Node(self.tape[self.at])
    }
    /// The token as it is in the text.
    #[inline]
    pub(crate) fn token(self) -> &'d str {
        let start = self.node().start();
        &self.text[start..start + self.node().len()]
    }
    /// The position behind the value.
    #[inline]
    pub(crate) fn behind(self) -> usize {
        let node = self.node();
        if !matches!(node.tag(), ARRAY | OBJECT) {
            return self.at + 1;
        }
        if node.len() != 0 {
            return self.at + node.len();
        }
        let mut next = self.go(self.at + 1); // it was too large for the field
        while !next.node().is_end() {
            next.at = next.behind();
        }
        next.at + 1
    }

    /// What it is.
    pub fn kind(self) -> Kind {
        match self.node().tag() {
            TRUE | FALSE => Kind::Bool,
            INT | NUMBER => Kind::Number,
            STRING => Kind::String,
            ARRAY => Kind::Array,
            OBJECT => Kind::Object,
            _ => Kind::Null,
        }
    }
    /// Whether it is `null`.
    pub fn is_null(self) -> bool {
        self.kind() == Kind::Null
    }
    /// The boolean, or `None` if it is something else.
    pub fn as_bool(self) -> Option<bool> {
        match self.node().tag() {
            TRUE => Some(true),
            FALSE => Some(false),
            _ => None,
        }
    }
    /// The number, if it is written as an integer and fits.
    pub fn as_i64(self) -> Option<i64> {
        (self.node().tag() == INT).then(|| self.token().parse().ok()).flatten()
    }
    /// The number, if it is written as an integer and fits.
    pub fn as_u64(self) -> Option<u64> {
        (self.node().tag() == INT).then(|| self.token().parse().ok()).flatten()
    }
    /// Any number, as the nearest `f64`.
    pub fn as_f64(self) -> Option<f64> {
        matches!(self.node().tag(), INT | NUMBER).then(|| self.token().parse().ok()).flatten()
    }
    /// A string with its escapes decoded. It is borrowed from the text if there are none.
    pub fn as_str(self) -> Option<Cow<'d, str>> {
        (self.node().tag() == STRING).then(|| decode(self.token()))
    }

    /// The first member with this key, or `None` if there is none or it is not an object.
    pub fn get(self, key: &str) -> Option<Value<'d>> {
        self.members().find(|(k, _)| k == key).map(|(_, v)| v)
    }
    /// An element, or `None` if there is none or it is not an array.
    pub fn index(self, index: usize) -> Option<Value<'d>> {
        self.elements().nth(index)
    }
    /// What a JSON Pointer (RFC 6901) leads to, for example `/users/0/name`.
    pub fn pointer(self, pointer: &str) -> Option<Value<'d>> {
        if pointer.is_empty() {
            return Some(self);
        }
        pointer.strip_prefix('/')?.split('/').try_fold(self, |v, token| {
            if v.kind() == Kind::Array {
                let plain = token == "0" || !token.starts_with(['0', '+']);
                return if plain { v.index(token.parse().ok()?) } else { None };
            }
            v.get(&token.replace("~1", "/").replace("~0", "~"))
        })
    }

    /// Number of elements or members, 0 for everything else. It counts them.
    pub fn len(self) -> usize {
        self.elements().count() + self.members().count()
    }
    /// Whether there is nothing in it.
    pub fn is_empty(self) -> bool {
        self.len() == 0
    }
    /// The elements of an array. None if it is something else.
    pub fn elements(self) -> Elements<'d> {
        Elements((self.node().tag() == ARRAY).then(|| self.go(self.at + 1)))
    }
    /// The members of an object. None if it is something else.
    pub fn members(self) -> Members<'d> {
        Members((self.node().tag() == OBJECT).then(|| self.go(self.at + 1)))
    }

    /// The JSON as it is in the text.
    pub fn raw(self) -> &'d str {
        let start = self.node().start();
        match self.node().tag() {
            ARRAY | OBJECT => {
                let end = self.go(self.behind() - 1).node().start();
                &self.text[start..=end]
            }
            STRING => &self.text[start - 1..=start + self.node().len()],
            _ => self.token(),
        }
    }
}

impl fmt::Debug for Value<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(self.raw())
    }
}

/// The elements of an array.
#[derive(Clone, Debug)]
pub struct Elements<'d>(Option<Value<'d>>);

impl<'d> Iterator for Elements<'d> {
    type Item = Value<'d>;
    fn next(&mut self) -> Option<Value<'d>> {
        let value = self.0.filter(|v| !v.node().is_end())?;
        self.0 = Some(value.go(value.behind()));
        Some(value)
    }
}

/// The members of an object, in the order of the text.
#[derive(Clone, Debug)]
pub struct Members<'d>(Option<Value<'d>>);

impl<'d> Iterator for Members<'d> {
    type Item = (Cow<'d, str>, Value<'d>);
    fn next(&mut self) -> Option<Self::Item> {
        let key = self.0.filter(|v| !v.node().is_end())?;
        let value = key.go(key.at + 1);
        self.0 = Some(value.go(value.behind()));
        Some((decode(key.token()), value))
    }
}
