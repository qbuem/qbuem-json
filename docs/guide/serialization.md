# Serialization

`write` turns a C++ object into JSON, `dump` a parsed document. Both write straight into the output, without a tree in between.

---

## 🗺️ `dump()` vs `write()` — Which One Should You Use?

This is the most common source of confusion. Here is the short answer:

| You have… | Use… |
| :--- | :--- |
| A **parsed** `qbuem::Value` and want to re-serialize it (possibly after mutations) | **`value.dump()`** |
| A **C++ object** (struct, STL container, scalar) and want to convert it to JSON | **`qbuem::write(obj)`** |

### `value.dump()` — Back to JSON from a Parsed Document

Call `.dump()` on any `qbuem::Value` you got from `qbuem::parse()`. It serializes the node and everything below it, including any mutations you applied.

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, R"({"user": {"name": "Alice", "age": 25}})");

root["user"]["age"] = 26;           // mutate in-place
std::string json = root.dump();     // re-serialize the whole document
// → {"user":{"name":"Alice","age":26}}

std::string subtree = root["user"].dump();  // serialize only the subtree
// → {"name":"Alice","age":26}
```

**When to use `dump()`:**
- Round-tripping: parse → inspect/mutate → serialize back.
- Extracting or forwarding a JSON subtree.
- Any time you are working with data that came from `qbuem::parse()`.

### `qbuem::write()` — C++ Object to JSON

Use `qbuem::write()` when you are starting from a C++ object that was never parsed from JSON.

```cpp
struct Order { int id; double price; std::string symbol; };
QBUEM_JSON_FIELDS(Order, id, price, symbol)

Order o{42, 99.5, "AAPL"};
std::string json = qbuem::write(o);         // compact
std::string pretty = qbuem::write(o, 2);    // 2-space indented
```

> [!TIP]
> A plain struct needs no `QBUEM_JSON_FIELDS`. See [Object Mapping](./mapping).

**When to use `qbuem::write()`:**
- Serializing application structs / STL containers to send over a network or write to disk.
- Any time you are building JSON from scratch in C++, not from a previously parsed document.

### Want to Pretty-Print a Parsed Document?

Use `value.dump(indent)` — it takes an indent size just like `qbuem::write()`:

```cpp
std::string pretty = root.dump(2);   // 2-space pretty-print of a parsed Value
```

### Want to Re-Serialize to a Reusable Buffer?

<!-- example: std::vector<int> my_struct; -->
```cpp
std::string buf;
buf.reserve(4096);

// From a parsed document (mutations reflected):
root.dump(buf);                    // replaces what is in buf

// From a C++ object:
buf.clear();
qbuem::write_to(buf, my_struct);   // appends to buf
```

---

## 📜 NDJSON / JSON Lines

[NDJSON](https://jsonlines.org/) (newline-delimited JSON — one value per line) is
the standard for logs, ML datasets, and streamed LLM output. `read_lines<T>`
decodes **one record at a time, reusing a single document**, so the memory
needed is that of the text and the longest record:

<!-- example: struct LogEntry { int level = 0; std::string msg; }; void index(const LogEntry &); std::string buf; -->
```cpp
// One record at a time
qbuem::read_lines<LogEntry>(text, [](LogEntry&& e) {
    index(e);
});

// Or collect them all
std::vector<LogEntry> all = qbuem::read_lines<LogEntry>(text);

// Write a range back out as NDJSON (compact value + '\n' per element)
std::string out = qbuem::write_lines(all);
qbuem::write_lines(buf, all);   // append into a reusable buffer
```

Each line may be any JSON value (object, array, scalar). Blank lines are skipped,
`\r\n` is handled, and the final line need not end in a newline. A record that
fails to parse throws `qbuem::parse_error` whose `line()`/`column()` are relative
to that record.

---

## 🔒 Canonical JSON (deterministic output)

`qbuem::canonicalize` produces a **deterministic** serialization — the same
logical document always yields the same bytes — so it can be hashed, signed, or
content-addressed:

```cpp
qbuem::canonicalize(R"({ "b":1, "a":2, "c":[3, 2] })");
// {"a":2,"b":1,"c":[3,2]}

qbuem::canonicalize(R"({"x":1.50,"y":1e2,"z":-0.0})");
// {"x":1.5,"y":100,"z":0}
```

It follows the [RFC 8785 (JCS)](https://www.rfc-editor.org/rfc/rfc8785.html)
structure: object keys sorted, no insignificant whitespace, shortest numeric
forms, minimal string escaping, and `-0` normalized to `0`. Input is
**strict-parsed** (a canonical form is only meaningful for valid input), so
malformed JSON throws `qbuem::parse_error`.

> [!NOTE]
> The output is that of RFC 8785: the vectors of its author come out byte for byte, with keys in UTF-16 order and numbers as in
> JavaScript (`1e+21`).
>
> **CBOR is canonical by construction:** a `QBUEM_JSON_FIELDS` struct always emits
> a definite-length map with fields in declaration order and shortest integers —
> so `cbor::encode` of a given struct is already byte-stable across runs.

---

## 🚀 Quick Start

```cpp
#include <qbuem_json/qbuem_json.hpp>

std::vector<int> v = {1, 2, 3};
std::string list = qbuem::write(v);            // [1,2,3]

std::map<std::string, int> m = {{"a", 1}};
std::string object = qbuem::write(m);          // {"a":1}
```

---

## 📤 Serialization APIs

### `qbuem::write(value)` — The Unified Serializer

Works with **any supported type** out of the box.

```cpp
// --- Scalars ---
qbuem::write(42);           // "42"
qbuem::write(3.14);         // "3.14"
qbuem::write(true);         // "true"
qbuem::write(nullptr);      // "null"
qbuem::write("hello");      // "\"hello\""

// --- STL Containers ---
qbuem::write(std::vector<int>{1, 2, 3});                   // "[1,2,3]"
qbuem::write(std::array<double, 2>{1.1, 2.2});             // "[1.1,2.2]"
qbuem::write(std::map<std::string, int>{{"a",1},{"b",2}}); // "{\"a\":1,\"b\":2}"
qbuem::write(std::set<int>{3, 1, 2});                      // "[1,2,3]"

// --- Optional / Nullable ---
qbuem::write(std::optional<int>{42});     // "42"
qbuem::write(std::optional<int>{});      // "null"

// --- Tuples & Pairs ---
qbuem::write(std::tuple{1, "hello", true}); // "[1,\"hello\",true]"
qbuem::write(std::pair{"key", 99});         // "[\"key\",99]"
```

### `qbuem::write(value, indent)` — Pretty Print

```cpp
struct Config { std::string host; int port; };
QBUEM_JSON_FIELDS(Config, host, port)

Config cfg{"localhost", 8080};

// Compact
std::string compact = qbuem::write(cfg);
// {"host":"localhost","port":8080}

// Pretty with 2-space indent
std::string pretty = qbuem::write(cfg, 2);
// {
//   "host": "localhost",
//   "port": 8080
// }

// Pretty with 4-space indent
std::string pretty4 = qbuem::write(cfg, 4);
```

### `qbuem::write_to(buffer, value)` — Zero-Allocation Buffer Reuse

The highest-performance option. Appends to an existing `std::string` buffer to avoid repeated allocations in hot loops.

<!-- example: std::vector<int> event_stream; -->
```cpp
std::string buffer;
buffer.reserve(4096); // warm up once

for (auto& event : event_stream) {
    buffer.clear();
    qbuem::write_to(buffer, event); // no malloc after buffer is warmed up!
    send(buffer);
}
```

### `Value::dump()` — Serialize a Parsed Value

When you have a `qbuem::Value` from a parsed document, you can serialize any subtree.

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, R"({"user": {"name": "Bob", "age": 25}, "active": true})");

// Serialize entire document
std::string full = root.dump();
// {"user":{"name":"Bob","age":25},"active":true}

// Serialize only the user subtree
std::string user = root["user"].dump();
// {"name":"Bob","age":25}

// Serialize a scalar
std::string name = root["user"]["name"].dump();
// "Bob"
```

### `Value::dump(indent)` — Pretty Print a Parsed Value

```cpp
std::string pretty = root.dump(2);
// {
//   "user": {
//     "name": "Bob",
//     "age": 25
//   },
//   "active": true
// }
```

### `Value::dump(buffer)` — Serialize into Existing Buffer

Perfect for repeated serialization of the same (potentially mutated) document.

```cpp
std::string buf;
buf.reserve(1024);

// Subsequent calls reuse the buffer's capacity
root["active"] = false;
root.dump(buf);
send(buf);
```

---

## 📦 Large Structs (> 32 Fields)

A struct can have up to 32 members, with or without the macro. If you have more, nest them, which makes the JSON nested, too:

```cpp
struct Header { int64_t seq = 0; std::string source; };
struct Prices { double bid = 0, ask = 0; };
struct Event  { Header header; Prices prices; };   // {"header":{…},"prices":{…}}
```

If the JSON has to stay flat, [write the functions yourself](/api/#large-structs-32-fields).

---

## 🔢 Number Serialization

qbuem-json uses **two purpose-built algorithms** instead of `std::to_chars` or `sprintf`:

### Integers — yy-itoa (Y. Yuan / yyjson, MIT)

Integer-to-decimal conversion via a 2-digit ASCII lookup table and multiply-shift
arithmetic, without a division.

```cpp
qbuem::write(9731);   // "9731"
qbuem::write(-42LL);  // "-42"
```

### Floats

Doubles are written as the **shortest decimal text that reads back as the same value**, with one exact
multiplication for the usual magnitudes and Schubfach for the rest.

- **Bit-accurate round-tripping**: Parsing the output gives back the exact same `double`.
- **Shortest representation**: Trailing zeros trimmed automatically.
- **Special values**: `NaN` and `±Inf` serialize as `null` (RFC 8259 compliant).

```cpp
double pi = 3.141592653589793;

qbuem::write(pi);  // "3.141592653589793"
// Not "3.14159265358979300" — trailing zeros stripped

qbuem::write(3.0); // "3"   — integer-looking doubles stay compact
qbuem::write(std::numeric_limits<double>::infinity()); // "null"
```

> [!NOTE]
> How it works: [Writing Numbers](/theory/numeric-serialization) and
> [Reading Numbers](/theory/reading-numbers). Sources: [Acknowledgments](/guide/acknowledgments) for full attribution.
