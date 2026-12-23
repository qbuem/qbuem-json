# Type Mapping & Macros

Standard containers and plain structs are read and written as they are. For everything else there is a macro, or functions of your own.

## 🪄 STL Type Mapping Schema

You don't need to write any conversion code for standard library containers. Just pass them to `qbuem::write()` or `qbuem::read<T>()`.

| C++ Type | JSON Schema | Example Input | JSON Output |
| :--- | :--- | :--- | :--- |
| **`std::vector<T>`**<br/>`std::list`, `std::deque` | Array `[ ... ]` | `{1, 2, 3}` | `[1,2,3]` |
| **`std::array<T, N>`** | Fixed Array `[ ... ]` | `{1.5, 2.0}` | `[1.5,2]` |
| **`std::set<T>`** | Array, sorted | `{3, 1, 2}` | `[1,2,3]` |
| **`std::unordered_set<T>`** | Array, in no particular order | `{3, 1, 2}` | `[2,1,3]` |
| **`std::map<string, T>`**<br/>`std::unordered_map` | Object `{ ... }` | `{{"a", 1}}` | `{"a":1}` |
| **`std::optional<T>`** | Value or `null` | `std::nullopt` | `null` |
| **`std::tuple<T...>`** | Heterogeneous Array | `{1, "A", true}` | `[1,"A",true]` |
| **`std::pair<T1, T2>`** | 2-element Array | `{"key", 42}` | `["key",42]` |
| **`std::string_view`**, `const char*` | String, **write only** | `"text"` | `"text"` |

`std::variant` and pointers have no mapping. A `std::array` that is larger than the JSON array keeps its
remaining elements; if it is smaller, the rest of the JSON is dropped without an error.

> [!TIP]
> **This mapping is fully recursive!** A `std::map<std::string, std::vector<std::optional<int>>>` works perfectly out of the box.
>
> ```cpp
> auto data = qbuem::read<std::map<std::string, std::vector<int>>>(
>     R"({"scores": [95, 87, 100], "ids": [1, 2]})"
> );
> // data["scores"][0] == 95
> ```

---

## `read` or `fuse`

```cpp
struct User { int64_t id = 0; std::string name; };
User a = qbuem::read<User>(json);
User b = qbuem::fuse<User>(json);
```

Both read [straight into the struct](/theory/nexus-fusion), at the same speed, and throw `qbuem::parse_error` if the text is not JSON.
They differ when a value does not fit its member: `read` throws, `fuse` keeps the default and goes on. Use `read` unless you want that.
[All differences](./nexus-diagnostics#all-cases)

---

## ✨ Macro-Free Mapping (Aggregate Reflection)

For a **plain aggregate** — a struct with public members, no
user-declared constructors, and no base classes — you don't need any macro at all.
`qbuem::write` / `read` / `read_strict`, the zero-tape `qbuem::fuse`, and
`cbor::encode` / `decode` reflect the fields (and recover their **names**, used as
JSON keys) automatically:

```cpp
struct CreateUserReq {            // no QBUEM_JSON_FIELDS needed
    std::string        name;
    int                age;
    std::optional<int> referrer;
};

std::string j = qbuem::write(CreateUserReq{"Ada", 30, std::nullopt});
// {"name":"Ada","age":30,"referrer":null}
CreateUserReq r = qbuem::read<CreateUserReq>(body);   // request DTO, zero boilerplate
std::string bin = qbuem::cbor::encode(r);             // same fields → CBOR
CreateUserReq f = qbuem::fuse<CreateUserReq>(body);   // zero-tape, still no macro
```

This is built for backends with many request/response DTOs: define the struct, serialize
it. Nested aggregates, **generic / template** aggregates (each instantiation reflects on
its own), `std::optional`, and STL containers all work — across every engine above.

| Detail | Behaviour |
|:---|:---|
| **Precedence** | A `QBUEM_JSON_FIELDS` / `from_qbuem_json` registration, if present, **always wins** — reflection is a fallback, so this is purely additive. |
| **When to use the macro instead** | To rename a member (`(member, "jsonKey")`), to leave one out, or for types with constructors, private members or base classes. |
| **Requirements** | Aggregate, can be created with `T{}`, at most 32 members. Local types and members such as `std::map` are fine. With more members, nest structs or write [the functions yourself](/api/#large-structs-32-fields). |
| **Why GCC/Clang only** | The names of the members come from `__PRETTY_FUNCTION__`. |

## ✅ Validating request DTOs {#validating-request-dtos}

At an API boundary you parse untrusted JSON into a DTO and then must validate it.
qbuem-json splits this into two layers — it owns the part that can't be done after
the fact, and leaves business rules to a couple of explicit lines.

**Required fields — `read_strict<T>`.** Plain `read<T>` is lenient: a
missing field is silently left default-constructed, so after deserializing you
can't tell whether `age == 0` means "they sent 0" or "they sent nothing". That
gap can't be closed in handler code. `read_strict<T>` closes it — a missing
**required** field throws `qbuem::parse_error`. A field is required unless it is a
`std::optional`; the check nests through aggregates, present optionals, lists and maps:

```cpp
struct Addr { std::string city; int zip; };
struct CreateUserReq {
    std::string             email;      // required
    int                     age;        // required
    std::optional<std::string> referrer; // optional — absence is fine
    Addr                    addr;       // required, and nested-checked
};

auto req = qbuem::read_strict<CreateUserReq>(body);  // throws if email/age/addr.* absent
```

`read_strict<T>` is reflection-driven, so it applies to plain aggregates (not
`QBUEM_JSON_FIELDS`-registered structs).

**Wrong types are errors in both.** A string where a number belongs, or a number where a
list belongs, throws and says where: `not an array (found int at line 1, column 10)`.
(Up to 1.16 an object or list of the wrong kind left the member empty without a word.)

**Value rules — keep them in the handler.** Range, length, format, and enum
checks are deliberately *not* a library feature: they belong next to the handler
where the precise error message lives, they're two lines, and a constraint
language tends to balloon (regex, cross-field rules, error aggregation, i18n). If
you want that, reach for a dedicated validator (reflect-cpp, a JSON Schema
library). The idiomatic pattern:

<!-- example: struct CreateUserReq { std::string email; int age = 0; }; int bad_request(const char *); -->
```cpp
auto req = qbuem::read_strict<CreateUserReq>(body);
if (req.age < 0 || req.age > 150)               return bad_request("age out of range");
if (req.email.find('@') == std::string::npos)   return bad_request("email malformed");
// ... use req
```

## 🏗️ Direct Struct Mapping with `QBUEM_JSON_FIELDS`

For renaming or leaving out members, and for types with constructors or private members, there is the
`QBUEM_JSON_FIELDS` macro. It takes up to 32 members, and it is as fast as going without. It **must** be placed **outside** the struct definition, at namespace scope.

```cpp
struct Address {
    std::string street;
    std::string city;
    std::string country;
};
QBUEM_JSON_FIELDS(Address, street, city, country)   // ← namespace scope, after closing }

struct User {
    uint64_t    id;
    std::string username;
    Address     address;                              // nested struct — works automatically!
    std::vector<std::string> tags;                   // STL container — works automatically!
    std::optional<double>    score;                  // optional — maps to null when empty
    bool        active = true;                       // default values are preserved
};
QBUEM_JSON_FIELDS(User, id, username, address, tags, score, active)
```

::: warning Inside vs outside the struct
`QBUEM_JSON_FIELDS` expands to **free function** definitions (`from_qbuem_json`, `to_qbuem_json`, etc.). Placing it **inside** a struct body turns those into member functions, which breaks Argument-Dependent Lookup (ADL) — `qbuem::read<T>()` and `qbuem::write()` rely on ADL to find the free functions and **will not compile** if they are members.

```cpp
// ✅ CORRECT — outside struct, at namespace scope
struct User {
    int id;
    std::string name;
};
QBUEM_JSON_FIELDS(User, id, name)       // free functions generated → ADL works
```
:::

### Generic (template) types: `QBUEM_JSON_FIELDS_TPL` {#generic-template-types}

`QBUEM_JSON_FIELDS` registers a single concrete type. To register a **class template** so that *every* instantiation works — without repeating the macro per type — use `QBUEM_JSON_FIELDS_TPL`. Pass the template-parameter list and the dependent type **each wrapped in parentheses** (so their commas survive as one macro argument), then the field names:

```cpp
template <typename T>
struct Box { T v; int tag; };
QBUEM_JSON_FIELDS_TPL((typename T), (Box<T>), v, tag)   // one line covers Box<int>, Box<std::string>, …

template <typename A, typename B>
struct Pair { A a; B b; };
QBUEM_JSON_FIELDS_TPL((typename A, typename B), (Pair<A, B>), a, b)
```

<!-- example: template <typename T> struct Box { T v; int tag; }; QBUEM_JSON_FIELDS_TPL((typename T), (Box<T>), v, tag) -->
```cpp
auto bytes = qbuem::cbor::encode(Box<int>{42, 7});      // works…
auto a     = qbuem::read<Box<std::string>>(json);        // …for every instantiation
auto f     = qbuem::fuse<Box<double>>(json);             // fuse as well
```

It emits the same ADL surface as `QBUEM_JSON_FIELDS` (DOM `read`/`write`, Nexus `fuse`, FastWriter, and [CBOR](./cbor) `encode`/`decode`) but as **function templates**, so ADL resolves them for any instantiation. Nesting works too — `Envelope<Box<int>>`, `std::vector<Box<int>>`, etc.

There is no cost at run time: the compiler generates the same functions as for a type that is registered by itself.

::: warning
- Like `QBUEM_JSON_FIELDS`, invoke it at **namespace scope** in the same namespace as the template (ADL).
- Don't *also* register a concrete instantiation of the same template with `QBUEM_JSON_FIELDS` — the template and the concrete overload would be ambiguous.
- The parentheses around the two type arguments are required; they are what lets multi-parameter templates (`(Pair<A, B>)`) pass through the preprocessor. A bare `QBUEM_JSON_FIELDS(Pair<int, std::string>, …)` does **not** compile because the preprocessor splits on the comma inside `<…>` — wrap multi-param instantiations in a `using` alias, or use `QBUEM_JSON_FIELDS_TPL`.
:::

### Renaming & skipping fields {#rename-skip}

By default a field's JSON/CBOR key is its C++ member name. To use a **different
wire key**, write the field as `(member, "jsonKey")` — useful for snake_case C++
↔ camelCase JSON, reserved words, or matching a third-party API:

```cpp
struct User {
    int64_t     id;
    std::string user_name;   // C++ snake_case
    int         level;
};
QBUEM_JSON_FIELDS(User, (id, "userId"), (user_name, "userName"), level)

qbuem::write(User{7, "neo", 42});
// {"userId":7,"userName":"neo","level":42}
```

A bare field name behaves exactly as before, so renaming is opt-in per field and
mixes freely with bare fields. Rename works across **DOM, `fuse`, and CBOR**, and
composes with [`QBUEM_JSON_FIELDS_TPL`](#generic-template-types).

**Skipping a field needs no syntax** — simply omit it from the list. A member
that isn't registered is neither serialized nor read (and is left at its default
on read). So computed/internal members just stay off the macro:

```cpp
struct Account {
    std::string name;
    std::string password_hash;  // not listed → never serialized or read
};
QBUEM_JSON_FIELDS(Account, name)
```

### Enums {#enums}

Any `enum` / `enum class` works out of the box, serializing as its **underlying
integer** across every engine (DOM, `fuse`, CBOR):

```cpp
enum class Dir { North, East, South, West };
struct Mob { int id; Dir facing; };
QBUEM_JSON_FIELDS(Mob, id, facing)

qbuem::write(Mob{7, Dir::West});   // {"id":7,"facing":3}
```

To serialize an enum as its **value name** instead, register it once with
`QBUEM_JSON_ENUM` (at the enum's namespace scope, like `QBUEM_JSON_FIELDS`):

```cpp
enum class Color { Red, Green, Blue };
QBUEM_JSON_ENUM(Color, Red, Green, Blue)

qbuem::write(Color::Green);                 // "Green"
qbuem::read<Color>("\"Blue\"");             // Color::Blue
qbuem::cbor::encode(Color::Red);            // CBOR text "Red"
```

It round-trips by name across JSON, `fuse`, and CBOR. On read, an unknown name
leaves the field at its default (`read`, `fuse`) or throws (`fuse_strict`, CBOR). The names are the C++ enumerator identifiers; for custom wire
strings, define the two ADL hooks yourself (`qbuem_enum_to_string(E)` and
`qbuem_enum_from_string(std::string_view, E&)`).

> [!NOTE] Default values are automatic
> When a registered field's key is **absent** from the input object, qbuem-json
> leaves that field at its default — no annotation needed. So a missing `"facing"`
> keeps whatever the struct's default-initialized `Dir` is.

---

## ✏️ Changing a parsed document

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, R"({"user":{"id":1,"name":"Alice"},"tags":["cpp","json"]})");

root["user"]["id"] = 99;                       // change what is there
root["user"].set("active", true);              // change it, or add it
root["tags"].push_back("simd");
root["tags"].insert(0, "fast");
root["tags"].erase(1);
root.set("limits", std::map<std::string, int>{{"cpu", 4}});  // any type that write() takes
root["limits"]["cpu"] = 8;                     // also inside what you just added

std::cout << root << "\n";
// {"user":{"id":99,"name":"Alice","active":true},"tags":["fast","json","simd"],"limits":{"cpu":8}}
```

Edits show at once in every way of reading: `[]`, `find()`, `size()`, loops, `dump()`.

- **Adding a member takes `set(key, value)`.** `root["new"] = 1` throws, because there is no
  value to change. Up to 1.16 it did nothing, silently.
- `insert(key, value)` adds without looking whether the key exists. Use it to build an object;
  used twice with one key it gives two members with that key.
- `set_json`, `insert_json` and `push_back_json` take JSON text and check it.
- `unset()` undoes `set()` on a value: it is again what was parsed.
- To change many parts of a document, read it into a struct, change that and write it. That is
  faster and the compiler checks the names.

### Merging JSON (RFC 7396 Merge Patch)

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, R"({"a": 1, "b": 2, "c": 3})");

// merge_patch: adds/updates fields from patch, removes fields set to null
root.merge_patch(R"({"b": 99, "c": null, "d": "new"})");

std::cout << root.dump() << "\n";
// {"a":1,"b":99,"d":"new"}  ("c" was removed because it was null in the patch)
```

### Diff & patch (RFC 6902) — `qbuem::diff` / `qbuem::apply_patch`

`qbuem::diff(from, to)` computes the JSON Patch (RFC 6902) that turns one document
into another — send **only the delta** for real-time state sync. `qbuem::apply_patch`
applies a patch and returns the new document:

```cpp
std::string before = R"({"hp":100,"pos":[0,0],"buffs":["haste"]})";
std::string after  = R"({"hp":80,"pos":[3,0],"buffs":["haste","shield"]})";

std::string patch = qbuem::diff(before, after);
// [{"op":"replace","path":"/hp","value":80},
//  {"op":"replace","path":"/pos/0","value":3},
//  {"op":"add","path":"/buffs/-","value":"shield"}]

std::string result = qbuem::apply_patch(before, patch);   // == after
```

`apply_patch` has all operations of RFC 6902 (`add`, `remove`, `replace`, `move`, `copy`, `test`). It is
`Value::patch()` for those who have text and no parsed document. A failing op (bad path, failed
`test`) throws — a patch is all-or-nothing. `apply_patch(A, diff(A, B))` always
reproduces `B`.

> Numbers compare by value (`1` == `1.0`) and strings by decoded text, so `diff`
> never emits spurious ops for representation-only differences. The cross-language
> story holds too: the generated patch is standard RFC 6902, so a JS/TS client can
> apply it with any conformant library.

---

## 🔧 Types of others {#types-of-others}

A type from another library needs two functions in **its namespace**: one that takes it from a parsed value, and one that writes it.

```cpp
namespace geo {                                     // not yours
    class Point {
    public:
        Point() = default;
        Point(double x, double y) : x_(x), y_(y) {}
        double x() const { return x_; }
        double y() const { return y_; }
    private:
        double x_ = 0, y_ = 0;
    };
}

namespace geo {                                     // yours: [x, y]
    inline void from_qbuem_json(const qbuem::Value &v, Point &p) {
        const auto xy = v.as<std::array<double, 2>>();
        p = Point(xy[0], xy[1]);
    }
    inline void append_qbuem_json(std::string &out, const Point &p) {
        qbuem::write_to(out, std::array{p.x(), p.y()});
    }
}

struct Stop { std::string name; geo::Point at; };   // used like any other member

Stop stop = qbuem::read<Stop>(R"({"name":"Center","at":[127.03,37.5]})");
std::string text = qbuem::write(stop);              // {"name":"Center","at":[127.03,37.5]}
```

It works in `read`, `fuse` and `write`. The function takes a `Value`, so the text goes through a document,
and that is slower: only this member with `fuse`, all of it with `read`. CBOR does not use these functions.

---

## 🧩 Complete Real-World Example

Here's how qbuem-json handles a full backend account-API response:

```cpp
struct Usage {
    int64_t api_calls  = 0;
    int64_t storage_mb = 0;
    double  cost_usd   = 0.0;
};
QBUEM_JSON_FIELDS(Usage, api_calls, storage_mb, cost_usd)

struct Plan {
    std::string tier;
    std::string renews_on;
    std::vector<std::string> features;
};
QBUEM_JSON_FIELDS(Plan, tier, renews_on, features)

struct Account {
    uint64_t    id;
    std::string email;
    int         seats   = 1;
    Usage       usage;
    Plan        plan;
    std::optional<std::string> org;
    std::vector<std::string>   roles;
};
QBUEM_JSON_FIELDS(Account, id, email, seats, usage, plan, org, roles)

int main() {
    // --- Deserialize an API response ---
    std::string api_json = R"({
        "id": 123456, "email": "ada@example.com", "seats": 25,
        "usage": {"api_calls": 1840221, "storage_mb": 4096, "cost_usd": 119.90},
        "plan": {"tier": "business", "renews_on": "2026-07-01", "features": ["sso", "audit-log"]},
        "org": "Acme Inc",
        "roles": ["admin", "billing"]
    })";

    Account a = qbuem::read<Account>(api_json);
    std::cout << a.email << " (" << a.seats << " seats)\n";
    std::cout << "Spend: $" << a.usage.cost_usd << "\n";
    std::cout << "Org: " << a.org.value_or("(personal)") << "\n";

    // --- Modify and serialize back ---
    a.seats = 30;
    a.roles.push_back("auditor");

    std::string updated_json = qbuem::write(a, 2); // pretty-print
    std::cout << updated_json << "\n";
}
```
