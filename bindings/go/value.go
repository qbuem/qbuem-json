// Package qbuem reads JSON (RFC 8259) with the C++ library qbuem-json.
//
// Unmarshal is encoding/json's, but faster. Parse gives access to parts of a text without
// making Go values of all of it. To write JSON, use encoding/json.
//
// The C++ code is compiled with the package: it needs cgo and a compiler for C++20.
package qbuem

import (
	"iter"
	"strconv"
	"strings"
	"unicode/utf16"
	"unicode/utf8"
)

// Kind is what a Value is.
type Kind uint8

const (
	Missing Kind = iota // there is no such value
	Null
	Bool
	Number
	String
	Array
	Object
)

func (k Kind) String() string {
	return [...]string{"missing", "null", "bool", "number", "string", "array", "object"}[k]
}

// node is a QbuemJSONNode with its length and position.
type node uint64

const (
	nodeTrue      = 1
	nodeFalse     = 2
	nodeInt       = 3
	nodeString    = 5
	nodeNumber    = 6
	nodeArray     = 7
	nodeArrayEnd  = 8
	nodeObject    = 9
	nodeObjectEnd = 10
)

func (n node) tag() int    { return int(n >> 28 & 15) }
func (n node) len() int    { return int(n & 0x3ffffff) }
func (n node) start() int  { return int(n >> 32) }
func (n node) isEnd() bool { return n.tag() == nodeArrayEnd || n.tag() == nodeObjectEnd }

// tape is a parsed text.
type tape struct {
	text  string
	nodes []uint64
}

func (t *tape) node(at int) node { return node(t.nodes[at]) }

func (t *tape) token(n node) string { return t.text[n.start() : n.start()+n.len()] }

// behind is the position of what follows the value.
func (t *tape) behind(at int) int {
	n := t.node(at)
	if n.tag() != nodeArray && n.tag() != nodeObject {
		return at + 1
	}
	if n.len() != 0 {
		return at + n.len()
	}
	for at++; !t.node(at).isEnd(); { // it was too large for the field
		at = t.behind(at)
	}
	return at + 1
}

// raw is the value as it is in the text.
func (t *tape) raw(at int) string {
	n := t.node(at)
	switch n.tag() {
	case nodeArray, nodeObject:
		return t.text[n.start() : t.node(t.behind(at)-1).start()+1]
	case nodeString:
		return t.text[n.start()-1 : n.start()+n.len()+1]
	}
	return t.token(n)
}

// Document is a text that has been checked and read. Goroutines may share it.
type Document struct{ tape }

// Parse checks and reads a text. It keeps a copy, so json may be used for other things.
func Parse(json []byte) (*Document, error) { return ParseString(string(json)) }

// ParseString is Parse without the copy.
func ParseString(json string) (*Document, error) {
	p := parsers.Get().(*parser)
	defer p.release()
	nodes, err := p.parse(json)
	if err != nil {
		return nil, err
	}
	return &Document{tape{json, append([]uint64(nil), nodes...)}}, nil
}

// Root returns the outermost value.
func (d *Document) Root() Value { return Value{&d.tape, 0} }

// Value is a part of a Document. What is looked up and not there is a Value of the kind
// Missing, and so is everything in it: check the end of a chain only.
type Value struct {
	tape *tape
	at   int
}

func (v Value) tag() int {
	if v.tape == nil {
		return -1
	}
	return v.tape.node(v.at).tag()
}

func (v Value) token() string { return v.tape.token(v.tape.node(v.at)) }

// Exists reports whether there is such a value. A null exists.
func (v Value) Exists() bool { return v.tape != nil }

// Kind returns what the value is.
func (v Value) Kind() Kind {
	switch v.tag() {
	case -1:
		return Missing
	case nodeTrue, nodeFalse:
		return Bool
	case nodeInt, nodeNumber:
		return Number
	case nodeString:
		return String
	case nodeArray:
		return Array
	case nodeObject:
		return Object
	}
	return Null
}

// Bool returns a boolean, or false if it is not one.
func (v Value) Bool() (value, ok bool) {
	t := v.tag()
	return t == nodeTrue, t == nodeTrue || t == nodeFalse
}

// Int64 returns a number that is written as an integer and fits.
func (v Value) Int64() (int64, bool) {
	if v.tag() != nodeInt {
		return 0, false
	}
	n, err := strconv.ParseInt(v.token(), 10, 64)
	return n, err == nil
}

// Uint64 returns a number that is written as an integer and fits.
func (v Value) Uint64() (uint64, bool) {
	if v.tag() != nodeInt {
		return 0, false
	}
	n, err := strconv.ParseUint(v.token(), 10, 64)
	return n, err == nil
}

// Float64 returns any number that is not too large.
func (v Value) Float64() (float64, bool) {
	if t := v.tag(); t != nodeInt && t != nodeNumber {
		return 0, false
	}
	f, err := strconv.ParseFloat(v.token(), 64)
	return f, err == nil
}

// Text returns a string with its escapes decoded. It shares memory with the document if
// there are none.
func (v Value) Text() (string, bool) {
	if v.tag() != nodeString {
		return "", false
	}
	return decoded(v.token()), true
}

// String returns the JSON of the value as it is in the text, so that it can be printed. The
// content of a JSON string is what Text returns.
func (v Value) String() string {
	if v.tape == nil {
		return "<missing>"
	}
	return v.tape.raw(v.at)
}

// Get returns the first member of an object with this key.
func (v Value) Get(key string) Value {
	for k, member := range v.Members() {
		if k == key {
			return member
		}
	}
	return Value{}
}

// Index returns an element of an array.
func (v Value) Index(i int) Value {
	for element := range v.Elements() {
		if i == 0 {
			return element
		}
		i--
	}
	return Value{}
}

// Pointer returns what a JSON Pointer (RFC 6901) leads to, for example /users/0/name.
func (v Value) Pointer(pointer string) Value {
	if pointer == "" {
		return v
	}
	if pointer[0] != '/' {
		return Value{}
	}
	for _, token := range strings.Split(pointer[1:], "/") {
		if v.tag() == nodeArray {
			i, err := strconv.ParseUint(token, 10, 31)
			if err != nil || (len(token) > 1 && token[0] == '0') {
				return Value{}
			}
			v = v.Index(int(i))
			continue
		}
		v = v.Get(strings.ReplaceAll(strings.ReplaceAll(token, "~1", "/"), "~0", "~"))
	}
	return v
}

// Len counts the elements of an array or the members of an object.
func (v Value) Len() int {
	switch v.tag() {
	case nodeArray:
		return v.tape.count(v.at)
	case nodeObject:
		return v.tape.count(v.at) / 2
	}
	return 0
}

// count is the number of values in a container, keys included.
func (t *tape) count(at int) (n int) {
	for at++; !t.node(at).isEnd(); at = t.behind(at) {
		n++
	}
	return n
}

// Elements goes through an array.
func (v Value) Elements() iter.Seq[Value] {
	return func(yield func(Value) bool) {
		if v.tag() != nodeArray {
			return
		}
		for at := v.at + 1; !v.tape.node(at).isEnd(); at = v.tape.behind(at) {
			if !yield(Value{v.tape, at}) {
				return
			}
		}
	}
}

// Members goes through an object, in the order of the text.
func (v Value) Members() iter.Seq2[string, Value] {
	return func(yield func(string, Value) bool) {
		if v.tag() != nodeObject {
			return
		}
		for at := v.at + 1; !v.tape.node(at).isEnd(); at = v.tape.behind(at + 1) {
			if !yield(decoded(v.tape.token(v.tape.node(at))), Value{v.tape, at + 1}) {
				return
			}
		}
	}
}

// Decode stores the value in what `to` points to, as Unmarshal does.
func (v Value) Decode(to any) error {
	if v.tape == nil {
		return &Error{Message: "there is no such value"}
	}
	return unmarshal(v.tape, v.at, to)
}

// decoded is the text of a string token. The parser has checked its escapes.
func decoded(raw string) string {
	at := strings.IndexByte(raw, '\\')
	if at < 0 {
		return raw
	}
	out := make([]byte, 0, len(raw))
	for at >= 0 {
		out = append(out, raw[:at]...)
		escape := raw[at+1]
		raw = raw[at+2:]
		switch escape {
		case 'n':
			out = append(out, '\n')
		case 't':
			out = append(out, '\t')
		case 'r':
			out = append(out, '\r')
		case 'b':
			out = append(out, '\b')
		case 'f':
			out = append(out, '\f')
		case 'u':
			r := hex(raw)
			raw = raw[4:]
			if utf16.IsSurrogate(r) {
				pair := rune(utf8.RuneError)
				if len(raw) >= 6 && raw[0] == '\\' && raw[1] == 'u' {
					pair = utf16.DecodeRune(r, hex(raw[2:]))
				}
				if r = pair; r != utf8.RuneError {
					raw = raw[6:]
				}
			}
			out = utf8.AppendRune(out, r)
		default: // " \ /
			out = append(out, escape)
		}
		at = strings.IndexByte(raw, '\\')
	}
	return string(append(out, raw...))
}

func hex(s string) rune {
	n, _ := strconv.ParseUint(s[:4], 16, 32)
	return rune(n)
}
