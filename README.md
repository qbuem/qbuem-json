<div align="center">

  <img src="docs/public/logo.svg" width="150" alt="qbuem-json">

  <h1>qbuem-json</h1>

  <p><b>Strict JSON, straight into your structs</b></p>

  <!-- CI & Security -->
  <p>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml/badge.svg" alt="Sanitizers (ASan · UBSan · TSan)"></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/benchmark.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/benchmark.yml/badge.svg" alt="Benchmark CI"></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/codeql.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/codeql.yml/badge.svg" alt="CodeQL"></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/packaging.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/packaging.yml/badge.svg" alt="Packaging (CMake · Conan)"></a>
  </p>

  <!-- Distribution -->
  <p>
    <img src="https://img.shields.io/badge/header--only-single%20file-blue" alt="single-header">
    <img src="https://img.shields.io/badge/CMake-find__package-064F8C" alt="CMake find_package">
    <img src="https://img.shields.io/badge/Conan-recipe-6699cb" alt="Conan recipe">
    <img src="https://img.shields.io/badge/vcpkg-overlay%20port-2596be" alt="vcpkg port">
    <img src="https://img.shields.io/badge/WASM-browser%20%26%20Node-654ff0" alt="WebAssembly">
  </p>

  <!-- Compliance & Standards -->
  <p>
    <a href="https://en.cppreference.com/w/cpp/20"><img src="https://img.shields.io/badge/C%2B%2B-20-blue" alt="C++20"></a>
    <a href="https://qbuem.com/qbuem-json/guide/correctness#rfc-8259-compliance"><img src="https://img.shields.io/badge/RFC%208259-compliant-brightgreen" alt="RFC 8259 compliant"></a>
    <a href="https://qbuem.com/qbuem-json/guide/correctness#rfc-8259-compliance"><img src="https://img.shields.io/badge/RFC%206901-JSON%20Pointer-brightgreen" alt="RFC 6901 JSON Pointer"></a>
    <a href="https://qbuem.com/qbuem-json/guide/correctness#rfc-8259-compliance"><img src="https://img.shields.io/badge/RFC%206902-JSON%20Patch-brightgreen" alt="RFC 6902 JSON Patch"></a>
    <a href="https://qbuem.com/qbuem-json/guide/correctness#ieee-754-floating-point-correctness"><img src="https://img.shields.io/badge/IEEE%20754-round--trip-brightgreen" alt="IEEE 754 round-trip"></a>
  </p>

  <!-- Testing -->
  <p>
    <a href="https://qbuem.com/qbuem-json/guide/correctness"><img src="https://img.shields.io/badge/tests-over%20700-brightgreen" alt="over 700 tests"></a>
    <a href="https://qbuem.com/qbuem-json/guide/correctness#fuzz-testing"><img src="https://img.shields.io/badge/fuzz-20%20libFuzzer%20targets-orange" alt="20 libFuzzer targets"></a>
    <a href="https://qbuem.com/qbuem-json/guide/correctness#jsontestsuite-conformance"><img src="https://img.shields.io/badge/JSONTestSuite-100%25%20(283%2F283)-brightgreen" alt="JSONTestSuite 100% (283/283 mandatory cases)"></a>
  </p>

  <!-- Distribution -->
  <p>
    <a href="https://github.com/qbuem/qbuem-json/releases/tag/v2.0.0"><img src="https://img.shields.io/badge/version-v2.0.0-blue" alt="v2.0.0"></a>
    <a href="https://opensource.org/licenses/Apache-2.0"><img src="https://img.shields.io/badge/license-Apache%202.0-blue" alt="Apache 2.0"></a>
    <a href="https://github.com/qbuem/qbuem-json/blob/main/include/qbuem_json/qbuem_json.hpp"><img src="https://img.shields.io/badge/header--only-single%20file-lightgrey" alt="header-only"></a>
    <img src="https://img.shields.io/badge/dependencies-zero-brightgreen" alt="zero dependencies">
    <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20macOS-lightgrey" alt="Linux | macOS">
  </p>

  <p>
    <a href="https://qbuem.com/qbuem-json/">
      <img src="https://img.shields.io/badge/Documentation-Hub-orange?style=for-the-badge&logo=vitepress" alt="Documentation Hub">
    </a>
  </p>

</div>

---

**qbuem-json** maps JSON straight into C++ structs and back. It checks every byte against
RFC 8259 while it does so, and is still faster than [Glaze](https://github.com/stephenberry/glaze)
at most of that work. One header, C++20, no dependencies, Linux and macOS.

```cpp
#include <qbuem_json/qbuem_json.hpp>

struct Item  { std::string sku; int qty = 0; double price = 0; };
struct Order { int64_t id = 0; std::string customer; std::vector<Item> items; };

Order order = qbuem::read<Order>(body);   // no macro, no DOM; throws parse_error on bad JSON
std::string reply = qbuem::write(order);
```

## Is it for you?

**Yes, if** your program knows the shape of its JSON: request bodies, responses, messages,
configuration. Especially if the JSON comes from people you do not trust, or if you use
RapidJSON or nlohmann/json today.

**Something else is better, if**

- you read a few fields of large documents on x86-64: use [simdjson](https://github.com/simdjson/simdjson) On-Demand, 2 to 3 times as fast there;
- you walk through every value of documents of unknown shape: [yyjson](https://github.com/ibireme/yyjson) is 1.0 to 1.6 times as fast;
- you need Windows (not supported), C, or a library with a large community. This one is young, has one main author and few users so far: test it with your own traffic before you depend on it.

## How fast, and why

Measured in CI on pull requests against yyjson 0.13.0, simdjson 5.5.0, Glaze 9.1.0,
nlohmann/json 3.12.0 and current RapidJSON. Every library gives the same results, checked
by a checksum. The ranges span Apple M1, Neoverse-N2, Intel Xeon 6975P-C, AMD EPYC 9V45 and AMD EPYC 9V74.

More than 1x means that qbuem-json is faster.

| Task | Compared with | Speed of qbuem-json |
|:---|:---|:---|
| JSON into structs | Glaze | 1.1x to 1.9x |
| JSON into structs | RapidJSON DOM, copied by hand | 3.3x to 13.5x |
| Structs into JSON | Glaze | 1.5x to 2.2x |
| Structs into JSON | RapidJSON Writer | 2.8x to 6.2x |
| Reading Korean text | Glaze | 1.4x to 3.3x |
| Writing long Korean texts | Glaze | **slower**: 0.29x to 0.70x |
| Writing integers of all lengths | Glaze | 0.63x to 1.8x |
| Doubles with 17 digits, both ways | Glaze | 0.79x to 2.0x |
| Any JSON, parse | RapidJSON with the same checks | 3.9x to 9.8x |
| Any JSON, parse | yyjson | 1.1x to 3.0x |
| Any JSON, parse | simdjson DOM, x86-64 | 0.64x to 2.5x |
| Any JSON, parse | simdjson DOM, Arm64 | 1.3x to 2.7x |
| Any JSON, parse and visit every value | yyjson | 0.61x to 1.0x |
| A few fields of a large document | simdjson On-Demand, x86-64 | **slower**: 0.36x to 0.45x |

**Why it wins with structs.** There is no intermediate document. Keys are compared in the
order of the struct first, so a member costs one comparison. Text is checked for UTF-8,
escapes and control characters while it is copied, 16 to 64 bytes at a time.

**Why it loses elsewhere.** simdjson finds the structure of the text with wide vector
instructions before it parses, and On-Demand does not look at values you skip. yyjson
converts numbers while it parses; our DOM keeps the text of a number and converts it when you
ask, so asking for all of them costs more. Glaze copies a string without checking it, so
long Korean text is written faster by Glaze, and malformed UTF-8 goes out unchanged; here it
becomes U+FFFD.

All tables, and how to run them yourself: **[Benchmarks](https://qbuem.com/qbuem-json/guide/benchmarks)**.

## Getting the most out of it

| You have | Use | Because |
|:---|:---|:---|
| A known shape | `read<T>(json)` | No DOM at all |
| Required fields | `read_strict<T>(json)` | A missing one is an error |
| Many messages | `write_to(buffer, value)`, one `Document` | Memory is reused |
| An unknown shape | `parse(doc, json)`, then `root["key"]` | Numbers you do not read are not converted |
| A loop over members | `for (const auto &[key, val] : root.items())` | By reference there is no reference count |
| One document, many threads | `doc.share()` before they start | [Threads](https://qbuem.com/qbuem-json/guide/threads) do not wait for each other |
| Text that may have escapes | `val.decoded(buffer)` | No copy unless there is one |
| Both ends are yours | `cbor::encode(value)` | A quarter smaller, same structs, about the same speed |

```cpp
qbuem::Document doc;                              // reuse it: the memory is kept
auto root = qbuem::parse(doc, body);              // body has to outlive doc

int count = root["page"]["count"] | 20;           // a default instead of a crash
for (const auto &[key, val] : root["tags"].items())
    use(key, val.as<std::string>());

root["page"]["count"] = count;                    // change a value that is there
root.set("by", "gateway");                        // change or add a member
std::string out = root.dump();
```

## If you use RapidJSON

Its DOM checks types with `assert`. In a release build a wrong type gives you garbage: we
read `"abc"` as the integer 6513249. Deeply nested input overflows the stack, and
malformed UTF-8 passes, unless you know the right flags. Here all three are errors you can catch, a
missing member can have a default, adding a value needs no allocator, and with the same
checks parsing is 4 to 10 times as fast.
**[Coming from RapidJSON](https://qbuem.com/qbuem-json/guide/from-rapidjson)** has the code
side by side, and what you give up.

## What it checks

Version 1.16.0 and earlier were less strict; the [changelog](CHANGELOG.md) lists what changed.


- **Strict by default.** RFC 8259 including UTF-8: all 283 mandatory cases of
  [JSONTestSuite](https://github.com/nst/JSONTestSuite). Errors have line, column and offset.
  `parse_relaxed()` or `QBUEM_JSON_RELAXED` accept what 1.16 and earlier did.
- **Doubles survive.** They are read correctly rounded and written with the fewest digits that give
  the same value.
- **Types, as strictly as you ask.** See the table below.
- **Tested** with over 700 tests, 21 fuzz targets, and ASan, UBSan and TSan on x86-64, AArch64
  and Apple silicon, for every pull request. Among them are tests with eight threads, and one that lets every
  memory allocation fail once: you get `std::bad_alloc`, not a dead process.

| `{"n": …}` into an `int` | `read<T>` | `fuse<T>` | `fuse_strict<T>` |
|:---|:---|:---|:---|
| `"abc"`, `99999999999` | error | ignored, keeps the default | error |
| `1.5` | 1 | 1 | error |
| not JSON | error | error | error |

Also in the header: JSON Pointer, Patch, Merge Patch, JSONPath, canonical JSON, NDJSON, SAX events and CBOR.

## Limits

- `parse` refers to the text you pass and does not copy it. A temporary `std::string` is a
  compile error; a string that goes out of scope too early is not.
- `root["key"]` and `array[i]` walk the object or array. Loop with `items()` and `elements()`.
- Documents up to 4 GB and 1024 levels; in the DOM, strings up to 64 MB.
- Of duplicate members the DOM and `read<T>` give the first, `fuse<T>` the last.
- Linux (GCC 13+, Clang 18+) and macOS only.

## Install

Copy [`qbuem_json.hpp`](include/qbuem_json/qbuem_json.hpp) into your project, or:

```cmake
include(FetchContent)
FetchContent_Declare(qbuem_json GIT_REPOSITORY https://github.com/qbuem/qbuem-json.git
                     GIT_TAG v2.0.0)
FetchContent_MakeAvailable(qbuem_json)
target_link_libraries(your_target PRIVATE qbuem_json::qbuem_json)
```

### Python, Go, Rust, JavaScript, C

There are packages for them at each [release](https://github.com/qbuem/qbuem-json/releases): `loads` and `dumps` for
Python, `Unmarshal` for Go, `serde` types for Rust, JSONPath and canonical JSON for browsers, and a C interface.
[How to install and use them, and how fast they are](https://qbuem.com/qbuem-json/guide/bindings).

---

## 🤖 AI / LLM Reference

Machine-readable documentation for AI agents and RAG pipelines. Always accessible regardless of bot-blocking (Cloudflare, etc.).

| File | URL |
|:---|:---|
| **llms.txt** (document index) | [`raw.githubusercontent.com/.../llms.txt`](https://raw.githubusercontent.com/qbuem/qbuem-json/gh-pages/llms.txt) |
| **llms-full.txt** (full reference) | [`raw.githubusercontent.com/.../llms-full.txt`](https://raw.githubusercontent.com/qbuem/qbuem-json/gh-pages/llms-full.txt) |

> These files follow the [llms.txt standard](https://llmstxt.org/) and contain complete installation instructions, API reference, and usage examples in plain text for direct consumption by LLMs.

---

## 📖 Documentation

**[qbuem.com/qbuem-json](https://qbuem.com/qbuem-json/)**

| Category | Topics |
|:---|:---|
| **Engineering Theory** | [Tape DOM](https://qbuem.com/qbuem-json/theory/architecture), [Nexus Fusion](https://qbuem.com/qbuem-json/theory/nexus-fusion), [SIMD](https://qbuem.com/qbuem-json/theory/simd), [Reading](https://qbuem.com/qbuem-json/theory/reading-numbers) and [Writing Numbers](https://qbuem.com/qbuem-json/theory/numeric-serialization) |
| **Advanced Usage** | [Low-Latency Patterns](https://qbuem.com/qbuem-json/guide/low-latency-patterns), [Custom Allocators](https://qbuem.com/qbuem-json/guide/allocators), [Language Bindings](https://qbuem.com/qbuem-json/guide/bindings) |
| **Guides** | [Getting Started](https://qbuem.com/qbuem-json/guide/getting-started), [Coming from RapidJSON](https://qbuem.com/qbuem-json/guide/from-rapidjson), [Object Mapping](https://qbuem.com/qbuem-json/guide/mapping), [Error Handling](https://qbuem.com/qbuem-json/guide/errors) |
| **API Reference** | [Full C++ Doxygen Reference](https://qbuem.com/qbuem-json/api/reference/index.html) |

---

## 🤝 Open Source Commitment

qbuem-json is licensed under the **Apache License 2.0** — permissive commercial use, modification, and distribution without copyleft friction.

* **Transparent Benchmarking** — All benchmark suites and data files are open and independently verifiable.
* **Community-Driven** — Contributions, critiques, and ideas are welcome.

---

## 💡 Inspiration & Acknowledgements

* **[yyjson / Y. Yuan](https://github.com/ibireme/yyjson)** (MIT) — source of the integer writer and of the port of **Raffaello Giulietti's** Schubfach algorithm in the `qj_nc` namespace.
* **[Michael Eisel & Daniel Lemire](https://arxiv.org/abs/2101.11408)** — the algorithm that reads doubles. Where it is inconclusive, an exact comparison decides.
* **[John Keiser & Daniel Lemire](https://arxiv.org/abs/2010.03090)** — UTF-8 validation with SIMD.
* **[zmij / Victor Zverovich](https://github.com/vitaut/zmij)** — the idea of splitting off the last digit when writing doubles.
* **[simdjson](https://github.com/simdjson/simdjson)** — Pioneered SIMD-accelerated JSON parsing at L1-cache speeds.
* **[glaze / Stephen Berry](https://github.com/stephenberry/glaze)** — Compile-time FNV-1a dispatch and struct reflection patterns that influenced Nexus Fusion.
* **[RapidJSON](https://github.com/Tencent/rapidjson)** — A decade of excellence in C++ JSON processing.

## 📝 References

1. **Raffaello Giulietti**, *"The Schubfach way to render doubles,"* 2020. [PDF](https://drive.google.com/file/d/1IEeATSVnEE6TkrHlCYNY2GjaraBjOT4f)
2. **Y. Yuan (ibireme)**, *yyjson — A fast JSON library in ANSI C,* MIT License. [GitHub](https://github.com/ibireme/yyjson)
3. **Michael Eisel & Daniel Lemire**, *"Number Parsing at a Gigabyte per Second,"* Software: Practice and Experience, 2021. [arXiv:2101.11408](https://arxiv.org/abs/2101.11408)
4. **John Keiser & Daniel Lemire**, *"Validating UTF-8 In Less Than One Instruction Per Byte,"* Software: Practice and Experience, 2021. [arXiv:2010.03090](https://arxiv.org/abs/2010.03090)
5. **Langdale & Lemire**, *"Parsing Gigabytes of JSON per Second,"* VLDB Journal, 2020. [DOI](https://doi.org/10.1007/s00778-019-00578-5)
6. **Stephen Berry et al.**, *glaze — Extremely fast, in-memory, JSON and interface library,* MIT License. [GitHub](https://github.com/stephenberry/glaze)

---

## 📋 Changelog

The release history is in **[CHANGELOG.md](CHANGELOG.md)**.
Per-release notes are also published on the [GitHub Releases](https://github.com/qbuem/qbuem-json/releases) page.

---

## ⚖️ License

qbuem-json is licensed under the **Apache License 2.0**.

* **Open Attribution** — The `qj_nc` numeric serialization namespace is adapted from
  [yyjson](https://github.com/ibireme/yyjson) (MIT License, Y. Yuan) with full attribution
  in source and documentation. All other code is an original C++20 implementation.
* **Fair Use & Citation** — Academic and blog citations provided for attribution under fair use.
