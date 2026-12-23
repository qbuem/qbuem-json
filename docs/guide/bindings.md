# Language Bindings

The parser is C++, but you do not have to be. There are packages for Python, Go, Rust and JavaScript, and a C
interface for everything else.

| | What it does best | Needs |
|---|---|---|
| [**Python**](#python) | `loads` and `dumps` like the `json` module, 2 to 14 times as fast | CPython 3.9 |
| [**Go**](#go) | `Unmarshal` like `encoding/json`, 1.6 to 4.1 times as fast | Go 1.24, cgo |
| [**Rust**](#rust) | reads your `serde` types; `Document` without copies | Rust 1.71 |
| [**JavaScript**](#javascript) | canonical JSON, JSONPath and JSON Patch, which it lacks | WebAssembly |
| [**C**](#c) | everything: parse, look, change, write | a C compiler |

Linux and macOS, x86-64 and ARM. Building one from source needs a compiler for C++20.

All of them are strict (RFC 8259), decode every escape, keep large integers and say where a mistake is. CI
compares them with the usual library of the language, on random and on broken input.

## Installing them

The packages of a version are at its [release on GitHub](https://github.com/qbuem/qbuem-json/releases).

| | |
|---|---|
| Python | `pip install <file>.whl`, or `pip install "git+https://github.com/qbuem/qbuem-json#subdirectory=bindings/python"` |
| Go | `go get github.com/qbuem/qbuem-json/bindings/go/v2` |
| Rust | `cargo add qbuem-json --git https://github.com/qbuem/qbuem-json` |
| JavaScript | `npm install <file>.tgz` |
| C | `cmake -B build -DQBUEM_JSON_BUILD_BINDINGS=ON`, then link `qbuem_json_c` |

They are not on PyPI, crates.io or npm yet.

## Why they are fast, and where they are not

A call from Go or Rust into C++ takes longer than reading a small number. So there is only one: the C++ side
checks the whole text and writes a list of what is where into memory that belongs to the *caller*. Your language
reads that list itself. There is nothing to free, and nothing that could be used after it was freed.

The time that is left is mostly spent on making the strings, lists and structs of your language. That part is
the same for every library, so do not expect wonders there. The gain is largest where few of them are made: if you
read one field of a large text.

**Python 3.14.** How many times as fast as the others, x86-64 / ARM. Above 1 we are faster:

| | than `json` | than orjson |
|:---|---:|---:|
| `loads`, 1000 objects (150 kB) | **1.8x** / **1.8x** | 0.93x / 0.87x |
| `loads`, one small object | **3.7x** / **3.4x** | 0.89x / 0.90x |
| `loads`, Korean text | **1.7x** / **1.6x** | 1.02x / 1.01x |
| `loads`, 10,000 real numbers | **4.3x** / **3.8x** | 0.78x / 0.68x |
| `loads`, twitter.json (630 kB) | **3.1x** / **3.1x** | 0.81x / 0.81x |
| one field of 1000 objects: `parse` | **16.4x** / **15.3x** | **8.4x** / **7.4x** |
| `dumpb`, 1000 objects | **6.5x** / **5.3x** | 0.69x / 0.64x |
| `dumpb`, one small object | **8.6x** / **6.5x** | 0.58x / 0.65x |
| `dumpb`, Korean text | **7.6x** / **5.6x** | 0.30x / 0.42x |
| `dumpb`, 10,000 real numbers | **14.4x** / **11.7x** | 0.94x / 0.93x |
| `dumpb`, twitter.json | **4.9x** / **4.5x** | 0.50x / 0.60x |

**Go.** How many times as fast as `encoding/json`:

| | x86-64 | ARM |
|:---|---:|---:|
| `Unmarshal`, one small struct | **1.8x** | **1.6x** |
| `Unmarshal`, 1000 structs | **2.4x** | **2.5x** |
| `Unmarshal`, 1000 objects into `any` | **4.1x** | **3.3x** |
| `Unmarshal`, Korean strings | **4.0x** | **3.7x** |
| one field of 1000 objects: `Parse` | **9.5x** | **9.2x** |

**Rust.** How many times as fast as `serde_json`:

| | x86-64 | ARM |
|:---|---:|---:|
| `from_slice`, one small struct | **1.1x** | 0.93x |
| `from_slice`, 1000 structs | **1.2x** | **1.1x** |
| `from_slice`, Korean strings | **2.4x** | **1.6x** |
| one field of 1000 objects: `Document` | **17.8x** | **17.7x** |

These are from CI, on shared machines: compare within a column, not across columns.

- **orjson is faster than we are** at making all objects of a text and, by more, at writing strings. If reading and
  writing whole objects in Python is all you need, take orjson. What we have instead: `parse`, which does not
  make objects that you do not look at, JSONPath, canonical JSON and patches.
- **Rust**: `serde_json` reads structs in one pass, we in two. It comes out 0.9 to 2.4 times as fast: level for
  small texts, ahead for long strings, which our first pass reads with vector instructions.
- **Go and Rust do not write JSON** with this library. Going through all your values from C++ would be slower than
  what the languages have.

## Python {#python}

```python
import qbuem_json

data = qbuem_json.loads('{"name": "Alice"}')  # str or bytes
text = qbuem_json.dumps(data)                 # dumpb() for bytes

# Checks all of it, but makes objects only of what you look at:
order = qbuem_json.parse(big_text)
price = order["items"][0]["price"]
names = order.query("$..name")  # JSONPath
```

| | `json` | `qbuem_json` |
|---|---|---|
| `NaN`, `Infinity` | read and written | an error: they are not JSON |
| Output | ASCII, with spaces | UTF-8, without spaces; `indent=` and `sort_keys=` as usual |
| `"\ud800"`, half a character | a `str` that cannot be encoded | U+FFFD |
| Nesting | until the stack ends | 1088 levels |

A text that is not JSON raises `json.JSONDecodeError`. For types that JSON does not have there is `default=`:
`dumps(order, default=str)`. Also there: `validate`, `canonicalize`, `diff`, `apply_patch`.

## Go {#go}

```go
import qbuem "github.com/qbuem/qbuem-json/bindings/go/v2"

var order Order
err := qbuem.Unmarshal(data, &order)

doc, err := qbuem.Parse(data) // or only the parts you need
price, ok := doc.Root().Pointer("/items/0/price").Float64()
for key, value := range doc.Root().Members() {
	fmt.Println(key, value)
}
```

`Unmarshal` can take the place of `json.Unmarshal`: tags, embedded structs, `json.Unmarshaler`, `time.Time` and the
rest. A fuzz test reads the same input with both and compares the results. The differences:

- Text that is not UTF-8 is an error.
- A slice always gets new memory, so old elements cannot show up again.
- A text that is not JSON gives a `*qbuem.Error` with line and column. Wrong types give a
  `*json.UnmarshalTypeError`, as you know it.

What is not there is no panic: `doc.Root().Get("a").Index(3).Get("b")` is a value that does not exist, and
`Int64()` of it returns `0, false`. Also there: `Validate`, `Canonicalize`, `Query`, `Diff`, `ApplyPatch`, `Format`.

The first build takes a few seconds longer, for the C++ code.

## Rust {#rust}

```rust
#[derive(Deserialize)]
struct Order<'a> {
    id: u64,
    symbol: &'a str, // borrowed from the text
    price: f64,
}
let order: Order = qbuem_json::from_str(text)?;

// Or only the parts you need:
let doc = qbuem_json::Document::parse(text)?;
let root = doc.root();
let price = root.pointer("/items/0/price").and_then(|v| v.as_f64());
let items: Vec<Item> = root.get("items").unwrap().to()?;
```

A `Document` borrows its text and a `Value` its document, so the compiler finds every use that is too late. All
`unsafe` code is in [one file](https://github.com/qbuem/qbuem-json/blob/main/bindings/rust/src/ffi.rs). For many texts in
a row, `Document::parse_into` uses the memory of the last one again.

Also there: `validate`, `minify`, `prettify`, `canonicalize`, `query`, `diff`, `apply_patch`.

## JavaScript (WebAssembly) {#javascript}

```js
import createQbuemJson from '@qbuem/json-wasm';
const Q = await createQbuemJson();

Q.canonicalize('{"b":1,"a":1.50}');             // '{"a":1.5,"b":1}', for signatures
Q.query('{"b":[{"t":"A"},{"t":"B"}]}', '$..t'); // '["A","B"]'
Q.diff('{"a":1}', '{"a":2}');                   // a JSON Patch; applyPatch() applies one
Q.check('[1,]');                                // throws a SyntaxError with line and column
```

It works in browsers and in Node. To turn text into objects use `JSON.parse`: it is about three times as fast as our
`validate`, because the text does not have to be copied into WebAssembly first.

## C, and other languages {#c}

```c
#include "qbuem_json_c.h"

QbuemJSONDocument *doc = qbuem_json_doc_create();
QbuemJSONValue root = qbuem_json_parse(doc, json, len); /* copies the text */
if (!qbuem_json_is_valid(root)) {
  const QbuemJSONError *e = qbuem_json_last_error();
  fprintf(stderr, "%zu:%zu: %s\n", e->line, e->column, e->message);
}

double price;
if (qbuem_json_get_double(qbuem_json_at_pointer(root, "/items/0/price"), &price)) printf("%g\n", price);

qbuem_json_set_member(root, "seen", "true", 4);
puts(qbuem_json_dump(doc, root, 2, NULL));
qbuem_json_doc_destroy(doc);
```

No function throws or ends the program. Every one that can fail says so. The
[header](https://github.com/qbuem/qbuem-json/blob/main/bindings/c/qbuem_json_c.h) describes them all.

For a new language, start with `qbuem_json_tape()`: one call that fills an array of 8-byte nodes, which you own. The
header has the layout. The Go package reads it in about
[400 lines](https://github.com/qbuem/qbuem-json/blob/main/bindings/go/value.go) and is a good example.

## Binaries for other machines

You can build on one processor and run on another: which vector instructions there are is found out at run time (AVX2
and AVX-512 on x86-64), so there is no need for `-march=native`, which would make a program that crashes elsewhere.
