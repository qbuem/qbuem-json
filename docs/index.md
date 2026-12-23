---
layout: home

hero:
  name: "qbuem-json"
  text: "Strict JSON, straight into your structs"
  tagline: "One C++20 header. Checks every byte, needs no macros, no dependencies."
  image:
    src: /logo.svg
    alt: qbuem-json
  actions:
    - theme: brand
      text: Get Started
      link: /guide/getting-started
    - theme: alt
      text: Benchmarks
      link: /guide/benchmarks
    - theme: alt
      text: Coming from RapidJSON
      link: /guide/from-rapidjson

features:
  - title: Structs in, structs out
    details: "One call reads a struct, one writes it. Plain structs need no macro and no registration, and are just as fast without."
  - title: Safe with other people's JSON
    details: "RFC 8259 is the default, UTF-8 included. A wrong type or a missing member is an error you can catch or a default you choose."
  - title: Fast where typed JSON is
    details: "1.2 to 1.9 times as fast as Glaze reading structs, 1.2 to 2.5 times writing them, across five builds in CI. The benchmarks also show where other libraries win."
  - title: A small DOM for the rest
    details: "Eight bytes per value, memory kept between documents. JSON Pointer, Patch, Merge Patch and JSONPath on top."
  - title: Numbers survive
    details: "Doubles are read to the nearest value and written with the fewest digits that give the same one back."
  - title: CBOR from the same structs
    details: "cbor::encode(order) for when both ends are yours. A quarter smaller."
---


<div style="max-width: 900px; margin: 4rem auto; padding: 0 1.5rem;">

## An order of 1.7 KB

<div class="qj-bars">
<figure><figcaption>Read into structs, checked, nanoseconds</figcaption>
<div class="qj-bar us" title="qbuem-json: 972 ns, 1.0x"><span>qbuem-json</span><i><b style="width:7.6%"></b></i><em>972</em></div>
<div class="qj-bar" title="Glaze: 1,778 ns, 1.8x"><span>Glaze</span><i><b style="width:13.9%"></b></i><em>1,778</em></div>
<div class="qj-bar" title="RapidJSON: 3,922 ns, 4.0x"><span>RapidJSON</span><i><b style="width:30.6%"></b></i><em>3,922</em></div>
<div class="qj-bar" title="nlohmann/json: 12,798 ns, 13.2x"><span>nlohmann/json</span><i><b style="width:100.0%"></b></i><em>12,798</em></div>
</figure>
<figure><figcaption>Write from structs, nanoseconds</figcaption>
<div class="qj-bar us" title="qbuem-json: 405 ns, 1.0x"><span>qbuem-json</span><i><b style="width:4.9%"></b></i><em>405</em></div>
<div class="qj-bar" title="Glaze: 678 ns, 1.7x"><span>Glaze</span><i><b style="width:8.2%"></b></i><em>678</em></div>
<div class="qj-bar" title="RapidJSON: 1,131 ns, 2.8x"><span>RapidJSON</span><i><b style="width:13.7%"></b></i><em>1,131</em></div>
<div class="qj-bar" title="nlohmann/json: 8,234 ns, 20.3x"><span>nlohmann/json</span><i><b style="width:100.0%"></b></i><em>8,234</em></div>
</figure>
</div>

Shorter is better. AMD EPYC 9V45, GCC 14, measured in CI. [All results](/guide/benchmarks), including the ones we lose.

## Is it for you?

**Yes**, if your program knows the shape of its JSON: request bodies, responses, messages. Especially if
it comes from people you do not trust, or if you use RapidJSON or nlohmann/json today.

**Rather [simdjson](https://github.com/simdjson/simdjson)** for a few fields of large documents on x86-64,
**[yyjson](https://github.com/ibireme/yyjson)** to visit every value of documents of unknown shape, and either of them for Windows.
The [benchmarks](/guide/benchmarks) say by how much, and why.

## Quick Start

```cpp
#include <qbuem_json/qbuem_json.hpp>

struct Item  { std::string sku; int qty = 0; double price = 0; };
struct Order { int64_t id = 0; std::string customer; std::vector<Item> items; };

Order order = qbuem::read<Order>(body);          // throws parse_error on bad JSON
std::string reply = qbuem::write(order);

qbuem::Document doc;                             // unknown shape
auto root = qbuem::parse(doc, body);
int count = root["page"]["count"] | 20;          // a default instead of a crash
```

## Two ways in

| You know the shape | You do not |
|---|---|
| `read<T>`, `write` | `parse` into a `Document` |
| Fills your struct while it checks the text | Builds a flat array, eight bytes per value |
| Memory: what your struct needs | Memory: one block, reused with the `Document` |

Map to structs whenever you can: it is faster, shorter, and the compiler checks the names.

## Platform Support

| Platform | Compiler | SIMD |
|---|---|---|
| Linux x86_64 | GCC 13+, Clang 18+ | SSE2; SSSE3, AVX2 and AVX-512 chosen at run time |
| Linux aarch64 | GCC 14+, Clang 18+ | ARM NEON |
| macOS Apple Silicon | Apple Clang | ARM NEON |

## Install

**CMake (FetchContent)**
```cmake
include(FetchContent)
FetchContent_Declare(qbuem_json
    GIT_REPOSITORY https://github.com/qbuem/qbuem-json.git
    GIT_TAG        v2.0.0
)
FetchContent_MakeAvailable(qbuem_json)
target_link_libraries(my_target PRIVATE qbuem_json::qbuem_json)
```

**Single Header (manual)**
```bash
# Copy include/qbuem_json/qbuem_json.hpp into your project
cp include/qbuem_json/qbuem_json.hpp /path/to/your/project/
```

**Compile flags**
```bash
g++ -std=c++20 -O3 my_app.cpp -o my_app
```

## How we know it works

| | |
|---|---|
| **Conformance** | All 283 mandatory cases of [JSONTestSuite](https://github.com/nst/JSONTestSuite), the JSONPath compliance suite except regular expressions, and the RFC 8785 vectors |
| **Tests** | Over 700, with GCC, Clang and Apple Clang on x86-64, Arm64 and Apple silicon |
| **Sanitizers** | Address, undefined behaviour and thread, on every pull request |
| **Fuzzing** | 20 targets. One compares whole documents with nlohmann/json, one the fast paths with the plain ones |
| **Numbers** | Compared with the standard library on millions of values, those next to a rounding boundary included |

[The details, and how to repeat them](/guide/correctness)

<p class="qj-badges">
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml/badge.svg" alt="Sanitizers" /></a>
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/fuzz.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/fuzz.yml/badge.svg" alt="Fuzz" /></a>
  <a href="https://github.com/qbuem/qbuem-json/releases/tag/v2.0.0"><img src="https://img.shields.io/badge/version-v2.0.0-blue" alt="v2.0.0" /></a>
  <a href="https://github.com/qbuem/qbuem-json/blob/main/LICENSE"><img src="https://img.shields.io/badge/license-Apache%202.0-blue" alt="Apache 2.0" /></a>
</p>

</div>
