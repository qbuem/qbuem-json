# Introduction

qbuem-json is a C++20 JSON library built around two parsing engines: a tape-based DOM engine and a zero-tape struct mapping engine (Nexus). Both ship in a single header with no dependencies.

---

## Two engines, one header

**DOM engine (`qbuem::parse`)** builds a flat tape of nodes in a single pass. No pointer chasing, no tree allocation — the output is a contiguous array you can traverse or mutate.

**Nexus engine (`qbuem::fuse<T>`)** skips the tape entirely. It maps JSON keys directly to struct fields using compile-time key hashes — raw little-endian bytes for short keys, FNV-1a for long ones — writing each value into the struct as it's encountered. No intermediate representation, no second pass.

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, json);    // DOM: tape → Value cursor

User u = qbuem::fuse<User>(json);       // Nexus: stream → struct, no tape
```

The two engines handle different shapes of work. DOM is the right choice when the schema isn't known at compile time, or when you need to inspect, mutate, or partially traverse arbitrary JSON. Nexus is right when you have a fixed struct and want it filled as fast as possible.

---

## What's in the library

- RFC 8259 checked by default, UTF-8 included, in the same pass that builds the result
- Schubfach dtoa for shortest round-trip float serialization
- yy-itoa for integer serialization without division
- Correctly rounded decimal-to-double parsing (Eisel-Lemire, then an exact comparison)
- JSON Pointer (RFC 6901), JSON Patch / diff (RFC 6902), JSONPath (RFC 9535, incl. filter selectors)
- CBOR (RFC 8949) binary codec from the same struct registration — cross-language
- Macro-free struct mapping for plain aggregates; `read_strict` for required-field enforcement
- Language bindings for Python, Go, Rust, C, and WebAssembly

[Benchmarks](/guide/benchmarks) shows where it wins and where another library is the better choice.
If you use RapidJSON today, see [Coming from RapidJSON](/guide/from-rapidjson).

[Getting Started](/guide/getting-started) has the install step and first example.
