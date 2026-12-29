# Changelog

All notable changes to **qbuem-json** are documented here.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

Scope: Linux (x86_64 / aarch64) and macOS (Apple Silicon), GCC and Clang.
Windows/MSVC is intentionally unsupported by design.

## [2.0.2] — 2026-12-30

### Security
What a small input could do to a program that takes patches or paths from strangers. Documents alone were never affected.
- **JSON Patch**: 26 operations that copy a value into itself took 1 GB, 40 would have taken a terabyte. What is copied may have 64 MiB
  and 8 times the size of the document now, what is moved 1 GiB more; beyond that `patch()` returns false and nothing has changed.
- **JSON Patch**: with 3 000 operations, each inside of the one before, a document could be nested deeper than what can be parsed, and
  the stack ran over. Deeper than 1024 is refused now.
- **`merge_patch()`** took the square of the number of members: 0.2 s for 49 KB, more than 5 s for 500 KB. Now 2.4 ms and 30 ms (M1 Pro).
- **JSONPath**: a filter with 512 parentheses, or any number of `length(`, ran over the stack of a thread with 512 KB, which is what
  macOS gives. Filters may be nested 64 deep now.
- **JSONPath**: `$..*..*..*..*` selected 63 million values of a document of 400 bytes. A query may look at 10 million values and 100 for
  each one in the document now; beyond that it throws `std::runtime_error`.
- `diff()` ran over a stack of 512 KB with two documents nested 1 000 deep, which the parser allows (Linux, up to 750 KB). `diff()`, comparing,
  `canonicalize()` and `merge_patch()` need less now: at most 430 KB for 1 000 levels, optimized, with GCC 14, Clang 18 and Apple clang. A thread
  with a smaller stack (musl gives 128 KB), or a build without optimization, still needs more than that for such documents.
- `merge_patch()` with a key whose text looks like an escape, such as `"a\\\\u0062"`, changed the member `"a\\u0062"` (that is `ab`).
- `diff()`, and the comparison in the operation `test`, took the square of the number of members or elements: 0.7 s for two objects with
  20 000 members. Now 11 ms.

## [2.0.1] — 2026-12-26

### Fixed
- **Tests and benchmarks were built inside projects that take this library with `FetchContent` or `add_subdirectory()`.** With them came
  four other JSON libraries, and the first run of CMake failed. They are built only if this is the project itself now, or with
  `-DQBUEM_JSON_BUILD_TESTS=ON` and `-DQBUEM_JSON_BUILD_BENCHMARKS=ON`. The header is the same but for its version.

## [2.0.0] — 2026-12-23

Strict by default, a new engine for structs, and public measurements against other libraries.
**Coming from 1.x:** read "Breaking" and the entry about string escapes under "Fixed".

### Breaking
- **RFC 8259 is the default.** `parse`, `parse_reuse`, `parse_partial`, `read<T>` and
  `fuse<T>` reject what is not JSON: trailing or missing commas, leading zeros, control
  characters in strings, invalid escapes, text after the value, malformed UTF-8. Up to
  1.16 only `parse_strict` did. Type mismatches are handled as before.
  To keep the old behaviour, call `parse_relaxed()` or define `QBUEM_JSON_RELAXED` for
  the whole program.
- Writing always gives well-formed UTF-8: malformed bytes in a C++ string come out as
  U+FFFD instead of being copied.
- JSONPath queries follow RFC 9535: four malformed forms that used to be accepted are
  errors now (also controlled by `QBUEM_JSON_RELAXED`).
- **`read<T>` rejects JSON of the wrong shape.** A number or object where a list belongs, or anything
  but an object for a struct, left the target empty without a word: `read<Order>("5")` was a
  default `Order`. It throws now, like a string in place of a number always did.
- **An edit that would be lost is an error.** `root["typo"] = 1`, `push_back` on an object or
  `insert(key, …)` on an array did nothing. They throw `std::runtime_error`. The JSON text given to
  `insert_json` and `push_back_json` is checked. (`QBUEM_JSON_RELAXED` keeps the old behaviour of
  this and the previous entry.)

- **The bindings for C, Python, Go, Rust and WebAssembly are gone.** They were experiments, never
  published as packages, and had serious bugs: strings came back with their escapes, integers
  beyond 64 bits as 0, and in Rust a value could be used after its document had been freed.
  What is good about this library, reading straight into C++ structs, does not carry over to
  other languages. This is a C++ library.

### Added
- `QBUEM_JSON_VERSION` (20000 for 2.0.0), to support 1.x and 2.x in one code base.
- **Macro-free `fuse<T>` for aggregates.** The zero-tape Nexus engine now works on a
  plain aggregate with no `QBUEM_JSON_FIELDS` — including generic (template) and nested
  aggregates — completing the macro-free story (already true for `read` / `write` /
  `read_strict` / CBOR). Up to 32 members. A `QBUEM_JSON_FIELDS` registration always wins when present.

- **Editing documents:** `set(key, value)` changes a member or adds it; `=`, `set`, `insert` and
  `push_back` take whatever `write()` takes, structs and containers included.
- `value.as<T>()` and `read<T>(value)` for structs and containers, `value == "text"`, comparison of
  two documents, `std::cout << value`, and `parse(text)` without a `Document`.
- Errors about a wrong type say what was found and where: `not an integer (found string at line 2,
  column 6)`. `read_strict<T>` looks into lists and maps, too.

- **`QBUEM_JSON_RAW_STRINGS`.** Defined for the whole program, it keeps the raw string
  bytes that `read<T>` / `fuse<T>` stored up to 1.16, for code that unescapes them itself.

- **`Document::share()`** for a document that several threads read at once. Values do not count
  references from then on. Eight threads reading one document took 328 us per pass on an Apple M1
  because they waited for each other's reference counts; after `share()` it is 7 us. A guide about
  threads is new as well.

- `write("text")` and string literals in tuples and pairs, `value_or("text")` with a literal, and
  `Document::reserve(bytes)`, which the documentation had promised before they existed.
- **The documentation is checked in CI.** Every C++ example is compiled, and the messages, allocation counts
  and drawings are compared with what the library does. All pages were rewritten or corrected on the way:
  numbers without a source and functions that never existed are gone.

### Performance
- **New single-pass strict parser.** `parse_strict` no longer validates byte by byte
  and then parses again; grammar, escapes and UTF-8 are checked in one pass that
  produces the same tape (differentially fuzzed against the old path). On an Apple
  M1 Pro: twitter 0.88 → 3.3 GB/s, citm_catalog 1.1 → 4.5, canada 0.67 → 2.1. On
  AArch64 the relaxed `parse` tries it first, so valid input gets the same speed.
- Skipping a container is O(1): its start node stores the span. Iteration no longer
  creates extra ref-counted temporaries per step.
- **`read<T>`, `fuse<T>` and `fuse_strict<T>` share a new tape-free engine**
  (`DirectReader`) that checks RFC 8259 while it fills the struct. Input it rejects
  goes to the previous relaxed paths, so lenient results are unchanged. A 1.7 KB order
  on an M1 Pro: `read` 5.6 -> 1.6 us, `fuse` 3.3 -> 1.6 us. Types with a hand-written
  `from_qbuem_json` / `nexus_pulse` hook keep the previous paths.
- `write<T>` formats numbers and short strings straight into its buffer, with one
  capacity check per member: 1.37 -> 0.64 us for the same order.
- Doubles are written 1.5x to 4x faster, with the same text: integral values and up to
  four decimals skip the shortest-digits search, and that search needs one 128-bit
  product instead of three.
- Integers from eight digits on and reals with a short fraction are read faster, and
  strings of any script are read, validated and copied 16 bytes at a time (AArch64 and x86-64):
  8x for long Korean text.
- Output longer than 1 KB is written straight into the result string instead of through
  a stack buffer, and strings are checked and copied in one pass: short Korean strings
  take less than half the time, long ASCII ones about half (AArch64).
- DOM traversal: `items()` / `elements()` hand out a reference to an element inside the
  iterator, so `for (const auto &[k, v] : obj.items())` costs no reference count. With
  `auto` by value, or when an element is copied out, it still keeps the document alive.
  Together with a cheaper step this is about 4x faster than 1.16.
- Integers of mixed lengths are written about 1.4x faster on Apple silicon.
- **Structs without `QBUEM_JSON_FIELDS` are as fast as registered ones.** Writing them took 4 times
  as long, and decoding CBOR into them 3 to 7 times.
- Doubles with many digits are written with one exact 64 x 64-bit multiplication on every platform.
- Long non-ASCII text is checked and copied 32 or 64 bytes at a time on x86-64 processors
  with AVX2 or AVX-512, chosen at run time; short text in one pass instead of two.
- Visiting every value of a document takes another 10 to 45 % less time: iterators do not check for
  edits in a document that has none, and integers and reals of a known length are read without a loop.
- Short non-ASCII strings are parsed into a document up to twice as fast: their UTF-8 is checked in
  whole blocks, without putting a last piece together.
- Doubles with 16 and 17 digits are read into structs 10 to 14 % faster, members of a document
  looked up 4 to 10 % faster.
- Pretty-printing with `dump(indent)` took 66 ms for twitter.json; it takes 0.7 ms.
- `decoded(std::string &buffer)` returns a view and copies only if there are escapes.

### Fixed
- `fuse<T>` and `fuse_strict<T>` left members empty, without an error, if their type has a hand-written
  `from_qbuem_json()`. They call it now.
- Every type error of `fuse_strict<T>` has a byte offset; it was missing below the root. A number that does not fit
  and a fraction for an integer are named as such.
- **`dump(buffer)` could write past the end of the buffer**, in 1.16 too: when the same `Document` had
  parsed something longer since the last `dump(buffer)`, and on Apple silicon also when the text had
  more white space than the output. If you use `dump(buffer)`, update.
- **Editing a document gave wrong results in several cases.** Replacing an object by a number wrote
  invalid JSON; loops left out elements added with `push_back`; positions were off after an `erase`;
  changes inside an inserted object were lost; `patch()` returned `true` with the wrong result when
  one operation built on another. What is in an object or array now is kept in one list that every
  way of reading uses, and random edits are compared with a plain tree in a test and a fuzz target.
- `apply_patch` replaced the whole document if an operation had no `path`, and took `/a/01` for an
  index. It works like `Value::patch()` now, without building the document again for every operation.
- **Running out of memory no longer ends the program.** `write`, `write_to`, `cbor::encode`, lookups
  and `value()` were `noexcept` around allocations, so a failed one called `std::terminate`. They
  throw `std::bad_alloc` now, and `try_as`, `value()` and `|` do not report it as a missing value.
  A test makes every single allocation of 25 calls fail once.
- **Reading one document from several threads was a data race** although the documentation allowed it:
  `dump(out)` stored the size it had seen, and looking up inserted values filled a table without a
  lock. New tests with eight threads run under ThreadSanitizer.
- Writing a number into a buffer whose size the compiler knows could abort with "buffer overflow
  detected" in programs built with `_FORTIFY_SOURCE`: the code formed a pointer one byte in front
  of the buffer (nothing was written there).
- Iterating over a document that the relaxed parser made of brackets that do not match (`[}`) stays
  inside the document.
- **Strings longer than 64 KiB** (an image in base64, for example) were rejected by the DOM.
  The limit is 64 MiB now, with nodes of the same size; `read<T>` and `fuse<T>` have none.
- **DOM keys are compared by meaning** (RFC 8259 section 8.3): `root["a"]` finds a member
  written `"\u0061"`. The spelling in the document is still accepted as well.
- `insert()` / `insert_json()` wrote a key with a quote, backslash or control character
  as it was, which made `dump()` invalid JSON. Keys are plain text and escaped now.
- `erase()` did not remove an inserted member; `decoded()` decoded a string set by the
  program a second time.
- `Value::patch()` took `~0` / `~1` in the last path segment literally and `move` / `copy`
  left the old member in place. `merge_patch()` kept `null` members of a new object
  (RFC 7396) and lost changes to an object inserted before.
- The relaxed parser stored a key without a value (`{"a"}`, `{"a":}`) as a bare key:
  `dump()` wrote invalid JSON and iteration could run past the object. Such input is
  still accepted and the value now reads as `null`.
- `fuse_strict<T>` accepted truncated or otherwise malformed JSON and fractions in
  integer fields. Both are errors now.
- `fuse<T>` silently ignored `std::set` / `std::unordered_set` / `std::array` members.
- `read<T>` / `fuse<T>` ignored members whose key was written with escapes
  (`{"\u0069d":1}`) in otherwise valid input (RFC 8259 section 8.3).
- **Doubles are correctly rounded.** Decimals at or next to the midpoint of two
  doubles were off by one unit in the last place in about 0.3 % of such cases (e.g.
  `295337981245719025e-2`). Parsing also no longer depends on the C locale.
- **`read<T>` / `fuse<T>` now decode string escapes.** `std::string` members, map
  keys and string enums used to receive the raw wire bytes (`\n`, `\"`, `\uXXXX`
  undecoded), so `write(read<T>(json))` escaped them a second time and corrupted
  the data a little more on every cycle. **Behaviour change:** code that called its
  own unescape on such a member must drop it, or define `QBUEM_JSON_RAW_STRINGS`. In the DOM,
  `as<std::string>()` (and `value()`, `|`, implicit conversion) decodes as well;
  `as<std::string_view>()` stays the bytes in the document. Strings without a backslash keep the plain-copy fast path.

## [1.16.0] — 2026-06-22

### Fixed
- **RFC conformance hardening, verified against the official suites.**
  - **JSONPath (RFC 9535):** now passes 647/647 of the
    jsonpath-compliance-test-suite (`match()`/`search()` I-Regexp excluded by
    design). Fixes in the parser: `\uXXXX`/surrogate decoding and rejection of
    control chars and invalid surrogates in quoted names; strict integer and
    number grammar; member-name first-character rules; no leading/trailing
    whitespace; decoded-key matching (`$["\n"]` now resolves correctly).
  - **Canonicalization (RFC 8785):** byte-exact on all six official JCS vectors —
    UTF-16 code-unit key ordering and the ECMAScript `Number` text format
    (`1e+30`, not `1E30`).
- CI gained a conformance job that fetches JSONTestSuite, the JSONPath CTS, and the
  JCS vectors at pinned commits and runs them under ASan + UBSan.

## [1.15.0] — 2026-06-22

### Added
- `qbuem::read_strict<T>()` — like `read<T>()` but throws when a required
  (non-`optional`) field is missing; checked recursively for nested structs.
  Aimed at validating backend request DTOs.

## [1.14.0] — 2026-06-21

### Added
- **Macro-free aggregate reflection (GCC/Clang).** Plain aggregates serialize to
  JSON and CBOR with no `QBUEM_JSON_FIELDS` registration. The macro still wins
  when present, and `fuse<T>` continues to require it.

## [1.13.0] — 2026-06-21

### Added
- **JSONPath filter selectors `[?…]` (RFC 9535 §2.3.5):** comparisons, existence
  tests, `&&`/`||`/`!` with parentheses, singular-query operands, and the
  `length()`/`count()`/`value()` functions. Filter nesting is depth-capped (512)
  as a DoS guard. `match()`/`search()` are intentionally not supported (no regex
  engine in a single header).

## [1.12.0] — 2026-06-21

### Changed
- **API hygiene.** Internal helpers and the JSONPath parser moved out of the public
  `qbuem::` namespace into `qbuem::json::detail`. Added buffer-append `_to`
  overloads (`canonicalize_to` / `diff_to` / `apply_patch_to`) and a
  `qbuem::jsonpath` alias for `query`. No behavioral change.

## [1.11.2] — 2026-06-21

### Fixed
- `value_equal` compared numbers as `double`, equating e.g. `2^53` and `2^53+1`
  (so `diff` missed large-integer-ID changes and the `test` op spuriously passed);
  now int64-exact with a double fallback.
- diff/`value_equal` matched object keys by raw escaped bytes, producing false
  remove+add for differently-escaped identical keys; added decoded-key matching.
- JSONPath index parsing could overflow; indices are now range-checked per RFC 9535.

## [1.11.1] — 2026-06-21

### Fixed
- Packaging: `find_package(qbuem_json CONFIG)` now works; added a Conan recipe and
  a vcpkg port.

## [1.11.0] — 2026-06-21

### Added
- `qbuem::diff()` (structural JSON diff) and a complete functional **RFC 6902**
  applier, `qbuem::apply_patch()`.

## [1.10.0] — 2026-06-21

### Added
- **SAX-style event visitor:** `qbuem::visit` / `sax_parse` with a `sax_handler`
  base. A static-dispatch event walk over the existing tape — not a second parser.

## [1.9.0] — 2026-06-21

### Added
- **WebAssembly module (`bindings/wasm`, Emscripten/Embind):** validate, minify,
  prettify, canonicalize, and JSONPath query in the browser and Node, exposing the
  same conformant core.

## [1.8.0] — 2026-06-21

### Added
- **JSONPath query (`qbuem::query`, RFC 9535 structural selectors):** root, member,
  index, wildcard, descendant `..`, slice, and union. Filters arrived in 1.13.0.

## [1.7.0] — 2026-06-21

### Added
- **Canonical JSON (`qbuem::canonicalize`, RFC 8785-style):** sorted keys, shortest
  number forms, `-0` → `0`. Completes roadmap Tier 1.

## [1.6.0] — 2026-06-21

### Added
- **NDJSON / JSON Lines:** `qbuem::read_lines` / `write_lines` with bounded memory
  (one reused `Document`).

### Fixed
- Null-document dereference in the array/object iterators on a malformed key with
  no value (`{"tags"}`); invalid `Value`s now iterate as empty per contract.

## [1.5.0] — 2026-06-21

### Added
- Field rename `(member, "jsonKey")` and skip-by-omission. The bare-field code path
  is byte-identical to before.

## [1.4.0] — 2026-06-21

### Added
- **Enum support.** Serialized as the underlying integer by default across all
  engines; opt into value-name strings with `QBUEM_JSON_ENUM(E, …)`.

## [1.3.0] — 2026-06-21

### Added
- **Rich parse-error context:** `parse_error::line()` / `column()` and
  `qbuem::format_error(e, src)` with a caret pointing at the offending byte.

## [1.2.0] — 2026-06-19

### Added
- `QBUEM_JSON_FIELDS_TPL` — register a class template once for all instantiations
  (DOM read/write, fuse, CBOR). Measured zero runtime overhead vs the concrete macro.

## [1.1.0] – [1.1.4] — 2026-06-19

### Added
- **CBOR (RFC 8949) binary codec.** `qbuem::cbor::encode<T>()` / `decode<T>()` drive
  off the same `QBUEM_JSON_FIELDS` list; the bytes decode in any language (e.g. JS
  `cbor-x`). The decoder is bounds-checked and depth-bounded for untrusted input.

### Changed
- CBOR hot-path performance (1.1.1–1.1.4): definite-length struct maps, compile-time
  key blobs and bulk writes on encode, `read_head` hot/cold split and a positional
  decode fast path. Encode/decode end up faster than the JSON path.

## [1.0.8] — 2026-06-16

### Added
- Typed `qbuem::parse_error` (derives `std::runtime_error`) with `offset()`.
- `decoded()` accessor; `decoded()` always returns valid UTF-8 (lone surrogates →
  U+FFFD).

### Fixed
- **Untrusted-input hardening.** Depth-overflow stack smashing, validator recursion
  DoS, oversized-token truncation, `dump()` heap overflow, exponential pretty-print
  blow-up, Nexus out-of-bounds / infinite-loop OOM, narrow-int range checks, full
  `uint64` support, the Nexus hash-only field-spoofing gap, and a zero-copy
  use-after-free foot-gun (the rvalue-`std::string` parse overloads are deleted).
- **Strict UTF-8 validation** in `rfc8259::validate` (rejects overlong forms,
  surrogates, out-of-range, truncated, and lone continuation bytes per Unicode
  Table 3-7). Relaxed mode stays byte-transparent.

### Changed
- CI: sanitizer matrix (ASan/UBSan/TSan) and a libFuzzer gate.

## [1.0.0] – [1.0.7] — 2026-03

### Added
- Initial public releases of the single-header, zero-dependency C++20 JSON library:
  dual-engine SIMD DOM parser plus zero-tape struct mapping via `QBUEM_JSON_FIELDS`,
  RFC 8259 compliance, and IEEE 754 round-tripping.

[Unreleased]: https://github.com/qbuem/qbuem-json/compare/v1.16.0...HEAD
[1.16.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.16.0
[1.15.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.15.0
[1.14.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.14.0
[1.13.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.13.0
[1.12.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.12.0
[1.11.2]: https://github.com/qbuem/qbuem-json/releases/tag/v1.11.2
[1.11.1]: https://github.com/qbuem/qbuem-json/releases/tag/v1.11.1
[1.11.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.11.0
[1.10.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.10.0
[1.9.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.9.0
[1.8.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.8.0
[1.7.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.7.0
[1.6.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.6.0
[1.5.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.5.0
[1.4.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.4.0
[1.3.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.3.0
[1.2.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.2.0
[1.1.4]: https://github.com/qbuem/qbuem-json/releases/tag/v1.1.4
[1.1.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.1.0
[1.0.8]: https://github.com/qbuem/qbuem-json/releases/tag/v1.0.8
[1.0.7]: https://github.com/qbuem/qbuem-json/releases/tag/v1.0.7
[1.0.0]: https://github.com/qbuem/qbuem-json/releases/tag/v1.0.0
