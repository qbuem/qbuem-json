package qbuem

/*
#cgo CXXFLAGS: -std=c++20 -O3 -DNDEBUG
#cgo noescape qj_tape
#cgo nocallback qj_tape
#cgo noescape qj_validate
#cgo nocallback qj_validate
#include <stdlib.h>
#include "qbuem_json_c.h"

// The last error belongs to a thread, and a goroutine may be on another one at the next call:
// it has to come back with the call that failed.
static size_t qj_tape(const char *json, size_t n, uint64_t *tape, size_t room, QbuemJSONError *e) {
  const size_t nodes = qbuem_json_tape(json, n, tape, room);
  if (!nodes) *e = *qbuem_json_last_error();
  return nodes;
}
static int qj_validate(const char *json, size_t n, QbuemJSONError *e) {
  const int ok = qbuem_json_validate(json, n);
  if (!ok) *e = *qbuem_json_last_error();
  return ok;
}
enum { QJ_CANONICALIZE, QJ_QUERY, QJ_DIFF, QJ_PATCH, QJ_FORMAT };
static char *qj_text(int what, const char *a, size_t an, const char *b, size_t bn, int indent,
                     size_t *n, QbuemJSONError *e) {
  char *s = what == QJ_CANONICALIZE ? qbuem_json_canonicalize(a, an, n)
          : what == QJ_QUERY        ? qbuem_json_query(a, an, b, bn, n)
          : what == QJ_DIFF         ? qbuem_json_diff(a, an, b, bn, n)
          : what == QJ_PATCH        ? qbuem_json_patch(a, an, b, bn, n)
                                    : qbuem_json_format(a, an, indent, n);
  if (!s) *e = *qbuem_json_last_error();
  return s;
}
*/
import "C"

import (
	"fmt"
	"sync"
	"unsafe"
)

// Error says why a text, a path or a patch was refused.
type Error struct {
	Message string
	Offset  int // of the wrong byte
	Line    int // from 1; 0 if the text is not to blame
	Column  int // from 1, in bytes
}

func (e *Error) Error() string { return "qbuem: " + e.Message }

func newError(e *C.QbuemJSONError) *Error {
	return &Error{C.GoString(&e.message[0]), int(e.offset), int(e.line), int(e.column)}
}

// parser is what the C++ side needs memory for.
type parser struct {
	tape []uint64
	err  C.QbuemJSONError
}

var parsers = sync.Pool{New: func() any { return new(parser) }}

const kept = 1 << 20 // nodes (8 MiB): a larger tape does not go back to the pool

func (p *parser) release() {
	if cap(p.tape) > kept {
		p.tape = nil
	}
	parsers.Put(p)
}

// parse fills p.tape. It returns positions in text, which is not kept.
func (p *parser) parse(text string) ([]uint64, error) {
	room := len(text) + 66 // QBUEM_JSON_TAPE_ROOM
	if cap(p.tape) < room {
		p.tape = make([]uint64, room+room/4)
	}
	n := C.qj_tape(chars(text), C.size_t(len(text)), (*C.uint64_t)(&p.tape[:1][0]),
		C.size_t(cap(p.tape)), &p.err)
	if n == 0 {
		return nil, newError(&p.err)
	}
	return p.tape[:n], nil
}

func chars(s string) *C.char { return (*C.char)(unsafe.Pointer(unsafe.StringData(s))) }

// view is b as a string without a copy. It must not be used after b may have changed.
func view(b []byte) string { return unsafe.String(unsafe.SliceData(b), len(b)) }

// Validate reports the first mistake in a text, or nil if it is valid JSON (RFC 8259).
func Validate(json []byte) error {
	p := parsers.Get().(*parser)
	defer p.release()
	if C.qj_validate(chars(view(json)), C.size_t(len(json)), &p.err) == 0 {
		return newError(&p.err)
	}
	return nil
}

func text(what C.int, a, b []byte, indent int) ([]byte, error) {
	var n C.size_t
	var e C.QbuemJSONError
	s := C.qj_text(what, chars(view(a)), C.size_t(len(a)), chars(view(b)), C.size_t(len(b)),
		C.int(indent), &n, &e)
	if s == nil {
		return nil, newError(&e)
	}
	defer C.qbuem_json_free(s)
	return append([]byte(nil), unsafe.Slice((*byte)(unsafe.Pointer(s)), int(n))...), nil
}

// Canonicalize returns the one form for signatures and hashes (RFC 8785).
func Canonicalize(json []byte) ([]byte, error) { return text(C.QJ_CANONICALIZE, json, nil, 0) }

// Query returns an array of all values that a JSONPath (RFC 9535) selects.
func Query(json []byte, path string) ([]byte, error) {
	return text(C.QJ_QUERY, json, []byte(path), 0)
}

// Diff returns the JSON Patch (RFC 6902) that turns one text into the other.
func Diff(from, to []byte) ([]byte, error) { return text(C.QJ_DIFF, from, to, 0) }

// ApplyPatch applies a JSON Patch (RFC 6902): all of it, or it is an error.
func ApplyPatch(json, patch []byte) ([]byte, error) { return text(C.QJ_PATCH, json, patch, 0) }

// Format writes a text without white space, or indented by that many spaces per level.
func Format(json []byte, indent int) ([]byte, error) {
	if indent < 0 || indent > 16 {
		return nil, fmt.Errorf("qbuem: indent must be from 0 to 16, not %d", indent)
	}
	return text(C.QJ_FORMAT, json, nil, indent)
}
