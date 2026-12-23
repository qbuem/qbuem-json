package qbuem

import (
	"encoding"
	"encoding/json"
	"reflect"
	"strconv"
	"strings"
	"sync"
	"unicode"
	"unsafe"
)

// Unmarshal stores the values of a text in what `to` points to. It follows the rules of
// encoding/json: tags, embedded structs, keys in another case, json.Unmarshaler and
// encoding.TextUnmarshaler. Values of a wrong type give a *json.UnmarshalTypeError, after
// everything else has been stored; a text that is not JSON gives an *Error.
//
// It differs in two things. Text that is not UTF-8 is an error. A slice always gets new
// memory, so that nothing of its old elements can show up again.
func Unmarshal(json []byte, to any) error {
	p := parsers.Get().(*parser)
	defer p.release()
	text := view(json) // strings are copied out of it
	nodes, err := p.parse(text)
	if err != nil {
		return err
	}
	return unmarshal(&tape{text, nodes}, 0, to)
}

func unmarshal(t *tape, at int, to any) error {
	v := reflect.ValueOf(to)
	if v.Kind() != reflect.Pointer || v.IsNil() {
		return &json.InvalidUnmarshalError{Type: reflect.TypeOf(to)}
	}
	d := decoder{tape: t}
	decoderOf(v.Type().Elem())(&d, at, v.UnsafePointer())
	return d.err
}

type decoder struct {
	*tape
	err error // the first one
}

// A decodeFunc stores the value at a position in a variable of the type it was made for.
type decodeFunc func(d *decoder, at int, to unsafe.Pointer)

func (d *decoder) fail(err error) {
	if d.err == nil {
		d.err = err
	}
}

func (d *decoder) wrongType(at int, t reflect.Type) {
	n := d.node(at)
	what := Value{d.tape, at}.Kind().String()
	if n.tag() == nodeInt || n.tag() == nodeNumber {
		what += " " + d.token(n)
	}
	d.fail(&json.UnmarshalTypeError{Value: what, Type: t, Offset: int64(n.start())})
}

// string is a string token as a string of its own.
func (d *decoder) string(n node) string {
	raw := d.token(n)
	if s := decoded(raw); len(s) != len(raw) { // it has been copied for its escapes
		return s
	}
	return strings.Clone(raw)
}

var decoders sync.Map // reflect.Type to decodeFunc

func decoderOf(t reflect.Type) decodeFunc {
	if f, ok := decoders.Load(t); ok {
		return f.(decodeFunc)
	}
	// Types may contain themselves: until it is made, there is one that waits for it.
	var made decodeFunc
	var ready sync.WaitGroup
	ready.Add(1)
	waiting := decodeFunc(func(d *decoder, at int, to unsafe.Pointer) {
		ready.Wait()
		made(d, at, to)
	})
	if f, loaded := decoders.LoadOrStore(t, waiting); loaded {
		return f.(decodeFunc)
	}
	made = makeDecoder(t)
	ready.Done()
	decoders.Store(t, made)
	return made
}

var (
	unmarshalerType     = reflect.TypeFor[json.Unmarshaler]()
	textUnmarshalerType = reflect.TypeFor[encoding.TextUnmarshaler]()
)

func makeDecoder(t reflect.Type) decodeFunc {
	if t.Kind() == reflect.Pointer {
		return pointerDecoder(t)
	}
	if p := reflect.PointerTo(t); p.Implements(unmarshalerType) ||
		p.Implements(textUnmarshalerType) || t == reflect.TypeFor[json.Number]() {
		return standardDecoder(t)
	}
	switch t.Kind() {
	case reflect.Bool:
		return func(d *decoder, at int, to unsafe.Pointer) {
			switch d.node(at).tag() {
			case nodeTrue:
				*(*bool)(to) = true
			case nodeFalse:
				*(*bool)(to) = false
			case 0:
			default:
				d.wrongType(at, t)
			}
		}
	case reflect.String:
		return func(d *decoder, at int, to unsafe.Pointer) {
			if n := d.node(at); n.tag() == nodeString {
				*(*string)(to) = d.string(n)
			} else if n.tag() != 0 {
				d.wrongType(at, t)
			}
		}
	case reflect.Int:
		return intDecoder[int](t)
	case reflect.Int8:
		return intDecoder[int8](t)
	case reflect.Int16:
		return intDecoder[int16](t)
	case reflect.Int32:
		return intDecoder[int32](t)
	case reflect.Int64:
		return intDecoder[int64](t)
	case reflect.Uint:
		return uintDecoder[uint](t)
	case reflect.Uint8:
		return uintDecoder[uint8](t)
	case reflect.Uint16:
		return uintDecoder[uint16](t)
	case reflect.Uint32:
		return uintDecoder[uint32](t)
	case reflect.Uint64:
		return uintDecoder[uint64](t)
	case reflect.Uintptr:
		return uintDecoder[uintptr](t)
	case reflect.Float32:
		return floatDecoder[float32](t, 32)
	case reflect.Float64:
		return floatDecoder[float64](t, 64)
	case reflect.Struct:
		return structDecoder(t)
	case reflect.Slice:
		return sliceDecoder(t)
	case reflect.Array:
		return arrayDecoder(t)
	case reflect.Map:
		return mapDecoder(t)
	case reflect.Interface:
		if t.NumMethod() == 0 {
			return decodeAny
		}
	}
	return standardDecoder(t)
}

// standardDecoder leaves types with rules of their own to encoding/json.
func standardDecoder(t reflect.Type) decodeFunc {
	return func(d *decoder, at int, to unsafe.Pointer) {
		if err := json.Unmarshal([]byte(d.raw(at)), reflect.NewAt(t, to).Interface()); err != nil {
			d.fail(err)
		}
	}
}

// integer reads up to 18 digits, which is nearly all of them.
func integer(token string) (n int64, ok bool) {
	digits := token
	if token[0] == '-' {
		digits = token[1:]
	}
	if len(digits) > 18 {
		return 0, false
	}
	for i := 0; i < len(digits); i++ {
		n = n*10 + int64(digits[i]-'0')
	}
	if len(digits) != len(token) {
		n = -n
	}
	return n, true
}

func intDecoder[T int | int8 | int16 | int32 | int64](t reflect.Type) decodeFunc {
	return func(d *decoder, at int, to unsafe.Pointer) {
		n := d.node(at)
		if n.tag() == nodeInt {
			v, ok := integer(d.token(n))
			if !ok {
				var err error
				v, err = strconv.ParseInt(d.token(n), 10, 64)
				ok = err == nil
			}
			if ok && int64(T(v)) == v {
				*(*T)(to) = T(v)
				return
			}
		}
		if n.tag() != 0 {
			d.wrongType(at, t)
		}
	}
}

func uintDecoder[T uint | uint8 | uint16 | uint32 | uint64 | uintptr](t reflect.Type) decodeFunc {
	return func(d *decoder, at int, to unsafe.Pointer) {
		n := d.node(at)
		if n.tag() == nodeInt {
			small, ok := integer(d.token(n))
			v := uint64(small)
			if !ok || d.token(n)[0] == '-' {
				var err error
				v, err = strconv.ParseUint(d.token(n), 10, 64)
				ok = err == nil
			}
			if ok && uint64(T(v)) == v {
				*(*T)(to) = T(v)
				return
			}
		}
		if n.tag() != 0 {
			d.wrongType(at, t)
		}
	}
}

func floatDecoder[T float32 | float64](t reflect.Type, bits int) decodeFunc {
	return func(d *decoder, at int, to unsafe.Pointer) {
		n := d.node(at)
		if n.tag() == nodeInt || n.tag() == nodeNumber {
			if v, err := strconv.ParseFloat(d.token(n), bits); err == nil {
				*(*T)(to) = T(v)
				return
			}
		}
		if n.tag() != 0 {
			d.wrongType(at, t)
		}
	}
}

func pointerDecoder(t reflect.Type) decodeFunc {
	element := t.Elem()
	decode := decoderOf(element)
	return func(d *decoder, at int, to unsafe.Pointer) {
		p := (*unsafe.Pointer)(to)
		if d.node(at).tag() == 0 {
			*p = nil
			return
		}
		if *p == nil {
			*p = reflect.New(element).UnsafePointer()
		}
		decode(d, at, *p)
	}
}

func sliceDecoder(t reflect.Type) decodeFunc {
	element := t.Elem()
	if element.Kind() == reflect.Uint8 { // base64
		return standardDecoder(t)
	}
	decode, size := decoderOf(element), element.Size()
	return func(d *decoder, at int, to unsafe.Pointer) {
		switch d.node(at).tag() {
		case nodeArray:
			n := d.count(at)
			slice := reflect.MakeSlice(t, n, n)
			first := slice.UnsafePointer()
			at++
			for i := range n {
				decode(d, at, unsafe.Add(first, uintptr(i)*size))
				at = d.behind(at)
			}
			reflect.NewAt(t, to).Elem().Set(slice)
		case 0:
			reflect.NewAt(t, to).Elem().SetZero()
		default:
			d.wrongType(at, t)
		}
	}
}

func arrayDecoder(t reflect.Type) decodeFunc {
	element, length := t.Elem(), t.Len()
	decode, size := decoderOf(element), element.Size()
	return func(d *decoder, at int, to unsafe.Pointer) {
		switch d.node(at).tag() {
		case nodeArray:
			i := 0
			for at++; !d.node(at).isEnd() && i < length; at = d.behind(at) {
				decode(d, at, unsafe.Add(to, uintptr(i)*size))
				i++
			}
			for ; i < length; i++ {
				reflect.NewAt(element, unsafe.Add(to, uintptr(i)*size)).Elem().SetZero()
			}
		case 0:
		default:
			d.wrongType(at, t)
		}
	}
}

func mapDecoder(t reflect.Type) decodeFunc {
	key, element := t.Key(), t.Elem()
	if key.Kind() != reflect.String || reflect.PointerTo(key).Implements(textUnmarshalerType) {
		return standardDecoder(t)
	}
	decode := decoderOf(element)
	return func(d *decoder, at int, to unsafe.Pointer) {
		m := reflect.NewAt(t, to).Elem()
		switch d.node(at).tag() {
		case nodeObject:
			if m.IsNil() {
				m.Set(reflect.MakeMapWithSize(t, d.count(at)/2))
			}
			k, v := reflect.New(key).Elem(), reflect.New(element).Elem()
			for at++; !d.node(at).isEnd(); at = d.behind(at + 1) {
				k.SetString(d.string(d.node(at)))
				v.SetZero()
				decode(d, at+1, v.Addr().UnsafePointer())
				m.SetMapIndex(k, v)
			}
		case 0:
			m.SetZero()
		default:
			d.wrongType(at, t)
		}
	}
}

func decodeAny(d *decoder, at int, to unsafe.Pointer) {
	p := (*any)(to)
	if *p != nil && reflect.TypeOf(*p).Kind() == reflect.Pointer { // it may be stored in there
		standardDecoder(reflect.TypeFor[any]())(d, at, to)
		return
	}
	*p, _ = d.any(at)
}

// any returns the value as encoding/json gives it, and the position behind it.
func (d *decoder) any(at int) (any, int) {
	n := d.node(at)
	switch n.tag() {
	case nodeTrue, nodeFalse:
		return n.tag() == nodeTrue, at + 1
	case nodeInt, nodeNumber:
		token := d.token(n)
		if n.tag() == nodeInt && len(token) <= 15 && token != "-0" {
			v, _ := integer(token)
			return float64(v), at + 1
		}
		f, err := strconv.ParseFloat(token, 64)
		if err != nil {
			d.wrongType(at, reflect.TypeFor[float64]())
			return nil, at + 1
		}
		return f, at + 1
	case nodeString:
		return d.string(n), at + 1
	case nodeArray:
		list := make([]any, d.count(at))
		at++
		for i := range list {
			list[i], at = d.any(at)
		}
		return list, at + 1
	case nodeObject:
		m := make(map[string]any, d.count(at)/2)
		for at++; !d.node(at).isEnd(); {
			key := d.string(d.node(at))
			m[key], at = d.any(at + 1)
		}
		return m, at + 1
	}
	return nil, at + 1
}

// field is a member that a struct has, itself or through embedded structs.
type field struct {
	name   string
	tagged bool
	decode decodeFunc
	steps  []step
}

// step leads from a struct to a field, or to an embedded struct behind a pointer.
type step struct {
	offset  uintptr
	pointer reflect.Type // what it points to, if there is a pointer to follow
}

func (f *field) in(p unsafe.Pointer) unsafe.Pointer {
	for i := range f.steps {
		s := &f.steps[i]
		p = unsafe.Add(p, s.offset)
		if s.pointer != nil {
			next := (*unsafe.Pointer)(p)
			if *next == nil {
				*next = reflect.New(s.pointer).UnsafePointer()
			}
			p = *next
		}
	}
	return p
}

func structDecoder(t reflect.Type) decodeFunc {
	fields, ok := fieldsOf(t)
	if !ok {
		return standardDecoder(t)
	}
	byName := make(map[string]int, len(fields))
	for i := range fields {
		byName[fields[i].name] = i
	}
	find := func(raw string) int {
		key := decoded(raw)
		if i, ok := byName[key]; ok {
			return i
		}
		for i := range fields {
			if strings.EqualFold(fields[i].name, key) {
				return i
			}
		}
		return -1
	}
	return func(d *decoder, at int, to unsafe.Pointer) {
		switch d.node(at).tag() {
		case nodeObject:
			next := 0 // members mostly come in the order of the fields
			for at++; !d.node(at).isEnd(); at = d.behind(at + 1) {
				key := d.token(d.node(at))
				i := next
				if i >= len(fields) || fields[i].name != key {
					if i = find(key); i < 0 {
						continue
					}
				}
				next = i + 1
				f := &fields[i]
				before := d.err
				f.decode(d, at+1, f.in(to))
				if d.err != before {
					if e, ok := d.err.(*json.UnmarshalTypeError); ok {
						if e.Struct == "" {
							e.Struct = t.Name()
						}
						e.Field = strings.TrimSuffix(f.name+"."+e.Field, ".")
					}
				}
			}
		case 0:
		default:
			d.wrongType(at, t)
		}
	}
}

// fieldsOf lists the fields by the rules of encoding/json. It is false for the rare structs
// that have ",string" or an embedded pointer to a struct that is not exported.
func fieldsOf(t reflect.Type) ([]field, bool) {
	type level struct {
		t     reflect.Type
		steps []step
	}
	var found []field
	taken := map[string]bool{} // names of the levels above
	seen := map[reflect.Type]bool{t: true}
	for current := []level{{t: t}}; len(current) > 0; {
		var next []level
		var here []field
		for _, l := range current {
			for i := range l.t.NumField() {
				sf := l.t.Field(i)
				name, options, _ := strings.Cut(sf.Tag.Get("json"), ",")
				if sf.Tag.Get("json") == "-" {
					continue
				}
				target := sf.Type
				if target.Kind() == reflect.Pointer && target.Name() == "" {
					target = target.Elem()
				}
				embedded := sf.Anonymous && target.Kind() == reflect.Struct
				if !sf.IsExported() && !embedded {
					continue
				}
				steps := append(append([]step(nil), l.steps...), step{offset: sf.Offset})
				if !validName(name) {
					name = ""
				}
				if embedded && name == "" {
					if sf.Type.Kind() == reflect.Pointer {
						if !sf.IsExported() {
							return nil, false
						}
						steps[len(steps)-1].pointer = target
					}
					next = append(next, level{target, steps})
					continue
				}
				if !sf.IsExported() && sf.Type.Kind() == reflect.Pointer {
					return nil, false
				}
				if hasOption(options, "string") {
					return nil, false
				}
				f := field{name: name, tagged: name != "", steps: steps}
				if name == "" {
					f.name = sf.Name
				}
				f.decode = decoderOf(sf.Type)
				here = append(here, f)
			}
		}
		// The same name twice on a level: the one with a tag wins, otherwise none does.
		names := map[string][]int{}
		for i, f := range here {
			names[f.name] = append(names[f.name], i)
		}
		for i, f := range here {
			same, tagged := names[f.name], 0
			for _, j := range same {
				if here[j].tagged {
					tagged++
				}
			}
			if !taken[f.name] && (len(same) == 1 || (f.tagged && tagged == 1)) {
				found = append(found, here[i])
			}
		}
		for name := range names {
			taken[name] = true
		}
		current = nil
		count := map[reflect.Type]int{}
		for _, l := range next {
			count[l.t]++
		}
		for _, l := range next {
			if count[l.t] > 1 {
				return nil, false // embedded twice
			}
			if !seen[l.t] {
				seen[l.t] = true
				current = append(current, l)
			}
		}
	}
	return found, true
}

func hasOption(options, name string) bool {
	for option := range strings.SplitSeq(options, ",") {
		if option == name {
			return true
		}
	}
	return false
}

// validName reports whether encoding/json takes a tag as a name.
func validName(s string) bool {
	for _, c := range s {
		if !strings.ContainsRune("!#$%&()*+-./:;<=>?@[]^_{|}~ ", c) && !unicode.IsLetter(c) &&
			!unicode.IsDigit(c) {
			return false
		}
	}
	return s != ""
}
