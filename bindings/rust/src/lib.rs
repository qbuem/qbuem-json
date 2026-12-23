#![doc = include_str!("../README.md")]
#![deny(missing_docs)]

use std::borrow::Cow;
use std::fmt;

#[cfg(feature = "serde")]
mod de;
mod ffi;
mod value;

#[cfg(feature = "serde")]
pub use de::{from_slice, from_str};
pub use value::{Elements, Kind, Members, Value};

/// Why a text was refused.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Error(Box<Inner>);

#[derive(Debug, Clone, PartialEq, Eq)]
struct Inner {
    message: String,
    offset: usize,
    line: usize,
    column: usize,
}

impl Error {
    pub(crate) fn new(message: String) -> Self {
        Self::at(message, 0, 0, 0)
    }
    pub(crate) fn at(message: String, offset: usize, line: usize, column: usize) -> Self {
        Error(Box::new(Inner { message, offset, line, column }))
    }
    /// Position of the wrong byte in the text. 0 if the text is not to blame.
    pub fn offset(&self) -> usize {
        self.0.offset
    }
    /// Its line, from 1. 0 if there is no position.
    pub fn line(&self) -> usize {
        self.0.line
    }
    /// Its column, from 1, in bytes. 0 if there is no position.
    pub fn column(&self) -> usize {
        self.0.column
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0.message)
    }
}
impl std::error::Error for Error {}

/// A text that has been checked and read.
///
/// It borrows the text, so the compiler makes sure that the text lives long enough.
#[derive(Debug, Clone)]
pub struct Document<'t> {
    text: &'t str,
    tape: Vec<u64>,
}

impl<'t> Document<'t> {
    /// Reads a text, all of it.
    pub fn parse(json: &'t str) -> Result<Self, Error> {
        Self::parse_into(json, Vec::new())
    }
    /// The same for bytes, which are checked to be UTF-8.
    pub fn parse_slice(json: &'t [u8]) -> Result<Self, Error> {
        let mut tape = Vec::new();
        ffi::tape(json, &mut tape)?;
        tape.shrink_to_fit();
        Ok(Document { text: ffi::parsed_str(json), tape })
    }
    /// The same with memory from [`into_memory`](Self::into_memory), for many texts in a row.
    pub fn parse_into(json: &'t str, memory: Vec<u64>) -> Result<Self, Error> {
        let (fresh, mut tape) = (memory.capacity() == 0, memory);
        ffi::tape(json.as_bytes(), &mut tape)?;
        if fresh {
            tape.shrink_to_fit(); // from the worst case to what it is
        }
        Ok(Document { text: json, tape })
    }
    /// The memory of the document, for the next one.
    pub fn into_memory(self) -> Vec<u64> {
        self.tape
    }
    /// The outermost value.
    pub fn root(&self) -> Value<'_> {
        Value::new(self.text, &self.tape, 0)
    }
}

/// Whether it is valid JSON, and if not, where the first mistake is.
pub fn validate(json: &[u8]) -> Result<(), Error> {
    ffi::validate(json)
}
/// Without white space.
pub fn minify(json: &str) -> Result<String, Error> {
    ffi::format(json, 0)
}
/// Indented by that many spaces per level.
pub fn prettify(json: &str, indent: u8) -> Result<String, Error> {
    ffi::format(json, indent)
}
/// The one form for signatures and hashes (RFC 8785).
pub fn canonicalize(json: &str) -> Result<String, Error> {
    ffi::canonicalize(json)
}
/// A JSON array of all values that a JSONPath (RFC 9535) selects.
pub fn query(json: &str, path: &str) -> Result<String, Error> {
    ffi::query(json, path)
}
/// The JSON Patch (RFC 6902) that turns one text into the other.
pub fn diff(old: &str, new: &str) -> Result<String, Error> {
    ffi::diff(old, new)
}
/// Applies a JSON Patch (RFC 6902): all of it, or it is an error.
pub fn apply_patch(json: &str, patch: &str) -> Result<String, Error> {
    ffi::patch(json, patch)
}

/// The text of a string token. The parser has checked that the escapes are well-formed.
pub(crate) fn decode(raw: &str) -> Cow<'_, str> {
    match raw.find('\\') {
        None => Cow::Borrowed(raw),
        Some(at) => Cow::Owned(decode_from(raw, at)),
    }
}

fn decode_from(raw: &str, mut at: usize) -> String {
    let mut out = String::with_capacity(raw.len());
    let mut rest = raw;
    loop {
        out.push_str(&rest[..at]);
        let escape = rest.as_bytes()[at + 1];
        rest = &rest[at + 2..];
        match escape {
            b'n' => out.push('\n'),
            b't' => out.push('\t'),
            b'r' => out.push('\r'),
            b'b' => out.push('\u{8}'),
            b'f' => out.push('\u{c}'),
            b'u' => {
                let mut unit = hex(rest);
                rest = &rest[4..];
                if (0xD800..0xDC00).contains(&unit) && rest.starts_with("\\u") {
                    let low = hex(&rest[2..]);
                    if (0xDC00..0xE000).contains(&low) {
                        unit = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                        rest = &rest[6..];
                    }
                }
                // Half of a pair alone is no character.
                out.push(char::from_u32(unit).unwrap_or('\u{FFFD}'));
            }
            other => out.push(other as char), // " \ /
        }
        match rest.find('\\') {
            Some(next) => at = next,
            None => {
                out.push_str(rest);
                return out;
            }
        }
    }
}

fn hex(s: &str) -> u32 {
    u32::from_str_radix(&s[..4], 16).unwrap_or(0xFFFD)
}
