---
layout: home

hero:
  name: "qbuem-json"
  text: "Strict JSON, straight into your structs"
  tagline: "small changes, big future · C++20 · Single Header · No Dependencies"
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
  - icon: ⚡
    title: "Fast where typed JSON is"
    details: "Faster than Glaze at most struct mapping, and 3 to 8 times as fast as RapidJSON. The Benchmarks page also shows where other libraries win."

  - icon: 🎯
    title: "Compact DOM for the rest"
    details: "Eight bytes per value, memory kept between documents, defaults for missing members, no reference count in a loop."

  - icon: 🔷
    title: "Macro-Free Struct Mapping"
    details: "Concepts-based C++20 API. Plain aggregate structs serialize to JSON and CBOR with zero registration (field names via reflection) — ideal for backend DTOs. Add QBUEM_JSON_FIELDS only for renames, skip, or the fuse fast path."

  - icon: 🚀
    title: "Nexus Fusion Engine"
    details: "Skip the tape entirely. FNV-1a compile-time dispatch maps JSON keys directly to struct fields — no allocation in between."

  - icon: 🔒
    title: "RFC Compliant & Hardened"
    details: "RFC 6901 JSON Pointer. RFC 6902 JSON Patch with transactional rollback. 100% JSONTestSuite conformance. Over 700 tests · ASan, UBSan, TSan on every pull request · 20 libFuzzer targets."

  - icon: 📦
    title: "Single Header · Apache 2.0"
    details: "Drop in qbuem_json.hpp and ship. No build system changes. No transitive dependencies. Free for commercial use."
---


<div style="max-width: 900px; margin: 4rem auto; padding: 0 1.5rem;">

<div style="margin: 2rem 0 1.75rem;">

  <!-- Row 1: CI Status -->
  <div style="display: flex; align-items: center; gap: 0.4rem; flex-wrap: wrap; margin-bottom: 0.5rem;">
    <span style="font-size: 0.68rem; font-weight: 700; letter-spacing: 0.07em; text-transform: uppercase; color: #999; min-width: 5.5rem; flex-shrink: 0;">CI Status</span>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml/badge.svg" alt="Sanitizers (ASan · UBSan · TSan)" /></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/benchmark.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/benchmark.yml/badge.svg" alt="Benchmark CI" /></a>
    <a href="https://github.com/qbuem/qbuem-json/actions/workflows/codeql.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/codeql.yml/badge.svg" alt="CodeQL" /></a>
  </div>

  <!-- Row 2: Standards -->
  <div style="display: flex; align-items: center; gap: 0.4rem; flex-wrap: wrap; margin-bottom: 0.5rem;">
    <span style="font-size: 0.68rem; font-weight: 700; letter-spacing: 0.07em; text-transform: uppercase; color: #999; min-width: 5.5rem; flex-shrink: 0;">Standards</span>
    <a href="https://en.cppreference.com/w/cpp/20"><img src="https://img.shields.io/badge/C%2B%2B-20-blue" alt="C++20" /></a>
    <a href="/qbuem-json/guide/correctness#rfc-8259-compliance"><img src="https://img.shields.io/badge/RFC%208259-compliant-brightgreen" alt="RFC 8259" /></a>
    <a href="/qbuem-json/guide/correctness#rfc-8259-compliance"><img src="https://img.shields.io/badge/RFC%206901-JSON%20Pointer-brightgreen" alt="RFC 6901" /></a>
    <a href="/qbuem-json/guide/correctness#rfc-8259-compliance"><img src="https://img.shields.io/badge/RFC%206902-JSON%20Patch-brightgreen" alt="RFC 6902" /></a>
    <a href="/qbuem-json/guide/correctness#ieee-754-floating-point-correctness"><img src="https://img.shields.io/badge/IEEE%20754-round--trip-brightgreen" alt="IEEE 754 round-trip" /></a>
  </div>

  <!-- Row 3: Testing -->
  <div style="display: flex; align-items: center; gap: 0.4rem; flex-wrap: wrap; margin-bottom: 0.5rem;">
    <span style="font-size: 0.68rem; font-weight: 700; letter-spacing: 0.07em; text-transform: uppercase; color: #999; min-width: 5.5rem; flex-shrink: 0;">Testing</span>
    <a href="/qbuem-json/guide/correctness"><img src="https://img.shields.io/badge/tests-over%20700-brightgreen" alt="over 700 tests" /></a>
    <a href="/qbuem-json/guide/correctness#fuzz-testing"><img src="https://img.shields.io/badge/fuzz-20%20libFuzzer%20targets-orange" alt="20 libFuzzer targets" /></a>
    <a href="/qbuem-json/guide/correctness#jsontestsuite-conformance"><img src="https://img.shields.io/badge/JSONTestSuite-100%25%20(283%2F283)-brightgreen" alt="JSONTestSuite 100% (283/283 mandatory cases)" /></a>
  </div>

  <!-- Row 4: Package -->
  <div style="display: flex; align-items: center; gap: 0.4rem; flex-wrap: wrap;">
    <span style="font-size: 0.68rem; font-weight: 700; letter-spacing: 0.07em; text-transform: uppercase; color: #999; min-width: 5.5rem; flex-shrink: 0;">Package</span>
    <a href="https://github.com/qbuem/qbuem-json/releases/tag/v1.16.0"><img src="https://img.shields.io/badge/version-v1.16.0-blue" alt="v1.16.0" /></a>
    <a href="https://opensource.org/licenses/Apache-2.0"><img src="https://img.shields.io/badge/license-Apache%202.0-blue" alt="Apache 2.0" /></a>
    <a href="https://github.com/qbuem/qbuem-json/blob/main/include/qbuem_json/qbuem_json.hpp"><img src="https://img.shields.io/badge/header--only-single%20file-lightgrey" alt="header-only" /></a>
    <img src="https://img.shields.io/badge/dependencies-zero-brightgreen" alt="zero dependencies" />
    <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20macOS-lightgrey" alt="Linux | macOS" />
  </div>

</div>

## Is it for you?

**Yes**, if your program knows the shape of its JSON: request bodies, responses, messages. Especially if
it comes from people you do not trust, or if you use RapidJSON or nlohmann/json today.

**Rather [simdjson](https://github.com/simdjson/simdjson)** for a few fields of large documents on x86-64,
**[yyjson](https://github.com/ibireme/yyjson)** to visit every value of documents of unknown shape, and either of them for Windows.
The [benchmarks](/guide/benchmarks) say by how much, and why.

## Quick Start

```cpp
#include <qbuem_json/qbuem_json.hpp>

// ── DOM engine — flexible parsing ────────────────────────────────────────
qbuem::Document doc;
qbuem::Value root = qbuem::parse(doc, R"({"user":"Alice","score":42})");

std::string_view name  = root["user"].as<std::string_view>();  // zero-copy
int              score = root["score"].as<int>();

// ── Nexus engine — direct struct mapping ─────────────────────────────────
struct Player {
    std::string name;
    int         score = 0;
};
QBUEM_JSON_FIELDS(Player, name, score)

auto player = qbuem::read<Player>(R"({"name":"Bob","score":99})");
std::string json = qbuem::write(player);
```

## Dual-Engine Architecture

qbuem-json ships **two complementary engines** in a single header:

| Engine | Use it for | Memory |
|---|---|---|
| **DOM (tape)** | Dynamic keys, partial reads, changes | One block, reused with the `Document` |
| **Direct mapping** | Known shapes | Only what your struct needs |

Choose the DOM engine when key names are dynamic or unknown at compile time. Map to structs whenever you know the shape: it is faster and shorter.

## Platform Support

| Platform | Compiler | SIMD |
|---|---|---|
| Linux x86_64 | GCC 13+, Clang 18+ | SSE2, SSSE3 at run time; more with `-march` |
| Linux aarch64 | GCC 14+, Clang 18+ | ARM NEON |
| macOS Apple Silicon | Apple Clang | ARM NEON |

## Install

**CMake (FetchContent)**
```cmake
include(FetchContent)
FetchContent_Declare(qbuem_json
    GIT_REPOSITORY https://github.com/qbuem/qbuem-json.git
    GIT_TAG        main   # better: a fixed commit or release tag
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

## Correctness & Safety

We are a new library and we take verification seriously.  Every claim here links
to CI you can inspect:

<div style="display: grid; grid-template-columns: repeat(auto-fit, minmax(220px, 1fr)); gap: 1rem; margin: 1.5rem 0 2rem;">

<div style="background: #f0f4ff; border: 1px solid rgba(30,46,92,0.15); border-radius: 10px; padding: 1.1rem;">
  <div style="font-weight: 700; color: #1e2e5c; margin-bottom: 0.4rem;">Over 700 tests · 34 files</div>
  <div style="color: rgba(30,46,92,0.7); font-size: 0.86rem; line-height: 1.55;">9,000 lines of C++ tests covering DOM, Nexus, STL mapping, error handling, Unicode, and edge cases.  <a href="/qbuem-json/guide/correctness">Details →</a></div>
</div>

<div style="background: #f0f4ff; border: 1px solid rgba(30,46,92,0.15); border-radius: 10px; padding: 1.1rem;">
  <div style="font-weight: 700; color: #1e2e5c; margin-bottom: 0.4rem;">73 RFC 8259 tests</div>
  <div style="color: rgba(30,46,92,0.7); font-size: 0.86rem; line-height: 1.55;">y_/n_/i_ JSONTestSuite naming convention.  RFC 6901 JSON Pointer and RFC 6902 JSON Patch with transactional rollback.  <a href="/qbuem-json/guide/correctness#rfc-8259-compliance">Details →</a></div>
</div>

<div style="background: #f0f4ff; border: 1px solid rgba(30,46,92,0.15); border-radius: 10px; padding: 1.1rem;">
  <div style="font-weight: 700; color: #1e2e5c; margin-bottom: 0.4rem;">ASan · UBSan · TSan</div>
  <div style="color: rgba(30,46,92,0.7); font-size: 0.86rem; line-height: 1.55;">Sanitizer jobs run on every commit via <a href="https://github.com/qbuem/qbuem-json/actions/workflows/sanitizers.yml">sanitizers.yml</a>.  Heap overflow, use-after-free, data races — all caught automatically.</div>
</div>

<div style="background: #f0f4ff; border: 1px solid rgba(30,46,92,0.15); border-radius: 10px; padding: 1.1rem;">
  <div style="font-weight: 700; color: #1e2e5c; margin-bottom: 0.4rem;">20 libFuzzer targets</div>
  <div style="color: rgba(30,46,92,0.7); font-size: 0.86rem; line-height: 1.55;">fuzz_dom · fuzz_parse · fuzz_rfc8259.  Seed corpus from real-world benchmark datasets.  <a href="/qbuem-json/guide/correctness#fuzz-testing">Details →</a></div>
</div>

<div style="background: #f0f4ff; border: 1px solid rgba(30,46,92,0.15); border-radius: 10px; padding: 1.1rem;">
  <div style="font-weight: 700; color: #1e2e5c; margin-bottom: 0.4rem;">10-config CI matrix</div>
  <div style="color: rgba(30,46,92,0.7); font-size: 0.86rem; line-height: 1.55;">GCC 13/14 · Clang 18 · Apple Clang · x86_64 · aarch64 · Apple Silicon · Debug + Release — native runners, no QEMU. <a href="https://github.com/qbuem/qbuem-json/blob/main/.github/workflows/ci.yml">ci.yml →</a></div>
</div>

<div style="background: #f0f4ff; border: 1px solid rgba(30,46,92,0.15); border-radius: 10px; padding: 1.1rem;">
  <div style="font-weight: 700; color: #1e2e5c; margin-bottom: 0.4rem;">IEEE 754 round-trip</div>
  <div style="color: rgba(30,46,92,0.7); font-size: 0.86rem; line-height: 1.55;"><code>parse(serialize(x)) == x</code> for all finite doubles. Parsing: Eisel-Lemire, then an exact integer comparison where that is inconclusive. Serialization: Schubfach (Giulietti 2020).  <a href="/qbuem-json/guide/correctness#ieee-754-floating-point-correctness">Details →</a></div>
</div>

</div>

<div style="text-align: center; margin: 0 0 3rem;">
  <a href="/qbuem-json/guide/correctness" style="display: inline-block; background: #1e2e5c; color: white; padding: 0.65rem 1.6rem; border-radius: 8px; font-weight: 600; text-decoration: none; font-size: 0.95rem;">View full correctness report →</a>
</div>

</div>
