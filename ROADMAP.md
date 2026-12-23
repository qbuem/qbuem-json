# Roadmap

What the library is for: the JSON and CBOR layer of C++20 servers on Linux, and of macOS while
developing them. Known structs first, speed that is measured in public, input that is not trusted.

A feature gets in if it is useful to many, if it is something we can do better than others, and
if the smallest version of it is worth having. One header without dependencies stays one header.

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
| JSON Schema | jsoncons, blaze and valijson do it. See [Correctness](https://qbuem.com/qbuem-json/guide/correctness#json-schema-validation-interop). |
| MessagePack, BSON, Ion | CBOR covers the need for a binary form. |
| `match()` and `search()` in JSONPath | They need a regular expression engine. |
| Parsing a document while it arrives | Messages come with their length. |
| C++26 reflection as the only way | No released compiler has it. Possible as an addition later. |
