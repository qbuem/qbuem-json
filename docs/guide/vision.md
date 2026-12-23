# Vision & Roadmap

qbuem-json wants to be the library you pick when a C++ backend reads and writes **typed JSON from
people it does not trust**: strict by default, direct to structs, and fast without giving up either.
It is not the fastest at everything; the [benchmarks](./benchmarks) say where it is not. A feature gets
in if it is useful to many, if it is something we can do better than others, and if the smallest
version of it is worth having.

## Shipped ✅

- **Dual engine** — flat-tape SIMD DOM + **Nexus Fusion** (zero-tape direct JSON↔struct mapping).
- **SIMD where it pays** — strings and UTF-8 with SSE, AVX2, AVX-512 and NEON, chosen at run time; numbers read
  correctly rounded and written with the fewest digits.
- **CBOR (RFC 8949)** — binary codec from the same `QBUEM_JSON_FIELDS` registration, positional
  decode fast-path, generic/template types via `QBUEM_JSON_FIELDS_TPL`. Cross-language (e.g. JS `cbor-x`).
- **Standards** — JSON Pointer (RFC 6901), JSON Patch (RFC 6902), Merge Patch (RFC 7396),
  RFC 8259 by default, a relaxed mode and comments on request.
- **Integration** — `std::pmr` support; [packages](./bindings) for Python, Go, Rust and JavaScript, a C interface; single-header,
  zero-dependency; continuously fuzzed + ASan/UBSan/TSan across x86-64 / aarch64 / Apple Silicon.

- **Queries and streams** — JSONPath with filters (RFC 9535), canonical JSON (RFC 8785), `diff` and
  `apply_patch`, NDJSON, an event visitor, WebAssembly.

## After 2.0

Nothing is promised here. In the order of what would help most:

1. **Reports from real services.** Bugs found there come before everything below.
2. **An option for text that is known to be UTF-8**, to skip the check when writing. Long non-ASCII
   text is the one thing we write much slower than a library that does not check.
3. **A structural index for the x86-64 document parser**, as simdjson has it. The parser is slower
   there on documents with much text. A large change with an open outcome.
4. Packages in ConanCenter and the vcpkg registry. The recipes are in this repository.

## Not planned

| | Why |
|:--|:--|
| Windows / MSVC | Nobody here runs or could test it. Reading structs without macros relies on GCC and Clang. |
| Reading a few fields without checking the rest | It is what simdjson On-Demand is for, and it is faster at it. We check the whole input. |
| JSON Schema | jsoncons, blaze and valijson do it. See [Correctness](./correctness#json-schema-validation-interop). |
| MessagePack, BSON, Ion | CBOR covers the need for a binary form. |
| `match()` and `search()` in JSONPath | They need a regular expression engine. |
| Parsing a document while it arrives | Messages come with their length. |
| C++26 reflection as the only way | No released compiler has it. Possible as an addition later. |
