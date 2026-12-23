# API Reference

The public functions and types of qbuem-json 2.0. The guide explains them; this page is for looking things up.

> [!TIP]
> Looking for auto-generated class/struct documentation? The **[Doxygen Reference](/qbuem-json/api/reference/index.html)** is rebuilt automatically whenever `qbuem_json.hpp` changes and deployed to Pages alongside this guide.

---

## 🏛️ Core Types

### `qbuem::Document`

The memory of a parsed text. It refers to the text, which has to outlive it. Each `Value` keeps its document alive.

```cpp
#include <qbuem_json/qbuem_json.hpp>

// Create a document and parse into it
qbuem::Document doc;
qbuem::Value root = qbuem::parse(doc, R"({"name": "Alice"})");

// Parse the next text into the same document: its memory is used again.
root = qbuem::parse(doc, R"({"name": "Bob"})");
// ⚠️ Values from before must not be used any more.

doc.reserve(64 * 1024);   // memory for a text of 64 KB, before it arrives
```

---

### `qbuem::Value`

A lightweight **16-byte handle** into the tape. It supports type checking, typed access, DOM navigation, iteration, and mutation.

---

### `qbuem::SafeValue`

A **never-throws proxy** created via `Value::get()`. Propagates the "absent" state through entire access chains. Use for untrusted or optional data.

```cpp
// Created via .get() — entire chain will never throw
auto city = root.get("address").get("city").value_or(std::string{"Unknown"});
```

---

## 🔵 Free Functions

### `qbuem::parse(doc, json)` — Parse JSON String

```cpp
qbuem::Document doc;
qbuem::Value root = qbuem::parse(doc, R"({"id": 1, "active": true})");
```

| Parameter | Type | Description |
| :--- | :--- | :--- |
| `doc` | `Document&` | The document that will own the tape. |
| `json` | `std::string_view` | The JSON text to parse. |

**Returns**: `qbuem::Value` pointing at the root of the parsed document.
**Throws** `qbuem::parse_error` unless the text is valid RFC 8259 JSON in well-formed UTF-8. For input that is not quite JSON, use `qbuem::parse_relaxed`.

---

### `qbuem::parse_reuse(doc, json)` — Explicit Hot-Loop Reuse

Identical to `qbuem::parse()` — resets the tape and mutation overlays, then parses. Provided as a self-documenting alias to make reuse intent explicit in high-frequency parsing loops.

```cpp
qbuem::Document doc;
doc.reserve(4 * 1024); // optional: pre-warm

while (auto text = next_message()) {
    qbuem::Value root = qbuem::parse_reuse(doc, *text);
    process(root["id"] | 0);
}
```

---

### `qbuem::parse_strict(doc, json)` — RFC 8259 Strict Parse

The same checks as `qbuem::parse`, and strict even when `QBUEM_JSON_RELAXED` is defined. Rejects trailing commas, leading zeros, single-quoted strings, trailing garbage, **and malformed UTF-8** (overlong encodings, UTF-8-encoded surrogates, code points > U+10FFFF, lone continuation bytes). Throws `qbuem::parse_error`.

```cpp
qbuem::Document doc;
try {
    auto root = qbuem::parse_strict(doc, R"({"key": "value"})"); // OK
    auto bad  = qbuem::parse_strict(doc, "[1, 2,]");             // throws!
} catch (const qbuem::parse_error& e) {
    std::cerr << e.what()        // "RFC 8259 violation at line 1 column 6 (byte offset 5): trailing comma in array"
              << " @ " << e.offset() << "\n"; // 5
}
```

---

### `qbuem::parse_relaxed(doc, json)` — Input That Is Not Quite JSON

Accepts what `parse` accepted up to 1.16: trailing or missing commas, leading zeros, control characters in strings, text after the value, malformed UTF-8. The result is a best effort and it still throws `qbuem::parse_error` when nothing sensible can be read. Do not use it for untrusted input that another JSON parser also reads: the two may disagree. To get this behaviour everywhere, define [`QBUEM_JSON_RELAXED`](/guide/compile-time) for the whole program.

---

### `qbuem::rfc8259::validate(json)` — Validate Only (No Parse)

Validates JSON text (syntax + UTF-8 well-formedness) without building a DOM. Throws `qbuem::parse_error` on violation.

```cpp
try {
    qbuem::rfc8259::validate(R"({"valid": true})");  // OK — no throw
    qbuem::rfc8259::validate("[1, 2,]");              // throws
} catch (const qbuem::parse_error& e) {
    std::cerr << e.what() << " @ " << e.offset() << "\n";
}
```

---

### `qbuem::parse_error` — Exception Type

Thrown by `parse`, `parse_reuse`, `parse_strict`, `read<T>`, `fuse<T>`, and `rfc8259::validate` on invalid input. Derives from `std::runtime_error`, so existing `catch (const std::runtime_error&)` / `catch (const std::exception&)` blocks keep working. Adds:

| Member | Returns | Meaning |
| :--- | :--- | :--- |
| `offset()` | `std::size_t` | 0-based byte position of the failure (== input size on premature end) |
| `line()`, `column()` | `std::size_t` | The same place, counted from 1; 0 for CBOR |
| `what()` | `const char*` | The message, with the place |

```cpp
try {
    qbuem::Document doc;
    qbuem::parse(doc, "[1, 2,"); // truncated
} catch (const qbuem::parse_error& e) {
    std::cerr << "at byte " << e.offset() << ": " << e.what();
}
```

---

### `qbuem::read<T>(json)` — Deserialize Directly to C++ Type

Reads a text straight into a type. Throws `qbuem::parse_error` if it is not JSON, `std::runtime_error` if a value does not fit. Relatives: `read_strict<T>` (missing members throw), `fuse<T>` (what does not fit is left out), `fuse_strict<T>`. [All differences](/guide/nexus-diagnostics#all-cases)

```cpp
// Scalars
int    n = qbuem::read<int>("42");
double d = qbuem::read<double>("3.14");
bool   b = qbuem::read<bool>("true");

// STL containers
auto vec = qbuem::read<std::vector<int>>("[1, 2, 3]");
auto map = qbuem::read<std::map<std::string, int>>(R"({"a":1,"b":2})");
auto opt = qbuem::read<std::optional<int>>("null");    // → std::nullopt
auto tup = qbuem::read<std::tuple<int, std::string>>("[42, \"hi\"]");

// A struct of your own
struct User { std::string name; int age = 0; };
auto user = qbuem::read<User>(R"({"name": "Alice", "age": 30})");
```

---

### `qbuem::write(value)` — Serialize Any Type to JSON String

```cpp
// Scalars
std::string s1 = qbuem::write(42);           // "42"
std::string s2 = qbuem::write(3.14);         // "3.14"
std::string s3 = qbuem::write(true);         // "true"
std::string s4 = qbuem::write(nullptr);      // "null"
std::string s5 = qbuem::write("hello");      // "\"hello\""

// STL containers
qbuem::write(std::vector<int>{1, 2, 3});           // "[1,2,3]"
qbuem::write(std::map<std::string,int>{{"a",1}});  // "{\"a\":1}"
qbuem::write(std::optional<int>{});                 // "null"
qbuem::write(std::tuple{1, "x", true});            // "[1,\"x\",true]"
qbuem::write(std::pair{"key", 99});                 // "[\"key\",99]"

// A struct of your own
struct Config { std::string host; int port = 0; };
Config cfg{"localhost", 8080};
qbuem::write(cfg); // "{\"host\":\"localhost\",\"port\":8080}"
```

### `qbuem::write(value, indent)` — Pretty Print

<!-- example: std::vector<int> cfg; -->
```cpp
qbuem::write(cfg, 2);  // 2-space indented JSON
qbuem::write(cfg, 4);  // 4-space indented JSON
```

### `qbuem::write_to(buffer, value)` — Append to Existing Buffer (Zero-Alloc)

For hot loops where you want to **reuse** a pre-allocated string buffer:

<!-- example: std::vector<int> live_events; -->
```cpp
std::string buf;
buf.reserve(4096);

for (auto& event : live_events) {
    buf.clear();
    qbuem::write_to(buf, event);   // no heap allocation after warmup!
    send(buf);
}
```

---

## 🟢 `Value` — Type Checkers

All type checkers return `bool` and **never throw**. They correctly reflect any in-place mutations.

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, R"({"n": 42, "s": "hi", "arr": [1,2], "obj": {}})");

auto v = root["n"];
v.is_valid();    // true  — Value points to a real node
v.is_null();     // false — not null
v.is_bool();     // false
v.is_int();      // true  — 42 is an integer
v.is_double();   // false
v.is_number();   // true  — int is a number
v.is_string();   // false

root["s"].is_string();    // true
root["arr"].is_array();   // true
root["obj"].is_object();  // true

// Missing key
root["missing"].is_valid();  // false
root["missing"].is_int();    // false — never crashes

// Human-readable type name
std::string_view tname = root["n"].type_name(); // "int"
```

---

## 🟢 `Value` — Typed Access

### `.as<T>()` — Strict (Throws on Mismatch)

```cpp
auto root = qbuem::parse(doc, R"({"id":42,"score":9.87,"tag":"vip","flag":true})");

int64_t      id    = root["id"].as<int64_t>();
double       score = root["score"].as<double>();
std::string  tag   = root["tag"].as<std::string>();
bool         flag  = root["flag"].as<bool>();

// Without a copy: valid as long as the text is
std::string_view sv = root["tag"].as<std::string_view>();

// Throws std::runtime_error on type mismatch or missing key
```

### `.decoded(buffer)` — Text Without a Copy

`as<std::string>()` is the decoded text; `as<std::string_view>()` is the string as it
is written in the document. `decoded(buffer)` returns a view of the text: into the
document if there are no escapes, else into `buffer`. `decoded()` returns a `std::string`.

```cpp
auto v = qbuem::parse(doc, R"({"p":"C:\\tmp"})");
std::string_view raw  = v["p"].as<std::string_view>(); // C:\\tmp
std::string      text = v["p"].as<std::string>();      // C:\tmp
std::string      buffer;
std::string_view view = v["p"].decoded(buffer);        // C:\tmp
```

### Implicit Conversion — `operator T()`

```cpp
int         id    = root["id"];     // operator int()
double      score = root["score"];  // operator double()
std::string tag   = root["tag"];    // operator std::string()
bool        flag  = root["flag"];   // operator bool()
```

### `.try_as<T>()` — Non-Throwing (Returns `std::optional<T>`)

```cpp
std::optional<int>    id    = root["id"].try_as<int>();
std::optional<double> score = root["score"].try_as<double>();

if (id.has_value()) std::cout << "ID: " << *id << "\n";
```

The one exception that still gets out, here and with `|` and `value()`, is `std::bad_alloc`: running
out of memory is not the same as a missing value.

### `| default` — Pipe Fallback (Never Throws)

```cpp
int    id    = root["id"]    | -1;
double score = root["score"] | 0.0;
bool   flag  = root["flag"]  | false;
std::string tag = root["tag"] | std::string{"unknown"};
```

---

## 🟢 `Value` — Object Navigation

### `operator[](key)` — Key Lookup (No-Throw)

Returns an invalid `Value{}` when the key is missing (check with `is_valid()`).

```cpp
auto user = root["user"]["profile"]["name"]; // safe even if "user" is missing
if (user.is_valid()) { /* ... */ }
```

### `.find(key)` — Returns `std::optional<Value>`

Distinguishes between "key absent" and "wrong type":

```cpp
if (auto cfg = root.find("config")) {
    int timeout = cfg->value("timeout", 5000);
}
// cfg == std::nullopt means the key doesn't exist at all
```

### `.contains(key)` — Key Existence

```cpp
if (root.contains("optional_field")) {
    process(root["optional_field"]);
}
```

### `.value(key, default)` — Access with Default

```cpp
int    port = root.value("port", 8080);
double ratio = root.value("ratio", 1.0);
std::string mode = root.value("mode", std::string{"fast"});
```

### `.get(key)` — Start a Safe Monadic Chain (`SafeValue`)

```cpp
// Never throws — propagates absent state
std::string city = root.get("user").get("address").get("city").value_or(std::string{"Seoul"});
int port = root.get("server").get("port") | 8080;
```

### `.at(json_pointer)` — RFC 6901 JSON Pointer

```cpp
auto root = qbuem::parse(doc, R"({"store": {"books": [{"title": "C++ Primer"}]}})");

// Runtime JSON Pointer (string)
std::string t = root.at("/store/books/0/title").as<std::string>();
// "C++ Primer"

// The same, taken apart at compile time
auto title = root.at<"/store/books/0/title">().as<std::string>();
```

---

## 🟢 `Value` — Array Navigation

### `operator[](index)` — Index Access

Accepts `int`, `unsigned int`, or `size_t` — no cast needed. Returns an invalid `Value{}` if the index is out of range or negative (never throws).

```cpp
auto root = qbuem::parse(doc, R"({"tags": ["cpp", "simd", "json"]})");
std::string first  = root["tags"][0].as<std::string>(); // "cpp"
std::string second = root["tags"][1].as<std::string>(); // "simd"
std::string third  = root["tags"][2].as<std::string>(); // "json"

int i = 1;
std::string by_var = root["tags"][i].as<std::string>(); // "simd" — int var works too
```

### `.size()` — Element Count

```cpp
size_t n = root["tags"].size(); // 3
```

### `.empty()` — Empty Check

```cpp
bool is_empty = root["tags"].empty(); // false
```

---

## 🟢 `Value` — Iteration

### `.items()` — Object Key-Value Pairs

Iterates all key-value pairs, including keys added via `insert()` after parsing.

```cpp
auto root = qbuem::parse(doc, R"({"a": 1, "b": 2})");
root.insert("c", 3); // structural addition

for (auto [key, val] : root.items()) {
    std::cout << key << " = " << val.as<int>() << "\n";
    // outputs: a=1, b=2, c=3  (insert()ed key is included)
}

// Keys and values separately
for (std::string_view key : root.keys()) { /* ... */ }
for (auto val : root.values()) { /* ... */ }
```

### `.elements()` — Array Elements

```cpp
auto root = qbuem::parse(doc, R"({"scores": [95, 87, 100]})");

for (auto elem : root["scores"].elements()) {
    std::cout << elem.as<int>() << " ";  // 95 87 100
}
```

### Loops: by reference or by value

A loop by reference costs no reference count, a loop by value costs one per step. Both
are safe: whatever is copied or moved out of the loop keeps the document alive.

```cpp
std::vector<qbuem::Value> kept;
for (const auto &[key, val] : root.items())              // fastest
    if (val.is_string()) kept.push_back(val);            // the copy owns the document
for (auto elem : root["scores"].elements()) return elem; // fine as well
```

The reference itself is good until the iterator moves, as with any container.

### `.as_array<T>()` — Typed Array View (Zero Allocation)

Iterates the array, casting each element to `T`. **Throws `std::runtime_error`** if an element cannot be cast to `T`. Use when you know all elements have a uniform type.

```cpp
for (int score : root["scores"].as_array<int>()) {
    std::cout << score << "\n";
}
```

### `.try_as_array<T>()` — Optional Typed Array (Non-Throwing)

Returns `std::optional<T>` per element — **never throws**. Use when the array may contain mixed types or elements that might not match `T`.

```cpp
for (auto v : root["scores"].try_as_array<int>()) {
    if (v) std::cout << *v << "\n";  // skip elements that can't be cast to int
}
```

### C++20 Ranges

```cpp
#include <ranges>

auto high_scores = root["scores"].elements()
    | std::views::filter([](const qbuem::Value &v){ return v.as<int>() >= 90; })
    | std::views::transform([](const qbuem::Value &v){ return v.as<int>(); });

auto max_val = std::ranges::max(root["scores"].as_array<int>());
```

---

## 🟡 Serialization — `dump()` vs `write()`

> **Quick rule:** use `.dump()` on a **parsed** `Value`; use `qbuem::write()` for **C++ objects**.
>
> | You have… | Use… |
> | :--- | :--- |
> | `qbuem::Value` from `qbuem::parse()` | `value.dump()` |
> | C++ struct / STL container / scalar | `qbuem::write(obj)` |

## 🟡 `Value` — Serialization

### `.dump()` — Serialize to `std::string` (Compact)

```cpp
std::string json   = root.dump();            // whole document
std::string subtree = root["user"].dump();   // subtree only
std::string scalar  = root["id"].dump();     // "42"
```

### `.dump(indent)` — Pretty Print

```cpp
std::string pretty = root.dump(2);  // 2-space indent
std::string pretty4 = root.dump(4); // 4-space indent
```

### `.dump(buffer)` — Into a string that exists

Replaces what is in it. (`write_to` appends.)

```cpp
std::string buf;
buf.reserve(1024);

for (int i = 0; i < 1'000'000; ++i) {
    root["counter"] = i;
    root.dump(buf);   // no allocation once buf is large enough
    send(buf);
}
```

---

## 🔴 `Value` — Changing a document

The parsed document is not touched: edits are kept beside it and show in every way of reading.
Every `value` below may be of any type that `write()` takes, or another `Value`, which is copied.

| Call | Does |
| :--- | :--- |
| `v = value`, `v.set(value)` | replaces what is there. Throws if there is nothing: `root["typo"] = 1` |
| `v.set(key, value)` | changes the member, or adds it |
| `v.insert(key, value)` | adds a member without looking for the key first |
| `v.insert(index, value)` | inserts an element before the one at `index` |
| `v.push_back(value)` | appends an element |
| `v.erase(key)`, `v.erase(index)` | removes; `false` if there was nothing |
| `v.unset()` | undoes `set()`: again what was parsed |
| `set_json`, `insert_json`, `push_back_json` | the same from JSON text, which is checked |
| `v.merge(other)` | takes over all members of `other`, one level deep |
| `v.merge_patch(text)` | JSON Merge Patch (RFC 7396): recursive, `null` removes |
| `v.patch(text)` | JSON Patch (RFC 6902): all operations, or `false` and no change |

<!-- example: struct User { std::string name; } user; -->
```cpp
auto root = qbuem::parse(doc, R"({"id":1,"tags":["a"]})");
root["id"] = 99;
root.set("owner", user);              // a struct
root["tags"].push_back("b");
root["owner"]["name"] = "Bob";        // inside what was added

bool ok = root.patch(R"([
    {"op": "add",    "path": "/version", "value": 2},
    {"op": "remove", "path": "/tags/0"}
])");
```

`push_back` on something that is no array, `insert(key, …)` on something that is no object and an
index past the end throw `std::runtime_error`; text that is not JSON throws `qbuem::parse_error`.

## 🔴 `Value` — Comparing and printing

<!-- example: qbuem::Value a, b; -->
```cpp
bool order = root["type"] == "order"; // false, not an error, if it is a number or missing
bool same = a == b;                   // two documents: same meaning, whatever the order of members
std::cout << root["tags"];            // JSON text
```

---

## 🟣 `SafeValue` — Monadic Chain

`.get()` on a `Value` gives a `SafeValue`. Missing members and wrong types do not throw; `value_or` or `|` gives the default.

```cpp
// Object traversal
std::string city = root.get("user").get("address").get("city")
                       .value_or(std::string{"Unknown"});

// Array traversal
int first = root.get("scores").get(0).value_or(0);

// Pipe shorthand
int port = root.get("server").get("port") | 8080;
double lat = root.get("location").get("lat") | 0.0;

// Presence check
if (auto sv = root.get("optional_key")) {
    std::cout << sv.value_or("") << "\n";
}
```

---

## 🟣 `QBUEM_JSON_FIELDS` Macro

Auto-generates `from_qbuem_json` / `to_qbuem_json` **free functions** at compile time via Argument-Dependent Lookup (ADL). It **must** be placed **outside** the struct definition.

::: warning Why outside?
`QBUEM_JSON_FIELDS` expands to free function definitions. If placed inside a struct body, they become **member functions** instead, and ADL cannot find them — `qbuem::read<T>()` and `qbuem::write()` will fail to compile with a "no matching function" error. Always place the macro at **namespace scope**, immediately after the closing `}` of the struct.
:::

```cpp
struct Address {
    std::string street;
    std::string city;
    std::string country;
};
QBUEM_JSON_FIELDS(Address, street, city, country)   // ← outside, at namespace scope

struct User {
    uint64_t    id;
    std::string username;
    Address     address;                              // nested — auto-recursive
    std::vector<std::string> tags;                   // STL — auto
    std::optional<double>    score;                  // null when empty
    bool        active = true;
};
QBUEM_JSON_FIELDS(User, id, username, address, tags, score, active) // ← outside

// ❌ WRONG — placing it inside the struct makes from_qbuem_json a member function
// struct Bad {
//     int x;
//     QBUEM_JSON_FIELDS(Bad, x)   // inside struct → ADL breaks → compile error
// };

// Deserialize
auto user = qbuem::read<User>(R"({
    "id": 1, "username": "alice",
    "address": {"street": "Main St", "city": "Seoul", "country": "KR"},
    "tags": ["admin"], "score": 99.5, "active": true
})");

// Serialize
std::string json = qbuem::write(user);
std::string pretty = qbuem::write(user, 2); // pretty print
```

**Rules:**
- Missing JSON fields keep their C++ **default values** (not an error)
- JSON `null` on a non-optional field is **silently skipped**
- Extra JSON fields not in the struct are **skipped**, but checked to be valid JSON
- Supports up to **32 fields** per struct (see [Large Structs](#large-structs-32-fields) below)
- Works **recursively** for nested structs

---

## 🟣 Large Structs (> 32 fields) {#large-structs-32-fields}

With or without the macro, a struct can have up to **32 members**. If you can, nest structs. If the JSON has to stay flat, write
the two functions that the library looks for, in the **same namespace** as the struct:

```cpp
struct Sensors {                          // imagine 40 of them
    double t01 = 0, t02 = 0, t03 = 0;
};

inline void from_qbuem_json(const qbuem::Value &v, Sensors &s) {
    s.t01 = v["t01"] | s.t01;             // a default instead of an error
    s.t02 = v["t02"] | s.t02;
    s.t03 = v["t03"].as<double>();        // an error if it is missing
}

inline void append_qbuem_json(std::string &out, const Sensors &s) {
    out += "{\"t01\":";  qbuem::write_to(out, s.t01);
    out += ",\"t02\":";  qbuem::write_to(out, s.t02);
    out += ",\"t03\":";  qbuem::write_to(out, s.t03);
    out += '}';
}
```

It goes through a document and is slower than a generated reader.

## 🟣 Types of others

The same two functions, in the namespace of the type: [example](/guide/mapping#types-of-others).

---

## ⚡ Quick Reference Table

| API | Throws? | Returns | Use When |
| :--- | :---: | :--- | :--- |
| `qbuem::parse(doc, s)` | ✅ | `Value` | Standard RFC 8259 parsing |
| `qbuem::parse_strict(doc, s)` | ✅ | `Value` | Strict even with `QBUEM_JSON_RELAXED` |
| `qbuem::parse_relaxed(doc, s)` | ✅ | `Value` | Input that is not quite JSON |
| `qbuem::rfc8259::validate(s)` | ✅ | `void` | Validation without DOM |
| `qbuem::read<T>(s)` | ✅ | `T` | Deserialize directly |
| `qbuem::write(v)` | ❌ | `std::string` | Serialize any type |
| `qbuem::write(v, indent)` | ❌ | `std::string` | Pretty print |
| `qbuem::write_to(buf, v)` | ❌ | `void` | Zero-alloc hot loops |
| `v.as<T>()`, `qbuem::read<T>(v)` | ✅ | `T` | Typed access; also structs and containers |
| `v.try_as<T>()` | ❌ | `optional<T>` | Safe typed access |
| `v \| default` | ❌ | `T` | Access with fallback |
| `v.get("key")` | ❌ | `SafeValue` | Deep optional chain |
| `v["key"]` | ❌ | `Value` | Object key lookup |
| `v.find("key")` | ❌ | `optional<Value>` | Distinguish absent vs wrong type |
| `v.at("/a/b")` | ❌ | `Value` | JSON Pointer access |
| `v.dump()` | ❌ | `std::string` | Serialize subtree |
| `v.erase(key)` | ❌ | `bool` | Remove object key |
| `v = val`, `v.set(val)` | ✅ | | Replace a value that is there |
| `v.set(key, val)` | ✅ | `void` | Change or add a member |
| `v.insert(key, val)` | ✅ | `void` | Add a member |
| `v.push_back(val)` | ✅ | `void` | Append array element |
| `v.merge_patch(json)` | ✅ | `void` | RFC 7396 merge |
| `v.patch(json)` | ✅ (not JSON) | `bool` | RFC 6902 JSON Patch |
