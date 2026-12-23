package qbuem

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"net/netip"
	"reflect"
	"runtime"
	"strings"
	"sync"
	"testing"
	"time"
)

type Base struct {
	ID      int64 `json:"id"`
	Created time.Time
	Shadow  string `json:"shadow"`
}
type hidden struct{ Inner string }
type Extra struct {
	Note   *string `json:"note,omitempty"`
	Shadow int     `json:"shadow"`
}
type Name string
type Level struct {
	Price, Size float64
	Next        *Level
}

// everything has all that Unmarshal treats in a way of its own.
type everything struct {
	Base
	hidden
	*Extra
	Shadow  bool   `json:"shadow"`
	A       string `json:"a"`
	B       Name
	Dash    int `json:"-,"`
	Not     int `json:"-"`
	private int
	I8      int8
	I32     int32
	U8      uint8
	U64     uint64
	F32     float32
	F64     float64 `json:"b"`
	OK      bool    `json:"true"`
	P       **int
	S       []int
	SS      [][]string
	Bytes   []byte
	Arr     [2]int16
	M       map[string]int `json:"0"`
	MS      map[Name]Level
	MI      map[int]string
	Any     any
	Raw     json.RawMessage
	Num     json.Number
	Addr    netip.Addr
	Big     *big.Int
	Levels  []Level `json:"levels"`
	F       func()
	Unicode string `json:"한글"`
}
type quoted struct {
	N int `json:",string"`
	S string
}

var samples = []func() any{
	func() any { return new(any) }, func() any { return new(everything) },
	func() any { return new([]everything) }, func() any { return new(map[string]everything) },
	func() any { return new(string) }, func() any { return new(int) },
	func() any { return new(uint16) }, func() any { return new(float64) },
	func() any { return new([]any) }, func() any { return new(map[string]any) },
	func() any { return new([3]*Level) }, func() any { return new(quoted) },
	func() any {
		one, two := 1, &struct{ A int }{5}
		return &everything{A: "old", P: func() **int { p := &one; return &p }(), Any: two,
			M: map[string]int{"old": 1}, Arr: [2]int16{7, 7}, Extra: &Extra{Shadow: 3}}
	},
}

// compare reads the text into all samples. encoding/json has to agree.
func compare(t *testing.T, text []byte) {
	t.Helper()
	valid := Validate(text) == nil
	if valid && !json.Valid(text) {
		t.Fatalf("not JSON, but accepted: %q", text)
	}
	if !valid {
		var v any
		if Unmarshal(text, &v) == nil {
			t.Fatalf("Validate and Unmarshal do not agree on %q", text)
		}
		return // encoding/json takes text that is not UTF-8
	}
	for i, sample := range samples {
		ours, theirs := sample(), sample()
		e1, e2 := Unmarshal(text, ours), json.Unmarshal(text, theirs)
		if (e1 == nil) != (e2 == nil) {
			t.Fatalf("%q into %T (%d):\n ours   %v\n theirs %v", text, ours, i, e1, e2)
		}
		if e2 == nil && !reflect.DeepEqual(ours, theirs) {
			t.Fatalf("%q into %T (%d):\n ours   %+v\n theirs %+v", text, ours, i, ours, theirs)
		}
	}
	doc, err := Parse(text)
	if err != nil {
		t.Fatal(err)
	}
	walk(t, doc.Root())
	var v any
	if json.Unmarshal(text, &v) == nil {
		var w any
		if err := doc.Root().Decode(&w); err != nil || !reflect.DeepEqual(v, w) {
			t.Fatalf("Decode of %q: %v", text, err)
		}
	}
}

func walk(t *testing.T, v Value) {
	if !json.Valid([]byte(v.String())) {
		t.Fatalf("not a value: %s", v)
	}
	n := 0
	for e := range v.Elements() {
		walk(t, e)
		n++
	}
	for _, m := range v.Members() {
		walk(t, m)
		n++
	}
	if n != v.Len() {
		t.Fatalf("Len of %s is %d", v, v.Len())
	}
}

var seeds = []string{
	`null`, `-0`, `1e400`, `[1,2.5,-3]`, `"a\n\u00e9\ud83d\ude00\ud800x\ud800\u0041"`, `18446744073709551615`,
	`{"id":5,"Created":"2026-01-02T03:04:05Z","Inner":"x","note":"n","shadow":true,"a":"\"","b":1.5}`,
	`{"ID":5,"A":"x","-":3,"private":4,"I8":300,"U8":-1,"F32":1e39,"P":7,"S":[1,"x",3]}`,
	`{"SS":[["a"],null,[]],"Bytes":"aGk=","Arr":[1],"0":{"x":1,"y":null},"MS":{"k":{"Price":1}}}`,
	`{"MI":{"5":"five"},"Any":{"a":[1,{}],"A":7},"Raw":[1, 2],"Num":12.50,"Addr":"::1","Big":123456789012345678901}`,
	`{"levels":[{"Price":1,"Next":{"Size":2,"Next":null}}],"F":null,"한글":"값","U64":18446744073709551615}`,
	`{"N":"5","S":"x"}`, `{"N":5}`, `{"a":null,"b":null,"true":null,"P":null,"S":null,"Arr":null,"Raw":null}`,
	`{"a":"1","a":"2","A":"3"}`, `{"Arr":[1,2,3],"i32":-2147483648,"I32":2147483648}`, `[[],[[]],{}]`,
}

func TestAgreesWithEncodingJSON(t *testing.T) {
	for _, seed := range seeds {
		compare(t, []byte(seed))
	}
	// Members of all kinds with values of all kinds.
	values := []string{`null`, `true`, `false`, `0`, `-1`, `255`, `1.5`, `1e2`, `""`, `"x\ty"`, `"5"`,
		`[]`, `[1]`, `["a"]`, `{}`, `{"a":1}`, `{"1":"x"}`, `-9223372036854775809`}
	r := rand.New(rand.NewSource(1))
	fields := reflect.VisibleFields(reflect.TypeFor[everything]())
	for range 4000 {
		var parts []string
		for range r.Intn(6) {
			f := fields[r.Intn(len(fields))]
			name, _, _ := strings.Cut(f.Tag.Get("json"), ",")
			if name == "" {
				name = f.Name
			}
			if r.Intn(8) == 0 {
				name = strings.ToUpper(name)
			}
			parts = append(parts, fmt.Sprintf("%q:%s", name, values[r.Intn(len(values))]))
		}
		compare(t, []byte("{"+strings.Join(parts, " , ")+"}"))
	}
}

func FuzzUnmarshal(f *testing.F) {
	for _, seed := range seeds {
		f.Add([]byte(seed))
	}
	f.Fuzz(func(t *testing.T, text []byte) {
		if strings.Count(string(text), "[")+strings.Count(string(text), "{") < 1000 {
			compare(t, text)
		}
	})
}

func TestErrors(t *testing.T) {
	var v everything
	var syntax *Error
	if err := Unmarshal([]byte("{\"a\":1,\n \"b\":}"), &v); !errors.As(err, &syntax) ||
		syntax.Line != 2 || syntax.Column != 6 || !strings.Contains(err.Error(), "line 2") {
		t.Errorf("%#v", err)
	}
	var kind *json.UnmarshalTypeError
	err := Unmarshal([]byte(`{"levels":[{"Next":{"Price":"x"}}],"a":"still stored"}`), &v)
	if !errors.As(err, &kind) || kind.Field != "levels.Next.Price" || v.A != "still stored" {
		t.Errorf("%v %q", err, v.A)
	}
	for _, to := range []any{nil, v, (*int)(nil)} {
		if Unmarshal([]byte(`1`), to) == nil {
			t.Errorf("no error for %T", to)
		}
	}
	for _, text := range []string{"", " ", "[1,]", "\"\xff\"", strings.Repeat("[", 100000), "1 2"} {
		if _, err := Parse([]byte(text)); err == nil || Validate([]byte(text)) == nil {
			t.Errorf("accepted: %.20q", text)
		}
	}
}

func TestValue(t *testing.T) {
	text := []byte(`{"a":[1,{"b/c":"x\n"},[]],"n":-1,"a":2,"u":18446744073709551615,"t":true,"z":null}`)
	doc, err := Parse(text)
	if err != nil {
		t.Fatal(err)
	}
	for i := range text { // the document has its own copy
		text[i] = 'X'
	}
	root := doc.Root()
	if s, ok := root.Pointer("/a/1/b~1c").Text(); s != "x\n" || !ok {
		t.Errorf("%q", s)
	}
	if n, ok := root.Get("n").Int64(); n != -1 || !ok {
		t.Error(n)
	}
	if n, ok := root.Get("u").Uint64(); n != math.MaxUint64 || !ok {
		t.Error(n)
	}
	if b, ok := root.Get("t").Bool(); !b || !ok || root.Get("z").Kind() != Null || root.Len() != 6 {
		t.Error("t, z or Len")
	}
	for _, p := range []string{"/x", "/a/3", "/a/01", "/a/-", "/a/+1", "/n/0", "a", "/a/99999999999"} {
		v := root.Pointer(p)
		_, isInt := v.Int64()
		_, isText := v.Text()
		if v.Exists() || v.Kind() != Missing || isInt || isText || v.Get("x").Index(1).Exists() ||
			v.Len() != 0 || v.String() != "<missing>" || v.Decode(new(any)) == nil {
			t.Errorf("%s leads to %v", p, v)
		}
	}
	var list []any
	if err := root.Get("a").Decode(&list); err != nil || len(list) != 3 {
		t.Error(err, list)
	}
	if fmt.Sprint(root.Get("a")) != `[1,{"b/c":"x\n"},[]]` {
		t.Error(root.Get("a"))
	}
}

func TestTexts(t *testing.T) {
	check := func(want string) func([]byte, error) {
		return func(got []byte, err error) {
			t.Helper()
			if string(got) != want || err != nil {
				t.Errorf("%s, not %s (%v)", got, want, err)
			}
		}
	}
	check(`{"a":2,"b":1}`)(Canonicalize([]byte(`{"b":1.0,"a":2}`)))
	check(`[8]`)(Query([]byte(`[{"p":8},{"p":12}]`), "$[?@.p<10].p"))
	check(`{"a":2}`)(ApplyPatch([]byte(`{"a":1}`), []byte(`[{"op":"replace","path":"/a","value":2}]`)))
	check(`[{"op":"replace","path":"/a","value":2}]`)(Diff([]byte(`{"a":1}`), []byte(`{"a":2}`)))
	check(`[1]`)(Format([]byte(" [ 1 ] "), 0))
	check("[\n  1\n]")(Format([]byte("[1]"), 2))
	for _, f := range []func() ([]byte, error){
		func() ([]byte, error) { return Query([]byte("[]"), "$[") },
		func() ([]byte, error) { return Query([]byte("[]"), "") },
		func() ([]byte, error) { return Canonicalize(nil) },
		func() ([]byte, error) { return Format([]byte("[1"), 0) },
		func() ([]byte, error) { return Format([]byte("[1]"), -1) },
	} {
		if got, err := f(); err == nil || got != nil || err.Error() == "" {
			t.Errorf("%q %v", got, err)
		}
	}
}

// Many goroutines, and errors that belong to the right one.
func TestGoroutines(t *testing.T) {
	doc, _ := ParseString(seeds[6])
	var group sync.WaitGroup
	for g := range 4 * runtime.NumCPU() {
		group.Add(1)
		go func() {
			defer group.Done()
			bad := []byte(strings.Repeat("\n", g) + "x")
			for range 300 {
				var v everything
				if err := Unmarshal([]byte(seeds[6]), &v); err != nil || v.ID != 5 {
					t.Error(err, v)
				}
				if e := Unmarshal(bad, &v).(*Error); e.Line != g+1 {
					t.Errorf("line %d, not %d", e.Line, g+1)
				}
				if s, _ := doc.Root().Get("Inner").Text(); s != "x" {
					t.Error(s)
				}
			}
		}()
	}
	group.Wait()
}

// Nothing that was read may share memory with the input or with the pool.
func TestResultsOwnTheirMemory(t *testing.T) {
	text := []byte(`{"a":"first","S":[1,2],"Any":["x",{"k":"v"}],"Raw":[7]}`)
	var v everything
	if err := Unmarshal(text, &v); err != nil {
		t.Fatal(err)
	}
	copy(text, bytes.Repeat([]byte("Z"), len(text)))
	runtime.GC()
	want := []any{"x", map[string]any{"k": "v"}}
	if v.A != "first" || !reflect.DeepEqual(v.Any, want) || string(v.Raw) != "[7]" {
		t.Errorf("%+v", v)
	}
}

type user struct {
	ID     int64    `json:"id"`
	Name   string   `json:"name"`
	Score  float64  `json:"score"`
	Active bool     `json:"active"`
	Tags   []string `json:"tags"`
}

func users(n int) []byte {
	list := make([]user, n)
	for i := range list {
		list[i] = user{int64(i * 7), fmt.Sprint("user", i), float64(i) + 0.25, i%3 == 0, []string{"a", "bc", "def"}}
	}
	text, _ := json.Marshal(list)
	return text
}

func BenchmarkUnmarshal(b *testing.B) {
	korean := []byte("[" + strings.Repeat(`"오늘도 좋은 하루 되세요. 안녕하세요.",`, 1000) + `""]`)
	for _, c := range []struct {
		name string
		text []byte
		to   func() any
	}{
		{"OneUser", users(1), func() any { return new([]user) }},
		{"1000Users", users(1000), func() any { return new([]user) }},
		{"1000UsersAny", users(1000), func() any { return new(any) }},
		{"Korean", korean, func() any { return new([]string) }},
	} {
		for _, lib := range []struct {
			name string
			f    func([]byte, any) error
		}{{"std", json.Unmarshal}, {"qbuem", Unmarshal}} {
			b.Run(c.name+"/"+lib.name, func(b *testing.B) {
				b.SetBytes(int64(len(c.text)))
				b.ReportAllocs()
				for b.Loop() {
					if err := lib.f(c.text, c.to()); err != nil {
						b.Fatal(err)
					}
				}
			})
		}
	}
}

func BenchmarkOneField(b *testing.B) {
	text := users(1000)
	b.Run("std", func(b *testing.B) {
		for b.Loop() {
			var v []struct {
				ID int64 `json:"id"`
			}
			_ = json.Unmarshal(text, &v)
		}
	})
	b.Run("qbuem", func(b *testing.B) {
		for b.Loop() {
			doc, _ := Parse(text)
			doc.Root().Pointer("/0/id").Int64()
		}
	})
}
