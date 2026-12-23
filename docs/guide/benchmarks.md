# Performance Benchmarks

<div style="display: flex; flex-wrap: wrap; gap: 0.4rem; margin: 0.75rem 0 1.5rem; line-height: 1.9;">
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
  <a href="https://github.com/qbuem/qbuem-json/actions/workflows/benchmark.yml"><img src="https://github.com/qbuem/qbuem-json/actions/workflows/benchmark.yml/badge.svg" alt="Benchmark CI" /></a>
  <img src="https://img.shields.io/badge/data-open%20source-blue" alt="Open benchmark data" />
  <img src="https://img.shields.io/badge/platforms-x86__64%20%7C%20aarch64%20%7C%20Apple%20Silicon-lightgrey" alt="Platforms" />
</div>

The comparison is one [program](https://github.com/qbuem/qbuem-json/tree/main/benchmarks/compare)
with pinned versions of every library. CI runs it on each pull request that touches the
header, and you can run it in a few minutes. Before it times anything, it checks that all libraries
read the same values.

## Summary

yyjson 0.13.0, simdjson 5.5.0, Glaze 9.1.0, nlohmann/json 3.12.0, RapidJSON master of 2025.
Machines: Apple M1, Neoverse-N2, Intel Xeon 6975P-C, AMD EPYC 9V45 and AMD EPYC 9V74.
The range covers all of them and all inputs of the task; more than 1x means that qbuem-json is faster.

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

The full tables of a run are in its [job summary](https://github.com/qbuem/qbuem-json/actions/workflows/compare.yml).

## What the numbers say

### Where qbuem-json is the faster choice

**JSON to structs and back.** There is no document in between: the reader fills the struct while it
checks the grammar. Members usually arrive in the order of the struct, so it compares the next key
with the next member first, and only then looks it up. Numbers and short strings are written straight
into the output, with one capacity check for each member.

**Text that is not ASCII.** Text is checked and copied in blocks of 16 to 64 bytes, whatever the script.
The check is the one by Keiser and Lemire that simdjson uses, too.

**Number-heavy documents, parse only.** The DOM checks a number but stores only where it is. That is why
`canada.json` parses 2 to 3 times as fast as with yyjson, and also why the lead is gone once you read
all the numbers.

**Coming from RapidJSON or nlohmann/json.** Both build a tree with a node for each value, and RapidJSON
reads byte by byte unless told otherwise. See [Coming from RapidJSON](./from-rapidjson).

**Many threads.** Every function works on objects of its own without locks. One document may be read by
many threads, see [Threads](./threads) for the numbers and for `share()`.

### Where it is not

**Looking up members of a document: yyjson and simdjson DOM.** They compare keys faster and have
converted the numbers already. With structs there is nothing to look up.

**A few fields of a large document on x86-64: simdjson On-Demand, 2 to 3 times as fast.** It finds
the structure of the text 64 bytes at a time with AVX-512 or AVX2 and then goes to the fields you
ask for. It does not check what it skips. We check and index the whole document.

**Parsing text-heavy documents on x86-64: simdjson DOM,** for the same reason. On Arm64, with its
narrower vectors, our single pass is the faster one.

**Visiting every value: yyjson, 1.0 to 1.6 times as fast.** Its nodes hold converted numbers and
decoded strings; ours refer to the text, and each `as<double>()` converts. The nodes are half the size,
but the work comes later.

**Writing non-ASCII text: Glaze, up to 4 times as fast for long text.** It copies the bytes. We check them, so that the output is
always valid JSON; malformed UTF-8 comes out as U+FFFD. With Glaze it goes to your client.

**Writing integers of mixed lengths: Glaze, up to 1.6 times as fast on x86-64.** It has a 40 KB table of digits. In a
benchmark that table is always in the cache; we use 200 bytes instead and accept the difference.

## CBOR

1270 bytes as CBOR, 1703 as JSON. Apple M1:

| Library | Read | Write |
|:---|---:|---:|
| qbuem-json | 1744 ns | 718 ns |
| Glaze | 1917 ns | 815 ns |
| nlohmann/json | 24088 ns | 12816 ns |
| qbuem-json, JSON instead of CBOR | 1767 ns | 677 ns |

Mostly it saves bytes; the gain in time is small.

The structs are the ones of the JSON tables (an order with 16 items). `cbor::decode` checks every
length and type, and is fuzzed.

## How it is measured

- Best of 60 rounds in which the libraries take turns, about one millisecond each.
- `-O3`, and `-march=native` except for the run called "baseline". GCC 14, Clang 20, LLVM on Apple silicon.
- Every parser keeps its memory between calls if its API allows that. The output buffers are reused.
- Default settings. RapidJSON is measured with its checks for UTF-8 and exact doubles, which the
  others have built in, and once without them for `twitter.json`.
- CI machines are shared and differ between runs. Compare within one table, not across tables. We have seen the
  same ratio move by 10 % and more between runs.

What it does not measure: compile time, binary size, memory under load, latency percentiles, and
your data. If performance decides, put your own message into `compare.cpp`.

```bash
git clone https://github.com/qbuem/qbuem-json.git && cd qbuem-json
cmake -S benchmarks/compare -B build-compare -DCMAKE_BUILD_TYPE=Release   # GCC 14, Clang 20 or newer
cmake --build build-compare --parallel
./build-compare/compare > result.md
python3 benchmarks/compare/summary.py result.md
```

Glaze needs C++23 and a recent compiler, which is why the comparison does; the library itself is C++20.

---

## 🧬 Generic Types — Zero Overhead {#generic-types-zero-overhead}

[`QBUEM_JSON_FIELDS_TPL`](./mapping#generic-template-types) registers a class
template once for every instantiation. Because it emits the codecs as function
templates that the compiler instantiates to the **same machine code** as a
concrete `QBUEM_JSON_FIELDS` registration, it carries **no runtime cost**.

The bytes written are the same. Use it whenever you have a `Box<T>` / `Message<T>` style type.

---

## Trend on `main`

For the Python, Go and Rust packages see [Language Bindings](./bindings). An older suite runs on every push to `main`. Its
[raw results](https://github.com/qbuem/qbuem-json/blob/main/docs/public/benchmark-results.json) are in
the repository. Use it to see changes over time; for a comparison of libraries use the
tables above.

<BenchmarkCi />
