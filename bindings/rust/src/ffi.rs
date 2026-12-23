//! What is used of `qbuem_json_c.h`. All `unsafe` code of the crate is in this file.

use crate::Error;
use std::ffi::{c_char, c_int, CStr};

#[repr(C)]
struct CError {
    offset: usize,
    line: usize,
    column: usize,
    message: [c_char; 232],
}

extern "C" {
    fn qbuem_json_last_error() -> *const CError;
    fn qbuem_json_validate(json: *const c_char, len: usize) -> c_int;
    fn qbuem_json_format(j: *const c_char, n: usize, indent: c_int, out: *mut usize)
        -> *mut c_char;
    fn qbuem_json_canonicalize(j: *const c_char, n: usize, out: *mut usize) -> *mut c_char;
    fn qbuem_json_query(
        j: *const c_char, n: usize, path: *const c_char, path_n: usize, out: *mut usize,
    ) -> *mut c_char;
    fn qbuem_json_diff(
        a: *const c_char, an: usize, b: *const c_char, bn: usize, out: *mut usize,
    ) -> *mut c_char;
    fn qbuem_json_patch(
        j: *const c_char, n: usize, patch: *const c_char, patch_n: usize, out: *mut usize,
    ) -> *mut c_char;
    fn qbuem_json_free(text: *mut c_char);
    fn qbuem_json_tape(json: *const c_char, len: usize, tape: *mut u64, room: usize) -> usize;
}

fn last_error() -> Error {
    // SAFETY: never null, belongs to this thread, and the message ends with a zero.
    unsafe {
        let e = &*qbuem_json_last_error();
        let message = CStr::from_ptr(e.message.as_ptr()).to_string_lossy().into_owned();
        Error::at(message, e.offset, e.line, e.column)
    }
}

/// Parses `text` into `tape`, whose memory is used again.
pub(crate) fn tape(text: &[u8], tape: &mut Vec<u64>) -> Result<(), Error> {
    let room = text.len() + 66; // QBUEM_JSON_TAPE_ROOM
    tape.clear();
    tape.reserve(room);
    // SAFETY: there is room for `room` nodes, and the first `n` of them have been written.
    unsafe {
        match qbuem_json_tape(text.as_ptr().cast(), text.len(), tape.as_mut_ptr(), room) {
            0 => Err(last_error()),
            n => {
                tape.set_len(n);
                Ok(())
            }
        }
    }
}

/// Text that the parser has accepted is UTF-8, and so is every token of it.
pub(crate) fn parsed_str(text: &[u8]) -> &str {
    debug_assert!(std::str::from_utf8(text).is_ok());
    // SAFETY: it is only called with text for which tape() has returned Ok, which includes
    // the check that all of it is UTF-8.
    unsafe { std::str::from_utf8_unchecked(text) }
}

pub(crate) fn validate(json: &[u8]) -> Result<(), Error> {
    // SAFETY: reads `len` bytes.
    if unsafe { qbuem_json_validate(json.as_ptr().cast(), json.len()) } == 1 {
        Ok(())
    } else {
        Err(last_error())
    }
}

fn take(call: impl FnOnce(*mut usize) -> *mut c_char) -> Result<String, Error> {
    let mut len = 0;
    let text = call(&mut len);
    if text.is_null() {
        return Err(last_error());
    }
    // SAFETY: `text` has `len` bytes and is ours until it is freed.
    unsafe {
        let copy = std::slice::from_raw_parts(text.cast::<u8>(), len).to_vec();
        qbuem_json_free(text);
        String::from_utf8(copy).map_err(|e| Error::new(e.to_string()))
    }
}

// SAFETY (all of them): the pointers go with their lengths and are only read.
pub(crate) fn format(j: &str, indent: u8) -> Result<String, Error> {
    take(|n| unsafe { qbuem_json_format(j.as_ptr().cast(), j.len(), indent.into(), n) })
}
pub(crate) fn canonicalize(j: &str) -> Result<String, Error> {
    take(|n| unsafe { qbuem_json_canonicalize(j.as_ptr().cast(), j.len(), n) })
}
pub(crate) fn query(j: &str, path: &str) -> Result<String, Error> {
    take(|n| unsafe {
        qbuem_json_query(j.as_ptr().cast(), j.len(), path.as_ptr().cast(), path.len(), n)
    })
}
pub(crate) fn diff(a: &str, b: &str) -> Result<String, Error> {
    take(|n| unsafe { qbuem_json_diff(a.as_ptr().cast(), a.len(), b.as_ptr().cast(), b.len(), n) })
}
pub(crate) fn patch(j: &str, patch: &str) -> Result<String, Error> {
    take(|n| unsafe {
        qbuem_json_patch(j.as_ptr().cast(), j.len(), patch.as_ptr().cast(), patch.len(), n)
    })
}
