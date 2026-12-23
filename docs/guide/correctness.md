# Correctness & Safety

A JSON library that is fast and wrong is worthless. This page lists what is checked, how, and what is not. Everything here can be run
by you; the commands are at the end.

<p class="qj-badges">
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml/badge.svg" alt="Sanitizers" /></a>
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/fuzz.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/fuzz.yml/badge.svg" alt="Fuzz" /></a>
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/codeql.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/codeql.yml/badge.svg" alt="CodeQL" /></a>
</p>

## At a glance

| What | How |
|:---|:---|
| Tests | Over 700, with GCC, Clang and Apple Clang, on x86-64, Arm64 and Apple silicon |
| Test suites of others | JSONTestSuite, the JSONPath compliance suite, the RFC 8785 vectors |
| Address, undefined behaviour and thread sanitizers | All tests, on each pull request that changes the code |
| Fuzzing | 21 targets, on each pull request that changes the code and weekly |
| Running out of memory | In 25 calls, each allocation fails once; `std::bad_alloc` arrives and nothing leaks |
| Static analysis | CodeQL, for each change and weekly |
| This documentation | Its C++ examples are compiled, and its messages and drawings compared with the library |

---

## Standards

| | What is tested | Result |
|:---|:---|:---|
| **RFC 8259** JSON | [JSONTestSuite](https://github.com/nst/JSONTestSuite), 318 files | all 95 valid ones accepted, all 188 invalid ones rejected; for the other 35 [see below](#where-the-rfc-leaves-a-choice) |
| **RFC 9535** JSONPath | its [compliance suite](https://github.com/jsonpath-standard/jsonpath-compliance-test-suite) | passes, except for `match()` and `search()`, which we do not have |
| **RFC 8785** canonical JSON | the [vectors of its author](https://github.com/cyberphone/json-canonicalization) | all 6, byte for byte |
| **RFC 6901, 6902, 7396** pointer, patch, merge patch | the examples of the RFCs and our own tests | pass |
| **RFC 8949** CBOR | our own tests | only what a struct needs: no tags, no large integers |

### UTF-8

The text has to be well-formed UTF-8; that is part of RFC 8259. Rejected are overlong forms (`C0 AF`), surrogates
(`ED A0 80`), code points above U+10FFFF, and sequences that are cut off. Writing gives well-formed UTF-8 as well:
malformed bytes in your strings come out as U+FFFD.

### Where the RFC leaves a choice

| Case | We |
|:---|:---|
| Numbers too large or too small for a `double`: `1e400` | accept them: infinity, or zero |
| Integers too large for the type you ask for | throw |
| `"\uD800"`, half of a surrogate pair | accept it, and decode it as U+FFFD |
| A byte order mark at the start | reject it |
| The same key twice | accept it: `parse` and `read<T>` give the first, `fuse<T>` the last |
| Nesting | up to 1024 levels |

If the same key twice would be an attack in your system, check for it: other programs may pick the other one.

---

## Numbers

**Reading** gives the `double` nearest to the text, always. **Writing** gives the shortest text that reads back as the same `double`. This is
compared with the standard library for millions of random values, for values next to a rounding boundary, and for the smallest and largest
ones. It cannot be tried for all 2⁶⁴; for reading, the argument that covers the rest is in
[Reading Numbers](/theory/reading-numbers).

---

## Fuzzing

A fuzzer makes up inputs, millions of them, and keeps those that reach new code. A crash is the simplest thing it can
find. More important here are the targets that compare:

| Target | Compares |
|:---|:---|
| `fuzz_diff` | whole documents with nlohmann/json: same acceptance, same values, doubles to the last bit |
| `fuzz_strict` | every way in with the plain validator |
| `fuzz_direct_reader` | reading into structs with reading through a document |
| `fuzz_edit` | an edited document with a simple tree that gets the same edits |
| `fuzz_roundtrip`, `fuzz_typed_strings`, `fuzz_cbor` | what was written with what is read back |

The [others](https://github.com/qbuem/qbuem-json/tree/main/fuzz) look for crashes in the remaining parts. On a pull request each one runs
for 45 seconds, which is not enough to find everything: a run of 15 minutes in December 2026 found a string reader that left out the
UTF-8 check when the first escape stood in the last 16 bytes of the text. That was before the release of 2.0.

---

## Faults we know of in old versions

Up to 1.16, `parse()` was lenient: it accepted much that is not JSON, and `read<T>` left members empty when an object or
list of the wrong kind arrived. `dump(buffer)` could write past the end of its memory when keys had to be escaped. If
you use 1.x, [move to 2.0](https://github.com/qbuem/qbuem-json/blob/main/CHANGELOG.md).

---

## JSON Schema validation (interop) {#json-schema-validation-interop}

There is no schema validator in this library. For shapes that you know, a struct and `read_strict<T>` do most of the work:

```cpp
struct CreateUser { std::string name; int age = 0; std::optional<std::string> referrer; };
CreateUser user = qbuem::read_strict<CreateUser>(body);   // wrong types and missing members throw
```

For schemas that come from outside, use [jsoncons](https://github.com/danielaparker/jsoncons),
[blaze](https://github.com/sourcemeta/blaze) or [valijson](https://github.com/tristanpenman/valijson) first and this library
afterwards.

---

## What all this does not tell you

Tests find the faults that somebody thought of, and fuzzers those that they come across. Time in many different programs finds
others, and this library has less of that than its older competitors. If something looks wrong, please
[tell us](https://github.com/qbuem/qbuem-json/issues). For a security problem, see the
[security policy](https://github.com/qbuem/qbuem-json/blob/main/SECURITY.md) instead.

---

## Run it yourself

```bash
git clone https://github.com/qbuem/qbuem-json.git && cd qbuem-json
git clone https://github.com/nst/JSONTestSuite.git ../JSONTestSuite

cmake -B build -DCMAKE_BUILD_TYPE=Debug -DQBUEM_JSON_BUILD_TESTS=ON
cmake --build build --parallel
QBUEM_JSONTESTSUITE_DIR=$PWD/../JSONTestSuite ctest --test-dir build --output-on-failure
```

With sanitizers, add `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"`, or `-fsanitize=thread` in a build of its own. Fuzzing needs
Clang:

```bash
cmake -B build-fuzz -DCMAKE_CXX_COMPILER=clang++ -DQBUEM_JSON_BUILD_FUZZ=ON
cmake --build build-fuzz --parallel
./build-fuzz/fuzz/fuzz_diff fuzz/corpus
```
