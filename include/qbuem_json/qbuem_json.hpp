/**
 * @brief qbuem-json v2.0.0 - strict JSON and CBOR, straight into C++20 structs
 * @version 2.0.0
 *
 * v2.0.0: RFC 8259 is the default for parse, read<T> and fuse<T>; what 1.x accepted
 *         needs parse_relaxed() or QBUEM_JSON_RELAXED. Escapes in std::string members
 *         are decoded (QBUEM_JSON_RAW_STRINGS keeps them raw). One pass reads JSON
 *         into structs, without a tape. All changes: CHANGELOG.md.
 *
 * v1.16.0: RFC conformance hardening, verified against the official external
 *          test suites. (1) JSONPath (RFC 9535): qbuem::query now passes the full
 *          JSONPath Compliance Test Suite (cts.json) — name selectors decode
 *          \uXXXX + surrogate pairs and match escaped object keys; invalid
 *          selectors are rejected (leading/trailing whitespace, leading zeros,
 *          '+', '-0', out-of-I-JSON-range indices, malformed number literals,
 *          unescaped control chars / invalid surrogates in strings, digit-leading
 *          shorthand names, space before a function '('); whitespace is allowed
 *          between segments inside queries. (2) Canonical JSON (RFC 8785/JCS):
 *          qbuem::canonicalize is now BYTE-EXACT — member keys sort by UTF-16
 *          code units and doubles use ECMAScript Number::toString formatting
 *          (1e+30, not 1E30). Both are locked by tests/test_rfc_conformance.cpp
 *          against the pinned official suites in CI. No public API change.
 *
 * v1.15.0: qbuem::read_strict<T> — strict deserialization for reflectable
 *          aggregates. Unlike read<T> (which silently default-constructs absent
 *          fields), read_strict throws qbuem::parse_error when a REQUIRED field
 *          is missing. A field is required unless it is a std::optional; the
 *          check nests through aggregates and present optionals (nested DTOs are
 *          validated) but not into list/map elements. Closes the "can't tell
 *          absent from default after the fact" gap for backend request DTOs.
 *          Value-rule validation (range/length/format) stays in handler code by
 *          design — see the mapping guide. Additive; read<T> is unchanged.
 *
 * v1.14.0: Macro-free aggregate reflection (GCC/Clang). A plain aggregate struct
 *          now serializes/deserializes with NO QBUEM_JSON_FIELDS registration —
 *          qbuem::write(dto) / read<Dto> and cbor::encode/decode just work, with
 *          field names recovered from __PRETTY_FUNCTION__. Covers JSON (write +
 *          read) and CBOR (encode + decode); nested aggregates, optional, and STL
 *          containers included. A QBUEM_JSON_FIELDS / from_qbuem_json
 *          registration, if present, ALWAYS wins, so this is purely additive and
 *          source-compatible. Works for aggregates of any linkage (incl.
 *          anonymous-namespace / function-local) and with non-constexpr members
 *          (std::map, etc.); up to 32 fields, default-constructible. The zero-tape
 *          fuse<T> path still requires the macro (the perf opt-in). GCC/Clang-only
 *          by design — this leverages, rather than fights, the no-MSVC scope.
 *
 * v1.13.0: JSONPath filter selectors (RFC 9535 §2.3.5). query()/jsonpath() now
 *          support `[?<expr>]`: comparisons (== != < <= > >=), existence tests
 *          (a bare relative/absolute query is true iff it selects ≥1 node), the
 *          logical operators && || ! with parentheses, literals (numbers,
 *          strings, true/false/null), singular queries (@.a.b, $.x[0]) as
 *          comparison operands, and the non-regex functions length(), count(),
 *          value(). The I-Regexp functions match()/search() are intentionally
 *          unsupported (they need a regex engine — out of scope for a single-
 *          header zero-dep library) and throw qbuem::parse_error. Filter
 *          nesting is depth-capped (512) so an adversarial query can't overflow
 *          the stack. Additive — every previously valid query behaves identically.
 *
 * v1.12.0: API hygiene (no behavior change). (1) The internal helpers behind
 *          canonicalize / diff / apply_patch / query (canon_emit_, value_equal,
 *          the p6902_* / diff_* helpers, the JSONPath parser, ndjson_blank_) now
 *          live in qbuem::json::detail instead of leaking into the public
 *          qbuem:: namespace. (2) Added buffer-reuse overloads canonicalize_to,
 *          diff_to (Value + string_view), and apply_patch_to that APPEND into a
 *          caller-owned std::string; the string-returning forms now delegate to
 *          them. (3) Added qbuem::jsonpath() as an alias for query() (the RFC 9535
 *          spelling). Public API is otherwise unchanged and source-compatible.
 *
 * v1.11.2: Correctness fixes from a full review. (1) value_equal (diff / patch
 *          `test`) now compares integers exactly — a double compare wrongly
 *          equated e.g. 2^53 and 2^53+1, so diff could miss changes to large
 *          integer IDs. (2) diff / value_equal match object keys by their DECODED
 *          name, so "a" and "a" are one key (no false remove+add). (3) the
 *          JSONPath index parser rejects out-of-int64-range indices cleanly
 *          (RFC 9535) instead of wrapping via signed overflow.
 *
 * v1.11.1: Packaging (roadmap Tier 3). Fixed the CMake install to generate and
 *          install qbuem_jsonConfig.cmake, so `find_package(qbuem_json CONFIG)`
 *          works downstream (previously only Targets + ConfigVersion shipped).
 *          Added a Conan recipe (conanfile.py + test_package) and a vcpkg port.
 *          Library code unchanged.
 *
 * v1.11.0: JSON diff + a complete functional RFC 6902 applier (roadmap Tier 3).
 *          qbuem::diff(from, to) computes the JSON Patch taking one document to
 *          the other (real-time state sync); qbuem::apply_patch(doc, patch)
 *          applies a patch and returns the result. The applier is functional
 *          (rebuild per op), so multi-op patches, array-index removal, JSON
 *          Pointer ~0/~1 unescaping, and whole-document replacement all behave
 *          correctly — the cases the in-place overlay Value::patch() cannot.
 *          Round-trip apply_patch(A, diff(A,B)) == B is verified + fuzzed.
 *
 * v1.10.0: SAX-style event visitor (roadmap Tier 2). qbuem::visit(value, handler)
 *          and sax_parse(json, handler) walk a document depth-first, emitting an
 *          event per node (start_object/key/string/integer/…) to a handler
 *          derived from qbuem::sax_handler — for transcoding / inspection / folds
 *          without hand-navigating the DOM. Static dispatch (no virtuals); a
 *          handler returning false aborts the walk. An event walk over the proven
 *          tape parser, not a second parser (use NDJSON for data larger than RAM).
 *
 * v1.9.0: WebAssembly module (roadmap Tier 2). bindings/wasm compiles the engine
 *         to WASM via Emscripten/Embind, exposing validate / minify / prettify /
 *         canonicalize / JSONPath query to the browser and Node — the operations
 *         JS lacks natively. No library change; a new build target + npm package.
 *
 * v1.8.0: JSONPath query (roadmap Tier 2, RFC 9535 structural selectors).
 *         qbuem::query(root, "$.store.book[-1].title") returns every Value a
 *         query selects, in document order. Supports root, member access,
 *         array index (incl. negative), wildcard, recursive descent (..),
 *         array slices (start:end:step), and unions. Filter expressions
 *         ([?...]) are rejected (planned). The query parser is fuzzed.
 *
 * v1.7.0: Canonical JSON (roadmap Tier 1, final). qbuem::canonicalize(json)
 *         returns a deterministic serialization — object keys sorted, no
 *         whitespace, shortest numbers, minimal string escaping, -0 normalized —
 *         so the same logical document always hashes to the same bytes (for
 *         signing / dedup / content-addressing). Follows the RFC 8785 (JCS)
 *         structure; strict-parses its input.
 *
 * v1.6.0: NDJSON / JSON Lines (roadmap Tier 1). qbuem::read_lines<T>(text, fn)
 *         decodes one JSON value per line, reusing a single Document so a
 *         multi-GB stream is processed in bounded memory; a vector-returning
 *         overload collects them. qbuem::write_lines(buf, range) serializes a
 *         range as NDJSON. Blank lines are skipped, CRLF trimmed, and the final
 *         line need not be newline-terminated.
 *
 * v1.5.0: Field rename (roadmap Tier 1). A field in QBUEM_JSON_FIELDS may now be
 *         written `(member, "jsonKey")` to map it to a different wire key
 *         (snake_case C++ ↔ camelCase JSON, reserved words, API interop); a bare
 *         name behaves exactly as before. Skipping a field needs no syntax —
 *         omit it from the list. Works across DOM, fuse, and CBOR, and composes
 *         with QBUEM_JSON_FIELDS_TPL.
 *
 * v1.4.0: Enum support (roadmap Tier 1). Any enum/enum class now serializes out
 *         of the box as its underlying integer across every engine (DOM, fuse,
 *         CBOR). Opt into a string representation with QBUEM_JSON_ENUM(E, A, B,
 *         …): the value round-trips as its enumerator name (JSON string / CBOR
 *         text). Absent object keys already leave a field at its default, so
 *         "default value on read" needs no annotation.
 *
 * v1.3.0: Rich parse-error context (roadmap Tier 1). parse_error now carries
 *         line() and column() (1-based) in addition to offset(), and what()
 *         reads "… at line L column C (byte offset N)". New free function
 *         qbuem::format_error(e, source) renders the failing line with a caret
 *         under the column (Glaze/serde-style). Location is computed only on the
 *         cold error path; binary/CBOR errors report line/column 0.
 * v1.2.0: QBUEM_JSON_FIELDS_TPL — register a CLASS TEMPLATE once and every
 *         instantiation gets the full ADL surface (DOM read/write, Nexus fuse,
 *         FastWriter, CBOR encode/decode) as function templates. Pass the
 *         template-parameter list and dependent type parenthesized:
 *         QBUEM_JSON_FIELDS_TPL((typename T), (Box<T>), v, tag). Single- and
 *         multi-parameter templates supported; no per-instantiation registration.
 * v1.1.4: CBOR DECODE positional fast path (same wire format). A struct map whose
 *         keys arrive in declaration order (our own encoder, and most others,
 *         preserve order) is decoded with one direct byte compare per field — no
 *         hash, no switch indirect branch. The first out-of-order key flips to
 *         the existing hash-dispatch loop, so reordered / foreign / partial maps
 *         stay correct. ~1.4–1.8x faster struct decode (all-scalar messages land
 *         near the key-less floor). 572/572 green, ASan/UBSan + 8M-iter fuzz clean.
 * v1.1.3: CBOR DECODE hot-path optimization (same wire format). read_head splits
 *         into a tiny inline fast path (value < 24, the common case) + an
 *         out-of-line multi-byte tail; short field-name keys (≤8 B) verify by
 *         length alone (the hash already IS the bytes, so it's a complete
 *         anti-spoof check) skipping a per-field memcmp; multi-byte heads and
 *         IEEE-754 doubles are read/written via bswap+memcpy instead of byte
 *         loops. ~7% faster decode on all-scalar messages, ~15% on nested/struct
 *         payloads. 571/571 green, ASan/UBSan + fuzz clean.
 * v1.1.2: CBOR encode/decode hot-path optimization (same wire format). Encode now
 *         runs through the FastWriter (stack buffer, batched flush), precomputes
 *         each struct field key at compile time, and bulk-writes multi-byte heads
 *         + doubles; decode reserves definite-length sequences (capped). Encode is
 *         ~2.5x faster (now faster than JSON) and decode faster still.
 * v1.1.1: CBOR struct maps are now DEFINITE-length (0xA0|N, no trailing break) —
 *         smaller payloads + counted-loop decode. Wire-compatible (decoders read
 *         both definite and indefinite maps).
 *
 * 🏆 Ultimate C++20 JSON Library - 100% Complete!
 *
 * (c) 2026 qbuem and the qbuem-json Authors.
 *
 * Performance (Hybrid Strategy, twitter.json, -O3 -march=native):
 * ✨ qbuem-json DOM:   2.4–2.9 GB/s parse · 5.3–7.2 GB/s serialize
 * ✨ qbuem-json Nexus: 50–230 ns struct mapping (Simple→Recursive Tree)
 *
 * Core Engines:
 * ✅ Dual-Engine Architecture: Choose between DOM and Nexus Fusion.
 * ✅ Nexus Fusion (Zero-Tape): Direct JSON-to-Struct mapping.
 * ✅ Correctly rounded float parsing: Eisel-Lemire + exact comparison for ties.
 * ✅ Full SIMD: AVX-512, NEON, and SWAR structural indexing.
 * ✅ C++20 Native: Concepts, Ranges, and std::pmr support.
 * ✅ CBOR codec (RFC 8949): qbuem::cbor::encode/decode — the same
 *    QBUEM_JSON_FIELDS list serializes to compact binary that any RFC 8949
 *    decoder (e.g. JS cbor-x) reads without a shared schema.
 *
 * Documentation: https://qbuem.com/qbuem-json/
 *
 * License: Apache License 2.0
 *
 * ============================================================================
 * 🤖 AI & Developer Context Guide
 * ============================================================================
 * Welcome to the qbuem_json source! When modifying this file, keep the
 * following architectural guidelines and constraints in mind:
 *
 * 1. The Value vs SafeValue Dichotomy
 *    - `Value`: Strict, confident access. Returns an invalid `Value{}` on
 * missing key, BUT throws `std::runtime_error` if you call `.as<T>()` and the
 * type mismatches. Use `is_int()` etc. first if unsure.
 *    - `SafeValue`: Monadic, untrusted access. Created via `root.get("key")`.
 *                   NEVER throws. Propagates missing keys or type mismatches
 * across deep chains. Terminated by `.value_or(default)`.
 *
 * 2. Auto-Serialization & ADL (Argument-Dependent Lookup)
 *    - The magic `QBUEM_JSON_FIELDS` macro works by generating
 * `from_qbuem_json(const Value&, T&)` and `to_qbuem_json(Value&, const T&)`
 * functions inside the struct's namespace.
 *    - To support third-party types without macro injection, simply implement
 * these two ADL functions manually in the target type's namespace.
 *
 * 3. High-Performance Constraints (PGO/LTO Sensitivities)
 *    - Tape nodes (TapeNode) are strictly 8 bytes.
 *    - Adding new loop back-edges (`continue`, `break`) in the core
 * serialization loop has historically devastated Apple Silicon (PGO/LTO)
 * performance.
 *    - `std::to_chars` is the backbone of the "qbuem-json Float/Int" serialization
 * paths.
 *
 * 4. Limits & Invariants (enforced at parse time)
 *    - Max token length in the DOM: TapeNode::kMaxLength (64 MiB). A longer string
 * or number is REJECTED (it does not fit the length field of a TapeNode; accepting it
 * would silently truncate on dump). read<T>() and fuse<T>() have no such limit. Parse returns failure / throws "Invalid
 * JSON". Whole documents may of course be far larger.
 *    - Max nesting depth: Parser::kMaxDepth (1088) for the tape engine and 1024
 * for the rfc8259 validator / Nexus skip path. Deeper input is rejected — this
 * prevents stack-buffer-overflow / native-stack exhaustion on adversarial
 * deeply-nested input. All engines reject the same over-deep inputs.
 *    - `as<std::string>()` is the decoded text. `as<std::string_view>()` is the RAW
 * on-the-wire slice — escape sequences (\n, \uXXXX, …) are NOT decoded (zero-copy
 * view into the source); `decoded(buffer)` is a view of the decoded text.
 *    - The typed mapping (`read<T>()`, `fuse<T>()` and variants) decodes, too:
 * std::string members, map keys and string enums hold the logical value, so
 * `write(read<T>(json))` round-trips. Define QBUEM_JSON_RAW_STRINGS for the whole
 * program to get the raw slice there too, as in 1.16 and earlier.
 * ============================================================================
 */

/**
 * @mainpage qbuem-json — API Reference
 *
 * Auto-generated API reference for **qbuem-json**, a single-header,
 * zero-dependency C++20 JSON + CBOR library. It is generated directly from this
 * header, so it always matches the source.
 *
 * - Full guide, tutorials, and architecture: https://qbuem.com/qbuem-json/
 * - Source, releases, and issues: https://github.com/qbuem/qbuem-json
 *
 * @section mainpage_start Where to start
 *
 * Register a struct once with `QBUEM_JSON_FIELDS(T, field1, field2, ...)` at
 * namespace scope (outside the struct), then:
 * - qbuem::parse() — build a DOM tape, returns a qbuem::Value cursor.
 * - qbuem::read() / qbuem::fuse() — map JSON straight into a registered struct
 *   (tape vs. zero-tape).
 * - qbuem::read_strict() — reject a payload missing a required (non-optional) field.
 * - qbuem::write() / qbuem::write_to() — serialize a struct to JSON.
 * - qbuem::cbor::encode() / qbuem::cbor::decode() — the same field list as CBOR
 *   (RFC 8949).
 * - qbuem::canonicalize() (RFC 8785), qbuem::query() (RFC 9535),
 *   qbuem::diff() / qbuem::apply_patch() (RFC 6902).
 *
 * @note A qbuem::Value / qbuem::Document holds a *non-owning* view into the bytes
 * you parse — the input buffer must outlive every Value. Passing a temporary
 * `std::string` to parse() is a compile error (the rvalue overload is deleted);
 * the copying read() / fuse() take a `string_view` and are safe with temporaries.
 *
 * Supported platforms: Linux (x86_64 / aarch64) and macOS (Apple Silicon), GCC and
 * Clang. Browse the Namespaces, Concepts, and Data Structures for the full reference.
 */

#ifndef QBUEM_JSON_HPP
#define QBUEM_JSON_HPP

#define QBUEM_JSON_VERSION 20000 // major * 10000 + minor * 100 + patch

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <bitset>
#include <cassert>
#include <charconv> // For from_chars in number parsing
#include <climits>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <memory_resource>
#include <mutex>
#include <optional>
#include <ranges>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

// ============================================================================
// SIMD-Accelerated C++20 Architecture
// ============================================================================
// QBUEM-JSON uses architecture-specific SIMD where it wins (AVX-512 / AVX2 /
// SSE2 on x86-64, NEON on AArch64) for structural indexing and string/number
// scanning, and falls back to portable 64-bit SWAR + C++20 branch hints +
// consteval lookup tables on targets without SIMD.  The intrinsic headers
// (<immintrin.h>, <arm_neon.h>) are included behind the QBUEM_HAS_* guards.
//
// Number conversion is self-contained (no ryu/fast_float dependency): the
// serializer uses Schubfach (double->decimal) + yy-itoa (integer->decimal),
// and the parser uses Eisel-Lemire with an exact big-integer comparison for the
// cases it cannot settle (no strtod, so no locale dependence).  All number code is scalar.

// ============================================================================
// Platform Detection
// ============================================================================

#if defined(__x86_64__) || defined(_M_X64)
#define QBUEM_ARCH_X86_64 1
#elif defined(__aarch64__) || defined(_M_ARM64)
#define QBUEM_ARCH_ARM64 1
// Apple Silicon (M1/M2/M3/M4 family) — distinct from generic AArch64:
//   • 128-byte L1/L2 cache lines (vs 64-byte generic ARM64)
//   • ~576-entry ROB (vs ~200 generic ARM64, ~300 on Neoverse)
//   • No SVE/SVE2 exposure — SIGILL risk does NOT exist here
//   • DOTPROD (UDOT/SDOT) always available
//   • SHA3 (EOR3) available on M2+ but not M1
//   • AMX (Apple Matrix Coprocessor) — proprietary, not exposed via intrinsics
#if defined(__APPLE__)
#define QBUEM_ARCH_APPLE_SILICON 1
#endif
#elif defined(__arm__) || defined(_M_ARM)
#define QBUEM_ARCH_ARM32 1
#elif defined(__mips__)
#define QBUEM_ARCH_MIPS 1
#elif defined(__riscv)
#define QBUEM_ARCH_RISCV 1
#elif defined(__s390x__)
#define QBUEM_ARCH_S390X 1
#elif defined(__powerpc__) || defined(_M_PPC)
#define QBUEM_ARCH_PPC 1
#endif

// SIMD Detection (compile-time)
#if defined(QBUEM_ARCH_X86_64)
// SSE2 is mandatory on x86-64 (part of the ABI); always include it.
#include <emmintrin.h>
#include <tmmintrin.h> // used only where the CPU has SSSE3
#if defined(__AVX512F__)
#define QBUEM_HAS_AVX512 1
#define QBUEM_HAS_AVX2 1 // AVX-512 is a superset of AVX2; all ymm code active
#include <immintrin.h>
#elif defined(__AVX2__)
#define QBUEM_HAS_AVX2 1
#include <immintrin.h>
#elif defined(__SSE4_2__)
#define QBUEM_HAS_SSE42 1
#include <nmmintrin.h>
#endif
#elif defined(QBUEM_ARCH_ARM64) || defined(QBUEM_ARCH_ARM32)
#if defined(__ARM_NEON) || defined(__aarch64__)
#define QBUEM_HAS_NEON 1
#include <arm_neon.h>
#endif
// ARM ISA extension detection — all require -march=native or explicit target
// flags DOTPROD: UDOT/SDOT 4×uint8 multiply-accumulate.
//   Available on: Apple Silicon, ARM v8.2+ CPUs.
//   Enables branchless 4-byte character classification in a single instruction.
#if defined(__ARM_FEATURE_DOTPROD)
#define QBUEM_HAS_DOTPROD 1
#endif
// SVE: ARM Scalable Vector Extension (variable-width SIMD: 128–2048 bits).
//   Available on: AWS Graviton 3 (Neoverse V1, 256-bit), Neoverse V2,
//   Cortex-X4. NOT available on Apple Silicon (AMX is Apple's proprietary
//   equivalent). NOT exposed on Linux kernels < 5.16 even when hardware
//   supports it. Use only with explicit -march=armv8.4-a+sve guard or runtime
//   detection.
#if defined(__ARM_FEATURE_SVE)
#define QBUEM_HAS_SVE 1
#include <arm_sve.h>
#endif
// SHA3/EOR3: 3-way XOR (EOR3), rotate-XOR (RAX1), XOR-accumulate (XAR).
//   Available on: Apple Silicon (M2+), ARM v8.4+ CPUs.
//   NOT available on Apple M1.
//   EOR3 enables single-instruction backslash-escape propagation in Stage 1.
#if defined(__ARM_FEATURE_SHA3)
#define QBUEM_HAS_SHA3 1
#endif
#endif

// ============================================================================
// Cache Line Size & Prefetch Distance
// ============================================================================
//
// Architecture-specific tuning constants:
//
//  QBUEM_CACHE_LINE_SIZE: L1 cache line size in bytes.
//    Apple Silicon (M1/M2/M3): 128 bytes — double the ARM standard.
//      Impacts: alignas() for hot tables, prefetch stride granularity.
//    All other AArch64: 64 bytes (ARM standard).
//    x86_64: 64 bytes (Intel/AMD standard).
//
//  QBUEM_PREFETCH_DISTANCE: bytes to look ahead in __builtin_prefetch.
//    Optimal = (pipeline depth × clock speed × bytes/cycle).
//    Apple Silicon L2 latency ≈ 10ns × 3.2 GHz ≈ 32 cycles.
//      At 10 bytes/cycle parse throughput → 320B ideal; round to 384B
//      (3 × 128B cache lines). Using 512B (4 lines) gives headroom.
//    Cortex-X3 L2 latency ≈ 12ns × 3.4 GHz ≈ 40 cycles.
//      A/B result: 256B optimal (4 × 64B cache lines).
//    x86_64: 192B optimal (measured on Raptor Lake).
//
//  QBUEM_PREFETCH_LOCALITY: __builtin_prefetch 'locality' hint (0-3).
//    0 = NTA (non-temporal, bypass L1/L2 — for once-through streaming)
//    1 = L2 hint (data used soon but L1 has better uses) ← parse hot path
//    3 = L1 hint (data used immediately) ← for x86 tight loops

#if defined(QBUEM_ARCH_APPLE_SILICON)
#define QBUEM_CACHE_LINE_SIZE 128
#define QBUEM_PREFETCH_DISTANCE 512 // 4 × 128B M1 cache lines
#define QBUEM_PREFETCH_LOCALITY 1   // L2 hint; parse consumes sequentially
#elif defined(QBUEM_ARCH_ARM64)
#define QBUEM_CACHE_LINE_SIZE 64
#define QBUEM_PREFETCH_DISTANCE 256 // 4 × 64B; A/B winner
#define QBUEM_PREFETCH_LOCALITY 1   // L2 hint (NTA hurt: )
#elif defined(QBUEM_ARCH_X86_64)
#define QBUEM_CACHE_LINE_SIZE 64
#define QBUEM_PREFETCH_DISTANCE 192 // measured optimum
#define QBUEM_PREFETCH_LOCALITY 1   // L2 hint
#else
#define QBUEM_CACHE_LINE_SIZE 64
#define QBUEM_PREFETCH_DISTANCE 128
#define QBUEM_PREFETCH_LOCALITY 1
#endif

// ============================================================================
// C++20 Compiler Intrinsics & Branching Hints
// ============================================================================

#ifdef __GNUC__
#define QBUEM_INLINE __attribute__((always_inline)) inline
#define QBUEM_NOINLINE __attribute__((noinline))
// QBUEM_COLD marks functions that are never on the hot path (error handlers,
// skip helpers, type-mismatch reporters).  Two effects:
//   1. noinline — prevents the compiler from copying the function body into
//      every template instantiation of from_json_direct<T>.  Each call site
//      becomes a single `call` instruction, shrinking per-type code and
//      reducing compile time for projects with many mapped structs.
//   2. cold — moves the function to a "cold" ELF section, freeing instruction
//      cache for the hot path, and improves branch-prediction in callers
//      (the compiler knows branches leading here are unlikely).
// Net effect: faster compile, smaller object files, zero hot-path overhead.
#define QBUEM_COLD __attribute__((cold, noinline))
// Read-ahead prefetch with architecture-tuned locality hint.
// Always use this macro in the parse hot loop — never hardcode
// distance/locality.
#define QBUEM_PREFETCH(addr)                                                   \
  __builtin_prefetch((addr), 0, QBUEM_PREFETCH_LOCALITY)
#else
#define QBUEM_INLINE inline
#define QBUEM_NOINLINE
#define QBUEM_COLD
#define QBUEM_PREFETCH(addr) ((void)0)
#endif

// Branch hinting macros
#ifdef __GNUC__
#define QBUEM_LIKELY(x) __builtin_expect(!!(x), 1)
#define QBUEM_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#define QBUEM_LIKELY(x) (x)
#define QBUEM_UNLIKELY(x) (x)
#endif

// Fallbacks for CLZ/CTZ use C++20 <bit> uniformly (already included above)
#define QBUEM_CLZ(x) std::countl_zero(static_cast<unsigned long long>(x))
#define QBUEM_CTZ(x) std::countr_zero(static_cast<unsigned long long>(x))

namespace qbuem {
namespace json {

// Forward declarations
class DocumentView;
class Value;

inline Value parse_reuse(DocumentView &doc, ::std::string_view json);
class SafeValue;

// Input is held to RFC 8259 (and JSONPath queries to RFC 9535) everywhere by default.
// QBUEM_JSON_RELAXED, defined for the whole program, restores the leniency of 1.16:
// parse / read / fuse then accept trailing or missing commas, missing values and
// malformed UTF-8. parse_relaxed() does the same for a single call.
#ifdef QBUEM_JSON_RELAXED
inline constexpr bool kRelaxed = true;
#else
inline constexpr bool kRelaxed = false;
#endif
namespace rfc8259 {
inline Value parse_strict(DocumentView &doc, ::std::string_view json);
inline const char *value_end_(::std::string_view json) noexcept;
} // namespace rfc8259

// Thrown by parse / parse_reuse / parse_strict (and read<T> / fuse<T>) when the
// input is not valid JSON.  Derives from std::runtime_error, so existing
// `catch (const std::exception&)` / `catch (const std::runtime_error&)` blocks
// keep working unchanged; offset() additionally reports the 0-based byte
// position in the input where parsing failed (== input size when the input ends
// prematurely).  what() embeds the same offset for log-only callers.
class parse_error : public ::std::runtime_error {
public:
  // Offset-only (line/column unknown — reported as 0). Kept for backward
  // compatibility and for binary inputs (e.g. CBOR) where lines are meaningless.
  parse_error(const ::std::string &msg, ::std::size_t offset)
      : ::std::runtime_error(msg), offset_(offset), line_(0), column_(0) {}
  // Full source location.  line/column are 1-based.
  parse_error(const ::std::string &msg, ::std::size_t offset,
              ::std::size_t line, ::std::size_t column)
      : ::std::runtime_error(msg), offset_(offset), line_(line),
        column_(column) {}
  // Byte offset of the failure within the input.
  ::std::size_t offset() const noexcept { return offset_; }
  // 1-based line / column of the failure, or 0 if not available (binary input).
  ::std::size_t line() const noexcept { return line_; }
  ::std::size_t column() const noexcept { return column_; }

private:
  ::std::size_t offset_;
  ::std::size_t line_;
  ::std::size_t column_;
};

// 1-based (line, column) of byte `off` within `src`.  Column counts bytes (not
// code points), which matches the offset and keeps the scan branch-light.  A
// single forward pass — cold path (only runs when an error is being thrown).
struct source_position {
  ::std::size_t offset;
  ::std::size_t line;
  ::std::size_t column;
};
inline source_position compute_source_position(::std::string_view src,
                                               ::std::size_t off) noexcept {
  if (off > src.size()) off = src.size();
  ::std::size_t line = 1, line_start = 0;
  for (::std::size_t i = 0; i < off; ++i)
    if (src[i] == '\n') { ++line; line_start = i + 1; }
  return {off, line, off - line_start + 1};
}

// Build "<msg> at line L column C (byte N)" and throw parse_error with the full
// location.  failpos is clamped into the input; a null failpos (no position
// available) reports the end of input.
[[noreturn]] inline void throw_parse_error(const char *msg, const char *failpos,
                                           ::std::string_view json) {
  ::std::size_t off = json.size();
  if (failpos && failpos >= json.data() &&
      failpos <= json.data() + json.size())
    off = static_cast<::std::size_t>(failpos - json.data());
  const source_position loc = compute_source_position(json, off);
  char buf[128];
  ::std::snprintf(buf, sizeof(buf), "%s at line %zu column %zu (byte offset %zu)",
                  msg, loc.line, loc.column, loc.offset);
  throw parse_error(buf, loc.offset, loc.line, loc.column);
}

// Require C++20 for optimal constexpr, bit_cast, and concepts
#if __cplusplus >= 202002L
using String = std::pmr::string;
template <typename T> using Vector = std::pmr::vector<T>;
using Allocator = std::pmr::polymorphic_allocator<char>;
#else
#error "qbuem-json requires a C++20 compatible compiler."
#endif

namespace simd {
// prefix_xor: compute prefix-XOR of a 64-bit mask.
// Used by Stage 1 two-(AVX-512/NEON) to track in-string state.
// If mask has 1s at quote positions, prefix_xor(mask) has 1s inside strings.
QBUEM_INLINE uint64_t prefix_xor(uint64_t x) noexcept {
  x ^= x << 1;
  x ^= x << 2;
  x ^= x << 4;
  x ^= x << 8;
  x ^= x << 16;
  x ^= x << 32;
  return x;
}
} // namespace simd

// TapeNode — 8 bytes (compaction)

// TapeNode — 8 bytes (compaction)
//
// meta layout (uint32_t):
//   bits 31-28 : TapeNodeType  (values 0-10)
//   bits 27-26 : separator that dump() writes in front: none, comma, colon
//   bits 25-0  : length of the token, or the node count of a container
//
// Dropped: next_sib (4 bytes) — was written but never read.
// Halves store operations per push(): 5 → 2.
// Fits 8 nodes per 64-byte cache line (vs ~5 before).

enum class TapeNodeType : uint8_t {
  Null = 0,
  BooleanTrue,
  BooleanFalse,
  Integer,
  Double,
  StringRaw,
  NumberRaw,
  ArrayStart,
  ArrayEnd,
  ObjectStart,
  ObjectEnd,
};

struct TapeNode {
  uint32_t meta;   // type << 28 | separator << 26 | length
  uint32_t offset; // byte offset into source (max 4 GB)
                   // = 8 bytes total

  static constexpr uint32_t kMaxLength = (1u << 26) - 1; // 64 MiB

  TapeNode() = default;

  static constexpr uint32_t pack(TapeNodeType t, uint32_t sep, uint32_t len) noexcept {
    return static_cast<uint32_t>(t) << 28 | sep << 26 | len;
  }

  // Field accessors — inline, zero overhead in optimised builds
  QBUEM_INLINE TapeNodeType type() const noexcept {
    return static_cast<TapeNodeType>(meta >> 28);
  }
  QBUEM_INLINE uint8_t separator() const noexcept { return (meta >> 26) & 3u; }
  QBUEM_INLINE uint32_t length() const noexcept { return meta & kMaxLength; }
};
static_assert(sizeof(TapeNode) == 8, "TapeNode must be exactly 8 bytes");

// A container's start node stores its node count (start..end inclusive) in the
// otherwise unused length bits, so skipping it is O(1). 0 means "too large for
// the field": the reader then hops over the children, which carry their own spans.
QBUEM_INLINE void set_container_span(TapeNode *base, uint32_t start,
                                     uint32_t next) noexcept {
  const uint32_t span = next - start;
  if (QBUEM_LIKELY(span <= TapeNode::kMaxLength))
    base[start].meta |= span;
}

// TapeArena — qbuem-json Flat Arena

struct TapeArena {
  TapeNode *base = nullptr;
  TapeNode *head = nullptr;
  TapeNode *cap = nullptr;

  TapeArena() = default;
  ~TapeArena() { std::free(base); }

  TapeArena(const TapeArena &) = delete;
  TapeArena &operator=(const TapeArena &) = delete;

  TapeArena(TapeArena &&o) noexcept : base(o.base), head(o.head), cap(o.cap) {
    o.base = o.head = o.cap = nullptr;
  }
  TapeArena &operator=(TapeArena &&o) noexcept {
    if (this != &o) {
      std::free(base);
      base = o.base;
      head = o.head;
      cap = o.cap;
      o.base = o.head = o.cap = nullptr;
    }
    return *this;
  }

  void reserve(size_t n) {
    if (base && static_cast<size_t>(cap - base) >= n) {
      head = base;
      return;
    }
    std::free(base);
    base = static_cast<TapeNode *>(std::malloc((n + 2) * sizeof(TapeNode))); // + close()
    if (!base)
      throw std::bad_alloc();
    head = base;
    cap = base + n;
  }

  QBUEM_INLINE void reset() noexcept { head = base; }

  // Two end nodes behind the last one, which size() does not count. The relaxed parser
  // accepts "[}"; an iterator stops here at the latest and needs no check of its own.
  QBUEM_INLINE void close() noexcept {
    head[0].meta = head[1].meta = TapeNode::pack(TapeNodeType::ArrayEnd, 0, 0);
    head[0].offset = head[1].offset = 0;
  }

  QBUEM_INLINE size_t size() const noexcept {
    return static_cast<size_t>(head - base);
  }

  QBUEM_INLINE TapeNode &operator[](size_t i) noexcept { return base[i]; }
  QBUEM_INLINE const TapeNode &operator[](size_t i) const noexcept {
    return base[i];
  }
};

// Stage1Index — flat array of structural char offsets
// Reused across parse_reuse() calls (amortises malloc cost).

struct Stage1Index {
  uint32_t *positions = nullptr;
  uint32_t count = 0;
  uint32_t capacity = 0;

  Stage1Index() = default;
  ~Stage1Index() { std::free(positions); }

  Stage1Index(const Stage1Index &) = delete;
  Stage1Index &operator=(const Stage1Index &) = delete;

  Stage1Index(Stage1Index &&o) noexcept
      : positions(o.positions), count(o.count), capacity(o.capacity) {
    o.positions = nullptr;
    o.count = o.capacity = 0;
  }
  Stage1Index &operator=(Stage1Index &&o) noexcept {
    if (this != &o) {
      std::free(positions);
      positions = o.positions;
      count = o.count;
      capacity = o.capacity;
      o.positions = nullptr;
      o.count = o.capacity = 0;
    }
    return *this;
  }

  void reserve(size_t n) {
    if (positions && capacity >= static_cast<uint32_t>(n))
      return;
    std::free(positions);
    positions = static_cast<uint32_t *>(std::malloc(n * sizeof(uint32_t)));
    if (!positions)
      throw std::bad_alloc();
    capacity = static_cast<uint32_t>(n);
  }

  void reset() noexcept { count = 0; }
};

// DocumentView

// Mutation overlay entry: stores the new type + serialized content for a
// value that has been set() since parse.  Keyed by tape index.
struct MutationEntry {
  TapeNodeType type;
  std::string data; // string content (no quotes) for StringRaw;
                    // decimal text for Integer/Double;
                    // empty for Null/BooleanTrue/BooleanFalse
};

// DocumentState: The heap-allocated internal data for a JSON document.
// This preserves stable pointers for Value objects even if the Document handle
// is moved or destroyed.
struct DocumentState {
  ::std::string_view source;
  TapeArena tape;
  Stage1Index idx; // structural index reused across calls
  ::std::atomic<int> ref_count{0};

  // Size of the last dump() of the whole document, 0 if not known. Atomic because dump()
  // counts as reading, which several threads may do at once.
  struct RelaxedSize {
    ::std::atomic<size_t> v{0};
    operator size_t() const noexcept { return v.load(::std::memory_order_relaxed); }
    void operator=(size_t n) noexcept { // no write if nothing changes: threads may share it
      if (v.load(::std::memory_order_relaxed) != n) v.store(n, ::std::memory_order_relaxed);
    }
  };
  mutable RelaxedSize last_dump_size_;
  // Set once any of the overlays below may be non-empty, so that reading an unedited
  // document tests one byte. Every write to them goes through edit_().
  bool edited_ = false;
  // Set by share(): Values do not count references, and synthetic_docs_ is complete.
  bool shared_ = false;
  DocumentState &edit_() noexcept {
    edited_ = true;
    shared_ = false;
    return *this;
  }
  ::std::unordered_map<uint32_t, MutationEntry> mutations_;
  ::std::unordered_set<uint32_t> deleted_;
  ::std::unordered_map<uint32_t,
                       ::std::vector<::std::pair<::std::string, ::std::string>>>
      additions_;

  struct ArrayInsertion {
    size_t index;
    ::std::string data;
  };
  ::std::unordered_map<uint32_t, ::std::vector<ArrayInsertion>>
      array_insertions_;

  mutable ::std::unordered_map<::std::string, ::std::shared_ptr<DocumentState>>
      synthetic_docs_;
  // Lookups in an edited document fill synthetic_docs_; several threads may do that.
  mutable ::std::mutex synthetic_mutex_;

  DocumentState() = default;
  explicit DocumentState(::std::string_view json) : source(json) {}

  // Whether the source has a backslash at all, looked up when a key is not found
  // byte for byte. 0: not known yet, 1: no, 2: yes.
  mutable ::std::atomic<uint8_t> escapes_{0};
  bool has_escapes_() const noexcept {
    uint8_t known = escapes_.load(::std::memory_order_relaxed);
    if (known == 0) {
      known = !source.empty() && ::std::memchr(source.data(), '\\', source.size()) ? 2 : 1;
      escapes_.store(known, ::std::memory_order_relaxed);
    }
    return known == 2;
  }

  void ref() { ref_count.fetch_add(1, ::std::memory_order_relaxed); }
  void deref() {
    // Only the last owner has to see the others' writes; a release-only decrement
    // is visibly cheaper when a loop drops one Value per element.
    if (ref_count.fetch_sub(1, ::std::memory_order_release) == 1) {
      (void)ref_count.load(::std::memory_order_acquire);
      delete this;
    }
  }

  void share() {
    (void)has_escapes_();
    for (const auto &[at, members] : additions_)
      for (const auto &m : members) (void)get_synthetic(m.second);
    for (const auto &[at, elements] : array_insertions_)
      for (const auto &e : elements) (void)get_synthetic(e.data);
    for (const auto &[text, doc] : synthetic_docs_)
      if (doc) doc->share();
    shared_ = true;
  }

  // Forward declaration of get_synthetic for DocumentState
  DocumentState *get_synthetic(const ::std::string &json_str) const;

  // Prevent copying/moving the state itself; always handle via pointers.
  DocumentState(const DocumentState &) = delete;
  DocumentState &operator=(const DocumentState &) = delete;
};

/// @brief A lightweight handle to a parsed JSON document's internal state.
/// @details DocumentView (aliased as Document) manages the lifetime of a
/// DocumentState via reference counting. Moving a DocumentView is a O(1)
/// operation that does not invalidate any Associated Value objects.
class DocumentView {
  DocumentState *state_ = nullptr;

public:
  DocumentView() : state_(new DocumentState()) { state_->ref(); }

  explicit DocumentView(::std::string_view json)
      : state_(new DocumentState(json)) {
    state_->ref();
  }

  ~DocumentView() {
    if (state_)
      state_->deref();
  }

  DocumentView(const DocumentView &o) : state_(o.state_) {
    if (state_)
      state_->ref();
  }

  DocumentView &operator=(const DocumentView &o) {
    if (this != &o) {
      if (state_)
        state_->deref();
      state_ = o.state_;
      if (state_)
        state_->ref();
    }
    return *this;
  }

  DocumentView(DocumentView &&o) noexcept : state_(o.state_) {
    o.state_ = nullptr;
  }

  DocumentView &operator=(DocumentView &&o) noexcept {
    if (this != &o) {
      if (state_)
        state_->deref();
      state_ = o.state_;
      o.state_ = nullptr;
    }
    return *this;
  }

  /// Call this before several threads read the document at once. From then on Values
  /// do not count references, which would make the threads wait for each other, so the
  /// Document has to outlive every Value. Editing or parsing again ends it.
  void share() {
    if (state_) state_->share();
  }

  // Handle accessors
  DocumentState *state() const { return state_; }
  const char *data() const { return state_ ? state_->source.data() : nullptr; }
  size_t size() const { return state_ ? state_->source.size() : 0; }

  // Implicit conversion to bool for validity check
  explicit operator bool() const noexcept { return state_ != nullptr; }

  // Forward synthetic doc lookup to state
  DocumentState *get_synthetic(const ::std::string &json_str) const {
    return state_ ? state_->get_synthetic(json_str) : nullptr;
  }
};

// C++20 Concepts — named constraints used throughout Value/SafeValue

/// Matches any integral type except bool (maps to JSON integer).
template <typename T>
concept JsonInteger = std::integral<T> && !std::same_as<T, bool>;

/// Matches floating-point types (maps to JSON double).
template <typename T>
concept JsonFloat = std::floating_point<T>;

/// Types that can be read back from a JSON value via as<T>().
template <typename T>
concept JsonReadable =
    std::same_as<T, bool> || JsonInteger<T> || JsonFloat<T> ||
    std::same_as<T, std::string> || std::same_as<T, std::string_view>;

/// Types that can be written into a JSON value via set()/operator=().
template <typename T>
concept JsonWritable =
    std::same_as<T, std::nullptr_t> || std::same_as<T, bool> ||
    JsonInteger<T> || JsonFloat<T> || std::convertible_to<T, std::string_view>;

/// Scalar-only subset of JsonWritable: excludes string-like types.
/// Used for insert<T>/push_back<T> templates to prevent ambiguity with
/// the insert(key, string_view) overload that would cause infinite recursion.
template <typename T>
concept JsonScalarOnly =
    std::same_as<T, std::nullptr_t> || std::same_as<T, bool> ||
    JsonInteger<T> || JsonFloat<T>;

// Forward declarations

class SafeValue; // optional-propagating proxy (defined after Value)

// Value + zero-copy dump()

/// @brief The primary accessor type for the qbuem-json DOM.
/// @details `Value` is a lightweight handle consisting of a pointer to the
// ── qj_nc: Fast numeric serialization — defined early so Value/detail can use it
namespace detail {
// ── Fast numeric serialization (Schubfach + yy-itoa) ────────────────────────
// Algorithm : Schubfach (R. Giulietti 2020) for double→decimal
//             yy-itoa   (Y. Yuan 2018)      for integer→decimal
// Source    : https://github.com/ibireme/yyjson  (MIT)
// Reference : https://github.com/stephenberry/glaze (MIT)
namespace qj_nc {
using std::uint8_t; using std::uint16_t; using std::uint32_t; using std::uint64_t;
using std::int32_t; using std::int64_t;

   static constexpr char char_table[200] = {
      '0', '0', '0', '1', '0', '2', '0', '3', '0', '4', '0', '5', '0', '6', '0', '7', '0', '8', '0', '9', '1', '0', '1',
      '1', '1', '2', '1', '3', '1', '4', '1', '5', '1', '6', '1', '7', '1', '8', '1', '9', '2', '0', '2', '1', '2', '2',
      '2', '3', '2', '4', '2', '5', '2', '6', '2', '7', '2', '8', '2', '9', '3', '0', '3', '1', '3', '2', '3', '3', '3',
      '4', '3', '5', '3', '6', '3', '7', '3', '8', '3', '9', '4', '0', '4', '1', '4', '2', '4', '3', '4', '4', '4', '5',
      '4', '6', '4', '7', '4', '8', '4', '9', '5', '0', '5', '1', '5', '2', '5', '3', '5', '4', '5', '5', '5', '6', '5',
      '7', '5', '8', '5', '9', '6', '0', '6', '1', '6', '2', '6', '3', '6', '4', '6', '5', '6', '6', '6', '7', '6', '8',
      '6', '9', '7', '0', '7', '1', '7', '2', '7', '3', '7', '4', '7', '5', '7', '6', '7', '7', '7', '8', '7', '9', '8',
      '0', '8', '1', '8', '2', '8', '3', '8', '4', '8', '5', '8', '6', '8', '7', '8', '8', '8', '9', '9', '0', '9', '1',
      '9', '2', '9', '3', '9', '4', '9', '5', '9', '6', '9', '7', '9', '8', '9', '9'};

   template <class T>
      requires std::same_as<std::remove_cvref_t<T>, uint32_t>
   auto* to_chars(auto* buf, T val) noexcept
   {
      /* The maximum value of uint32_t is 4294967295 (10 digits), */
      /* these digits are named as 'aabbccddee' here.             */
      uint32_t aa, bb, cc, dd, ee, aabb, bbcc, ccdd, ddee, aabbcc;

      /* Leading zero count in the first pair.                    */
      uint32_t lz;

      /* Although most compilers may convert the "division by     */
      /* constant value" into "multiply and shift", manual        */
      /* conversion can still help some compilers generate        */
      /* fewer and better instructions.                           */

      if (val < 100) { /* 1-2 digits: aa */
         lz = val < 10;
         std::memcpy(buf, char_table + (val * 2 + lz), 2);
         return buf + 2 - lz;
      }
      else if (val < 10000) { /* 3-4 digits: aabb */
         aa = (val * 5243) >> 19; /* (val / 100) */
         bb = val - aa * 100; /* (val % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + (aa * 2 + lz), 2);
         std::memcpy(buf + 2 - lz, char_table + (2 * bb), 2);

         return buf + 4 - lz;
      }
      else if (val < 1000000) { /* 5-6 digits: aabbcc */
         aa = uint32_t((uint64_t(val) * 429497) >> 32); /* (val / 10000) */
         bbcc = val - aa * 10000; /* (val % 10000) */
         bb = (bbcc * 5243) >> 19; /* (bbcc / 100) */
         cc = bbcc - bb * 100; /* (bbcc % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         return buf + 6 - lz;
      }
      else if (val < 100000000) { /* 7~8 digits: aabbccdd */
         /* (val / 10000) */
         aabb = uint32_t((uint64_t(val) * 109951163) >> 40);
         ccdd = val - aabb * 10000; /* (val % 10000) */
         aa = (aabb * 5243) >> 19; /* (aabb / 100) */
         cc = (ccdd * 5243) >> 19; /* (ccdd / 100) */
         bb = aabb - aa * 100; /* (aabb % 100) */
         dd = ccdd - cc * 100; /* (ccdd % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         std::memcpy(buf + 6 - lz, char_table + dd * 2, 2);
         return buf + 8 - lz;
      }
      else { /* 9~10 digits: aabbccddee */
         /* (val / 10000) */
         aabbcc = uint32_t((uint64_t(val) * 3518437209ul) >> 45);
         /* (aabbcc / 10000) */
         aa = uint32_t((uint64_t(aabbcc) * 429497) >> 32);
         ddee = val - aabbcc * 10000; /* (val % 10000) */
         bbcc = aabbcc - aa * 10000; /* (aabbcc % 10000) */
         bb = (bbcc * 5243) >> 19; /* (bbcc / 100) */
         dd = (ddee * 5243) >> 19; /* (ddee / 100) */
         cc = bbcc - bb * 100; /* (bbcc % 100) */
         ee = ddee - dd * 100; /* (ddee % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         std::memcpy(buf + 6 - lz, char_table + dd * 2, 2);
         std::memcpy(buf + 8 - lz, char_table + ee * 2, 2);
         return buf + 10 - lz;
      }
   }

   template <class T>
      requires std::same_as<std::remove_cvref_t<T>, int32_t>
   auto* to_chars(auto* buf, T x) noexcept
   {
      *buf = '-';
      // shifts are necessary to have the numeric_limits<int32_t>::min case
      return to_chars(buf + (x < 0), uint32_t(x ^ (x >> 31)) - (x >> 31));
   }

   template <class T>
      requires(std::same_as<std::remove_cvref_t<T>, uint32_t>)
   QBUEM_INLINE auto* to_chars_u64_len_8(auto* buf, T val) noexcept
   {
      /* 8 digits: aabbccdd */
      const uint32_t aabb = uint32_t((uint64_t(val) * 109951163) >> 40); /* (val / 10000) */
      const uint32_t ccdd = val - aabb * 10000; /* (val % 10000) */
      const uint32_t aa = (aabb * 5243) >> 19; /* (aabb / 100) */
      const uint32_t cc = (ccdd * 5243) >> 19; /* (ccdd / 100) */
      const uint32_t bb = aabb - aa * 100; /* (aabb % 100) */
      const uint32_t dd = ccdd - cc * 100; /* (ccdd % 100) */
      std::memcpy(buf, char_table + aa * 2, 2);
      std::memcpy(buf + 2, char_table + bb * 2, 2);
      std::memcpy(buf + 4, char_table + cc * 2, 2);
      std::memcpy(buf + 6, char_table + dd * 2, 2);
      return buf + 8;
   }

   template <class T>
      requires(std::same_as<std::remove_cvref_t<T>, uint32_t>)
   QBUEM_INLINE auto* to_chars_u64_len_4(auto* buf, T val) noexcept
   {
      /* 4 digits: aabb */
      const uint32_t aa = (val * 5243) >> 19; /* (val / 100) */
      const uint32_t bb = val - aa * 100; /* (val % 100) */
      std::memcpy(buf, char_table + aa * 2, 2);
      std::memcpy(buf + 2, char_table + bb * 2, 2);
      return buf + 4;
   }

   template <class T>
      requires(std::same_as<std::remove_cvref_t<T>, uint32_t>)
   inline auto* to_chars_u64_len_1_8(auto* buf, T val) noexcept
   {
      uint32_t aa, bb, cc, dd, aabb, bbcc, ccdd, lz;

      if (val < 100) { /* 1-2 digits: aa */
         lz = val < 10;
         std::memcpy(buf, char_table + val * 2 + lz, 2);
         return buf + 2 - lz;
      }
      else if (val < 10000) { /* 3-4 digits: aabb */
         aa = (val * 5243) >> 19; /* (val / 100) */
         bb = val - aa * 100; /* (val % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         return buf + 4 - lz;
      }
      else if (val < 1000000) { /* 5-6 digits: aabbcc */
         aa = uint32_t((uint64_t(val) * 429497) >> 32); /* (val / 10000) */
         bbcc = val - aa * 10000; /* (val % 10000) */
         bb = (bbcc * 5243) >> 19; /* (bbcc / 100) */
         cc = bbcc - bb * 100; /* (bbcc % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         return buf + 6 - lz;
      }
      else { /* 7-8 digits: aabbccdd */
         /* (val / 10000) */
         aabb = uint32_t((uint64_t(val) * 109951163) >> 40);
         ccdd = val - aabb * 10000; /* (val % 10000) */
         aa = (aabb * 5243) >> 19; /* (aabb / 100) */
         cc = (ccdd * 5243) >> 19; /* (ccdd / 100) */
         bb = aabb - aa * 100; /* (aabb % 100) */
         dd = ccdd - cc * 100; /* (ccdd % 100) */
         lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         std::memcpy(buf + 6 - lz, char_table + dd * 2, 2);
         return buf + 8 - lz;
      }
   }

   template <class T>
      requires(std::same_as<std::remove_cvref_t<T>, uint32_t>)
   auto* to_chars_u64_len_5_8(auto* buf, T val) noexcept
   {
      if (val < 1000000) { /* 5-6 digits: aabbcc */
         const uint32_t aa = uint32_t((uint64_t(val) * 429497) >> 32); /* (val / 10000) */
         const uint32_t bbcc = val - aa * 10000; /* (val % 10000) */
         const uint32_t bb = (bbcc * 5243) >> 19; /* (bbcc / 100) */
         const uint32_t cc = bbcc - bb * 100; /* (bbcc % 100) */
         const uint32_t lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         return buf + 6 - lz;
      }
      else { /* 7-8 digits: aabbccdd */
         /* (val / 10000) */
         const uint32_t aabb = uint32_t((uint64_t(val) * 109951163) >> 40);
         const uint32_t ccdd = val - aabb * 10000; /* (val % 10000) */
         const uint32_t aa = (aabb * 5243) >> 19; /* (aabb / 100) */
         const uint32_t cc = (ccdd * 5243) >> 19; /* (ccdd / 100) */
         const uint32_t bb = aabb - aa * 100; /* (aabb % 100) */
         const uint32_t dd = ccdd - cc * 100; /* (ccdd % 100) */
         const uint32_t lz = aa < 10;
         std::memcpy(buf, char_table + aa * 2 + lz, 2);
         std::memcpy(buf + 2 - lz, char_table + bb * 2, 2);
         std::memcpy(buf + 4 - lz, char_table + cc * 2, 2);
         std::memcpy(buf + 6 - lz, char_table + dd * 2, 2);
         return buf + 8 - lz;
      }
   }

#if defined(QBUEM_ARCH_ARM64) && QBUEM_HAS_NEON
#define QBUEM_HAS_SIXTEEN_DIGITS 1
   // Two values below 10^8 as sixteen characters.
   QBUEM_INLINE uint8x16_t sixteen_digits(uint32_t a, uint32_t b) noexcept
   {
      const uint64x2_t v = vcombine_u64(vcreate_u64(a), vcreate_u64(b));
      // Every step splits a lane into quotient (low half) and remainder (high half).
      const uint64x2_t q4 = vshrq_n_u64(vmull_n_u32(vmovn_u64(v), 3518437209u), 45);
      const uint32x4_t r4 = vmlsq_n_u32(vreinterpretq_u32_u64(v), vreinterpretq_u32_u64(q4), 10000);
      const uint32x4_t x4 =
         vreinterpretq_u32_u64(vsliq_n_u64(q4, vreinterpretq_u64_u32(r4), 32));
      const uint32x4_t q2 = vshrq_n_u32(vmulq_n_u32(x4, 5243), 19);
      const uint16x8_t x2 = vreinterpretq_u16_u32(
         vsliq_n_u32(q2, vmlsq_n_u32(x4, q2, 100), 16));
      const uint16x8_t q1 = vshrq_n_u16(vmulq_n_u16(x2, 103), 10);
      const uint8x16_t x1 = vreinterpretq_u8_u16(vsliq_n_u16(q1, vmlsq_n_u16(x2, q1, 10), 8));
      return vorrq_u8(x1, vdupq_n_u8('0'));
   }
   QBUEM_INLINE uint64_t first_eight(uint8x16_t v) noexcept
   {
      return vgetq_lane_u64(vreinterpretq_u64_u8(v), 0);
   }
   QBUEM_INLINE uint64_t last_eight(uint8x16_t v) noexcept
   {
      return vgetq_lane_u64(vreinterpretq_u64_u8(v), 1);
   }
#elif defined(QBUEM_ARCH_X86_64)
#define QBUEM_HAS_SIXTEEN_DIGITS 1
   // Two values below 10^8 as sixteen characters.
   QBUEM_INLINE __m128i sixteen_digits(uint32_t a, uint32_t b) noexcept
   {
      const __m128i v = _mm_set_epi64x(b, a);
      // Every step splits a lane into quotient (low half) and remainder (high half).
      const __m128i q4 = _mm_srli_epi64(_mm_mul_epu32(v, _mm_set1_epi64x(3518437209u)), 45);
      const __m128i r4 = _mm_sub_epi64(v, _mm_mul_epu32(q4, _mm_set1_epi64x(10000)));
      const __m128i x4 = _mm_or_si128(q4, _mm_slli_epi64(r4, 32));
      const __m128i q2 = _mm_srli_epi16(_mm_mulhi_epu16(x4, _mm_set1_epi32(5243)), 3);
      const __m128i r2 = _mm_sub_epi16(x4, _mm_mullo_epi16(q2, _mm_set1_epi32(100)));
      const __m128i x2 = _mm_or_si128(q2, _mm_slli_epi32(r2, 16));
      const __m128i q1 = _mm_srli_epi16(_mm_mullo_epi16(x2, _mm_set1_epi16(103)), 10);
      const __m128i r1 = _mm_sub_epi16(x2, _mm_mullo_epi16(q1, _mm_set1_epi16(10)));
      return _mm_or_si128(_mm_or_si128(q1, _mm_slli_epi16(r1, 8)), _mm_set1_epi8('0'));
   }
   QBUEM_INLINE uint64_t first_eight(__m128i v) noexcept
   {
      return uint64_t(_mm_cvtsi128_si64(v));
   }
   QBUEM_INLINE uint64_t last_eight(__m128i v) noexcept
   {
      return uint64_t(_mm_cvtsi128_si64(_mm_unpackhi_epi64(v, v)));
   }
#endif

#if defined(QBUEM_HAS_SIXTEEN_DIGITS) && defined(__APPLE__)
   inline constexpr uint64_t kPow10U64[] = {
      0,           10,           100,           1000,           10000,           100000,
      1000000,     10000000,     100000000,     1000000000,     10000000000,     100000000000,
      1000000000000, 10000000000000, 100000000000000, 1000000000000000, 10000000000000000};

   // 1 to 4 digits.
   QBUEM_INLINE char* put_short_(char* buf, uint32_t val) noexcept
   {
      if (val < 100) {
         const uint32_t lz = val < 10;
         std::memcpy(buf, char_table + val * 2 + lz, 2);
         return buf + 2 - lz;
      }
      const uint32_t aa = (val * 5243) >> 19; /* (val / 100) */
      const uint32_t lz = aa < 10;
      std::memcpy(buf, char_table + aa * 2 + lz, 2);
      std::memcpy(buf + 2 - lz, char_table + (val - aa * 100) * 2, 2);
      return buf + 4 - lz;
   }

   // Any integer. Up to 16 digits are made at once and the leading zeros shifted out, so
   // numbers of mixed lengths cost no mispredicted branches. Writes 21 bytes at most.
   // For Apple cores only (1.4x faster there): Ice Lake and Neoverse N2 were slower with
   // it than with the scalar way below.
   QBUEM_INLINE char* put_u64_(char* buf, uint64_t val) noexcept
   {
      if (val < 10000) return put_short_(buf, uint32_t(val));
      constexpr uint64_t k16 = 10000000000000000ULL;
      if (val >= k16) [[unlikely]] {
         const uint64_t top = val / k16;
         buf = put_short_(buf, uint32_t(top));
         val -= top * k16;
         const uint64_t head = val / 100000000;
         const auto text = sixteen_digits(uint32_t(head), uint32_t(val - head * 100000000));
         std::memcpy(buf, &text, 16);
         return buf + 16;
      }
      const uint64_t head = val / 100000000;
      const auto text = sixteen_digits(uint32_t(head), uint32_t(val - head * 100000000));
      const uint32_t bits = 64 - uint32_t(QBUEM_CLZ(val));
      uint32_t digits = (bits * 1233) >> 12;
      digits += val >= kPow10U64[digits];
      uint64_t a = first_eight(text), b = last_eight(text);
      const uint32_t shift = 8 * (16 - digits); // 0..88
      const uint64_t wide = b >> (shift & 63);
      const uint64_t both = (a >> (shift & 63)) | ((b << 1) << (~shift & 63));
      a = both ^ ((both ^ wide) & (0 - uint64_t(shift >> 6))); // no branch, please
      b = wide; // meaningless past the last digit
      std::memcpy(buf, &a, 8);
      std::memcpy(buf + 8, &b, 8);
      return buf + digits;
   }
#endif

   template <class T>
      requires(std::same_as<std::remove_cvref_t<T>, uint64_t>)
   auto* to_chars(auto* buf, T val) noexcept
   {
#if defined(QBUEM_HAS_SIXTEEN_DIGITS) && defined(__APPLE__)
      if constexpr (std::is_same_v<decltype(buf), char*>) return put_u64_(buf, val);
#endif
      if (val < 100000000) { /* 1-8 digits */
         buf = to_chars_u64_len_1_8(buf, uint32_t(val));
         return buf;
      }
      else if (val < 100000000ull * 100000000ull) { /* 9-16 digits */
         const uint64_t hgh = val / 100000000;
         const auto low = uint32_t(val - hgh * 100000000); /* (val % 100000000) */
         buf = to_chars_u64_len_1_8(buf, uint32_t(hgh));
         buf = to_chars_u64_len_8(buf, low);
         return buf;
      }
      else { /* 17-20 digits */
         const uint64_t tmp = val / 100000000;
         const auto low = uint32_t(val - tmp * 100000000); /* (val % 100000000) */
         const auto hgh = uint32_t(tmp / 10000);
         const auto mid = uint32_t(tmp - hgh * 10000); /* (tmp % 10000) */
         buf = to_chars_u64_len_5_8(buf, hgh);
         buf = to_chars_u64_len_4(buf, mid);
         buf = to_chars_u64_len_8(buf, low);
         return buf;
      }
   }

   template <class T>
      requires std::same_as<std::remove_cvref_t<T>, int64_t>
   auto* to_chars(auto* buf, T x) noexcept
   {
      *buf = '-';
      // shifts are necessary to have the numeric_limits<int64_t>::min case
      return to_chars(buf + (x < 0), uint64_t(x ^ (x >> 63)) - (x >> 63));
   }

   // Source: https://github.com/ibireme/yyjson/blob/master/src/yyjson.c

   /** Multiplies two 64-bit unsigned integers (a * b),
       returns the 128-bit result as 'hi' and 'lo'. */
   QBUEM_INLINE void u128_mul(uint64_t a, uint64_t b, uint64_t* hi, uint64_t* lo) noexcept
   {
#ifdef __SIZEOF_INT128__
#if defined(__GNUC__) || defined(__GNUG__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
      unsigned __int128 m = static_cast<unsigned __int128>(a) * b;
#if defined(__GNUC__) || defined(__GNUG__)
#pragma GCC diagnostic pop
#endif
      *hi = uint64_t(m >> 64);
      *lo = uint64_t(m);
#elif defined(_M_X64)
      *lo = _umul128(a, b, hi);
#elif defined(_M_ARM64)
      *hi = __umulh(a, b);
      *lo = a * b;
#else
      uint32_t a0 = (uint32_t)(a), a1 = (uint32_t)(a >> 32);
      uint32_t b0 = (uint32_t)(b), b1 = (uint32_t)(b >> 32);
      uint64_t p00 = (uint64_t)a0 * b0, p01 = (uint64_t)a0 * b1;
      uint64_t p10 = (uint64_t)a1 * b0, p11 = (uint64_t)a1 * b1;
      uint64_t m0 = p01 + (p00 >> 32);
      uint32_t m00 = (uint32_t)(m0), m01 = (uint32_t)(m0 >> 32);
      uint64_t m1 = p10 + m00;
      uint32_t m10 = (uint32_t)(m1), m11 = (uint32_t)(m1 >> 32);
      *hi = p11 + m01 + m11;
      *lo = ((uint64_t)m10 << 32) | (uint32_t)p00;
#endif
   }

   /** Multiplies two 64-bit unsigned integers and add a value (a * b + c),
       returns the 128-bit result as 'hi' and 'lo'. */
   QBUEM_INLINE void u128_mul_add(uint64_t a, uint64_t b, uint64_t c, uint64_t* hi, uint64_t* lo) noexcept
   {
#ifdef __SIZEOF_INT128__
#if defined(__GNUC__) || defined(__GNUG__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
      unsigned __int128 m = static_cast<unsigned __int128>(a) * b + c;
#if defined(__GNUC__) || defined(__GNUG__)
#pragma GCC diagnostic pop
#endif
      *hi = uint64_t(m >> 64);
      *lo = uint64_t(m);
#else
      uint64_t h, l, t;
      u128_mul(a, b, &h, &l);
      t = l + c;
      h += ((t < l) | (t < c));
      *hi = h;
      *lo = t;
#endif
   }

   /** Multiplies 128-bit integer and returns highest 64-bit rounded value. */
   QBUEM_INLINE uint64_t round_to_odd(uint64_t hi, uint64_t lo, uint64_t cp) noexcept
   {
      uint64_t x_hi, x_lo, y_hi, y_lo;
      u128_mul(cp, lo, &x_hi, &x_lo);
      u128_mul_add(cp, hi, x_hi, &y_hi, &y_lo);
      return y_hi | (y_lo > 1);
   }

   /*==============================================================================
    * Power10 Lookup Table
    *============================================================================*/

   /** Minimum decimal exponent in pow10_sig_table. */
   inline constexpr auto POW10_SIG_TABLE_128_MIN_EXP = -343;

   /** Maximum decimal exponent in pow10_sig_table. */
   inline constexpr auto POW10_SIG_TABLE_128_MAX_EXP = 324;

   /** Minimum exact decimal exponent in pow10_sig_table */
   inline constexpr auto POW10_SIG_TABLE_128_MIN_EXACT_EXP = 0;

   /** Maximum exact decimal exponent in pow10_sig_table */
   inline constexpr auto POW10_SIG_TABLE_128_MAX_EXACT_EXP = 55;

      static constexpr uint64_t pow10_sig_table_128[1336] = {
      0xBF29DCABA82FDEAE, 0x7432EE873880FC33, /* ~= 10^-343 */
      0xEEF453D6923BD65A, 0x113FAA2906A13B3F, /* ~= 10^-342 */
      0x9558B4661B6565F8, 0x4AC7CA59A424C507, /* ~= 10^-341 */
      0xBAAEE17FA23EBF76, 0x5D79BCF00D2DF649, /* ~= 10^-340 */
      0xE95A99DF8ACE6F53, 0xF4D82C2C107973DC, /* ~= 10^-339 */
      0x91D8A02BB6C10594, 0x79071B9B8A4BE869, /* ~= 10^-338 */
      0xB64EC836A47146F9, 0x9748E2826CDEE284, /* ~= 10^-337 */
      0xE3E27A444D8D98B7, 0xFD1B1B2308169B25, /* ~= 10^-336 */
      0x8E6D8C6AB0787F72, 0xFE30F0F5E50E20F7, /* ~= 10^-335 */
      0xB208EF855C969F4F, 0xBDBD2D335E51A935, /* ~= 10^-334 */
      0xDE8B2B66B3BC4723, 0xAD2C788035E61382, /* ~= 10^-333 */
      0x8B16FB203055AC76, 0x4C3BCB5021AFCC31, /* ~= 10^-332 */
      0xADDCB9E83C6B1793, 0xDF4ABE242A1BBF3D, /* ~= 10^-331 */
      0xD953E8624B85DD78, 0xD71D6DAD34A2AF0D, /* ~= 10^-330 */
      0x87D4713D6F33AA6B, 0x8672648C40E5AD68, /* ~= 10^-329 */
      0xA9C98D8CCB009506, 0x680EFDAF511F18C2, /* ~= 10^-328 */
      0xD43BF0EFFDC0BA48, 0x0212BD1B2566DEF2, /* ~= 10^-327 */
      0x84A57695FE98746D, 0x014BB630F7604B57, /* ~= 10^-326 */
      0xA5CED43B7E3E9188, 0x419EA3BD35385E2D, /* ~= 10^-325 */
      0xCF42894A5DCE35EA, 0x52064CAC828675B9, /* ~= 10^-324 */
      0x818995CE7AA0E1B2, 0x7343EFEBD1940993, /* ~= 10^-323 */
      0xA1EBFB4219491A1F, 0x1014EBE6C5F90BF8, /* ~= 10^-322 */
      0xCA66FA129F9B60A6, 0xD41A26E077774EF6, /* ~= 10^-321 */
      0xFD00B897478238D0, 0x8920B098955522B4, /* ~= 10^-320 */
      0x9E20735E8CB16382, 0x55B46E5F5D5535B0, /* ~= 10^-319 */
      0xC5A890362FDDBC62, 0xEB2189F734AA831D, /* ~= 10^-318 */
      0xF712B443BBD52B7B, 0xA5E9EC7501D523E4, /* ~= 10^-317 */
      0x9A6BB0AA55653B2D, 0x47B233C92125366E, /* ~= 10^-316 */
      0xC1069CD4EABE89F8, 0x999EC0BB696E840A, /* ~= 10^-315 */
      0xF148440A256E2C76, 0xC00670EA43CA250D, /* ~= 10^-314 */
      0x96CD2A865764DBCA, 0x380406926A5E5728, /* ~= 10^-313 */
      0xBC807527ED3E12BC, 0xC605083704F5ECF2, /* ~= 10^-312 */
      0xEBA09271E88D976B, 0xF7864A44C633682E, /* ~= 10^-311 */
      0x93445B8731587EA3, 0x7AB3EE6AFBE0211D, /* ~= 10^-310 */
      0xB8157268FDAE9E4C, 0x5960EA05BAD82964, /* ~= 10^-309 */
      0xE61ACF033D1A45DF, 0x6FB92487298E33BD, /* ~= 10^-308 */
      0x8FD0C16206306BAB, 0xA5D3B6D479F8E056, /* ~= 10^-307 */
      0xB3C4F1BA87BC8696, 0x8F48A4899877186C, /* ~= 10^-306 */
      0xE0B62E2929ABA83C, 0x331ACDABFE94DE87, /* ~= 10^-305 */
      0x8C71DCD9BA0B4925, 0x9FF0C08B7F1D0B14, /* ~= 10^-304 */
      0xAF8E5410288E1B6F, 0x07ECF0AE5EE44DD9, /* ~= 10^-303 */
      0xDB71E91432B1A24A, 0xC9E82CD9F69D6150, /* ~= 10^-302 */
      0x892731AC9FAF056E, 0xBE311C083A225CD2, /* ~= 10^-301 */
      0xAB70FE17C79AC6CA, 0x6DBD630A48AAF406, /* ~= 10^-300 */
      0xD64D3D9DB981787D, 0x092CBBCCDAD5B108, /* ~= 10^-299 */
      0x85F0468293F0EB4E, 0x25BBF56008C58EA5, /* ~= 10^-298 */
      0xA76C582338ED2621, 0xAF2AF2B80AF6F24E, /* ~= 10^-297 */
      0xD1476E2C07286FAA, 0x1AF5AF660DB4AEE1, /* ~= 10^-296 */
      0x82CCA4DB847945CA, 0x50D98D9FC890ED4D, /* ~= 10^-295 */
      0xA37FCE126597973C, 0xE50FF107BAB528A0, /* ~= 10^-294 */
      0xCC5FC196FEFD7D0C, 0x1E53ED49A96272C8, /* ~= 10^-293 */
      0xFF77B1FCBEBCDC4F, 0x25E8E89C13BB0F7A, /* ~= 10^-292 */
      0x9FAACF3DF73609B1, 0x77B191618C54E9AC, /* ~= 10^-291 */
      0xC795830D75038C1D, 0xD59DF5B9EF6A2417, /* ~= 10^-290 */
      0xF97AE3D0D2446F25, 0x4B0573286B44AD1D, /* ~= 10^-289 */
      0x9BECCE62836AC577, 0x4EE367F9430AEC32, /* ~= 10^-288 */
      0xC2E801FB244576D5, 0x229C41F793CDA73F, /* ~= 10^-287 */
      0xF3A20279ED56D48A, 0x6B43527578C1110F, /* ~= 10^-286 */
      0x9845418C345644D6, 0x830A13896B78AAA9, /* ~= 10^-285 */
      0xBE5691EF416BD60C, 0x23CC986BC656D553, /* ~= 10^-284 */
      0xEDEC366B11C6CB8F, 0x2CBFBE86B7EC8AA8, /* ~= 10^-283 */
      0x94B3A202EB1C3F39, 0x7BF7D71432F3D6A9, /* ~= 10^-282 */
      0xB9E08A83A5E34F07, 0xDAF5CCD93FB0CC53, /* ~= 10^-281 */
      0xE858AD248F5C22C9, 0xD1B3400F8F9CFF68, /* ~= 10^-280 */
      0x91376C36D99995BE, 0x23100809B9C21FA1, /* ~= 10^-279 */
      0xB58547448FFFFB2D, 0xABD40A0C2832A78A, /* ~= 10^-278 */
      0xE2E69915B3FFF9F9, 0x16C90C8F323F516C, /* ~= 10^-277 */
      0x8DD01FAD907FFC3B, 0xAE3DA7D97F6792E3, /* ~= 10^-276 */
      0xB1442798F49FFB4A, 0x99CD11CFDF41779C, /* ~= 10^-275 */
      0xDD95317F31C7FA1D, 0x40405643D711D583, /* ~= 10^-274 */
      0x8A7D3EEF7F1CFC52, 0x482835EA666B2572, /* ~= 10^-273 */
      0xAD1C8EAB5EE43B66, 0xDA3243650005EECF, /* ~= 10^-272 */
      0xD863B256369D4A40, 0x90BED43E40076A82, /* ~= 10^-271 */
      0x873E4F75E2224E68, 0x5A7744A6E804A291, /* ~= 10^-270 */
      0xA90DE3535AAAE202, 0x711515D0A205CB36, /* ~= 10^-269 */
      0xD3515C2831559A83, 0x0D5A5B44CA873E03, /* ~= 10^-268 */
      0x8412D9991ED58091, 0xE858790AFE9486C2, /* ~= 10^-267 */
      0xA5178FFF668AE0B6, 0x626E974DBE39A872, /* ~= 10^-266 */
      0xCE5D73FF402D98E3, 0xFB0A3D212DC8128F, /* ~= 10^-265 */
      0x80FA687F881C7F8E, 0x7CE66634BC9D0B99, /* ~= 10^-264 */
      0xA139029F6A239F72, 0x1C1FFFC1EBC44E80, /* ~= 10^-263 */
      0xC987434744AC874E, 0xA327FFB266B56220, /* ~= 10^-262 */
      0xFBE9141915D7A922, 0x4BF1FF9F0062BAA8, /* ~= 10^-261 */
      0x9D71AC8FADA6C9B5, 0x6F773FC3603DB4A9, /* ~= 10^-260 */
      0xC4CE17B399107C22, 0xCB550FB4384D21D3, /* ~= 10^-259 */
      0xF6019DA07F549B2B, 0x7E2A53A146606A48, /* ~= 10^-258 */
      0x99C102844F94E0FB, 0x2EDA7444CBFC426D, /* ~= 10^-257 */
      0xC0314325637A1939, 0xFA911155FEFB5308, /* ~= 10^-256 */
      0xF03D93EEBC589F88, 0x793555AB7EBA27CA, /* ~= 10^-255 */
      0x96267C7535B763B5, 0x4BC1558B2F3458DE, /* ~= 10^-254 */
      0xBBB01B9283253CA2, 0x9EB1AAEDFB016F16, /* ~= 10^-253 */
      0xEA9C227723EE8BCB, 0x465E15A979C1CADC, /* ~= 10^-252 */
      0x92A1958A7675175F, 0x0BFACD89EC191EC9, /* ~= 10^-251 */
      0xB749FAED14125D36, 0xCEF980EC671F667B, /* ~= 10^-250 */
      0xE51C79A85916F484, 0x82B7E12780E7401A, /* ~= 10^-249 */
      0x8F31CC0937AE58D2, 0xD1B2ECB8B0908810, /* ~= 10^-248 */
      0xB2FE3F0B8599EF07, 0x861FA7E6DCB4AA15, /* ~= 10^-247 */
      0xDFBDCECE67006AC9, 0x67A791E093E1D49A, /* ~= 10^-246 */
      0x8BD6A141006042BD, 0xE0C8BB2C5C6D24E0, /* ~= 10^-245 */
      0xAECC49914078536D, 0x58FAE9F773886E18, /* ~= 10^-244 */
      0xDA7F5BF590966848, 0xAF39A475506A899E, /* ~= 10^-243 */
      0x888F99797A5E012D, 0x6D8406C952429603, /* ~= 10^-242 */
      0xAAB37FD7D8F58178, 0xC8E5087BA6D33B83, /* ~= 10^-241 */
      0xD5605FCDCF32E1D6, 0xFB1E4A9A90880A64, /* ~= 10^-240 */
      0x855C3BE0A17FCD26, 0x5CF2EEA09A55067F, /* ~= 10^-239 */
      0xA6B34AD8C9DFC06F, 0xF42FAA48C0EA481E, /* ~= 10^-238 */
      0xD0601D8EFC57B08B, 0xF13B94DAF124DA26, /* ~= 10^-237 */
      0x823C12795DB6CE57, 0x76C53D08D6B70858, /* ~= 10^-236 */
      0xA2CB1717B52481ED, 0x54768C4B0C64CA6E, /* ~= 10^-235 */
      0xCB7DDCDDA26DA268, 0xA9942F5DCF7DFD09, /* ~= 10^-234 */
      0xFE5D54150B090B02, 0xD3F93B35435D7C4C, /* ~= 10^-233 */
      0x9EFA548D26E5A6E1, 0xC47BC5014A1A6DAF, /* ~= 10^-232 */
      0xC6B8E9B0709F109A, 0x359AB6419CA1091B, /* ~= 10^-231 */
      0xF867241C8CC6D4C0, 0xC30163D203C94B62, /* ~= 10^-230 */
      0x9B407691D7FC44F8, 0x79E0DE63425DCF1D, /* ~= 10^-229 */
      0xC21094364DFB5636, 0x985915FC12F542E4, /* ~= 10^-228 */
      0xF294B943E17A2BC4, 0x3E6F5B7B17B2939D, /* ~= 10^-227 */
      0x979CF3CA6CEC5B5A, 0xA705992CEECF9C42, /* ~= 10^-226 */
      0xBD8430BD08277231, 0x50C6FF782A838353, /* ~= 10^-225 */
      0xECE53CEC4A314EBD, 0xA4F8BF5635246428, /* ~= 10^-224 */
      0x940F4613AE5ED136, 0x871B7795E136BE99, /* ~= 10^-223 */
      0xB913179899F68584, 0x28E2557B59846E3F, /* ~= 10^-222 */
      0xE757DD7EC07426E5, 0x331AEADA2FE589CF, /* ~= 10^-221 */
      0x9096EA6F3848984F, 0x3FF0D2C85DEF7621, /* ~= 10^-220 */
      0xB4BCA50B065ABE63, 0x0FED077A756B53A9, /* ~= 10^-219 */
      0xE1EBCE4DC7F16DFB, 0xD3E8495912C62894, /* ~= 10^-218 */
      0x8D3360F09CF6E4BD, 0x64712DD7ABBBD95C, /* ~= 10^-217 */
      0xB080392CC4349DEC, 0xBD8D794D96AACFB3, /* ~= 10^-216 */
      0xDCA04777F541C567, 0xECF0D7A0FC5583A0, /* ~= 10^-215 */
      0x89E42CAAF9491B60, 0xF41686C49DB57244, /* ~= 10^-214 */
      0xAC5D37D5B79B6239, 0x311C2875C522CED5, /* ~= 10^-213 */
      0xD77485CB25823AC7, 0x7D633293366B828B, /* ~= 10^-212 */
      0x86A8D39EF77164BC, 0xAE5DFF9C02033197, /* ~= 10^-211 */
      0xA8530886B54DBDEB, 0xD9F57F830283FDFC, /* ~= 10^-210 */
      0xD267CAA862A12D66, 0xD072DF63C324FD7B, /* ~= 10^-209 */
      0x8380DEA93DA4BC60, 0x4247CB9E59F71E6D, /* ~= 10^-208 */
      0xA46116538D0DEB78, 0x52D9BE85F074E608, /* ~= 10^-207 */
      0xCD795BE870516656, 0x67902E276C921F8B, /* ~= 10^-206 */
      0x806BD9714632DFF6, 0x00BA1CD8A3DB53B6, /* ~= 10^-205 */
      0xA086CFCD97BF97F3, 0x80E8A40ECCD228A4, /* ~= 10^-204 */
      0xC8A883C0FDAF7DF0, 0x6122CD128006B2CD, /* ~= 10^-203 */
      0xFAD2A4B13D1B5D6C, 0x796B805720085F81, /* ~= 10^-202 */
      0x9CC3A6EEC6311A63, 0xCBE3303674053BB0, /* ~= 10^-201 */
      0xC3F490AA77BD60FC, 0xBEDBFC4411068A9C, /* ~= 10^-200 */
      0xF4F1B4D515ACB93B, 0xEE92FB5515482D44, /* ~= 10^-199 */
      0x991711052D8BF3C5, 0x751BDD152D4D1C4A, /* ~= 10^-198 */
      0xBF5CD54678EEF0B6, 0xD262D45A78A0635D, /* ~= 10^-197 */
      0xEF340A98172AACE4, 0x86FB897116C87C34, /* ~= 10^-196 */
      0x9580869F0E7AAC0E, 0xD45D35E6AE3D4DA0, /* ~= 10^-195 */
      0xBAE0A846D2195712, 0x8974836059CCA109, /* ~= 10^-194 */
      0xE998D258869FACD7, 0x2BD1A438703FC94B, /* ~= 10^-193 */
      0x91FF83775423CC06, 0x7B6306A34627DDCF, /* ~= 10^-192 */
      0xB67F6455292CBF08, 0x1A3BC84C17B1D542, /* ~= 10^-191 */
      0xE41F3D6A7377EECA, 0x20CABA5F1D9E4A93, /* ~= 10^-190 */
      0x8E938662882AF53E, 0x547EB47B7282EE9C, /* ~= 10^-189 */
      0xB23867FB2A35B28D, 0xE99E619A4F23AA43, /* ~= 10^-188 */
      0xDEC681F9F4C31F31, 0x6405FA00E2EC94D4, /* ~= 10^-187 */
      0x8B3C113C38F9F37E, 0xDE83BC408DD3DD04, /* ~= 10^-186 */
      0xAE0B158B4738705E, 0x9624AB50B148D445, /* ~= 10^-185 */
      0xD98DDAEE19068C76, 0x3BADD624DD9B0957, /* ~= 10^-184 */
      0x87F8A8D4CFA417C9, 0xE54CA5D70A80E5D6, /* ~= 10^-183 */
      0xA9F6D30A038D1DBC, 0x5E9FCF4CCD211F4C, /* ~= 10^-182 */
      0xD47487CC8470652B, 0x7647C3200069671F, /* ~= 10^-181 */
      0x84C8D4DFD2C63F3B, 0x29ECD9F40041E073, /* ~= 10^-180 */
      0xA5FB0A17C777CF09, 0xF468107100525890, /* ~= 10^-179 */
      0xCF79CC9DB955C2CC, 0x7182148D4066EEB4, /* ~= 10^-178 */
      0x81AC1FE293D599BF, 0xC6F14CD848405530, /* ~= 10^-177 */
      0xA21727DB38CB002F, 0xB8ADA00E5A506A7C, /* ~= 10^-176 */
      0xCA9CF1D206FDC03B, 0xA6D90811F0E4851C, /* ~= 10^-175 */
      0xFD442E4688BD304A, 0x908F4A166D1DA663, /* ~= 10^-174 */
      0x9E4A9CEC15763E2E, 0x9A598E4E043287FE, /* ~= 10^-173 */
      0xC5DD44271AD3CDBA, 0x40EFF1E1853F29FD, /* ~= 10^-172 */
      0xF7549530E188C128, 0xD12BEE59E68EF47C, /* ~= 10^-171 */
      0x9A94DD3E8CF578B9, 0x82BB74F8301958CE, /* ~= 10^-170 */
      0xC13A148E3032D6E7, 0xE36A52363C1FAF01, /* ~= 10^-169 */
      0xF18899B1BC3F8CA1, 0xDC44E6C3CB279AC1, /* ~= 10^-168 */
      0x96F5600F15A7B7E5, 0x29AB103A5EF8C0B9, /* ~= 10^-167 */
      0xBCB2B812DB11A5DE, 0x7415D448F6B6F0E7, /* ~= 10^-166 */
      0xEBDF661791D60F56, 0x111B495B3464AD21, /* ~= 10^-165 */
      0x936B9FCEBB25C995, 0xCAB10DD900BEEC34, /* ~= 10^-164 */
      0xB84687C269EF3BFB, 0x3D5D514F40EEA742, /* ~= 10^-163 */
      0xE65829B3046B0AFA, 0x0CB4A5A3112A5112, /* ~= 10^-162 */
      0x8FF71A0FE2C2E6DC, 0x47F0E785EABA72AB, /* ~= 10^-161 */
      0xB3F4E093DB73A093, 0x59ED216765690F56, /* ~= 10^-160 */
      0xE0F218B8D25088B8, 0x306869C13EC3532C, /* ~= 10^-159 */
      0x8C974F7383725573, 0x1E414218C73A13FB, /* ~= 10^-158 */
      0xAFBD2350644EEACF, 0xE5D1929EF90898FA, /* ~= 10^-157 */
      0xDBAC6C247D62A583, 0xDF45F746B74ABF39, /* ~= 10^-156 */
      0x894BC396CE5DA772, 0x6B8BBA8C328EB783, /* ~= 10^-155 */
      0xAB9EB47C81F5114F, 0x066EA92F3F326564, /* ~= 10^-154 */
      0xD686619BA27255A2, 0xC80A537B0EFEFEBD, /* ~= 10^-153 */
      0x8613FD0145877585, 0xBD06742CE95F5F36, /* ~= 10^-152 */
      0xA798FC4196E952E7, 0x2C48113823B73704, /* ~= 10^-151 */
      0xD17F3B51FCA3A7A0, 0xF75A15862CA504C5, /* ~= 10^-150 */
      0x82EF85133DE648C4, 0x9A984D73DBE722FB, /* ~= 10^-149 */
      0xA3AB66580D5FDAF5, 0xC13E60D0D2E0EBBA, /* ~= 10^-148 */
      0xCC963FEE10B7D1B3, 0x318DF905079926A8, /* ~= 10^-147 */
      0xFFBBCFE994E5C61F, 0xFDF17746497F7052, /* ~= 10^-146 */
      0x9FD561F1FD0F9BD3, 0xFEB6EA8BEDEFA633, /* ~= 10^-145 */
      0xC7CABA6E7C5382C8, 0xFE64A52EE96B8FC0, /* ~= 10^-144 */
      0xF9BD690A1B68637B, 0x3DFDCE7AA3C673B0, /* ~= 10^-143 */
      0x9C1661A651213E2D, 0x06BEA10CA65C084E, /* ~= 10^-142 */
      0xC31BFA0FE5698DB8, 0x486E494FCFF30A62, /* ~= 10^-141 */
      0xF3E2F893DEC3F126, 0x5A89DBA3C3EFCCFA, /* ~= 10^-140 */
      0x986DDB5C6B3A76B7, 0xF89629465A75E01C, /* ~= 10^-139 */
      0xBE89523386091465, 0xF6BBB397F1135823, /* ~= 10^-138 */
      0xEE2BA6C0678B597F, 0x746AA07DED582E2C, /* ~= 10^-137 */
      0x94DB483840B717EF, 0xA8C2A44EB4571CDC, /* ~= 10^-136 */
      0xBA121A4650E4DDEB, 0x92F34D62616CE413, /* ~= 10^-135 */
      0xE896A0D7E51E1566, 0x77B020BAF9C81D17, /* ~= 10^-134 */
      0x915E2486EF32CD60, 0x0ACE1474DC1D122E, /* ~= 10^-133 */
      0xB5B5ADA8AAFF80B8, 0x0D819992132456BA, /* ~= 10^-132 */
      0xE3231912D5BF60E6, 0x10E1FFF697ED6C69, /* ~= 10^-131 */
      0x8DF5EFABC5979C8F, 0xCA8D3FFA1EF463C1, /* ~= 10^-130 */
      0xB1736B96B6FD83B3, 0xBD308FF8A6B17CB2, /* ~= 10^-129 */
      0xDDD0467C64BCE4A0, 0xAC7CB3F6D05DDBDE, /* ~= 10^-128 */
      0x8AA22C0DBEF60EE4, 0x6BCDF07A423AA96B, /* ~= 10^-127 */
      0xAD4AB7112EB3929D, 0x86C16C98D2C953C6, /* ~= 10^-126 */
      0xD89D64D57A607744, 0xE871C7BF077BA8B7, /* ~= 10^-125 */
      0x87625F056C7C4A8B, 0x11471CD764AD4972, /* ~= 10^-124 */
      0xA93AF6C6C79B5D2D, 0xD598E40D3DD89BCF, /* ~= 10^-123 */
      0xD389B47879823479, 0x4AFF1D108D4EC2C3, /* ~= 10^-122 */
      0x843610CB4BF160CB, 0xCEDF722A585139BA, /* ~= 10^-121 */
      0xA54394FE1EEDB8FE, 0xC2974EB4EE658828, /* ~= 10^-120 */
      0xCE947A3DA6A9273E, 0x733D226229FEEA32, /* ~= 10^-119 */
      0x811CCC668829B887, 0x0806357D5A3F525F, /* ~= 10^-118 */
      0xA163FF802A3426A8, 0xCA07C2DCB0CF26F7, /* ~= 10^-117 */
      0xC9BCFF6034C13052, 0xFC89B393DD02F0B5, /* ~= 10^-116 */
      0xFC2C3F3841F17C67, 0xBBAC2078D443ACE2, /* ~= 10^-115 */
      0x9D9BA7832936EDC0, 0xD54B944B84AA4C0D, /* ~= 10^-114 */
      0xC5029163F384A931, 0x0A9E795E65D4DF11, /* ~= 10^-113 */
      0xF64335BCF065D37D, 0x4D4617B5FF4A16D5, /* ~= 10^-112 */
      0x99EA0196163FA42E, 0x504BCED1BF8E4E45, /* ~= 10^-111 */
      0xC06481FB9BCF8D39, 0xE45EC2862F71E1D6, /* ~= 10^-110 */
      0xF07DA27A82C37088, 0x5D767327BB4E5A4C, /* ~= 10^-109 */
      0x964E858C91BA2655, 0x3A6A07F8D510F86F, /* ~= 10^-108 */
      0xBBE226EFB628AFEA, 0x890489F70A55368B, /* ~= 10^-107 */
      0xEADAB0ABA3B2DBE5, 0x2B45AC74CCEA842E, /* ~= 10^-106 */
      0x92C8AE6B464FC96F, 0x3B0B8BC90012929D, /* ~= 10^-105 */
      0xB77ADA0617E3BBCB, 0x09CE6EBB40173744, /* ~= 10^-104 */
      0xE55990879DDCAABD, 0xCC420A6A101D0515, /* ~= 10^-103 */
      0x8F57FA54C2A9EAB6, 0x9FA946824A12232D, /* ~= 10^-102 */
      0xB32DF8E9F3546564, 0x47939822DC96ABF9, /* ~= 10^-101 */
      0xDFF9772470297EBD, 0x59787E2B93BC56F7, /* ~= 10^-100 */
      0x8BFBEA76C619EF36, 0x57EB4EDB3C55B65A, /* ~= 10^-99 */
      0xAEFAE51477A06B03, 0xEDE622920B6B23F1, /* ~= 10^-98 */
      0xDAB99E59958885C4, 0xE95FAB368E45ECED, /* ~= 10^-97 */
      0x88B402F7FD75539B, 0x11DBCB0218EBB414, /* ~= 10^-96 */
      0xAAE103B5FCD2A881, 0xD652BDC29F26A119, /* ~= 10^-95 */
      0xD59944A37C0752A2, 0x4BE76D3346F0495F, /* ~= 10^-94 */
      0x857FCAE62D8493A5, 0x6F70A4400C562DDB, /* ~= 10^-93 */
      0xA6DFBD9FB8E5B88E, 0xCB4CCD500F6BB952, /* ~= 10^-92 */
      0xD097AD07A71F26B2, 0x7E2000A41346A7A7, /* ~= 10^-91 */
      0x825ECC24C873782F, 0x8ED400668C0C28C8, /* ~= 10^-90 */
      0xA2F67F2DFA90563B, 0x728900802F0F32FA, /* ~= 10^-89 */
      0xCBB41EF979346BCA, 0x4F2B40A03AD2FFB9, /* ~= 10^-88 */
      0xFEA126B7D78186BC, 0xE2F610C84987BFA8, /* ~= 10^-87 */
      0x9F24B832E6B0F436, 0x0DD9CA7D2DF4D7C9, /* ~= 10^-86 */
      0xC6EDE63FA05D3143, 0x91503D1C79720DBB, /* ~= 10^-85 */
      0xF8A95FCF88747D94, 0x75A44C6397CE912A, /* ~= 10^-84 */
      0x9B69DBE1B548CE7C, 0xC986AFBE3EE11ABA, /* ~= 10^-83 */
      0xC24452DA229B021B, 0xFBE85BADCE996168, /* ~= 10^-82 */
      0xF2D56790AB41C2A2, 0xFAE27299423FB9C3, /* ~= 10^-81 */
      0x97C560BA6B0919A5, 0xDCCD879FC967D41A, /* ~= 10^-80 */
      0xBDB6B8E905CB600F, 0x5400E987BBC1C920, /* ~= 10^-79 */
      0xED246723473E3813, 0x290123E9AAB23B68, /* ~= 10^-78 */
      0x9436C0760C86E30B, 0xF9A0B6720AAF6521, /* ~= 10^-77 */
      0xB94470938FA89BCE, 0xF808E40E8D5B3E69, /* ~= 10^-76 */
      0xE7958CB87392C2C2, 0xB60B1D1230B20E04, /* ~= 10^-75 */
      0x90BD77F3483BB9B9, 0xB1C6F22B5E6F48C2, /* ~= 10^-74 */
      0xB4ECD5F01A4AA828, 0x1E38AEB6360B1AF3, /* ~= 10^-73 */
      0xE2280B6C20DD5232, 0x25C6DA63C38DE1B0, /* ~= 10^-72 */
      0x8D590723948A535F, 0x579C487E5A38AD0E, /* ~= 10^-71 */
      0xB0AF48EC79ACE837, 0x2D835A9DF0C6D851, /* ~= 10^-70 */
      0xDCDB1B2798182244, 0xF8E431456CF88E65, /* ~= 10^-69 */
      0x8A08F0F8BF0F156B, 0x1B8E9ECB641B58FF, /* ~= 10^-68 */
      0xAC8B2D36EED2DAC5, 0xE272467E3D222F3F, /* ~= 10^-67 */
      0xD7ADF884AA879177, 0x5B0ED81DCC6ABB0F, /* ~= 10^-66 */
      0x86CCBB52EA94BAEA, 0x98E947129FC2B4E9, /* ~= 10^-65 */
      0xA87FEA27A539E9A5, 0x3F2398D747B36224, /* ~= 10^-64 */
      0xD29FE4B18E88640E, 0x8EEC7F0D19A03AAD, /* ~= 10^-63 */
      0x83A3EEEEF9153E89, 0x1953CF68300424AC, /* ~= 10^-62 */
      0xA48CEAAAB75A8E2B, 0x5FA8C3423C052DD7, /* ~= 10^-61 */
      0xCDB02555653131B6, 0x3792F412CB06794D, /* ~= 10^-60 */
      0x808E17555F3EBF11, 0xE2BBD88BBEE40BD0, /* ~= 10^-59 */
      0xA0B19D2AB70E6ED6, 0x5B6ACEAEAE9D0EC4, /* ~= 10^-58 */
      0xC8DE047564D20A8B, 0xF245825A5A445275, /* ~= 10^-57 */
      0xFB158592BE068D2E, 0xEED6E2F0F0D56712, /* ~= 10^-56 */
      0x9CED737BB6C4183D, 0x55464DD69685606B, /* ~= 10^-55 */
      0xC428D05AA4751E4C, 0xAA97E14C3C26B886, /* ~= 10^-54 */
      0xF53304714D9265DF, 0xD53DD99F4B3066A8, /* ~= 10^-53 */
      0x993FE2C6D07B7FAB, 0xE546A8038EFE4029, /* ~= 10^-52 */
      0xBF8FDB78849A5F96, 0xDE98520472BDD033, /* ~= 10^-51 */
      0xEF73D256A5C0F77C, 0x963E66858F6D4440, /* ~= 10^-50 */
      0x95A8637627989AAD, 0xDDE7001379A44AA8, /* ~= 10^-49 */
      0xBB127C53B17EC159, 0x5560C018580D5D52, /* ~= 10^-48 */
      0xE9D71B689DDE71AF, 0xAAB8F01E6E10B4A6, /* ~= 10^-47 */
      0x9226712162AB070D, 0xCAB3961304CA70E8, /* ~= 10^-46 */
      0xB6B00D69BB55C8D1, 0x3D607B97C5FD0D22, /* ~= 10^-45 */
      0xE45C10C42A2B3B05, 0x8CB89A7DB77C506A, /* ~= 10^-44 */
      0x8EB98A7A9A5B04E3, 0x77F3608E92ADB242, /* ~= 10^-43 */
      0xB267ED1940F1C61C, 0x55F038B237591ED3, /* ~= 10^-42 */
      0xDF01E85F912E37A3, 0x6B6C46DEC52F6688, /* ~= 10^-41 */
      0x8B61313BBABCE2C6, 0x2323AC4B3B3DA015, /* ~= 10^-40 */
      0xAE397D8AA96C1B77, 0xABEC975E0A0D081A, /* ~= 10^-39 */
      0xD9C7DCED53C72255, 0x96E7BD358C904A21, /* ~= 10^-38 */
      0x881CEA14545C7575, 0x7E50D64177DA2E54, /* ~= 10^-37 */
      0xAA242499697392D2, 0xDDE50BD1D5D0B9E9, /* ~= 10^-36 */
      0xD4AD2DBFC3D07787, 0x955E4EC64B44E864, /* ~= 10^-35 */
      0x84EC3C97DA624AB4, 0xBD5AF13BEF0B113E, /* ~= 10^-34 */
      0xA6274BBDD0FADD61, 0xECB1AD8AEACDD58E, /* ~= 10^-33 */
      0xCFB11EAD453994BA, 0x67DE18EDA5814AF2, /* ~= 10^-32 */
      0x81CEB32C4B43FCF4, 0x80EACF948770CED7, /* ~= 10^-31 */
      0xA2425FF75E14FC31, 0xA1258379A94D028D, /* ~= 10^-30 */
      0xCAD2F7F5359A3B3E, 0x096EE45813A04330, /* ~= 10^-29 */
      0xFD87B5F28300CA0D, 0x8BCA9D6E188853FC, /* ~= 10^-28 */
      0x9E74D1B791E07E48, 0x775EA264CF55347D, /* ~= 10^-27 */
      0xC612062576589DDA, 0x95364AFE032A819D, /* ~= 10^-26 */
      0xF79687AED3EEC551, 0x3A83DDBD83F52204, /* ~= 10^-25 */
      0x9ABE14CD44753B52, 0xC4926A9672793542, /* ~= 10^-24 */
      0xC16D9A0095928A27, 0x75B7053C0F178293, /* ~= 10^-23 */
      0xF1C90080BAF72CB1, 0x5324C68B12DD6338, /* ~= 10^-22 */
      0x971DA05074DA7BEE, 0xD3F6FC16EBCA5E03, /* ~= 10^-21 */
      0xBCE5086492111AEA, 0x88F4BB1CA6BCF584, /* ~= 10^-20 */
      0xEC1E4A7DB69561A5, 0x2B31E9E3D06C32E5, /* ~= 10^-19 */
      0x9392EE8E921D5D07, 0x3AFF322E62439FCF, /* ~= 10^-18 */
      0xB877AA3236A4B449, 0x09BEFEB9FAD487C2, /* ~= 10^-17 */
      0xE69594BEC44DE15B, 0x4C2EBE687989A9B3, /* ~= 10^-16 */
      0x901D7CF73AB0ACD9, 0x0F9D37014BF60A10, /* ~= 10^-15 */
      0xB424DC35095CD80F, 0x538484C19EF38C94, /* ~= 10^-14 */
      0xE12E13424BB40E13, 0x2865A5F206B06FB9, /* ~= 10^-13 */
      0x8CBCCC096F5088CB, 0xF93F87B7442E45D3, /* ~= 10^-12 */
      0xAFEBFF0BCB24AAFE, 0xF78F69A51539D748, /* ~= 10^-11 */
      0xDBE6FECEBDEDD5BE, 0xB573440E5A884D1B, /* ~= 10^-10 */
      0x89705F4136B4A597, 0x31680A88F8953030, /* ~= 10^-9 */
      0xABCC77118461CEFC, 0xFDC20D2B36BA7C3D, /* ~= 10^-8 */
      0xD6BF94D5E57A42BC, 0x3D32907604691B4C, /* ~= 10^-7 */
      0x8637BD05AF6C69B5, 0xA63F9A49C2C1B10F, /* ~= 10^-6 */
      0xA7C5AC471B478423, 0x0FCF80DC33721D53, /* ~= 10^-5 */
      0xD1B71758E219652B, 0xD3C36113404EA4A8, /* ~= 10^-4 */
      0x83126E978D4FDF3B, 0x645A1CAC083126E9, /* ~= 10^-3 */
      0xA3D70A3D70A3D70A, 0x3D70A3D70A3D70A3, /* ~= 10^-2 */
      0xCCCCCCCCCCCCCCCC, 0xCCCCCCCCCCCCCCCC, /* ~= 10^-1 */
      0x8000000000000000, 0x0000000000000000, /* == 10^0 */
      0xA000000000000000, 0x0000000000000000, /* == 10^1 */
      0xC800000000000000, 0x0000000000000000, /* == 10^2 */
      0xFA00000000000000, 0x0000000000000000, /* == 10^3 */
      0x9C40000000000000, 0x0000000000000000, /* == 10^4 */
      0xC350000000000000, 0x0000000000000000, /* == 10^5 */
      0xF424000000000000, 0x0000000000000000, /* == 10^6 */
      0x9896800000000000, 0x0000000000000000, /* == 10^7 */
      0xBEBC200000000000, 0x0000000000000000, /* == 10^8 */
      0xEE6B280000000000, 0x0000000000000000, /* == 10^9 */
      0x9502F90000000000, 0x0000000000000000, /* == 10^10 */
      0xBA43B74000000000, 0x0000000000000000, /* == 10^11 */
      0xE8D4A51000000000, 0x0000000000000000, /* == 10^12 */
      0x9184E72A00000000, 0x0000000000000000, /* == 10^13 */
      0xB5E620F480000000, 0x0000000000000000, /* == 10^14 */
      0xE35FA931A0000000, 0x0000000000000000, /* == 10^15 */
      0x8E1BC9BF04000000, 0x0000000000000000, /* == 10^16 */
      0xB1A2BC2EC5000000, 0x0000000000000000, /* == 10^17 */
      0xDE0B6B3A76400000, 0x0000000000000000, /* == 10^18 */
      0x8AC7230489E80000, 0x0000000000000000, /* == 10^19 */
      0xAD78EBC5AC620000, 0x0000000000000000, /* == 10^20 */
      0xD8D726B7177A8000, 0x0000000000000000, /* == 10^21 */
      0x878678326EAC9000, 0x0000000000000000, /* == 10^22 */
      0xA968163F0A57B400, 0x0000000000000000, /* == 10^23 */
      0xD3C21BCECCEDA100, 0x0000000000000000, /* == 10^24 */
      0x84595161401484A0, 0x0000000000000000, /* == 10^25 */
      0xA56FA5B99019A5C8, 0x0000000000000000, /* == 10^26 */
      0xCECB8F27F4200F3A, 0x0000000000000000, /* == 10^27 */
      0x813F3978F8940984, 0x4000000000000000, /* == 10^28 */
      0xA18F07D736B90BE5, 0x5000000000000000, /* == 10^29 */
      0xC9F2C9CD04674EDE, 0xA400000000000000, /* == 10^30 */
      0xFC6F7C4045812296, 0x4D00000000000000, /* == 10^31 */
      0x9DC5ADA82B70B59D, 0xF020000000000000, /* == 10^32 */
      0xC5371912364CE305, 0x6C28000000000000, /* == 10^33 */
      0xF684DF56C3E01BC6, 0xC732000000000000, /* == 10^34 */
      0x9A130B963A6C115C, 0x3C7F400000000000, /* == 10^35 */
      0xC097CE7BC90715B3, 0x4B9F100000000000, /* == 10^36 */
      0xF0BDC21ABB48DB20, 0x1E86D40000000000, /* == 10^37 */
      0x96769950B50D88F4, 0x1314448000000000, /* == 10^38 */
      0xBC143FA4E250EB31, 0x17D955A000000000, /* == 10^39 */
      0xEB194F8E1AE525FD, 0x5DCFAB0800000000, /* == 10^40 */
      0x92EFD1B8D0CF37BE, 0x5AA1CAE500000000, /* == 10^41 */
      0xB7ABC627050305AD, 0xF14A3D9E40000000, /* == 10^42 */
      0xE596B7B0C643C719, 0x6D9CCD05D0000000, /* == 10^43 */
      0x8F7E32CE7BEA5C6F, 0xE4820023A2000000, /* == 10^44 */
      0xB35DBF821AE4F38B, 0xDDA2802C8A800000, /* == 10^45 */
      0xE0352F62A19E306E, 0xD50B2037AD200000, /* == 10^46 */
      0x8C213D9DA502DE45, 0x4526F422CC340000, /* == 10^47 */
      0xAF298D050E4395D6, 0x9670B12B7F410000, /* == 10^48 */
      0xDAF3F04651D47B4C, 0x3C0CDD765F114000, /* == 10^49 */
      0x88D8762BF324CD0F, 0xA5880A69FB6AC800, /* == 10^50 */
      0xAB0E93B6EFEE0053, 0x8EEA0D047A457A00, /* == 10^51 */
      0xD5D238A4ABE98068, 0x72A4904598D6D880, /* == 10^52 */
      0x85A36366EB71F041, 0x47A6DA2B7F864750, /* == 10^53 */
      0xA70C3C40A64E6C51, 0x999090B65F67D924, /* == 10^54 */
      0xD0CF4B50CFE20765, 0xFFF4B4E3F741CF6D, /* == 10^55 */
      0x82818F1281ED449F, 0xBFF8F10E7A8921A4, /* ~= 10^56 */
      0xA321F2D7226895C7, 0xAFF72D52192B6A0D, /* ~= 10^57 */
      0xCBEA6F8CEB02BB39, 0x9BF4F8A69F764490, /* ~= 10^58 */
      0xFEE50B7025C36A08, 0x02F236D04753D5B4, /* ~= 10^59 */
      0x9F4F2726179A2245, 0x01D762422C946590, /* ~= 10^60 */
      0xC722F0EF9D80AAD6, 0x424D3AD2B7B97EF5, /* ~= 10^61 */
      0xF8EBAD2B84E0D58B, 0xD2E0898765A7DEB2, /* ~= 10^62 */
      0x9B934C3B330C8577, 0x63CC55F49F88EB2F, /* ~= 10^63 */
      0xC2781F49FFCFA6D5, 0x3CBF6B71C76B25FB, /* ~= 10^64 */
      0xF316271C7FC3908A, 0x8BEF464E3945EF7A, /* ~= 10^65 */
      0x97EDD871CFDA3A56, 0x97758BF0E3CBB5AC, /* ~= 10^66 */
      0xBDE94E8E43D0C8EC, 0x3D52EEED1CBEA317, /* ~= 10^67 */
      0xED63A231D4C4FB27, 0x4CA7AAA863EE4BDD, /* ~= 10^68 */
      0x945E455F24FB1CF8, 0x8FE8CAA93E74EF6A, /* ~= 10^69 */
      0xB975D6B6EE39E436, 0xB3E2FD538E122B44, /* ~= 10^70 */
      0xE7D34C64A9C85D44, 0x60DBBCA87196B616, /* ~= 10^71 */
      0x90E40FBEEA1D3A4A, 0xBC8955E946FE31CD, /* ~= 10^72 */
      0xB51D13AEA4A488DD, 0x6BABAB6398BDBE41, /* ~= 10^73 */
      0xE264589A4DCDAB14, 0xC696963C7EED2DD1, /* ~= 10^74 */
      0x8D7EB76070A08AEC, 0xFC1E1DE5CF543CA2, /* ~= 10^75 */
      0xB0DE65388CC8ADA8, 0x3B25A55F43294BCB, /* ~= 10^76 */
      0xDD15FE86AFFAD912, 0x49EF0EB713F39EBE, /* ~= 10^77 */
      0x8A2DBF142DFCC7AB, 0x6E3569326C784337, /* ~= 10^78 */
      0xACB92ED9397BF996, 0x49C2C37F07965404, /* ~= 10^79 */
      0xD7E77A8F87DAF7FB, 0xDC33745EC97BE906, /* ~= 10^80 */
      0x86F0AC99B4E8DAFD, 0x69A028BB3DED71A3, /* ~= 10^81 */
      0xA8ACD7C0222311BC, 0xC40832EA0D68CE0C, /* ~= 10^82 */
      0xD2D80DB02AABD62B, 0xF50A3FA490C30190, /* ~= 10^83 */
      0x83C7088E1AAB65DB, 0x792667C6DA79E0FA, /* ~= 10^84 */
      0xA4B8CAB1A1563F52, 0x577001B891185938, /* ~= 10^85 */
      0xCDE6FD5E09ABCF26, 0xED4C0226B55E6F86, /* ~= 10^86 */
      0x80B05E5AC60B6178, 0x544F8158315B05B4, /* ~= 10^87 */
      0xA0DC75F1778E39D6, 0x696361AE3DB1C721, /* ~= 10^88 */
      0xC913936DD571C84C, 0x03BC3A19CD1E38E9, /* ~= 10^89 */
      0xFB5878494ACE3A5F, 0x04AB48A04065C723, /* ~= 10^90 */
      0x9D174B2DCEC0E47B, 0x62EB0D64283F9C76, /* ~= 10^91 */
      0xC45D1DF942711D9A, 0x3BA5D0BD324F8394, /* ~= 10^92 */
      0xF5746577930D6500, 0xCA8F44EC7EE36479, /* ~= 10^93 */
      0x9968BF6ABBE85F20, 0x7E998B13CF4E1ECB, /* ~= 10^94 */
      0xBFC2EF456AE276E8, 0x9E3FEDD8C321A67E, /* ~= 10^95 */
      0xEFB3AB16C59B14A2, 0xC5CFE94EF3EA101E, /* ~= 10^96 */
      0x95D04AEE3B80ECE5, 0xBBA1F1D158724A12, /* ~= 10^97 */
      0xBB445DA9CA61281F, 0x2A8A6E45AE8EDC97, /* ~= 10^98 */
      0xEA1575143CF97226, 0xF52D09D71A3293BD, /* ~= 10^99 */
      0x924D692CA61BE758, 0x593C2626705F9C56, /* ~= 10^100 */
      0xB6E0C377CFA2E12E, 0x6F8B2FB00C77836C, /* ~= 10^101 */
      0xE498F455C38B997A, 0x0B6DFB9C0F956447, /* ~= 10^102 */
      0x8EDF98B59A373FEC, 0x4724BD4189BD5EAC, /* ~= 10^103 */
      0xB2977EE300C50FE7, 0x58EDEC91EC2CB657, /* ~= 10^104 */
      0xDF3D5E9BC0F653E1, 0x2F2967B66737E3ED, /* ~= 10^105 */
      0x8B865B215899F46C, 0xBD79E0D20082EE74, /* ~= 10^106 */
      0xAE67F1E9AEC07187, 0xECD8590680A3AA11, /* ~= 10^107 */
      0xDA01EE641A708DE9, 0xE80E6F4820CC9495, /* ~= 10^108 */
      0x884134FE908658B2, 0x3109058D147FDCDD, /* ~= 10^109 */
      0xAA51823E34A7EEDE, 0xBD4B46F0599FD415, /* ~= 10^110 */
      0xD4E5E2CDC1D1EA96, 0x6C9E18AC7007C91A, /* ~= 10^111 */
      0x850FADC09923329E, 0x03E2CF6BC604DDB0, /* ~= 10^112 */
      0xA6539930BF6BFF45, 0x84DB8346B786151C, /* ~= 10^113 */
      0xCFE87F7CEF46FF16, 0xE612641865679A63, /* ~= 10^114 */
      0x81F14FAE158C5F6E, 0x4FCB7E8F3F60C07E, /* ~= 10^115 */
      0xA26DA3999AEF7749, 0xE3BE5E330F38F09D, /* ~= 10^116 */
      0xCB090C8001AB551C, 0x5CADF5BFD3072CC5, /* ~= 10^117 */
      0xFDCB4FA002162A63, 0x73D9732FC7C8F7F6, /* ~= 10^118 */
      0x9E9F11C4014DDA7E, 0x2867E7FDDCDD9AFA, /* ~= 10^119 */
      0xC646D63501A1511D, 0xB281E1FD541501B8, /* ~= 10^120 */
      0xF7D88BC24209A565, 0x1F225A7CA91A4226, /* ~= 10^121 */
      0x9AE757596946075F, 0x3375788DE9B06958, /* ~= 10^122 */
      0xC1A12D2FC3978937, 0x0052D6B1641C83AE, /* ~= 10^123 */
      0xF209787BB47D6B84, 0xC0678C5DBD23A49A, /* ~= 10^124 */
      0x9745EB4D50CE6332, 0xF840B7BA963646E0, /* ~= 10^125 */
      0xBD176620A501FBFF, 0xB650E5A93BC3D898, /* ~= 10^126 */
      0xEC5D3FA8CE427AFF, 0xA3E51F138AB4CEBE, /* ~= 10^127 */
      0x93BA47C980E98CDF, 0xC66F336C36B10137, /* ~= 10^128 */
      0xB8A8D9BBE123F017, 0xB80B0047445D4184, /* ~= 10^129 */
      0xE6D3102AD96CEC1D, 0xA60DC059157491E5, /* ~= 10^130 */
      0x9043EA1AC7E41392, 0x87C89837AD68DB2F, /* ~= 10^131 */
      0xB454E4A179DD1877, 0x29BABE4598C311FB, /* ~= 10^132 */
      0xE16A1DC9D8545E94, 0xF4296DD6FEF3D67A, /* ~= 10^133 */
      0x8CE2529E2734BB1D, 0x1899E4A65F58660C, /* ~= 10^134 */
      0xB01AE745B101E9E4, 0x5EC05DCFF72E7F8F, /* ~= 10^135 */
      0xDC21A1171D42645D, 0x76707543F4FA1F73, /* ~= 10^136 */
      0x899504AE72497EBA, 0x6A06494A791C53A8, /* ~= 10^137 */
      0xABFA45DA0EDBDE69, 0x0487DB9D17636892, /* ~= 10^138 */
      0xD6F8D7509292D603, 0x45A9D2845D3C42B6, /* ~= 10^139 */
      0x865B86925B9BC5C2, 0x0B8A2392BA45A9B2, /* ~= 10^140 */
      0xA7F26836F282B732, 0x8E6CAC7768D7141E, /* ~= 10^141 */
      0xD1EF0244AF2364FF, 0x3207D795430CD926, /* ~= 10^142 */
      0x8335616AED761F1F, 0x7F44E6BD49E807B8, /* ~= 10^143 */
      0xA402B9C5A8D3A6E7, 0x5F16206C9C6209A6, /* ~= 10^144 */
      0xCD036837130890A1, 0x36DBA887C37A8C0F, /* ~= 10^145 */
      0x802221226BE55A64, 0xC2494954DA2C9789, /* ~= 10^146 */
      0xA02AA96B06DEB0FD, 0xF2DB9BAA10B7BD6C, /* ~= 10^147 */
      0xC83553C5C8965D3D, 0x6F92829494E5ACC7, /* ~= 10^148 */
      0xFA42A8B73ABBF48C, 0xCB772339BA1F17F9, /* ~= 10^149 */
      0x9C69A97284B578D7, 0xFF2A760414536EFB, /* ~= 10^150 */
      0xC38413CF25E2D70D, 0xFEF5138519684ABA, /* ~= 10^151 */
      0xF46518C2EF5B8CD1, 0x7EB258665FC25D69, /* ~= 10^152 */
      0x98BF2F79D5993802, 0xEF2F773FFBD97A61, /* ~= 10^153 */
      0xBEEEFB584AFF8603, 0xAAFB550FFACFD8FA, /* ~= 10^154 */
      0xEEAABA2E5DBF6784, 0x95BA2A53F983CF38, /* ~= 10^155 */
      0x952AB45CFA97A0B2, 0xDD945A747BF26183, /* ~= 10^156 */
      0xBA756174393D88DF, 0x94F971119AEEF9E4, /* ~= 10^157 */
      0xE912B9D1478CEB17, 0x7A37CD5601AAB85D, /* ~= 10^158 */
      0x91ABB422CCB812EE, 0xAC62E055C10AB33A, /* ~= 10^159 */
      0xB616A12B7FE617AA, 0x577B986B314D6009, /* ~= 10^160 */
      0xE39C49765FDF9D94, 0xED5A7E85FDA0B80B, /* ~= 10^161 */
      0x8E41ADE9FBEBC27D, 0x14588F13BE847307, /* ~= 10^162 */
      0xB1D219647AE6B31C, 0x596EB2D8AE258FC8, /* ~= 10^163 */
      0xDE469FBD99A05FE3, 0x6FCA5F8ED9AEF3BB, /* ~= 10^164 */
      0x8AEC23D680043BEE, 0x25DE7BB9480D5854, /* ~= 10^165 */
      0xADA72CCC20054AE9, 0xAF561AA79A10AE6A, /* ~= 10^166 */
      0xD910F7FF28069DA4, 0x1B2BA1518094DA04, /* ~= 10^167 */
      0x87AA9AFF79042286, 0x90FB44D2F05D0842, /* ~= 10^168 */
      0xA99541BF57452B28, 0x353A1607AC744A53, /* ~= 10^169 */
      0xD3FA922F2D1675F2, 0x42889B8997915CE8, /* ~= 10^170 */
      0x847C9B5D7C2E09B7, 0x69956135FEBADA11, /* ~= 10^171 */
      0xA59BC234DB398C25, 0x43FAB9837E699095, /* ~= 10^172 */
      0xCF02B2C21207EF2E, 0x94F967E45E03F4BB, /* ~= 10^173 */
      0x8161AFB94B44F57D, 0x1D1BE0EEBAC278F5, /* ~= 10^174 */
      0xA1BA1BA79E1632DC, 0x6462D92A69731732, /* ~= 10^175 */
      0xCA28A291859BBF93, 0x7D7B8F7503CFDCFE, /* ~= 10^176 */
      0xFCB2CB35E702AF78, 0x5CDA735244C3D43E, /* ~= 10^177 */
      0x9DEFBF01B061ADAB, 0x3A0888136AFA64A7, /* ~= 10^178 */
      0xC56BAEC21C7A1916, 0x088AAA1845B8FDD0, /* ~= 10^179 */
      0xF6C69A72A3989F5B, 0x8AAD549E57273D45, /* ~= 10^180 */
      0x9A3C2087A63F6399, 0x36AC54E2F678864B, /* ~= 10^181 */
      0xC0CB28A98FCF3C7F, 0x84576A1BB416A7DD, /* ~= 10^182 */
      0xF0FDF2D3F3C30B9F, 0x656D44A2A11C51D5, /* ~= 10^183 */
      0x969EB7C47859E743, 0x9F644AE5A4B1B325, /* ~= 10^184 */
      0xBC4665B596706114, 0x873D5D9F0DDE1FEE, /* ~= 10^185 */
      0xEB57FF22FC0C7959, 0xA90CB506D155A7EA, /* ~= 10^186 */
      0x9316FF75DD87CBD8, 0x09A7F12442D588F2, /* ~= 10^187 */
      0xB7DCBF5354E9BECE, 0x0C11ED6D538AEB2F, /* ~= 10^188 */
      0xE5D3EF282A242E81, 0x8F1668C8A86DA5FA, /* ~= 10^189 */
      0x8FA475791A569D10, 0xF96E017D694487BC, /* ~= 10^190 */
      0xB38D92D760EC4455, 0x37C981DCC395A9AC, /* ~= 10^191 */
      0xE070F78D3927556A, 0x85BBE253F47B1417, /* ~= 10^192 */
      0x8C469AB843B89562, 0x93956D7478CCEC8E, /* ~= 10^193 */
      0xAF58416654A6BABB, 0x387AC8D1970027B2, /* ~= 10^194 */
      0xDB2E51BFE9D0696A, 0x06997B05FCC0319E, /* ~= 10^195 */
      0x88FCF317F22241E2, 0x441FECE3BDF81F03, /* ~= 10^196 */
      0xAB3C2FDDEEAAD25A, 0xD527E81CAD7626C3, /* ~= 10^197 */
      0xD60B3BD56A5586F1, 0x8A71E223D8D3B074, /* ~= 10^198 */
      0x85C7056562757456, 0xF6872D5667844E49, /* ~= 10^199 */
      0xA738C6BEBB12D16C, 0xB428F8AC016561DB, /* ~= 10^200 */
      0xD106F86E69D785C7, 0xE13336D701BEBA52, /* ~= 10^201 */
      0x82A45B450226B39C, 0xECC0024661173473, /* ~= 10^202 */
      0xA34D721642B06084, 0x27F002D7F95D0190, /* ~= 10^203 */
      0xCC20CE9BD35C78A5, 0x31EC038DF7B441F4, /* ~= 10^204 */
      0xFF290242C83396CE, 0x7E67047175A15271, /* ~= 10^205 */
      0x9F79A169BD203E41, 0x0F0062C6E984D386, /* ~= 10^206 */
      0xC75809C42C684DD1, 0x52C07B78A3E60868, /* ~= 10^207 */
      0xF92E0C3537826145, 0xA7709A56CCDF8A82, /* ~= 10^208 */
      0x9BBCC7A142B17CCB, 0x88A66076400BB691, /* ~= 10^209 */
      0xC2ABF989935DDBFE, 0x6ACFF893D00EA435, /* ~= 10^210 */
      0xF356F7EBF83552FE, 0x0583F6B8C4124D43, /* ~= 10^211 */
      0x98165AF37B2153DE, 0xC3727A337A8B704A, /* ~= 10^212 */
      0xBE1BF1B059E9A8D6, 0x744F18C0592E4C5C, /* ~= 10^213 */
      0xEDA2EE1C7064130C, 0x1162DEF06F79DF73, /* ~= 10^214 */
      0x9485D4D1C63E8BE7, 0x8ADDCB5645AC2BA8, /* ~= 10^215 */
      0xB9A74A0637CE2EE1, 0x6D953E2BD7173692, /* ~= 10^216 */
      0xE8111C87C5C1BA99, 0xC8FA8DB6CCDD0437, /* ~= 10^217 */
      0x910AB1D4DB9914A0, 0x1D9C9892400A22A2, /* ~= 10^218 */
      0xB54D5E4A127F59C8, 0x2503BEB6D00CAB4B, /* ~= 10^219 */
      0xE2A0B5DC971F303A, 0x2E44AE64840FD61D, /* ~= 10^220 */
      0x8DA471A9DE737E24, 0x5CEAECFED289E5D2, /* ~= 10^221 */
      0xB10D8E1456105DAD, 0x7425A83E872C5F47, /* ~= 10^222 */
      0xDD50F1996B947518, 0xD12F124E28F77719, /* ~= 10^223 */
      0x8A5296FFE33CC92F, 0x82BD6B70D99AAA6F, /* ~= 10^224 */
      0xACE73CBFDC0BFB7B, 0x636CC64D1001550B, /* ~= 10^225 */
      0xD8210BEFD30EFA5A, 0x3C47F7E05401AA4E, /* ~= 10^226 */
      0x8714A775E3E95C78, 0x65ACFAEC34810A71, /* ~= 10^227 */
      0xA8D9D1535CE3B396, 0x7F1839A741A14D0D, /* ~= 10^228 */
      0xD31045A8341CA07C, 0x1EDE48111209A050, /* ~= 10^229 */
      0x83EA2B892091E44D, 0x934AED0AAB460432, /* ~= 10^230 */
      0xA4E4B66B68B65D60, 0xF81DA84D5617853F, /* ~= 10^231 */
      0xCE1DE40642E3F4B9, 0x36251260AB9D668E, /* ~= 10^232 */
      0x80D2AE83E9CE78F3, 0xC1D72B7C6B426019, /* ~= 10^233 */
      0xA1075A24E4421730, 0xB24CF65B8612F81F, /* ~= 10^234 */
      0xC94930AE1D529CFC, 0xDEE033F26797B627, /* ~= 10^235 */
      0xFB9B7CD9A4A7443C, 0x169840EF017DA3B1, /* ~= 10^236 */
      0x9D412E0806E88AA5, 0x8E1F289560EE864E, /* ~= 10^237 */
      0xC491798A08A2AD4E, 0xF1A6F2BAB92A27E2, /* ~= 10^238 */
      0xF5B5D7EC8ACB58A2, 0xAE10AF696774B1DB, /* ~= 10^239 */
      0x9991A6F3D6BF1765, 0xACCA6DA1E0A8EF29, /* ~= 10^240 */
      0xBFF610B0CC6EDD3F, 0x17FD090A58D32AF3, /* ~= 10^241 */
      0xEFF394DCFF8A948E, 0xDDFC4B4CEF07F5B0, /* ~= 10^242 */
      0x95F83D0A1FB69CD9, 0x4ABDAF101564F98E, /* ~= 10^243 */
      0xBB764C4CA7A4440F, 0x9D6D1AD41ABE37F1, /* ~= 10^244 */
      0xEA53DF5FD18D5513, 0x84C86189216DC5ED, /* ~= 10^245 */
      0x92746B9BE2F8552C, 0x32FD3CF5B4E49BB4, /* ~= 10^246 */
      0xB7118682DBB66A77, 0x3FBC8C33221DC2A1, /* ~= 10^247 */
      0xE4D5E82392A40515, 0x0FABAF3FEAA5334A, /* ~= 10^248 */
      0x8F05B1163BA6832D, 0x29CB4D87F2A7400E, /* ~= 10^249 */
      0xB2C71D5BCA9023F8, 0x743E20E9EF511012, /* ~= 10^250 */
      0xDF78E4B2BD342CF6, 0x914DA9246B255416, /* ~= 10^251 */
      0x8BAB8EEFB6409C1A, 0x1AD089B6C2F7548E, /* ~= 10^252 */
      0xAE9672ABA3D0C320, 0xA184AC2473B529B1, /* ~= 10^253 */
      0xDA3C0F568CC4F3E8, 0xC9E5D72D90A2741E, /* ~= 10^254 */
      0x8865899617FB1871, 0x7E2FA67C7A658892, /* ~= 10^255 */
      0xAA7EEBFB9DF9DE8D, 0xDDBB901B98FEEAB7, /* ~= 10^256 */
      0xD51EA6FA85785631, 0x552A74227F3EA565, /* ~= 10^257 */
      0x8533285C936B35DE, 0xD53A88958F87275F, /* ~= 10^258 */
      0xA67FF273B8460356, 0x8A892ABAF368F137, /* ~= 10^259 */
      0xD01FEF10A657842C, 0x2D2B7569B0432D85, /* ~= 10^260 */
      0x8213F56A67F6B29B, 0x9C3B29620E29FC73, /* ~= 10^261 */
      0xA298F2C501F45F42, 0x8349F3BA91B47B8F, /* ~= 10^262 */
      0xCB3F2F7642717713, 0x241C70A936219A73, /* ~= 10^263 */
      0xFE0EFB53D30DD4D7, 0xED238CD383AA0110, /* ~= 10^264 */
      0x9EC95D1463E8A506, 0xF4363804324A40AA, /* ~= 10^265 */
      0xC67BB4597CE2CE48, 0xB143C6053EDCD0D5, /* ~= 10^266 */
      0xF81AA16FDC1B81DA, 0xDD94B7868E94050A, /* ~= 10^267 */
      0x9B10A4E5E9913128, 0xCA7CF2B4191C8326, /* ~= 10^268 */
      0xC1D4CE1F63F57D72, 0xFD1C2F611F63A3F0, /* ~= 10^269 */
      0xF24A01A73CF2DCCF, 0xBC633B39673C8CEC, /* ~= 10^270 */
      0x976E41088617CA01, 0xD5BE0503E085D813, /* ~= 10^271 */
      0xBD49D14AA79DBC82, 0x4B2D8644D8A74E18, /* ~= 10^272 */
      0xEC9C459D51852BA2, 0xDDF8E7D60ED1219E, /* ~= 10^273 */
      0x93E1AB8252F33B45, 0xCABB90E5C942B503, /* ~= 10^274 */
      0xB8DA1662E7B00A17, 0x3D6A751F3B936243, /* ~= 10^275 */
      0xE7109BFBA19C0C9D, 0x0CC512670A783AD4, /* ~= 10^276 */
      0x906A617D450187E2, 0x27FB2B80668B24C5, /* ~= 10^277 */
      0xB484F9DC9641E9DA, 0xB1F9F660802DEDF6, /* ~= 10^278 */
      0xE1A63853BBD26451, 0x5E7873F8A0396973, /* ~= 10^279 */
      0x8D07E33455637EB2, 0xDB0B487B6423E1E8, /* ~= 10^280 */
      0xB049DC016ABC5E5F, 0x91CE1A9A3D2CDA62, /* ~= 10^281 */
      0xDC5C5301C56B75F7, 0x7641A140CC7810FB, /* ~= 10^282 */
      0x89B9B3E11B6329BA, 0xA9E904C87FCB0A9D, /* ~= 10^283 */
      0xAC2820D9623BF429, 0x546345FA9FBDCD44, /* ~= 10^284 */
      0xD732290FBACAF133, 0xA97C177947AD4095, /* ~= 10^285 */
      0x867F59A9D4BED6C0, 0x49ED8EABCCCC485D, /* ~= 10^286 */
      0xA81F301449EE8C70, 0x5C68F256BFFF5A74, /* ~= 10^287 */
      0xD226FC195C6A2F8C, 0x73832EEC6FFF3111, /* ~= 10^288 */
      0x83585D8FD9C25DB7, 0xC831FD53C5FF7EAB, /* ~= 10^289 */
      0xA42E74F3D032F525, 0xBA3E7CA8B77F5E55, /* ~= 10^290 */
      0xCD3A1230C43FB26F, 0x28CE1BD2E55F35EB, /* ~= 10^291 */
      0x80444B5E7AA7CF85, 0x7980D163CF5B81B3, /* ~= 10^292 */
      0xA0555E361951C366, 0xD7E105BCC332621F, /* ~= 10^293 */
      0xC86AB5C39FA63440, 0x8DD9472BF3FEFAA7, /* ~= 10^294 */
      0xFA856334878FC150, 0xB14F98F6F0FEB951, /* ~= 10^295 */
      0x9C935E00D4B9D8D2, 0x6ED1BF9A569F33D3, /* ~= 10^296 */
      0xC3B8358109E84F07, 0x0A862F80EC4700C8, /* ~= 10^297 */
      0xF4A642E14C6262C8, 0xCD27BB612758C0FA, /* ~= 10^298 */
      0x98E7E9CCCFBD7DBD, 0x8038D51CB897789C, /* ~= 10^299 */
      0xBF21E44003ACDD2C, 0xE0470A63E6BD56C3, /* ~= 10^300 */
      0xEEEA5D5004981478, 0x1858CCFCE06CAC74, /* ~= 10^301 */
      0x95527A5202DF0CCB, 0x0F37801E0C43EBC8, /* ~= 10^302 */
      0xBAA718E68396CFFD, 0xD30560258F54E6BA, /* ~= 10^303 */
      0xE950DF20247C83FD, 0x47C6B82EF32A2069, /* ~= 10^304 */
      0x91D28B7416CDD27E, 0x4CDC331D57FA5441, /* ~= 10^305 */
      0xB6472E511C81471D, 0xE0133FE4ADF8E952, /* ~= 10^306 */
      0xE3D8F9E563A198E5, 0x58180FDDD97723A6, /* ~= 10^307 */
      0x8E679C2F5E44FF8F, 0x570F09EAA7EA7648, /* ~= 10^308 */
      0xB201833B35D63F73, 0x2CD2CC6551E513DA, /* ~= 10^309 */
      0xDE81E40A034BCF4F, 0xF8077F7EA65E58D1, /* ~= 10^310 */
      0x8B112E86420F6191, 0xFB04AFAF27FAF782, /* ~= 10^311 */
      0xADD57A27D29339F6, 0x79C5DB9AF1F9B563, /* ~= 10^312 */
      0xD94AD8B1C7380874, 0x18375281AE7822BC, /* ~= 10^313 */
      0x87CEC76F1C830548, 0x8F2293910D0B15B5, /* ~= 10^314 */
      0xA9C2794AE3A3C69A, 0xB2EB3875504DDB22, /* ~= 10^315 */
      0xD433179D9C8CB841, 0x5FA60692A46151EB, /* ~= 10^316 */
      0x849FEEC281D7F328, 0xDBC7C41BA6BCD333, /* ~= 10^317 */
      0xA5C7EA73224DEFF3, 0x12B9B522906C0800, /* ~= 10^318 */
      0xCF39E50FEAE16BEF, 0xD768226B34870A00, /* ~= 10^319 */
      0x81842F29F2CCE375, 0xE6A1158300D46640, /* ~= 10^320 */
      0xA1E53AF46F801C53, 0x60495AE3C1097FD0, /* ~= 10^321 */
      0xCA5E89B18B602368, 0x385BB19CB14BDFC4, /* ~= 10^322 */
      0xFCF62C1DEE382C42, 0x46729E03DD9ED7B5, /* ~= 10^323 */
      0x9E19DB92B4E31BA9, 0x6C07A2C26A8346D1 /* ~= 10^324 */
   };

   /**
    Get the cached pow10 value from pow10_sig_table.
    @param exp10 The exponent of pow(10, e). This value must in range
                 POW10_SIG_TABLE_MIN_EXP to POW10_SIG_TABLE_MAX_EXP.
    @param hi    The highest 64 bits of pow(10, e).
    @param lo    The lower 64 bits after `hi`.
    */
   

   inline void pow10_table_get_sig_128(const int32_t exp10, uint64_t hilo[2]) noexcept
   {
      const int32_t idx = exp10 - (POW10_SIG_TABLE_128_MIN_EXP);
      std::memcpy(hilo, pow10_sig_table_128 + idx * 2, 16);
   }

   /**
    Convert double number from binary to decimal.
    The output significand is shortest decimal but may have trailing zeros.

    This function use the Schubfach algorithm:
    Raffaello Giulietti, The Schubfach way to render doubles, 2020.
    https://drive.google.com/open?id=1luHhyQF9zKlM8yJ1nebU0OgVYhfC6CBN
    https://github.com/abolz/Drachennest

    See also:
    Dragonbox: A New Floating-Point Binary-to-Decimal Conversion Algorithm, 2020.
    https://github.com/jk-jeon/dragonbox/blob/master/other_files/Dragonbox.pdf
    https://github.com/jk-jeon/dragonbox

    @param sig_raw The raw value of significand in IEEE 754 format.
    @param exp_raw The raw value of exponent in IEEE 754 format.
    @param sig_bin The decoded value of significand in binary.
    @param exp_bin The decoded value of exponent in binary.
    @param sig_dec The output value of significand in decimal.
    @param exp_dec The output value of exponent in decimal.
    @warning The input double number should not be 0, inf, nan.
    */
   inline void f64_bin_to_dec(uint64_t sig_raw, int32_t exp_raw, uint64_t sig_bin, int32_t exp_bin, uint64_t* sig_dec,
                              int32_t* exp_dec) noexcept
   {
      uint64_t sp, mid;

      const bool is_even = !(sig_bin & 1);
      const bool lower_bound_closer = (sig_raw == 0 && exp_raw > 1);

      const uint64_t cb = 4 * sig_bin;
      const uint64_t cbl = cb - 2 + lower_bound_closer;
      const uint64_t cbr = cb + 2;

      /* exp_bin: [-1074, 971]                                                  */
      /* k = lower_bound_closer ? floor(log10(pow(2, exp_bin)))                 */
      /*                        : floor(log10(pow(2, exp_bin) * 3.0 / 4.0))     */
      /*   = lower_bound_closer ? floor(exp_bin * log10(2))                     */
      /*                        : floor(exp_bin * log10(2) + log10(3.0 / 4.0))  */
      const int32_t k = (exp_bin * 315653 - (lower_bound_closer ? 131237 : 0)) >> 20;

      /* k: [-324, 292]                                                         */
      /* h = exp_bin + floor(log2(pow(10, e)))                                  */
      /*   = exp_bin + floor(log2(10) * e)                                      */
      const int32_t exp10 = -k;
      const int32_t h = exp_bin + ((exp10 * 217707) >> 16) + 1;

      uint64_t pow10hilo[2];
      pow10_table_get_sig_128(exp10, pow10hilo);
      const uint64_t& pow10hi = pow10hilo[0];
      uint64_t& pow10lo = pow10hilo[1];
      pow10lo += (exp10 < POW10_SIG_TABLE_128_MIN_EXACT_EXP || exp10 > POW10_SIG_TABLE_128_MAX_EXACT_EXP);
      const uint64_t vbl = round_to_odd(pow10hi, pow10lo, cbl << h);
      const uint64_t vb = round_to_odd(pow10hi, pow10lo, cb << h);
      const uint64_t vbr = round_to_odd(pow10hi, pow10lo, cbr << h);

      const uint64_t lower = vbl + !is_even;
      const uint64_t upper = vbr - !is_even;

      bool u_inside, w_inside;

      const uint64_t s = vb / 4;
      if (s >= 10) {
         sp = s / 10;
         u_inside = (lower <= 40 * sp);
         w_inside = (upper >= 40 * sp + 40);
         if (u_inside != w_inside) {
            *sig_dec = sp + w_inside;
            *exp_dec = k + 1;
            return;
         }
      }

      u_inside = (lower <= 4 * s);
      w_inside = (upper >= 4 * s + 4);

      mid = 4 * s + 2;
      const bool round_up = (vb > mid) || (vb == mid && (s & 1) != 0);

      *sig_dec = s + ((u_inside != w_inside) ? w_inside : round_up);
      *exp_dec = k;
   }

   /** Trailing zero count table for number 0 to 99.
    (generate with misc/make_tables.c) */
   inline constexpr uint8_t dec_trailing_zero_table[] = {
      2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};

   /**
    Write an unsigned integer with a length of 15 to 17 with trailing zero trimmed.
    These digits are named as "aabbccddeeffgghhii" here.
    For example, input 1234567890123000, output "1234567890123".
    */
   inline auto* write_u64_len_15_to_17_trim(auto* buf, uint64_t sig) noexcept
   {
      uint32_t tz1, tz2, tz; /* trailing zero */

      uint32_t abbccddee = uint32_t(sig / 100000000);
      uint32_t ffgghhii = uint32_t(sig - uint64_t(abbccddee) * 100000000);
      uint32_t abbcc = abbccddee / 10000; /* (abbccddee / 10000) */
      uint32_t ddee = abbccddee - abbcc * 10000; /* (abbccddee % 10000) */
      uint32_t abb = uint32_t((uint64_t(abbcc) * 167773) >> 24); /* (abbcc / 100) */
      uint32_t a = (abb * 41) >> 12; /* (abb / 100) */
      uint32_t bb = abb - a * 100; /* (abb % 100) */
      uint32_t cc = abbcc - abb * 100; /* (abbcc % 100) */

      /* write abbcc */
      buf[0] = uint8_t(a + '0');
      buf += a > 0;
      bool lz = bb < 10 && a == 0; /* leading zero */
      std::memcpy(buf, char_table + (bb * 2 + lz), 2);
      auto* const rest = buf + 2 - lz; // never a pointer in front of the buffer
      std::memcpy(rest, char_table + 2 * cc, 2);

      if (ffgghhii) {
         uint32_t dd = (ddee * 5243) >> 19; /* (ddee / 100) */
         uint32_t ee = ddee - dd * 100; /* (ddee % 100) */
         uint32_t ffgg = uint32_t((uint64_t(ffgghhii) * 109951163) >> 40); /* (val / 10000) */
         uint32_t hhii = ffgghhii - ffgg * 10000; /* (val % 10000) */
         uint32_t ff = (ffgg * 5243) >> 19; /* (ffgg / 100) */
         uint32_t gg = ffgg - ff * 100; /* (ffgg % 100) */
         std::memcpy(rest + 2, char_table + 2 * dd, 2);
         std::memcpy(rest + 4, char_table + 2 * ee, 2);
         std::memcpy(rest + 6, char_table + 2 * ff, 2);
         std::memcpy(rest + 8, char_table + 2 * gg, 2);
         if (hhii) {
            uint32_t hh = (hhii * 5243) >> 19; /* (hhii / 100) */
            uint32_t ii = hhii - hh * 100; /* (hhii % 100) */
            std::memcpy(rest + 10, char_table + 2 * hh, 2);
            std::memcpy(rest + 12, char_table + 2 * ii, 2);
            tz1 = dec_trailing_zero_table[hh];
            tz2 = dec_trailing_zero_table[ii];
            tz = ii ? tz2 : (tz1 + 2);
            return rest + 14 - tz;
         }
         else {
            tz1 = dec_trailing_zero_table[ff];
            tz2 = dec_trailing_zero_table[gg];
            tz = gg ? tz2 : (tz1 + 2);
            return rest + 10 - tz;
         }
      }
      else {
         if (ddee) {
            uint32_t dd = (ddee * 5243) >> 19; /* (ddee / 100) */
            uint32_t ee = ddee - dd * 100; /* (ddee % 100) */
            std::memcpy(rest + 2, char_table + 2 * dd, 2);
            std::memcpy(rest + 4, char_table + 2 * ee, 2);
            tz1 = dec_trailing_zero_table[dd];
            tz2 = dec_trailing_zero_table[ee];
            tz = ee ? tz2 : (tz1 + 2);
            return rest + 6 - tz;
         }
         else {
            tz1 = dec_trailing_zero_table[bb];
            tz2 = dec_trailing_zero_table[cc];
            tz = cc ? tz2 : (tz1 + tz2);
            return rest + 2 - tz;
         }
      }
   }

   consteval uint32_t numbits(uint32_t x) noexcept { return x < 2 ? x : 1 + numbits(x >> 1); }

   // Eight decimal digits as characters, most significant first in memory.
   QBUEM_INLINE uint64_t eight_digits(uint32_t v) noexcept
   {
      const uint64_t hi = v / 10000;
      const uint64_t a = hi | (uint64_t(v - uint32_t(hi) * 10000) << 32);
      const uint64_t b = ((a * 10486) >> 20) & 0x0000007F0000007FULL; // hundreds
      const uint64_t c = b | ((a - b * 100) << 16);
      const uint64_t d = ((c * 103) >> 10) & 0x000F000F000F000FULL; // tens
      return (d | ((c - d * 10) << 8)) + 0x3030303030303030ULL;
   }

   // For val = sig * 2^-n: 10^e * 2^(62-n), with e chosen so that sig * 2^-n * 10^e has 15
   // or 16 digits; 10^e; 10^(16-e), or 1; min(e, 16) and what e has beyond that.
   struct F64Scale { uint64_t mul, pow, pad; uint8_t places, zeros; };
   inline constexpr auto kF64Scale = [] {
      std::array<F64Scale, 67> t{};
      for (int n = 1; n <= 66; ++n) {
         const int e = -((-n * 315653) >> 20) - 1; // 0..19
         uint64_t pow = 1, pad = 1;
         for (int i = 0; i < e; ++i) pow *= 10;
         for (int i = e; i < 16; ++i) pad *= 10;
         t[size_t(n)] = {n <= 62 ? pow << (62 - n) : pow >> (n - 62), pow, pad,
                         uint8_t(e < 16 ? e : 16), uint8_t(e < 16 ? 0 : e - 16)};
      }
      return t;
   }();

   // The usual magnitudes, with the text to_chars below would give; nullptr for the
   // rest. |val| is not negative. Writes up to 34 bytes.
   inline char* f64_to_chars_common(char* buf, double val) noexcept
   {
      if (val < 9007199254740992.0) { // 2^53
         const uint64_t i = uint64_t(int64_t(val));
         if (double(int64_t(i)) == val) return to_chars(buf, i);
         // Up to four decimals. No two decimals of at most 15 digits share a double, so
         // one that converts back is the shortest.
         const double scaled = val * 1e4;
         if (scaled < 999999999999999.0) {
            const uint64_t m = uint64_t(int64_t(scaled + 0.5));
            if (double(int64_t(m)) / 1e4 == val) {
               const uint32_t frac = uint32_t(m % 10000);
               char* const dot = to_chars(buf, m / 10000);
               const uint32_t hi = frac / 100, lo = frac - hi * 100;
               *dot = '.';
               std::memcpy(dot + 1, char_table + 2 * hi, 2);
               std::memcpy(dot + 3, char_table + 2 * lo, 2);
               return dot + 5 - (lo ? dec_trailing_zero_table[lo] : 2 + dec_trailing_zero_table[hi]);
            }
         }
      }
      uint64_t raw;
      std::memcpy(&raw, &val, sizeof raw);
      const uint64_t sig_raw = raw & ((1ULL << 52) - 1);
      const int32_t exp_raw = int32_t(raw >> 52);
      // 2^-14 .. 2^52: no exponent in the text, and a normal number.
      if (exp_raw < 1023 - 14 || exp_raw >= 1023 + 52 || sig_raw == 0) return nullptr;

      // val = sig_bin * 2^-n with n in 1..66. Scaled by 10^e it has 15 or 16 digits in
      // front of the point. e is at most 19, so one multiplication gives the product
      // exactly: |whole| + frac / 2^64. (Splitting off the last digit like this is an
      // idea of zmij, https://github.com/vitaut/zmij; so is the test below.)
      const F64Scale& k = kF64Scale[size_t(1075 - exp_raw)];
      const uint64_t sig_bin = sig_raw | (1ULL << 52);
      uint64_t whole, frac;
      u128_mul(sig_bin << 2, k.mul, &whole, &frac);
      // Everything nearer than half a unit in the last place reads as |val|, and exactly
      // half does if sig_bin is even. An integer in there is the shortest text; if there is
      // none, the nearest text with one more digit is. No branches: it cannot be predicted.
      const uint64_t half = k.mul << 1, odd = sig_bin & 1;
      const bool up = frac > 0 - half - !odd, down = frac < half + !odd;
      uint64_t last, rest;
      u128_mul(frac, 10, &last, &rest);
      last += rest + (last & 1) > (1ULL << 63) || rest + (last & 1) < rest;
      last = (up | down) ? 0 : last;
      whole += up;
      // The integer part, then sixteen digits, then the last one.
      const uint64_t in = uint64_t(int64_t(val));
      char* dot = buf;
      if (in < 10) *dot++ = char('0' + in);
      else dot = to_chars(buf, in);
      std::memcpy(dot, ".000", 4);
      const uint64_t digits = (whole - in * k.pow) * k.pad;
      const uint32_t top = uint32_t(digits / 100000000);
      const uint32_t low = uint32_t(digits - uint64_t(top) * 100000000);
      char* const text = dot + 1 + k.zeros;
      const int32_t places = k.places;
#if defined(QBUEM_ARCH_ARM64) && QBUEM_HAS_NEON
      const uint8x16_t t = sixteen_digits(top, low);
      vst1q_u8(reinterpret_cast<uint8_t*>(text), t);
      const uint64_t used = vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(
                                vreinterpretq_u16_u8(vcgtq_u8(t, vdupq_n_u8('0'))), 4)), 0);
      const int32_t count = 16 - int32_t(QBUEM_CLZ(used | 1) >> 2);
#elif defined(QBUEM_ARCH_X86_64)
      const __m128i t = sixteen_digits(top, low);
      _mm_storeu_si128(reinterpret_cast<__m128i*>(text), t);
      const uint32_t used = uint32_t(_mm_movemask_epi8(_mm_cmpgt_epi8(t, _mm_set1_epi8('0'))));
      const int32_t count = 64 - int32_t(QBUEM_CLZ(uint64_t(used) | 1));
#else
      constexpr uint64_t kZeros = 0x3030303030303030ULL;
      const uint64_t w1 = eight_digits(top), w2 = eight_digits(low);
      std::memcpy(text, &w1, 8);
      std::memcpy(text + 8, &w2, 8);
      const int32_t count = w2 != kZeros ? 16 - int32_t(QBUEM_CLZ(w2 ^ kZeros) >> 3)
                                         : 8 - int32_t(QBUEM_CLZ((w1 ^ kZeros) | 1) >> 3);
#endif
      text[places] = char('0' + last);
      return text + (last ? places + 1 : count);
   }

   template <std::floating_point T>
   inline auto* to_chars(auto* buffer, T val) noexcept
   {
      if constexpr (std::is_same_v<T, double> && std::is_same_v<decltype(buffer), char*>) {
         uint64_t bits;
         std::memcpy(&bits, &val, sizeof bits);
         *buffer = '-';
         char* const digits = buffer + (bits >> 63);
         bits &= ~0ULL >> 1;
         std::memcpy(&val, &bits, sizeof bits);
         if (char* const end = f64_to_chars_common(digits, val)) [[likely]] return end;
         // The general way below also writes the sign.
         bits |= uint64_t(digits != buffer) << 63;
         std::memcpy(&val, &bits, sizeof bits);
      }
      static_assert(std::numeric_limits<T>::is_iec559);
      static_assert(std::numeric_limits<T>::radix == 2);
      static_assert(std::is_same_v<float, T> || std::is_same_v<double, T>);
      static_assert(sizeof(float) == 4 && sizeof(double) == 8);
      using Raw = std::conditional_t<std::is_same_v<float, T>, uint32_t, uint64_t>;

      Raw raw;
      std::memcpy(&raw, &val, sizeof(T));

      /* decode from raw bytes from IEEE-754 double format. */
      constexpr uint32_t exponent_bits =
         numbits(std::numeric_limits<T>::max_exponent - std::numeric_limits<T>::min_exponent + 1);
      constexpr Raw sig_mask = Raw(-1) >> (exponent_bits + 1);
      bool sign = (raw >> (sizeof(T) * 8 - 1));
      uint64_t sig_raw = raw & sig_mask;
      int32_t exp_raw = raw << 1 >> (sizeof(Raw) * 8 - exponent_bits);

      if (exp_raw == (uint32_t(1) << exponent_bits) - 1) [[unlikely]] {
         // NaN or Infinity
         std::memcpy(buffer, "null", 4);
         return buffer + 4;
      }
      if (sign) {
         *buffer = '-';
         ++buffer;
      }
      if ((raw << 1) != 0) [[likely]] {
         uint64_t sig_bin;
         int32_t exp_bin;
         if (exp_raw == 0) [[unlikely]] {
            // subnormal
            sig_bin = sig_raw;
            exp_bin = 1 - (std::numeric_limits<T>::max_exponent - 1) - (std::numeric_limits<T>::digits - 1);
         }
         else {
            sig_bin = sig_raw | uint64_t(1ull << (std::numeric_limits<T>::digits - 1));
            exp_bin =
               int32_t(exp_raw) - (std::numeric_limits<T>::max_exponent - 1) - (std::numeric_limits<T>::digits - 1);
         }

         /* binary to decimal */
         uint64_t sig_dec;
         int32_t exp_dec;
         f64_bin_to_dec(sig_raw, exp_raw, sig_bin, exp_bin, &sig_dec, &exp_dec);
         if constexpr (std::same_as<T, float>) {
            sig_dec *= 100000000;
            exp_dec -= 8;
         }

         int32_t sig_len = 17;
         sig_len -= (sig_dec < 100000000ull * 100000000ull);
         sig_len -= (sig_dec < 100000000ull * 10000000ull);

         /* the decimal point position relative to the first digit */
         int32_t dot_pos = sig_len + exp_dec;

         if (-6 < dot_pos && dot_pos <= 21) {
            /* no need to write exponent part */
            if (dot_pos <= 0) {
               auto num_hdr = buffer + (2 - dot_pos);
               auto num_end = write_u64_len_15_to_17_trim(num_hdr, sig_dec);
               buffer[0] = '0';
               buffer[1] = '.';
               buffer += 2;
               // we don't have to increment the buffer because we are returning
               std::memset(buffer, '0', num_hdr - buffer);
               return num_end;
            }
            else {
               /* dot after first digit */
               /* such as 1.234, 1234.0, 123400000000000000000.0 */
               std::memset(buffer, '0', 8);
               std::memset(buffer + 8, '0', 8);
               std::memset(buffer + 16, '0', 8);
               auto num_hdr = buffer + 1;
               auto num_end = write_u64_len_15_to_17_trim(num_hdr, sig_dec);
               std::memmove(buffer, buffer + 1, dot_pos); // shift characters to the left
               buffer[dot_pos] = '.';
               return ((num_end - num_hdr) <= dot_pos) ? buffer + dot_pos : num_end;
            }
         }
         else {
            /* write with scientific notation */
            /* such as 1.234e56 */
            auto end = write_u64_len_15_to_17_trim(buffer + 1, sig_dec);
            end -= (end == buffer + 2); /* remove '.0', e.g. 2.0e34 -> 2e34 */
            exp_dec += sig_len - 1;
            buffer[0] = buffer[1];
            buffer[1] = '.';
            end[0] = 'E';
            buffer = end + 1;
            buffer[0] = '-';
            buffer += exp_dec < 0;
            exp_dec = std::abs(exp_dec);
            if (exp_dec < 100) {
               uint32_t lz = exp_dec < 10;
               std::memcpy(buffer, char_table + (exp_dec * 2 + lz), 2);
               return buffer + 2 - lz;
            }
            else {
               const uint32_t hi = (uint32_t(exp_dec) * 656) >> 16; /* exp / 100 */
               const uint32_t lo = uint32_t(exp_dec) - hi * 100; /* exp % 100 */
               buffer[0] = uint8_t(hi) + '0';
               std::memcpy(&buffer[1], char_table + (lo * 2), 2);
               return buffer + 3;
            }
         }
      }
      else [[unlikely]] {
         *buffer = '0';
         return buffer + 1;
      }
   }


// ============================================================================
// Decimal → Double: correctly rounded (nearest, ties to even), locale-free
// ============================================================================
//
// Stage 1 — Eisel-Lemire (https://arxiv.org/abs/2101.11408): multiply the
//   normalised mantissa by a 128-bit power of ten. The table is rounded down, so
//   the product is a lower bound, less than two units of its last place below the
//   true value. The result is used only when that gap cannot change the rounding.
//
// Stage 2 — exact: the lower bound picks the double at or just below the value,
//   and an integer comparison against the midpoint above it decides. Reached for
//   (near-)ties, subnormals, and >19-digit literals whose tail matters.
//
// std::strtod is deliberately not used: it obeys LC_NUMERIC, so a decimal-comma
// locale would silently truncate "1.5" to 1.
// ============================================================================

// Fixed-capacity unsigned integer, just large enough for decimal_above_midpoint.
struct ExactInt {
    static constexpr int kWords = 256; // 8192 bits; operands stay below 5600
    uint32_t w[kWords];
    int      n = 0;

    explicit ExactInt(uint64_t v) noexcept {
        while (v) { w[n++] = (uint32_t)v; v >>= 32; }
    }
    void mul_add(uint32_t m, uint32_t add) noexcept {
        uint64_t carry = add;
        for (int i = 0; i < n; ++i) {
            carry += (uint64_t)w[i] * m;
            w[i] = (uint32_t)carry;
            carry >>= 32;
        }
        if (carry) w[n++] = (uint32_t)carry;
    }
    void mul_pow5(int e) noexcept {
        for (; e >= 13; e -= 13) mul_add(1220703125u, 0); // 5^13
        uint32_t m = 1;
        for (; e > 0; --e) m *= 5;
        mul_add(m, 0);
    }
    void shl(int bits) noexcept {
        if (n == 0 || bits == 0) return;
        const int words = bits / 32, r = bits % 32;
        w[n] = 0;
        for (int i = n; i >= 0; --i) {
            const uint32_t lo = i > 0 ? w[i - 1] : 0;
            w[i + words] = r ? (w[i] << r) | (lo >> (32 - r)) : w[i];
        }
        for (int i = 0; i < words; ++i) w[i] = 0;
        n += words + 1;
        while (n > 0 && w[n - 1] == 0) --n;
    }
    int compare(const ExactInt &o) const noexcept {
        if (n != o.n) return n < o.n ? -1 : 1;
        for (int i = n - 1; i >= 0; --i)
            if (w[i] != o.w[i]) return w[i] < o.w[i] ? -1 : 1;
        return 0;
    }
};

// Sign of (decimal literal [p, end) without its sign) - mid * 2^k.
QBUEM_COLD inline int compare_decimal(const char *p, const char *end,
                                      int32_t explicit_exp, uint64_t mid,
                                      int32_t k) noexcept {
    // Midpoints of doubles have at most 767 significant digits, so any further
    // non-zero digit only matters as "slightly above": a single trailing 1.
    constexpr int kMaxDigits = 770;
    ExactInt lhs(0);
    int32_t  e10    = explicit_exp;
    int      digits = 0;
    bool     frac = false, rest = false;
    for (; p < end; ++p) {
        if (*p == '.') { frac = true; continue; }
        const unsigned d = (unsigned char)(*p - '0');
        if (d > 9) break; // exponent part
        if (digits < kMaxDigits) {
            if (digits || d) { lhs.mul_add(10, d); ++digits; }
            if (frac) --e10;
        } else {
            rest |= d != 0;
            if (!frac) ++e10;
        }
    }
    if (rest) { lhs.mul_add(10, 1); --e10; }

    ExactInt rhs(mid);
    if (e10 >= 0) lhs.mul_pow5(e10);
    else          rhs.mul_pow5(-e10);
    const int32_t twos = e10 - k;
    if (twos >= 0) lhs.shl(twos);
    else           rhs.shl(-twos);
    return lhs.compare(rhs);
}

/**
 * Lower-bound product for mant × 10^exp10 (mant != 0, exp10 inside the table).
 * Sets |bits| to the IEEE bits of the largest double not above that bound (0 for
 * an underflow) and returns whether rounding is settled; if so |bits| is rounded.
 */
QBUEM_INLINE bool eisel_lemire_bits(uint64_t mant, int32_t exp10,
                                    uint64_t &bits) noexcept {
    const int      lz = __builtin_clzll(mant);
    const uint64_t w  = mant << lz;
    uint64_t hilo[2];
    pow10_table_get_sig_128(exp10, hilo);

    uint64_t upper, lower;
    u128_mul(w, hilo[0], &upper, &lower);
    if ((upper & 0x1FF) == 0x1FF) { // a carry could reach the guard bit: refine
        uint64_t hi, lo;
        u128_mul(w, hilo[1], &hi, &lo);
        lower += hi;
        upper += lower < hi;
    }
    const bool exact = exp10 >= POW10_SIG_TABLE_128_MIN_EXACT_EXP &&
                       exp10 <= POW10_SIG_TABLE_128_MAX_EXACT_EXP;

    const int upperbit = (int)(upper >> 63);
    // floor(exp10 × log2(10)); 217706 / 2^16 is exact enough for the table range.
    const int32_t log2_10e = (int32_t)(((int64_t)exp10 * 217706) >> 16);
    const int32_t e2       = (63 - lz) + log2_10e + 1023 + upperbit;
    if (QBUEM_UNLIKELY(e2 <= 0)) { // subnormal: truncate, let the caller decide
        const int shift = 11 + upperbit - e2;
        bits = shift > 63 ? 0 : upper >> shift;
        return false;
    }
    if (QBUEM_UNLIKELY(e2 >= 2047)) {
        bits = 0x7FF0000000000000ULL;
        return true;
    }
    bits = ((uint64_t)e2 << 52) |
           ((upper >> (10 + upperbit)) & 0x000FFFFFFFFFFFFFULL);

    const uint64_t half = 1ULL << (9 + upperbit);
    const uint64_t rem  = upper & (2 * half - 1);
    // Just below the midpoint: the true value may be the tie or lie above it.
    if (QBUEM_UNLIKELY(rem == half - 1 && lower >= UINT64_MAX - 1 && !exact))
        return false;
    // Exactly at the midpoint is a tie only if nothing was dropped.
    // The carry out of an all-ones mantissa correctly bumps the exponent. No branch on
    // the common case: half of all numbers round up.
    if (QBUEM_UNLIKELY(rem == half))
        bits += lower != 0 || !exact || hilo[1] != 0 || (bits & 1);
    else
        bits += rem > half;
    return true;
}

// Settle the rounding exactly. |below| is the double at or just below the value.
QBUEM_COLD inline uint64_t round_exact(const char *digits, const char *end,
                                       int32_t explicit_exp,
                                       uint64_t below) noexcept {
    if (below >= 0x7FF0000000000000ULL) return below;
    const int32_t  e2  = (int32_t)(below >> 52);
    const uint64_t sig = (below & 0x000FFFFFFFFFFFFFULL) | (e2 ? 1ULL << 52 : 0);
    const int32_t  k   = (e2 ? e2 : 1) - 1075;
    const int c = compare_decimal(digits, end, explicit_exp, 2 * sig + 1, k - 1);
    return below + (c > 0 || (c == 0 && (below & 1)));
}

// The numbers that three times eight digits stand for: digit values, first digit lowest.
struct ThreeEights { uint64_t a, b, c; };
QBUEM_INLINE ThreeEights three_eights(uint64_t a, uint64_t b, uint64_t c) noexcept {
#if defined(QBUEM_ARCH_ARM64) && QBUEM_HAS_NEON
    static constexpr uint16_t kHundreds[8] = {100, 1, 100, 1, 100, 1, 100, 1};
    const uint16x8_t hundreds = vld1q_u16(kHundreds);
    auto fours = [&](uint64x2_t digits) { // four digits in every 32 bits
        const uint16x8_t v = vreinterpretq_u16_u64(digits);
        const uint16x8_t twos = vmlaq_n_u16(vshrq_n_u16(v, 8), vandq_u16(v, vdupq_n_u16(0xFF)), 10);
        return vreinterpretq_u16_u32(vpaddlq_u16(vmulq_u16(twos, hundreds)));
    };
    const uint16x8_t all = vuzp1q_u16(fours(vcombine_u64(vcreate_u64(a), vcreate_u64(b))),
                                      fours(vcombine_u64(vcreate_u64(c), vcreate_u64(0))));
    const uint32x4_t v = vmlal_n_u16(vmovl_u16(vget_low_u16(vuzp2q_u16(all, all))),
                                     vget_low_u16(vuzp1q_u16(all, all)), 10000);
    const uint64x2_t r = vreinterpretq_u64_u32(v);
    const uint64_t ab = vgetq_lane_u64(r, 0);
    return {ab & 0xFFFFFFFF, ab >> 32, vgetq_lane_u64(r, 1) & 0xFFFFFFFF};
#elif defined(QBUEM_ARCH_X86_64)
    auto fours = [](__m128i v) {
        const __m128i twos = _mm_add_epi16(
            _mm_mullo_epi16(_mm_and_si128(v, _mm_set1_epi16(0xFF)), _mm_set1_epi16(10)),
            _mm_srli_epi16(v, 8));
        return _mm_madd_epi16(twos, _mm_set1_epi32(1 << 16 | 100));
    };
    const __m128i ab = _mm_unpacklo_epi64(_mm_cvtsi64_si128((long long)a), _mm_cvtsi64_si128((long long)b));
    const __m128i v = _mm_madd_epi16(_mm_packs_epi32(fours(ab), fours(_mm_cvtsi64_si128((long long)c))),
                                     _mm_set1_epi32(1 << 16 | 10000));
    const uint64_t r = (uint64_t)_mm_cvtsi128_si64(v);
    return {r & 0xFFFFFFFF, r >> 32, (uint32_t)_mm_cvtsi128_si32(_mm_unpackhi_epi64(v, v))};
#else
    auto eight = [](uint64_t v) -> uint64_t {
        v = v * 10 + (v >> 8);
        return (uint32_t)((((v & 0x000000FF000000FFULL) * 0x000F424000000064ULL) +
                           (((v >> 16) & 0x000000FF000000FFULL) *
                            0x0000271000000001ULL)) >> 32);
    };
    return {eight(a), eight(b), eight(c)};
#endif
}

// For f fraction digits: which bytes of the last sixteen belong to them, 10^f, and
// what the multiplication by 10^-f needs.
struct alignas(64) Fraction { uint64_t hi, lo, pow, sig, sig_lo, exponent; };
inline constexpr auto kFraction = [] {
    std::array<Fraction, 19> t{};
    uint64_t pow = 1;
    for (int f = 0; f <= 18; ++f, pow *= 10) {
        auto last = [](int k) { return k == 0 ? 0 : ~0ULL << (8 * (8 - k)); };
        const size_t i = (size_t)(-f - POW10_SIG_TABLE_128_MIN_EXP) * 2;
        t[(size_t)f] = {last(f > 16 ? 8 : f > 8 ? f - 8 : 0), last(f > 8 ? 8 : f), pow,
                        pow10_sig_table_128[i], pow10_sig_table_128[i + 1],
                        (uint64_t)(63 + 1023 + ((-f * 217706) >> 16))};
    }
    return t;
}();
static_assert(POW10_SIG_TABLE_128_MIN_EXACT_EXP == 0); // 10^-f is never exact

// m * 10^-f to the nearest double, k = kFraction[f]. False if that needs more digits than
// the table has.
QBUEM_INLINE bool scale_fraction(uint64_t m, const Fraction &k, uint64_t neg, double &out) noexcept {
    uint64_t bits = 0;
    if (QBUEM_LIKELY(m != 0)) { // eisel_lemire_bits for these exponents
        const int lz = __builtin_clzll(m);
        const uint64_t w = m << lz;
        uint64_t upper, lower;
        u128_mul(w, k.sig, &upper, &lower);
        if (QBUEM_UNLIKELY((upper & 0x1FF) == 0x1FF)) {
            uint64_t hi, lo;
            u128_mul(w, k.sig_lo, &hi, &lo);
            lower += hi;
            upper += lower < hi;
        }
        const int top = (int)(upper >> 63);
        const uint64_t half = 1ULL << (9 + top), rem = upper & (2 * half - 1);
        if (QBUEM_UNLIKELY(rem == half - 1 && lower >= UINT64_MAX - 1)) return false;
        bits = ((k.exponent - (uint64_t)lz + (uint64_t)top) << 52) +
               ((upper >> (10 + top)) & 0x000FFFFFFFFFFFFFULL) + (rem >= half);
    }
    bits |= neg << 63;
    std::memcpy(&out, &bits, sizeof out);
    return true;
}

// The usual real number: 1..7 integer digits, '.', 1..18 fraction digits, 19 digits in
// all. The caller has found its end; 16 bytes before |stop| and 8 from |p| must be
// readable. Loading the fraction right-aligned leaves no step that depends on how many
// digits there are. False: another shape, use parse_f64.
QBUEM_INLINE bool parse_f64_known(const char *p, const char *stop, double &out) noexcept {
    auto load = [](const char *q) {
        uint64_t v;
        std::memcpy(&v, q, 8);
        return v;
    };
    const uint64_t neg = *p == '-';
    p += neg;
    const uint64_t head = load(p), x = head ^ 0x2E2E2E2E2E2E2E2EULL;
    const uint64_t dots = (x - 0x0101010101010101ULL) & ~x & 0x8080808080808080ULL;
    if (QBUEM_UNLIKELY(dots == 0)) return false;
    const int in = (int)(QBUEM_CTZ(dots) >> 3);
    const int64_t fr = stop - p - in - 1;
    if (QBUEM_UNLIKELY(in == 0 || fr < 1 || fr > 18 || in + fr > 19)) return false;
    const Fraction &k = kFraction[(size_t)fr];
    const uint64_t i = (head ^ 0x3030303030303030ULL) << (8 * (8 - in));
    const uint64_t a = (load(stop - 16) ^ 0x3030303030303030ULL) & k.hi;
    const uint64_t b = (load(stop - 8) ^ 0x3030303030303030ULL) & k.lo;
    // Anything but a digit: an exponent, or junk the relaxed parser let through.
    constexpr uint64_t k6 = 0x0606060606060606ULL;
    if (QBUEM_UNLIKELY(((i | (i + k6) | a | (a + k6) | b | (b + k6)) &
                        0xF0F0F0F0F0F0F0F0ULL) != 0))
        return false;
    const ThreeEights v = three_eights(i, a, b);
    uint64_t m = v.a * k.pow + v.b * 100000000 + v.c;
    if (fr > 16) { // one or two digits in front of the last sixteen
        const unsigned d0 = (unsigned char)(p[in + 1] - '0'), d1 = (unsigned char)(p[in + 2] - '0');
        if (QBUEM_UNLIKELY(d0 > 9 || d1 > 9)) return false;
        m += (fr == 17 ? d0 : d0 * 10 + d1) * 10000000000000000ULL;
    }
    return scale_fraction(m, k, neg, out);
}

// Common shape: 1..7 integer digits without a leading zero, maybe '.' and up to 18
// fraction digits, 19 digits in all, no exponent, with 32 readable bytes. Returns its end, or nullptr for any other
// shape. Digit counts come from bit masks, because loops would mispredict on lengths that
// vary from number to number.
QBUEM_INLINE const char *parse_f64_plain(const char *orig, const char *end,
                                         double &out) noexcept {
    if (QBUEM_UNLIKELY(end - orig < 32)) return nullptr;
    auto load = [](const char *q) {
        uint64_t v;
        std::memcpy(&v, q, 8);
        return v ^ 0x3030303030303030ULL;
    };
    auto count = [](uint64_t v) { // leading digits in the word, 0..8
        const uint64_t non = ((v + 0x0606060606060606ULL) | v) & 0xF0F0F0F0F0F0F0F0ULL;
        return non ? (int)(QBUEM_CTZ(non) >> 3) : 8;
    };
    const uint64_t neg = *orig == '-';
    const char *const p = orig + neg;
    const uint64_t iw = load(p);
    const int      in = count(iw);
    if (in < 1 || in > 7 || (*p == '0' && in > 1)) return nullptr;
    auto value = [](uint64_t v, int k) -> uint64_t { // first k digits, k <= 8
        v = v << (4 * (8 - k)) << (4 * (8 - k));
        v = v * 10 + (v >> 8);
        return (uint32_t)((((v & 0x000000FF000000FFULL) * 0x000F424000000064ULL) +
                           (((v >> 16) & 0x000000FF000000FFULL) *
                            0x0000271000000001ULL)) >> 32);
    };
    auto finish = [&](double d) {
        uint64_t bits;
        std::memcpy(&bits, &d, sizeof d);
        bits |= neg << 63;
        std::memcpy(&out, &bits, sizeof d);
    };
    if (p[in] != '.') { // an integer
        if ((p[in] | 0x20) == 'e') return nullptr;
        finish((double)(int64_t)value(iw, in));
        return p + in;
    }
    static constexpr double kScale[15] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7,
                                          1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14};
    // With its end inside the first word: close the gap of the dot, convert once.
    const uint64_t non = ((iw + 0x0606060606060606ULL) | iw) & 0xF0F0F0F0F0F0F0F0ULL;
    const uint64_t below = (1ULL << (8 * in)) - 1; // the integer digits
    if (const uint64_t after = non & ~(below << 8 | 0xFF); after != 0) {
        const int len = (int)(QBUEM_CTZ(after) >> 3); // characters, dot included
        if (len == in + 1 || (p[len] | 0x20) == 'e') return nullptr;
        const uint64_t w = (iw & below) | ((iw >> 8) & ~below);
        finish((double)(int64_t)value(w, len - 1) / kScale[len - 1 - in]);
        return p + len;
    }
    const char *f  = p + in + 1;
    const uint64_t w1 = load(f);
    const int n1 = count(w1);
    const int n2 = n1 == 8 ? count(load(f + 8)) : 0;
    const char *stop = f + n1 + n2;
    uint64_t more = 0, morePow = 1; // 17th and 18th fraction digit
    if (n2 == 8)
        for (int k = 0; k < 2; ++k) {
            const unsigned d = (unsigned char)(*stop - '0');
            if (d > 9) break;
            more = more * 10 + d;
            morePow *= 10;
            ++stop;
        }
    const unsigned char c = (unsigned char)*stop;
    if (n1 == 0 || (unsigned char)(c - '0') <= 9 || (c | 0x20) == 'e') return nullptr;
    static constexpr uint64_t kPow10[9] = {1, 10, 100, 1000, 10000, 100000,
                                           1000000, 10000000, 100000000};
    if (n1 == 8) { // the three words are digits already, so compute with them
        const int fr = (int)(stop - f);
        if (in + fr > 19) return nullptr;
        const ThreeEights v = three_eights(iw << (8 * (8 - in)), w1,
                                           n2 ? load(f + 8) << (8 * (8 - n2)) : 0);
        const uint64_t m = ((v.a * 100000000 + v.b) * kPow10[n2] + v.c) * morePow + more;
        return scale_fraction(m, kFraction[(size_t)fr], neg, out) ? stop : nullptr;
    }

    // At most 14 digits: both operands are exact, so the quotient is correctly rounded.
    const uint64_t m = value(iw, in) * kPow10[n1] + value(w1, n1);
    finish((double)(int64_t)m / kScale[n1]);
    return stop;
}

/**
 * Parse the JSON number [orig, end) to the nearest double. Never throws. Values
 * beyond the double range become ±infinity, values below it ±0.
 */
inline double parse_f64(const char *orig, const char *end,
                        const char **stop = nullptr) noexcept {
    const char *p   = orig;
    const bool  neg = p < end && *p == '-';
    p += neg;
    const char *const digits = p;

    // Up to 19 significant digits always fit in 64 bits.
    uint64_t mant    = 0;
    int      nd      = 0; // significant digits in mant
    int32_t  exp10   = 0;
    bool     dropped = false;
    auto digit = [&](const char *q) { return q < end && (unsigned char)(*q - '0') <= 9; };

    if (double out; const char *e = parse_f64_plain(orig, end, out)) {
        if (stop) *stop = e;
        return out;
    }

    while (digit(p) && *p == '0') ++p;
    const char *run = p;
    for (; digit(p) && p - run < 19; ++p) mant = mant * 10 + (unsigned char)(*p - '0');
    nd = (int)(p - run);
    for (; digit(p); ++p) { dropped |= *p != '0'; ++exp10; }
    if (p < end && *p == '.') {
        const char *const frac = ++p;
        if (nd == 0) while (digit(p) && *p == '0') ++p;
        while (nd <= 11 && end - p >= 8) { // eight digits at a time
            uint64_t v;
            std::memcpy(&v, p, 8);
            v ^= 0x3030303030303030ULL;
            if ((((v + 0x0606060606060606ULL) | v) & 0xF0F0F0F0F0F0F0F0ULL) != 0) break;
            v = v * 10 + (v >> 8);
            v = (((v & 0x000000FF000000FFULL) * 0x000F424000000064ULL) +
                 (((v >> 16) & 0x000000FF000000FFULL) * 0x0000271000000001ULL)) >> 32;
            mant = mant * 100000000 + (uint32_t)v;
            nd += 8;
            p += 8;
        }
        run = p;
        const int room = 19 - nd;
        for (; digit(p) && p - run < room; ++p) mant = mant * 10 + (unsigned char)(*p - '0');
        nd += (int)(p - run);
        exp10 -= (int32_t)(p - frac);
        for (; digit(p); ++p) dropped |= *p != '0';
    }

    int32_t explicit_exp = 0;
    if (p < end && (*p == 'e' || *p == 'E')) {
        ++p;
        bool eneg = false;
        if (p < end && (*p == '-' || *p == '+')) eneg = *p++ == '-';
        for (; p < end && (unsigned char)(*p - '0') <= 9; ++p)
            if (explicit_exp < 100000000) explicit_exp = explicit_exp * 10 + (*p - '0');
        if (eneg) explicit_exp = -explicit_exp;
        exp10 += explicit_exp;
    }
    if (stop) *stop = p;

    uint64_t bits = 0;
    // value < 10^(nd + exp10), and 1e-324 is less than half the least subnormal.
    if (mant != 0 && nd + exp10 > -324) {
        if (nd + exp10 > 309) {
            bits = 0x7FF0000000000000ULL;
        } else {
            bool ok = eisel_lemire_bits(mant, exp10, bits);
            if (dropped) { // the value lies in (mant, mant + 1) × 10^exp10
                uint64_t up;
                ok = ok && eisel_lemire_bits(mant + 1, exp10, up) && up == bits;
                if (!ok) { // restart from the truncated lower bound
                    (void)eisel_lemire_bits(mant, exp10, bits);
                    if (bits != 0) --bits;
                    const uint64_t b = round_exact(digits, end, explicit_exp, bits);
                    bits = b == bits ? b : round_exact(digits, end, explicit_exp, b);
                }
            } else if (QBUEM_UNLIKELY(!ok)) {
                bits = round_exact(digits, end, explicit_exp, bits);
            }
        }
    }
    bits |= (uint64_t)neg << 63;
    double out;
    std::memcpy(&out, &bits, sizeof out);
    return out;
}

} // namespace qj_nc

// Parse decimal text [beg,end) into integral type T with FULL-WIDTH range
// support and range checking.  Unsigned T is parsed via uint64_t so the entire
// unsigned range is readable (the old int64-only path could not read values
// above INT64_MAX, e.g. UINT64_MAX), and any value outside T's range throws
// instead of silently wrapping (the old static_cast<T> turned as<uint8_t>(256)
// into 0).  This is the safe, production-grade conversion contract.
// The value of the 1 to 16 digits before |stop|, 16 bytes before which must be readable.
// No loop: the number of digits varies from number to number. False: not all digits.
QBUEM_INLINE bool digits_before(const char *stop, size_t n, uint64_t &out) noexcept {
  auto load = [](const char *q) {
    uint64_t v;
    std::memcpy(&v, q, 8);
    return v;
  };
  auto eight = [](uint64_t v) -> uint64_t { // digit values, first digit lowest
    v = v * 10 + (v >> 8);
    return static_cast<uint32_t>((((v & 0x000000FF000000FFULL) * 0x000F424000000064ULL) +
                                  (((v >> 16) & 0x000000FF000000FFULL) *
                                   0x0000271000000001ULL)) >> 32);
  };
  constexpr uint64_t kZeros = 0x3030303030303030ULL, k6 = 0x0606060606060606ULL,
                     kHigh = 0xF0F0F0F0F0F0F0F0ULL;
  uint64_t b = load(stop - 8) ^ kZeros;
  if (n <= 8) {
    b &= ~0ULL << (8 * (8 - n));
    out = eight(b);
    return ((b | (b + k6)) & kHigh) == 0;
  }
  const uint64_t a = (load(stop - 16) ^ kZeros) & (~0ULL << (8 * (16 - n)));
  out = eight(a) * 100000000 + eight(b);
  return ((a | (a + k6) | b | (b + k6)) & kHigh) == 0;
}

template <typename T>
inline T to_integral_checked(const char *beg, const char *end) {
  { // up to 18 digits cannot overflow; anything unusual takes the checked path
    const char *p = beg;
    const bool neg = std::is_signed_v<T> && p < end && *p == '-';
    p += neg;
    const size_t n = static_cast<size_t>(end - p);
    if (n - 1 < 18) {
      uint64_t v = 0;
      while (p < end && static_cast<unsigned char>(*p - '0') <= 9)
        v = v * 10 + static_cast<unsigned char>(*p++ - '0');
      if (p == end && v <= static_cast<uint64_t>(std::numeric_limits<T>::max()))
        return neg ? static_cast<T>(-static_cast<int64_t>(v)) : static_cast<T>(v);
    }
  }
  if constexpr (std::is_unsigned_v<T>) {
    uint64_t v = 0;
    auto [ptr, ec] = std::from_chars(beg, end, v);
    if (ec != std::errc{})
      throw std::runtime_error(
          "qbuem::Value::as<integral>: negative, malformed, or out-of-range "
          "value for an unsigned target type");
    if (v > static_cast<uint64_t>(std::numeric_limits<T>::max()))
      throw std::runtime_error(
          "qbuem::Value::as<integral>: value exceeds target type maximum");
    return static_cast<T>(v);
  } else {
    int64_t v = 0;
    auto [ptr, ec] = std::from_chars(beg, end, v);
    if (ec != std::errc{})
      throw std::runtime_error(
          "qbuem::Value::as<integral>: malformed or out-of-range value");
    if (v < static_cast<int64_t>(std::numeric_limits<T>::min()) ||
        v > static_cast<int64_t>(std::numeric_limits<T>::max()))
      throw std::runtime_error(
          "qbuem::Value::as<integral>: value exceeds target type range");
    return static_cast<T>(v);
  }
}

// Decode a JSON string body (the raw bytes between the quotes) into its logical
// value: processes \" \\ \/ \b \f \n \r \t and \uXXXX (with surrogate pairs ->
// UTF-8).  Malformed/incomplete escapes are passed through literally (the input
// may come from the relaxed parser).  Used by Value::decoded() and by the typed
// mapping (read / fuse), where an owning std::string holds the logical value.
// UTF-8 for the writers (RFC 8259 section 8.1). Length of the well-formed sequence at p
// (Unicode Table 3-7), or 0.
inline size_t utf8_len(const char *p, const char *e) noexcept {
  const auto at = [&](size_t i) {
    return p + i < e ? static_cast<unsigned char>(p[i]) : 0u;
  };
  const auto cont = [&](size_t i) { return (at(i) & 0xC0u) == 0x80u; };
  const unsigned c = at(0), d = at(1);
  if (c < 0x80) return 1;
  if (c < 0xC2 || c > 0xF4 || !cont(1)) return 0;
  if (c < 0xE0) return 2;
  if (c < 0xF0)
    return (c == 0xE0 && d < 0xA0) || (c == 0xED && d > 0x9F) || !cont(2) ? 0 : 3;
  return (c == 0xF0 && d < 0x90) || (c == 0xF4 && d > 0x8F) || !cont(2) || !cont(3)
             ? 0 : 4;
}

// Sixteen bytes, with just the operations string handling needs. AArch64 has them all;
// on x86-64 lookup() and before() need SSSE3, which utf8_ok() tests for at run time
// unless the build targets it.
#if (defined(QBUEM_ARCH_ARM64) && QBUEM_HAS_NEON) || defined(QBUEM_ARCH_X86_64)
#define QBUEM_HAS_V16 1
#if defined(QBUEM_ARCH_ARM64) || defined(__SSSE3__)
#define QBUEM_HAS_UTF8_V16 1
#define QBUEM_TARGET_V16
#else
#define QBUEM_TARGET_V16 __attribute__((target("ssse3")))
#endif
#if defined(QBUEM_ARCH_ARM64)
struct V16 {
  uint8x16_t v;
  static QBUEM_INLINE V16 load(const char *p) noexcept {
    return {vld1q_u8(reinterpret_cast<const uint8_t *>(p))};
  }
  static QBUEM_INLINE V16 of(uint8_t c) noexcept { return {vdupq_n_u8(c)}; }
  static QBUEM_INLINE V16 of(uint64_t lo, uint64_t hi) noexcept {
    return {vcombine_u8(vcreate_u8(lo), vcreate_u8(hi))};
  }
  QBUEM_INLINE void store(char *p) const noexcept {
    vst1q_u8(reinterpret_cast<uint8_t *>(p), v);
  }
  QBUEM_INLINE V16 operator|(V16 o) const noexcept { return {vorrq_u8(v, o.v)}; }
  QBUEM_INLINE V16 operator&(V16 o) const noexcept { return {vandq_u8(v, o.v)}; }
  QBUEM_INLINE V16 operator^(V16 o) const noexcept { return {veorq_u8(v, o.v)}; }
  QBUEM_INLINE V16 equals(uint8_t c) const noexcept { return {vceqq_u8(v, vdupq_n_u8(c))}; }
  QBUEM_INLINE V16 below(uint8_t c) const noexcept { return {vcltq_u8(v, vdupq_n_u8(c))}; }
  QBUEM_INLINE V16 min(V16 o) const noexcept { return {vminq_u8(v, o.v)}; }
  QBUEM_INLINE V16 minus(uint8_t c) const noexcept { return {vqsubq_u8(v, vdupq_n_u8(c))}; }
  QBUEM_INLINE V16 high_nibbles() const noexcept { return {vshrq_n_u8(v, 4)}; }
  QBUEM_INLINE V16 lookup(const uint8_t (&table)[16]) const noexcept { // bytes below 16
    return {vqtbl1q_u8(vld1q_u8(table), v)};
  }
  template <int N> QBUEM_INLINE V16 before(V16 prev) const noexcept { // N bytes earlier
    return {vextq_u8(prev.v, v, 16 - N)};
  }
  QBUEM_INLINE bool any_high() const noexcept { return vmaxvq_u8(v) >= 0x80; }
  QBUEM_INLINE bool any() const noexcept { return vmaxvq_u8(v) != 0; }
  // A bit (every kStopBits) for each quote, backslash, control or non-ASCII byte.
  static constexpr int kStopBits = 4;
  QBUEM_INLINE uint64_t stops() const noexcept {
    const uint8x16_t m = vorrq_u8(vorrq_u8(vceqq_u8(v, vdupq_n_u8('"')), vceqq_u8(v, vdupq_n_u8('\\'))),
                                  vcltq_s8(vreinterpretq_s8_u8(v), vdupq_n_s8(0x20)));
    return vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(m), 4)), 0);
  }
  // Index of the first 0xFF where all bytes are 0 or 0xFF; 16 if there is none.
  QBUEM_INLINE int first() const noexcept {
    return static_cast<int>(QBUEM_CTZ(vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(
                                vreinterpretq_u16_u8(v), 4)), 0)) >> 2);
  }
};
#else
struct V16 {
  __m128i v;
  static QBUEM_INLINE V16 load(const char *p) noexcept {
    return {_mm_loadu_si128(reinterpret_cast<const __m128i *>(p))};
  }
  static QBUEM_INLINE V16 of(uint8_t c) noexcept {
    return {_mm_set1_epi8(static_cast<char>(c))};
  }
  static QBUEM_INLINE V16 of(uint64_t lo, uint64_t hi) noexcept {
    return {_mm_set_epi64x(static_cast<long long>(hi), static_cast<long long>(lo))};
  }
  QBUEM_INLINE void store(char *p) const noexcept {
    _mm_storeu_si128(reinterpret_cast<__m128i *>(p), v);
  }
  QBUEM_INLINE V16 operator|(V16 o) const noexcept { return {_mm_or_si128(v, o.v)}; }
  QBUEM_INLINE V16 operator&(V16 o) const noexcept { return {_mm_and_si128(v, o.v)}; }
  QBUEM_INLINE V16 operator^(V16 o) const noexcept { return {_mm_xor_si128(v, o.v)}; }
  QBUEM_INLINE V16 equals(uint8_t c) const noexcept { return {_mm_cmpeq_epi8(v, of(c).v)}; }
  QBUEM_INLINE V16 below(uint8_t c) const noexcept { // unsigned
    return {_mm_cmpgt_epi8(_mm_set1_epi8(static_cast<char>(c ^ 0x80)),
                           _mm_xor_si128(v, _mm_set1_epi8(-128)))};
  }
  QBUEM_INLINE V16 min(V16 o) const noexcept { return {_mm_min_epu8(v, o.v)}; }
  QBUEM_INLINE V16 minus(uint8_t c) const noexcept { return {_mm_subs_epu8(v, of(c).v)}; }
  QBUEM_INLINE V16 high_nibbles() const noexcept {
    return {_mm_and_si128(_mm_srli_epi16(v, 4), _mm_set1_epi8(0x0F))};
  }
  QBUEM_TARGET_V16 QBUEM_INLINE V16 lookup(const uint8_t (&table)[16]) const noexcept {
    return {_mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i *>(table)), v)};
  }
  template <int N> QBUEM_TARGET_V16 QBUEM_INLINE V16 before(V16 prev) const noexcept {
    return {_mm_alignr_epi8(v, prev.v, 16 - N)};
  }
  QBUEM_INLINE bool any_high() const noexcept { return _mm_movemask_epi8(v) != 0; }
  QBUEM_INLINE bool any() const noexcept {
    return _mm_movemask_epi8(_mm_cmpeq_epi8(v, _mm_setzero_si128())) != 0xFFFF;
  }
  static constexpr int kStopBits = 1;
  QBUEM_INLINE uint64_t stops() const noexcept {
    return static_cast<uint32_t>(_mm_movemask_epi8(
        _mm_or_si128(_mm_or_si128(_mm_cmpeq_epi8(v, _mm_set1_epi8('"')),
                                  _mm_cmpeq_epi8(v, _mm_set1_epi8('\\'))),
                     _mm_cmplt_epi8(v, _mm_set1_epi8(0x20)))));
  }
  QBUEM_INLINE int first() const noexcept {
    return static_cast<int>(QBUEM_CTZ(static_cast<unsigned>(_mm_movemask_epi8(v)) | 0x10000u));
  }
};
#endif

// Block-wise validation: Keiser and Lemire, "Validating UTF-8 In Less Than One
// Instruction Per Byte" (https://arxiv.org/abs/2010.03090). Three nibble lookups
// classify every pair of adjacent bytes; anything else after the text exposes a
// sequence that is cut off.
// The tables: which errors the high and the low half of a byte, and the high half of the
// byte after it, allow for. An error all three allow for is one.
struct Utf8Tables {
  enum : uint8_t {
    kShort = 1, kLong = 2, kOver3 = 4, kLarge = 8, kSurrogate = 16, kOver2 = 32,
    kLarge1000 = 64, kOver4 = 64, kTwoConts = 128, kCarry = kShort | kLong | kTwoConts
  };
  static constexpr uint8_t kLead[16] = {
      kLong, kLong, kLong, kLong, kLong, kLong, kLong, kLong,
      kTwoConts, kTwoConts, kTwoConts, kTwoConts, kShort | kOver2, kShort,
      kShort | kOver3 | kSurrogate, kShort | kLarge | kLarge1000 | kOver4};
  static constexpr uint8_t kLeadLow[16] = {
      kCarry | kOver3 | kOver2 | kOver4, kCarry | kOver2, kCarry, kCarry,
      kCarry | kLarge, kCarry | kLarge | kLarge1000, kCarry | kLarge | kLarge1000,
      kCarry | kLarge | kLarge1000, kCarry | kLarge | kLarge1000,
      kCarry | kLarge | kLarge1000, kCarry | kLarge | kLarge1000,
      kCarry | kLarge | kLarge1000, kCarry | kLarge | kLarge1000,
      kCarry | kLarge | kLarge1000 | kSurrogate, kCarry | kLarge | kLarge1000,
      kCarry | kLarge | kLarge1000};
  static constexpr uint8_t kNext[16] = {
      kShort, kShort, kShort, kShort, kShort, kShort, kShort, kShort,
      kLong | kOver2 | kTwoConts | kOver3 | kLarge1000 | kOver4,
      kLong | kOver2 | kTwoConts | kOver3 | kLarge,
      kLong | kOver2 | kTwoConts | kSurrogate | kLarge,
      kLong | kOver2 | kTwoConts | kSurrogate | kLarge,
      kShort, kShort, kShort, kShort};
};
struct Utf8Blocks : Utf8Tables {
  V16 prev = V16::of(0), error = V16::of(0);
  QBUEM_TARGET_V16 QBUEM_INLINE void add(V16 in) noexcept {
    add(in, in.before<1>(prev), in.before<2>(prev), in.before<3>(prev));
  }
  // |p1|..|p3|: the bytes one to three places before those of |in|.
  QBUEM_TARGET_V16 QBUEM_INLINE void add(V16 in, V16 p1, V16 p2, V16 p3) noexcept {
    const V16 special = p1.high_nibbles().lookup(kLead) &
                        (p1 & V16::of(0x0F)).lookup(kLeadLow) &
                        in.high_nibbles().lookup(kNext);
    // The third and fourth byte of a sequence must be continuations as well.
    const V16 must = (p2.minus(0xE0 - 0x80) | p3.minus(0xF0 - 0x80)) & V16::of(0x80);
    error = error | (must ^ special);
    prev = in;
  }
  QBUEM_INLINE bool ok() const noexcept { return !error.any(); }
};

// 0xFF for every byte that has to be escaped.
QBUEM_INLINE V16 to_escape(V16 v) noexcept {
  return v.equals('"') | v.equals('\\') | v.below(0x20);
}
// The |n| < 16 bytes at p, then spaces. Overlapping loads: no loop, no call.
QBUEM_INLINE V16 load_short(const char *p, size_t n) noexcept {
  constexpr uint64_t kSpaces = 0x2020202020202020ULL;
  uint64_t lo, hi = kSpaces;
  if (n >= 8) {
    std::memcpy(&lo, p, 8);
    std::memcpy(&hi, p + n - 8, 8);
    const unsigned drop = static_cast<unsigned>(4 * (16 - n)); // twice: may be 64 in all
    hi = (hi >> drop >> drop) | (kSpaces << (8 * (n - 8)));
  } else if (n >= 4) {
    uint32_t a, b;
    std::memcpy(&a, p, 4);
    std::memcpy(&b, p + n - 4, 4);
    lo = a | static_cast<uint64_t>(b) << (8 * (n - 4)) | kSpaces << (8 * n);
  } else {
    lo = kSpaces << (8 * n);
    for (size_t i = 0; i < n; ++i)
      lo |= static_cast<uint64_t>(static_cast<unsigned char>(p[i])) << (8 * i);
  }
  return V16::of(lo, hi);
}
QBUEM_TARGET_V16 QBUEM_NOINLINE inline bool utf8_blocks_ok(const char *p,
                                                           size_t n) noexcept {
  Utf8Blocks b;
  size_t i = 0;
  if (n >= 16) {
    b.add(V16::load(p));
    for (i = 16; i + 16 <= n; i += 16) {
      const char *q = p + i;
      b.add(V16::load(q), V16::load(q - 1), V16::load(q - 2), V16::load(q - 3));
    }
  }
  b.add(load_short(p + i, n - i));
  return b.ok();
}
inline bool utf8_ok(std::string_view s) noexcept;
inline bool utf8_ok_scalar(std::string_view s) noexcept;
// Whether the n < 16 bytes at p are UTF-8; |v| holds them, and ASCII after them.
QBUEM_INLINE bool utf8_ok_short(V16 v, const char *p, size_t n) noexcept {
#if QBUEM_HAS_UTF8_V16
  (void)p, (void)n;
  Utf8Blocks b;
  b.add(v);
  return b.ok();
#else
  (void)v;
  return utf8_ok({p, n});
#endif
}
// The first byte in [p, lim) that would have to be escaped, if everything before it is
// UTF-8. One pass: the check covers the whole block of that byte, so text behind it can
// make this give up. nullptr: not sure, find out in two steps.
QBUEM_TARGET_V16 QBUEM_NOINLINE inline const char *text_end_v16_(const char *p, const char *lim) noexcept {
  if (lim - p < 16) return nullptr;
  Utf8Blocks b;
  V16 v = V16::load(p);
  b.add(v);
  for (;;) {
    if (const int n = to_escape(v).first(); n < 16) return b.ok() ? p + n : nullptr;
    p += 16;
    if (lim - p < 16) return nullptr;
    v = V16::load(p);
    b.add(v, V16::load(p - 1), V16::load(p - 2), V16::load(p - 3));
  }
}
QBUEM_INLINE const char *checked_text_end(const char *p, const char *lim) noexcept {
#if defined(QBUEM_ARCH_X86_64) && !QBUEM_HAS_UTF8_V16
  if (!__builtin_cpu_supports("ssse3")) return nullptr;
#endif
  return text_end_v16_(p, lim);
}
enum class Plain : uint8_t { Ok, Escape, BadUtf8 };

// Whether the text before |e| ends in the middle of a character.
QBUEM_INLINE bool cut_off(const char *e) noexcept {
  const auto at = [e](int i) { return static_cast<unsigned char>(e[-i]); };
  return at(1) >= 0xC0 || at(2) >= 0xE0 || at(3) >= 0xF0;
}

// Text that is not ASCII, in one pass: checks it, looks for what has to be escaped
// if kEscapes, and copies it to d if kCopy. At least 19 bytes.
#if defined(QBUEM_ARCH_X86_64)
// Vector extensions instead of <immintrin.h>, which would add a third to the compile time.
#if defined(__clang__)
#define QBUEM_PSHUFB64(table, v) __builtin_ia32_pshufb512(table, v)
#else
#define QBUEM_PSHUFB64(table, v) __builtin_ia32_pshufb512_mask(table, v, table, ~0ULL)
#endif
#define QBUEM_PSHUFB32(table, v) __builtin_ia32_pshufb256(table, v)
inline constexpr std::array<std::array<uint8_t, 64>, 3> kWideTables = [] {
  std::array<std::array<uint8_t, 64>, 3> t{};
  for (size_t i = 0; i < 64; ++i) {
    t[0][i] = Utf8Tables::kLead[i % 16];
    t[1][i] = Utf8Tables::kLeadLow[i % 16];
    t[2][i] = Utf8Tables::kNext[i % 16];
  }
  return t;
}();
// All loads are from the text itself: putting the first and last bytes together in a
// buffer costs more than checking a hundred bytes, because a wide load has to wait for
// the narrow stores before it. n >= W + 3.
#define QBUEM_WIDE_TEXT(NAME, TARGET, W, LOOKUP)                                          \
  template <bool kCopy, bool kEscapes>                                                    \
  __attribute__((target(TARGET))) QBUEM_NOINLINE inline Plain NAME(char *d, const char *p, \
                                                                   size_t n) noexcept {   \
    typedef unsigned char Reg __attribute__((vector_size(W)));                            \
    typedef char Table __attribute__((vector_size(W)));                                   \
    Table lead, lead_low, next;                                                           \
    std::memcpy(&lead, kWideTables[0].data(), W);                                         \
    std::memcpy(&lead_low, kWideTables[1].data(), W);                                     \
    std::memcpy(&next, kWideTables[2].data(), W);                                         \
    Reg error{}, escape{};                                                                \
    Utf8Blocks start; /* the first bytes, with nothing before them */                     \
    const V16 first = V16::load(p);                                                       \
    start.add(first);                                                                     \
    if constexpr (kCopy) first.store(d);                                                  \
    for (size_t i = 3;; i += W) {                                                         \
      const bool last = i >= n - W;                                                       \
      if (last) i = n - W;                                                                \
      Reg in, p1, p2, p3;                                                                 \
      std::memcpy(&in, p + i, W);                                                         \
      std::memcpy(&p1, p + i - 1, W);                                                     \
      std::memcpy(&p2, p + i - 2, W);                                                     \
      std::memcpy(&p3, p + i - 3, W);                                                     \
      const Reg special = Reg(LOOKUP(lead, Table(p1 >> 4))) &                             \
                          Reg(LOOKUP(lead_low, Table(p1 & 0x0F))) &                       \
                          Reg(LOOKUP(next, Table(in >> 4)));                              \
      const Reg must = Reg(p2 >= 0xE0) | Reg(p3 >= 0xF0);                                 \
      error |= (must & 0x80) ^ special;                                                   \
      if constexpr (kEscapes) escape |= Reg(in == '"') | Reg(in == '\\') | Reg(in < 0x20); \
      if constexpr (kCopy) std::memcpy(d + i, &in, W);                                    \
      if (last) break;                                                                    \
    }                                                                                     \
    uint64_t bad[W / 8], esc[W / 8];                                                      \
    std::memcpy(bad, &error, W);                                                          \
    std::memcpy(esc, &escape, W);                                                         \
    for (int i = 1; i < W / 8; ++i) bad[0] |= bad[i], esc[0] |= esc[i];                   \
    if (kEscapes && (esc[0] != 0 || to_escape(first).any_high())) return Plain::Escape;   \
    return bad[0] != 0 || cut_off(p + n) || !start.ok() ? Plain::BadUtf8 : Plain::Ok;     \
  }
QBUEM_WIDE_TEXT(text_avx2_, "avx2", 32, QBUEM_PSHUFB32)
QBUEM_WIDE_TEXT(text_avx512_, "avx512f,avx512bw", 64, QBUEM_PSHUFB64)
#undef QBUEM_WIDE_TEXT
#undef QBUEM_PSHUFB64
#undef QBUEM_PSHUFB32
// 0: no wide registers, 1: AVX2, 2: AVX-512 on processors that do not slow down for it.
inline int wide_level() noexcept {
  static const int level = [] {
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx512bw") && __builtin_cpu_supports("avx512vbmi") ? 2
           : __builtin_cpu_supports("avx2")                                           ? 1
                                                                                      : 0;
  }();
  return level;
}
#endif
// The same with 16 bytes at a time. n >= 19.
template <bool kCopy, bool kEscapes>
QBUEM_TARGET_V16 QBUEM_NOINLINE inline Plain text_v16_(char *d, const char *p,
                                                       size_t n) noexcept {
  Utf8Blocks b;
  V16 esc = V16::of(0), v = V16::load(p);
  b.add(v);
  if constexpr (kCopy) v.store(d);
  if constexpr (kEscapes) esc = to_escape(v);
  for (size_t i = 16;; i += 16) {
    const bool last = i + 16 >= n;
    if (last) i = n - 16;
    const char *q = p + i;
    v = V16::load(q);
    if constexpr (kCopy) v.store(d + i);
    if constexpr (kEscapes) esc = esc | to_escape(v);
    b.add(v, V16::load(q - 1), V16::load(q - 2), V16::load(q - 3));
    if (last) break;
  }
  if (esc.any_high()) return Plain::Escape;
  return b.ok() && !cut_off(p + n) ? Plain::Ok : Plain::BadUtf8;
}
template <bool kCopy, bool kEscapes>
QBUEM_INLINE Plain long_text(char *d, const char *p, size_t n) noexcept {
#if defined(QBUEM_ARCH_X86_64)
  const int level = wide_level();
  if (level == 2 && n >= 67) return text_avx512_<kCopy, kEscapes>(d, p, n);
  if (level >= 1 && n >= 35) return text_avx2_<kCopy, kEscapes>(d, p, n);
#if !QBUEM_HAS_UTF8_V16
  if (!__builtin_cpu_supports("ssse3")) {
    if constexpr (kCopy) std::memcpy(d, p, n);
    V16 esc = V16::of(0);
    if constexpr (kEscapes) {
      for (size_t i = 0; i + 16 < n; i += 16) esc = esc | to_escape(V16::load(p + i));
      esc = esc | to_escape(V16::load(p + n - 16));
    }
    return esc.any_high() ? Plain::Escape : utf8_ok_scalar({p, n}) ? Plain::Ok : Plain::BadUtf8;
  }
#endif
#endif
  return text_v16_<kCopy, kEscapes>(d, p, n);
}
// Copies text to d, 16 bytes at least, and tells whether it can stand there as it is.
template <bool kLong>
QBUEM_INLINE Plain plain_text_(char *d, const char *p, size_t n) noexcept {
  V16 v, esc, all;
  if (n < 16) {
    v = all = load_short(p, n);
    v.store(d);
    esc = to_escape(v);
  } else {
    all = esc = V16::of(0);
    size_t i = 0;
    for (; kLong && i + 64 < n; i += 64) {
      const V16 a = V16::load(p + i), b = V16::load(p + i + 16);
      const V16 c = V16::load(p + i + 32), e = V16::load(p + i + 48);
      a.store(d + i);
      b.store(d + i + 16);
      c.store(d + i + 32);
      e.store(d + i + 48);
      // The smallest byte finds control characters for all four at once.
      auto quote = [](V16 x) { return x.equals('"') | x.equals('\\'); };
      esc = esc | a.min(b).min(c.min(e)).below(0x20) | (quote(a) | quote(b)) |
            (quote(c) | quote(e));
      all = all | ((a | b) | (c | e));
    }
    for (; i + 16 < n; i += 16) {
      v = V16::load(p + i);
      v.store(d + i);
      esc = esc | to_escape(v);
      all = all | v;
    }
    v = V16::load(p + n - 16);
    v.store(d + n - 16);
    esc = esc | to_escape(v);
    all = all | v;
  }
  if (QBUEM_LIKELY(!(esc | all).any_high())) return Plain::Ok;
  if (esc.any_high()) return Plain::Escape;
  if (kRelaxed) return Plain::Ok;
  return (n >= 16 ? utf8_ok({p, n}) : utf8_ok_short(v, p, n)) ? Plain::Ok : Plain::BadUtf8;
}
QBUEM_NOINLINE inline Plain plain_text_wide(char *d, const char *p, size_t n) noexcept {
  return long_text<true, true>(d, p, n);
}
QBUEM_NOINLINE inline Plain plain_text_long(char *d, const char *p, size_t n) noexcept {
  if (!kRelaxed && ((V16::load(p) | V16::load(p + 16)) | (V16::load(p + 32) | V16::load(p + 48)))
                       .any_high())
    return long_text<true, true>(d, p, n);
  return plain_text_<true>(d, p, n);
}
QBUEM_INLINE Plain plain_text(char *d, const char *p, size_t n) noexcept {
  if (n > 64) return plain_text_long(d, p, n);
  if (!kRelaxed && n >= 19 && V16::load(p).any_high()) return plain_text_wide(d, p, n);
  return plain_text_<false>(d, p, n);
}
#endif

inline bool utf8_ok_scalar(std::string_view s) noexcept {
  const char *p = s.data(), *e = p + s.size();
  for (;;) {
    for (uint64_t w; e - p >= 8; p += 8) {
      std::memcpy(&w, p, 8);
      if (w & 0x8080808080808080ULL) break;
    }
    while (p < e && static_cast<unsigned char>(*p) < 0x80) ++p;
    if (p == e) return true;
    // Runs of 3-byte characters: most non-Latin text.
    for (uint32_t w; e - p >= 4; p += 3) {
      std::memcpy(&w, p, 4);
      const uint32_t x = w & 0x0000200Fu; // 0: overlong, 0x200D: surrogate
      if ((w & 0x00C0C0F0u) != 0x008080E0u || x == 0 || x == 0x0000200Du) break;
    }
    if (p == e) return true;
    const size_t n = utf8_len(p, e);
    if (n == 0) return false;
    p += n;
  }
}
inline bool utf8_ok(std::string_view s) noexcept {
#if QBUEM_HAS_V16
  if (s.size() >= 128) return long_text<false, false>(nullptr, s.data(), s.size()) == Plain::Ok;
#endif
#if QBUEM_HAS_UTF8_V16
  return utf8_blocks_ok(s.data(), s.size());
#elif QBUEM_HAS_V16
  static const bool vector = __builtin_cpu_supports("ssse3");
  return vector ? utf8_blocks_ok(s.data(), s.size()) : utf8_ok_scalar(s);
#else
  return utf8_ok_scalar(s);
#endif
}
// Every byte that is not part of a well-formed sequence becomes U+FFFD, as in decoded().
inline std::string utf8_repaired(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 16);
  for (const char *p = s.data(), *e = p + s.size(); p < e;) {
    if (const size_t n = utf8_len(p, e)) {
      out.append(p, n);
      p += n;
    } else {
      out += "\xEF\xBF\xBD";
      ++p;
    }
  }
  return out;
}

inline void json_unescape_to(std::string &out, std::string_view s) {
  out.clear();
  out.reserve(s.size());
  const size_t n = s.size();
  auto hex4 = [&](size_t pos) -> int {
    int v = 0;
    for (int k = 0; k < 4; ++k) {
      char c = s[pos + k];
      int d;
      if (c >= '0' && c <= '9') d = c - '0';
      else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
      else return -1;
      v = (v << 4) | d;
    }
    return v;
  };
  auto put_utf8 = [&](unsigned cp) {
    if (cp <= 0x7F) {
      out += static_cast<char>(cp);
    } else if (cp <= 0x7FF) {
      out += static_cast<char>(0xC0 | (cp >> 6));
      out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp <= 0xFFFF) {
      out += static_cast<char>(0xE0 | (cp >> 12));
      out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
      out += static_cast<char>(0xF0 | (cp >> 18));
      out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
      out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (cp & 0x3F));
    }
  };
  size_t i = 0;
  while (i < n) {
    const char c = s[i];
    if (c != '\\') { // copy the whole run up to the next escape
      const void *bs = std::memchr(s.data() + i, '\\', n - i);
      const size_t stop =
          bs ? static_cast<size_t>(static_cast<const char *>(bs) - s.data()) : n;
      out.append(s.data() + i, stop - i);
      i = stop;
      continue;
    }
    if (i + 1 >= n) { out += c; ++i; break; } // trailing backslash
    switch (s[i + 1]) {
      case '"':  out += '"';  i += 2; break;
      case '\\': out += '\\'; i += 2; break;
      case '/':  out += '/';  i += 2; break;
      case 'b':  out += '\b'; i += 2; break;
      case 'f':  out += '\f'; i += 2; break;
      case 'n':  out += '\n'; i += 2; break;
      case 'r':  out += '\r'; i += 2; break;
      case 't':  out += '\t'; i += 2; break;
      case 'u': {
        if (i + 6 > n) { out += c; ++i; break; } // incomplete
        int cp = hex4(i + 2);
        if (cp < 0) { out += c; ++i; break; }    // bad hex
        i += 6;
        // U+FFFD substitution keeps decoded() output ALWAYS valid UTF-8: a
        // lone/unpaired surrogate has no Unicode scalar value, so encoding it
        // directly would emit invalid UTF-8 (the WTF-8 bytes ED A0 80 …).  This
        // matches WHATWG/JS TextDecoder and Python errors='replace'.
        constexpr unsigned kReplacement = 0xFFFDu;
        if (cp >= 0xD800 && cp <= 0xDBFF) {       // high surrogate
          if (i + 6 <= n && s[i] == '\\' && s[i + 1] == 'u') {
            int lo = hex4(i + 2);
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
              put_utf8(0x10000u + ((static_cast<unsigned>(cp) - 0xD800u) << 10) +
                       (static_cast<unsigned>(lo) - 0xDC00u));
              i += 6;
              break;
            }
          }
          put_utf8(kReplacement); // lone high surrogate → U+FFFD
        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
          put_utf8(kReplacement); // lone low surrogate → U+FFFD
        } else {
          put_utf8(static_cast<unsigned>(cp)); // BMP scalar value
        }
        break;
      }
      default: out += c; ++i; break; // unknown escape: keep literal
    }
  }
}
inline std::string json_unescape(std::string_view s) {
  std::string out;
  json_unescape_to(out, s);
  return out;
}

// Decode a raw JSON string body into |out|. Strings without a backslash (the
// common case) are a plain copy into the existing buffer.
//
// QBUEM_JSON_RAW_STRINGS (define it for the whole program) restores the behaviour of
// 1.16 and earlier: read<T> / fuse<T> leave the bytes between the quotes untouched,
// for code that unescapes them itself.
#ifdef QBUEM_JSON_RAW_STRINGS
inline constexpr bool kRawStrings = true;
#else
inline constexpr bool kRawStrings = false;
#endif
inline void assign_decoded(std::string &out, std::string_view raw) {
  if (kRawStrings || raw.find('\\') == std::string_view::npos) out.assign(raw);
  else json_unescape_to(out, raw);
}

} // namespace detail (qj_nc)

/// owning `DocumentView` and a 32-bit tape index. It provides zero-copy,
/// on-demand access to parsed JSON nodes. An invalid (null) `Value{}` is
/// returned by any access that fails, such as a missing key or out-of-range
/// index.
class Value {
  DocumentState *doc_ = nullptr;
  uint32_t idx_ = 0;

public:
  Value() = default;
  Value(DocumentState *state, uint32_t idx) noexcept : doc_(state), idx_(idx) {
    acquire_();
  }
  Value(DocumentView handle, uint32_t idx) noexcept
      : doc_(handle.state()), idx_(idx) {
    acquire_();
  }
  // Non-owning handle for the library's own loops and the element an iterator hands out
  // by reference: the atomic reference count costs more than reading the value. Copying
  // or moving it yields an owning Value, so whatever leaves a loop keeps the document.
  struct Borrow {};
  Value(Borrow, DocumentState *state, uint32_t idx) noexcept
      : doc_(state), idx_(idx) {}
  QBUEM_INLINE ~Value() { release_(); }
  Value(const Value &o) noexcept : doc_(o.doc_), idx_(o.idx_) { acquire_(); }
  Value(Value &&o) noexcept : doc_(o.doc_), idx_(o.idx_) { take_(o); }
  Value &operator=(const Value &o) noexcept {
    if (this != &o) {
      Value keep(o); // acquire first: o may live in the document released here
      swap_(keep);
    }
    return *this;
  }
  Value &operator=(Value &&o) noexcept {
    if (this != &o) {
      Value taken(std::move(o));
      swap_(taken);
    }
    return *this;
  }

private:
  bool owns_ = false; // fills padding: sizeof(Value) stays 16

  void acquire_() noexcept {
    if (doc_ && !doc_->shared_) {
      doc_->ref();
      owns_ = true;
    }
  }
  void release_() noexcept {
    if (owns_)
      release_owned_(doc_);
  }
  // Static, so that a Value nobody else sees can live in registers.
  static QBUEM_NOINLINE void release_owned_(DocumentState *doc) noexcept { doc->deref(); }
  QBUEM_INLINE void point_(DocumentState *doc, uint32_t idx) const noexcept {
    Value &self = const_cast<Value &>(*this); // only for the slot of an iterator
    if (QBUEM_UNLIKELY(owns_)) release_owned_(doc_);
    self.doc_ = doc;
    self.idx_ = idx;
    self.owns_ = false;
  }
  void take_(Value &o) noexcept {
    if (o.owns_) {
      owns_ = true;
      o.owns_ = false;
    } else {
      acquire_();
    }
    o.doc_ = nullptr;
  }
  void swap_(Value &o) noexcept {
    std::swap(doc_, o.doc_);
    std::swap(idx_, o.idx_);
    std::swap(owns_, o.owns_);
  }

public:
  // ── Internal: effective type after mutations ──────────────────────────────

private:
  // Pure: tells the compiler that what it has loaded is still good after the call.
  [[gnu::pure]] QBUEM_NOINLINE TapeNodeType edited_type_() const noexcept {
    if (doc_->deleted_.count(idx_)) return TapeNodeType::Null;
    auto it = doc_->mutations_.find(idx_);
    return it != doc_->mutations_.end() ? it->second.type : doc_->tape[idx_].type();
  }
  QBUEM_INLINE TapeNodeType effective_type_() const noexcept {
    if (QBUEM_UNLIKELY(!doc_))
      return TapeNodeType::Null;
    if (QBUEM_UNLIKELY(doc_->edited_)) return edited_type_();
    return doc_->tape[idx_].type();
  }

public:
  // ── Type checkers

  /// Returns true if this Value points to a valid parsed node.
  /// A default-constructed or missing Value returns false.
  bool is_valid() const noexcept { return doc_ != nullptr; }

  QBUEM_INLINE bool is_null() const noexcept {
    if (!doc_)
      return false;
    return effective_type_() == TapeNodeType::Null;
  }
  QBUEM_INLINE bool is_bool() const noexcept {
    if (!doc_)
      return false;
    const auto t = effective_type_();
    return t == TapeNodeType::BooleanTrue || t == TapeNodeType::BooleanFalse;
  }
  QBUEM_INLINE bool is_int() const noexcept {
    if (!doc_)
      return false;
    return effective_type_() == TapeNodeType::Integer;
  }
  QBUEM_INLINE bool is_double() const noexcept {
    if (!doc_)
      return false;
    const auto t = effective_type_();
    return t == TapeNodeType::Double || t == TapeNodeType::NumberRaw;
  }
  QBUEM_INLINE bool is_number() const noexcept {
    if (!doc_)
      return false;
    const auto t = effective_type_();
    return t == TapeNodeType::Integer || t == TapeNodeType::Double ||
           t == TapeNodeType::NumberRaw;
  }
  QBUEM_INLINE bool is_string() const noexcept {
    if (!doc_)
      return false;
    return effective_type_() == TapeNodeType::StringRaw;
  }
  QBUEM_INLINE bool is_object() const noexcept {
    if (!doc_)
      return false;
    return effective_type_() == TapeNodeType::ObjectStart;
  }
  QBUEM_INLINE bool is_array() const noexcept {
    if (!doc_)
      return false;
    return effective_type_() == TapeNodeType::ArrayStart;
  }

  /// Returns the type of this value, correctly accounting for live mutations.
  TapeNodeType type() const noexcept { return effective_type_(); }

  /// Internal: Returns the tape index of this value.
  uint32_t index() const noexcept { return idx_; }

  /// Internal: Returns the DocumentState pointer.
  DocumentState *state() const noexcept { return doc_; }

  // ── set<T>(): write / mutate a value
  //
  // Replaces the value at this tape position with a new value.
  // The mutation is stored in doc_->mutations_ (overlay map).
  // Subsequent as<T>(), type checkers, and dump() reflect the mutation.
  //
  // Structural mutations (object keys, array elements) are not supported here
  // — set() targets scalar replacement at an existing tape position.

  void set(std::nullptr_t) {
    if (!doc_)
      return;
    doc_->edit_().mutations_[idx_] = {TapeNodeType::Null, {}};
    doc_->last_dump_size_ = 0; // invalidate size cache
  }

  void set(bool b) {
    if (!doc_)
      return;
    doc_->edit_().mutations_[idx_] = {
        b ? TapeNodeType::BooleanTrue : TapeNodeType::BooleanFalse, {}};
    doc_->last_dump_size_ = 0;
  }

  template <JsonInteger T> void set(T val) {
    if (!doc_)
      return;
    char buf[24];
    // Dispatch on signedness so unsigned values above INT64_MAX serialize
    // correctly (static_cast<int64_t>(UINT64_MAX) would emit "-1").
    char *ptr = std::is_unsigned_v<T>
                    ? detail::qj_nc::to_chars(buf, static_cast<uint64_t>(val))
                    : detail::qj_nc::to_chars(buf, static_cast<int64_t>(val));
    doc_->edit_().mutations_[idx_] = {TapeNodeType::Integer, std::string(buf, ptr)};
    doc_->last_dump_size_ = 0;
  }

  template <JsonFloat T> void set(T val) {
    if (!doc_)
      return;
    char buf[40];
    char *ptr = detail::qj_nc::to_chars(buf, static_cast<double>(val));
    doc_->edit_().mutations_[idx_] = {TapeNodeType::Double, std::string(buf, ptr)};
    doc_->last_dump_size_ = 0;
  }

  void set(std::string_view s) {
    if (!doc_)
      return;
    doc_->edit_().mutations_[idx_] = {TapeNodeType::StringRaw, std::string(s)};
    doc_->last_dump_size_ = 0;
  }
  void set(const std::string &s) { set(std::string_view(s)); }
  void set(const char *s) { set(std::string_view(s)); }

  // unset() — undo a previous set() and revert to the original parsed value.
  //
  // Removes the mutation overlay for this tape position so that subsequent
  // reads (as<T>(), type_name(), dump()) return the value that was present
  // in the original parsed JSON.
  //
  // Important: this is NOT a "reset to null".  After unset():
  //   - type_name() reflects the *original* parsed type (e.g. still "bool"
  //     if the parsed value was a boolean)
  //   - as<T>() returns the original parsed value
  //
  // unset() only affects the scalar mutation overlay (mutations_).  Keys
  // added via insert() or elements added via push_back() are unaffected.
  // On an invalid Value (doc_=nullptr) this is a no-op.
  void unset() {
    if (!doc_)
      return;
    doc_->mutations_.erase(idx_);
    doc_->last_dump_size_ = 0;
  }

  // ── operator= write overloads ─────────────────────────────────────────────
  //
  // Enables: root["key"] = 42;  root["arr"][0] = "text";
  // Each overload delegates to set() and returns *this for chaining.
  // The compiler-generated copy assignment (Value& = const Value&) is
  // retained for view-copy semantics (root["x"] = other_value_ref).

  Value &operator=(std::nullptr_t) {
    set(nullptr);
    return *this;
  }
  Value &operator=(bool b) {
    set(b);
    return *this;
  }
  Value &operator=(const char *s) {
    set(s);
    return *this;
  }
  Value &operator=(std::string_view s) {
    set(s);
    return *this;
  }
  Value &operator=(const std::string &s) {
    set(s);
    return *this;
  }

  template <JsonInteger T> Value &operator=(T val) {
    set(val);
    return *this;
  }

  template <JsonFloat T> Value &operator=(T val) {
    set(val);
    return *this;
  }

  // ── Safe optional-chain access ────────────────────────────────────────────
  //
  // get(key/idx) starts — or continues — an optional chain.  The return
  // type is SafeValue (defined below), which propagates std::nullopt
  // silently through every subsequent operator[] so the chain NEVER throws.
  //
  // Usage:
  //   auto id = root.get("user")["id"].as<int>();     // std::optional<int>
  //   int  id = root.get("user")["id"].value_or(-1);  // int with default
  //
  // These are declared here and defined out-of-line after SafeValue.
  SafeValue get(std::string_view key) const;
  SafeValue get(const char *key) const;
  SafeValue get(size_t idx) const;
  SafeValue get(int idx) const;

  // ── Internal: skip past the value at tape[idx], return next tape index ─────
  // O(n) walk for nested objects/arrays; O(1) for scalar types.

private:
  uint32_t skip_value_(uint32_t idx) const noexcept {
    return skip_val_s_(doc_, idx);
  }

public:
  // ── Navigation: operator[] and find
  //
  // qbuem-json API philosophy:
  //   operator[](key/idx)   — non-throwing: returns an invalid Value{}
  //                           (is_valid() == false) when the key or index is
  //                           absent.  Use if(v) / v.is_valid() to check.
  //                           Use find() when you need an explicit optional.
  //   find(key)             — returns std::optional<Value> (no-throw)
  //
  // This is our own pattern: subscript for convenient chained access, find()
  // for conditional access — both non-throwing and composable.

  // const char* overload — exact match for string literals, avoids ambiguity
  // with built-in operator[](long, const char*) that would otherwise be
  // considered when Value has an implicit arithmetic conversion.
  Value operator[](const char *key) const {
    return (*this)[std::string_view(key)];
  }

  // operator[] — non-throwing: returns invalid Value{} (doc_=nullptr) when
  // the key or index is missing instead of throwing.  This enables safe chains:
  //   auto v = root["a"]["b"]["c"];   // never throws; check with if(v)
  //   int x  = root["a"]["b"].value_or(0); // via SafeValue chain
  //
  // Duplicate keys: RFC 8259 §4 permits them ("names SHOULD be unique").  When
  // an object contains the same key twice, this DOM lookup returns the FIRST
  // occurrence (first-wins).  Note that the Nexus engine (fuse<T>) is LAST-wins
  // — it overwrites the field on each occurrence — so the two engines resolve a
  // duplicate differently.  Both are deterministic.  If duplicate keys carry
  // security meaning in untrusted input, reject or canonicalize upstream; do not
  // rely on cross-engine agreement.
  Value operator[](std::string_view key) const {
    if (!is_object())
      return {};
    if (QBUEM_LIKELY(!doc_->edited_)) {
      const uint32_t at = member_(key);
      return at ? Value(doc_, at) : Value();
    }
    uint32_t i = idx_ + 1;
    const size_t ntape = doc_->tape.size();
    while (i < ntape) {
      const auto t = doc_->tape[i].type();
      if (t == TapeNodeType::ObjectEnd)
        break;
      // Skip deleted keys transparently
      if (QBUEM_UNLIKELY(!doc_->deleted_.empty() && doc_->deleted_.count(i))) {
        i = skip_value_(i + 1);
        continue;
      }
      const TapeNode &kn = doc_->tape[i];
      const char *kdata = doc_->source.data() + kn.offset;
      const size_t klen = kn.length();
      if (klen == key.size() && std::memcmp(kdata, key.data(), klen) == 0)
        return Value(doc_, i + 1);
      i = skip_value_(i + 1);
    }
    if (QBUEM_UNLIKELY(doc_->has_escapes_()))
      if (const uint32_t at = escaped_key_(key)) return Value(doc_, at + 1);
    if (QBUEM_UNLIKELY(!doc_->additions_.empty())) {
      auto ait = doc_->additions_.find(idx_);
      if (ait != doc_->additions_.end()) {
        for (const auto &p : ait->second) {
          if (is_key_(p.first, key)) {
            DocumentState *synth = doc_->get_synthetic(p.second);
            return Value(synth, 0);
          }
        }
      }
    }
    return {};
  }

  // int overload — prevents implicit conversion of int literals through
  // arithmetic operator T() to ambiguous built-in subscript.
  Value operator[](int index) const {
    if (index < 0)
      return {};
    return (*this)[static_cast<size_t>(index)];
  }
  // unsigned int overload — resolves ambiguity between int and size_t
  Value operator[](unsigned int index) const {
    return (*this)[static_cast<size_t>(index)];
  }

  Value operator[](size_t index) const {
    if (!is_array())
      return {};
    if (QBUEM_LIKELY(!doc_->edited_)) {
      const TapeNode *const base = doc_->tape.base;
      uint32_t i = idx_ + 1;
      for (; !is_end_(base[i]); --index, i = after_(doc_, i))
        if (index == 0) return Value(doc_, i);
      return {};
    }
    uint32_t i = idx_ + 1;
    const size_t ntape = doc_->tape.size();
    size_t count = 0;
    while (i < ntape) {
      const auto t = doc_->tape[i].type();
      if (t == TapeNodeType::ArrayEnd)
        break;
      // Skip deleted elements transparently
      if (QBUEM_UNLIKELY(!doc_->deleted_.empty() && doc_->deleted_.count(i))) {
        i = skip_value_(i);
        continue;
      }
      if (count == index)
        return Value(doc_, i);
      i = skip_value_(i);
      ++count;
    }

    // Check array_insertions_
    if (QBUEM_UNLIKELY(!doc_->array_insertions_.empty())) {
      auto iit = doc_->array_insertions_.find(idx_);
      if (iit != doc_->array_insertions_.end()) {
        for (const auto &ins : iit->second) {
          if (ins.index == index) {
            DocumentState *synth = doc_->get_synthetic(ins.data);
            return Value(synth, 0);
          }
        }
      }
    }
    return {};
  }

private:
  // Whether |raw|, a key as it stands in the document, means |key|. The raw spelling is
  // accepted too: it is what items() and keys() hand out.
  static bool is_key_(std::string_view raw, std::string_view key) {
    if (raw == key) return true;
    return !raw.empty() && std::memchr(raw.data(), '\\', raw.size()) &&
           detail::json_unescape(raw) == key;
  }
  // The tape index of a member whose key is |key| but written with escapes; 0 if none.
  // Node of the value of |key| in this object of an unedited document, or 0.
  QBUEM_INLINE uint32_t member_(std::string_view key) const {
    const TapeNode *const base = doc_->tape.base;
    const char *const text = doc_->source.data();
    for (uint32_t i = idx_ + 1; !is_end_(base[i]); i = after_(doc_, i + 1))
      if (base[i].length() == key.size() &&
          std::memcmp(text + base[i].offset, key.data(), key.size()) == 0)
        return i + 1;
    if (QBUEM_UNLIKELY(doc_->has_escapes_()))
      if (const uint32_t at = escaped_key_(key)) return at + 1;
    return 0;
  }

  QBUEM_NOINLINE uint32_t escaped_key_(std::string_view key) const {
    const TapeNode *const base = doc_->tape.base;
    const auto size = static_cast<uint32_t>(doc_->tape.size());
    for (uint32_t i = idx_ + 1; i < size && base[i].type() != TapeNodeType::ObjectEnd;
         i = skip_value_(i + 1)) {
      const std::string_view raw(doc_->source.data() + base[i].offset, base[i].length());
      if (raw.size() > key.size() && is_key_(raw, key) &&
          (doc_->deleted_.empty() || !doc_->deleted_.count(i)))
        return i;
    }
    return 0;
  }

public:
  // Internal (detail::FieldCursor): calls fn(value) for |key| if present, with a
  // borrowed handle. |next| is the resume point, see there.
  template <typename Fn>
  void with_member_(std::string_view key, uint32_t &next, Fn &fn) const {
    if (!doc_)
      return;
    if (QBUEM_UNLIKELY(!doc_->deleted_.empty() || !doc_->additions_.empty() ||
                       !doc_->mutations_.empty())) {
      if (auto v = find(key))
        fn(*v);
      return;
    }
    const TapeNode *base = doc_->tape.base;
    if (base[idx_].type() != TapeNodeType::ObjectStart)
      return;
    if (next == 0)
      next = idx_ + 1;
    const uint32_t size = static_cast<uint32_t>(doc_->tape.size());
    for (uint32_t i = next; i < size && base[i].type() != TapeNodeType::ObjectEnd;) {
      const uint32_t after = skip_value_(i + 1);
      if (base[i].length() == key.size() &&
          std::memcmp(doc_->source.data() + base[i].offset, key.data(), key.size()) == 0) {
        if (i == next)
          next = after;
        fn(Value(Borrow{}, doc_, i + 1));
        return;
      }
      i = after;
    }
    if (QBUEM_UNLIKELY(doc_->has_escapes_()))
      if (const uint32_t at = escaped_key_(key)) fn(Value(Borrow{}, doc_, at + 1));
  }

  // find() — returns optional<Value>; respects deleted keys.
  std::optional<Value> find(std::string_view key) const {
    if (!is_object())
      return std::nullopt;
    if (QBUEM_LIKELY(!doc_->edited_)) {
      const uint32_t at = member_(key);
      return at ? std::optional<Value>(Value(doc_, at)) : std::nullopt;
    }
    uint32_t i = idx_ + 1;
    const size_t ntape = doc_->tape.size();
    while (i < ntape) {
      const auto t = doc_->tape[i].type();
      if (t == TapeNodeType::ObjectEnd)
        break;
      if (QBUEM_UNLIKELY(!doc_->deleted_.empty() && doc_->deleted_.count(i))) {
        i = skip_value_(i + 1);
        continue;
      }
      const TapeNode &kn = doc_->tape[i];
      const char *kdata = doc_->source.data() + kn.offset;
      const size_t klen = kn.length();
      if (klen == key.size() && std::memcmp(kdata, key.data(), klen) == 0)
        return Value(doc_, i + 1);
      i = skip_value_(i + 1);
    }
    if (QBUEM_UNLIKELY(doc_->has_escapes_()))
      if (const uint32_t at = escaped_key_(key)) return Value(doc_, at + 1);
    // Key not found in tape, check additions_
    if (QBUEM_UNLIKELY(!doc_->additions_.empty())) {
      auto ait = doc_->additions_.find(idx_);
      if (ait != doc_->additions_.end()) {
        for (const auto &p : ait->second) {
          if (is_key_(p.first, key)) {
            DocumentState *synth = doc_->get_synthetic(p.second);
            return Value(synth, 0);
          }
        }
      }
    }
    return std::nullopt;
  }

  // ── Size (respects deletions + additions) ──────────────────────────────────

  size_t size() const noexcept {
    if (!doc_)
      return 0;
    const auto t = doc_->tape[idx_].type();
    const size_t ntape = doc_->tape.size();
    if (t == TapeNodeType::ArrayStart) {
      uint32_t i = idx_ + 1;
      size_t count = 0;
      while (i < ntape && doc_->tape[i].type() != TapeNodeType::ArrayEnd) {
        if (QBUEM_UNLIKELY(!doc_->deleted_.empty() &&
                           doc_->deleted_.count(i))) {
          i = skip_value_(i);
        } else {
          i = skip_value_(i);
          ++count;
        }
      }
      if (!doc_->array_insertions_.empty()) {
        auto iit = doc_->array_insertions_.find(idx_);
        if (iit != doc_->array_insertions_.end())
          count += iit->second.size();
      }
      // push_back() appends to additions_; count those too
      if (!doc_->additions_.empty()) {
        auto ait = doc_->additions_.find(idx_);
        if (ait != doc_->additions_.end())
          count += ait->second.size();
      }
      return count;
    }
    if (t == TapeNodeType::ObjectStart) {
      uint32_t i = idx_ + 1;
      size_t count = 0;
      while (i < ntape && doc_->tape[i].type() != TapeNodeType::ObjectEnd) {
        if (QBUEM_UNLIKELY(!doc_->deleted_.empty() &&
                           doc_->deleted_.count(i))) {
          i = skip_value_(i + 1); // skip deleted key+value
        } else {
          i = skip_value_(i + 1);
          ++count;
        }
      }
      if (!doc_->additions_.empty()) {
        auto ait = doc_->additions_.find(idx_);
        if (ait != doc_->additions_.end())
          count += ait->second.size();
      }
      return count;
    }
    return 0;
  }

  bool empty() const noexcept { return size() == 0; }

  // ── as<T>(): typed value extraction
  //
  // qbuem-json unique pattern: as<T>() is the single canonical accessor.
  // Throws std::runtime_error on type mismatch.
  // try_as<T>() is the non-throwing variant, returning std::optional<T>.
  //
  // Supported types:
  //   bool, int64_t (+ all integral types via cast), double (+ float),
  //   std::string, std::string_view

  template <typename T> QBUEM_INLINE T as() const {
    if (QBUEM_UNLIKELY(!doc_ || doc_->edited_)) {
      T out{};
      if (as_overlay_(out))
        return out;
    }
    // No mutation — read from tape (original fast path)
    if constexpr (std::is_same_v<T, bool>) {
      const auto t = doc_->tape[idx_].type();
      if (t == TapeNodeType::BooleanTrue)
        return true;
      if (t == TapeNodeType::BooleanFalse)
        return false;
      throw std::runtime_error("qbuem::Value::as<bool>: not a boolean");
    } else if constexpr (std::is_integral_v<T>) {
      const auto t = doc_->tape[idx_].type();
      if (t != TapeNodeType::Integer && t != TapeNodeType::NumberRaw)
        throw std::runtime_error("qbuem::Value::as<integral>: not an integer");
      const TapeNode &nd = doc_->tape[idx_];
      const char *beg = doc_->source.data() + nd.offset;
      const char *end = beg + nd.length();
      if (QBUEM_LIKELY(nd.offset >= 16)) {
        const bool neg = *beg == '-';
        const size_t n = nd.length() - neg;
        uint64_t v;
        if (QBUEM_LIKELY(n - 1 < 16 && (std::is_signed_v<T> || !neg) &&
                         detail::digits_before(end, n, v)) &&
            QBUEM_LIKELY(v <= static_cast<uint64_t>(std::numeric_limits<T>::max())))
          return static_cast<T>(neg ? 0 - v : v);
      }
      return detail::to_integral_checked<T>(beg, end);
    } else if constexpr (std::is_floating_point_v<T>) {
      const auto t = doc_->tape[idx_].type();
      if (t != TapeNodeType::Double && t != TapeNodeType::NumberRaw &&
          t != TapeNodeType::Integer)
        throw std::runtime_error("qbuem::Value::as<float>: not a number");
      const TapeNode &nd = doc_->tape[idx_];
      const char *beg = doc_->source.data() + nd.offset;
      // The literal delimits itself; the source end allows whole-word loads.
      const char *end = doc_->source.data() + doc_->source.size();
      double val;
      if (t == TapeNodeType::Integer) {
        const bool neg = *beg == '-';
        const size_t n = nd.length() - neg;
        uint64_t v;
        if (QBUEM_LIKELY(nd.offset >= 16 && n - 1 < 16) &&
            QBUEM_LIKELY(detail::digits_before(beg + nd.length(), n, v))) {
          val = static_cast<double>(static_cast<int64_t>(v)); // rounds once
          return static_cast<T>(neg ? -val : val);
        }
      } else if (QBUEM_LIKELY(nd.offset >= 16 && end - beg >= 16) &&
          QBUEM_LIKELY(detail::qj_nc::parse_f64_known(beg, beg + nd.length(), val)))
        return static_cast<T>(val);
      return static_cast<T>(detail::qj_nc::parse_f64(beg, end));
    } else if constexpr (std::is_same_v<T, std::string_view>) {
      // NOTE: returns the RAW on-the-wire bytes between the quotes — escape
      // sequences (\n, \", \uXXXX, …) are NOT decoded (this is a zero-copy view
      // into the source).  Use decoded() if you need the logical string value.
      if (doc_->tape[idx_].type() != TapeNodeType::StringRaw)
        throw std::runtime_error("qbuem::Value::as<string_view>: not a string");
      const TapeNode &nd = doc_->tape[idx_];
      return std::string_view(doc_->source.data() + nd.offset, nd.length());
    } else if constexpr (std::is_same_v<T, std::string>) {
      std::string out; // the text; as written with QBUEM_JSON_RAW_STRINGS
      detail::assign_decoded(out, as<std::string_view>());
      return out;
    } else {
      static_assert(sizeof(T) == 0, "qbuem::Value::as<T>: unsupported type");
    }
  }

private:
  // as<T>() for a missing value or a document with pending edits. Returns false
  // if this value itself is unedited, i.e. the tape still holds it.
  template <typename T> QBUEM_NOINLINE bool as_overlay_(T &out) const {
    if (!doc_ || (!doc_->deleted_.empty() && doc_->deleted_.count(idx_)))
      throw std::runtime_error(
          "qbuem::Value::as: value is missing, invalid, or deleted");
    // Check mutation overlay first — O(1) unordered_map lookup, only paid
    // when mutations_ is non-empty (guarded by QBUEM_UNLIKELY branch).
    if (QBUEM_UNLIKELY(!doc_->mutations_.empty())) {
      auto mit = doc_->mutations_.find(idx_);
      if (mit != doc_->mutations_.end()) {
        const MutationEntry &m = mit->second;
        if constexpr (std::is_same_v<T, bool>) {
          if (m.type == TapeNodeType::BooleanTrue)
            { out = true; return true; }
          if (m.type == TapeNodeType::BooleanFalse)
            { out = false; return true; }
          throw std::runtime_error("qbuem::Value::as<bool>: not a boolean");
        } else if constexpr (std::is_integral_v<T>) {
          if (m.type != TapeNodeType::Integer)
            throw std::runtime_error(
                "qbuem::Value::as<integral>: not an integer");
          { out = detail::to_integral_checked<T>(
              m.data.data(), m.data.data() + m.data.size()); return true; }
        } else if constexpr (std::is_floating_point_v<T>) {
          if (m.type != TapeNodeType::Double && m.type != TapeNodeType::Integer)
            throw std::runtime_error("qbuem::Value::as<float>: not a number");
          const char *beg = m.data.data();
          const char *end = beg + m.data.size();
          double val = detail::qj_nc::parse_f64(beg, end);
          { out = static_cast<T>(val); return true; }
        } else if constexpr (std::is_same_v<T, std::string_view>) {
          if (m.type != TapeNodeType::StringRaw)
            throw std::runtime_error(
                "qbuem::Value::as<string_view>: not a string");
          { out = std::string_view(m.data); return true; }
        } else if constexpr (std::is_same_v<T, std::string>) {
          if (m.type != TapeNodeType::StringRaw)
            throw std::runtime_error("qbuem::Value::as<string>: not a string");
          { out = m.data; return true; }
        }
      }
    }
    return false;
  }

public:
  // decoded(): the logical string value with JSON escape sequences DECODED
  // (\" \\ \/ \b \f \n \r \t and \uXXXX, including surrogate pairs → UTF-8).
  // Like as<std::string>(), but not affected by QBUEM_JSON_RAW_STRINGS.
  // Throws if the value is not a string.  O(n), allocates.
  [[nodiscard]] std::string decoded() const {
    std::string_view raw = as<std::string_view>();
    if (raw.data() != doc_->source.data() + doc_->tape[idx_].offset)
      return std::string(raw); // set by the program: plain text already
    return detail::json_unescape(raw);
  }

  // The same text without an allocation per call: a view into the document if the
  // string has no escapes (the usual case), else into `buffer`, which is overwritten.
  // The view is good as long as the document and the buffer stay as they are.
  [[nodiscard]] std::string_view decoded(std::string &buffer) const {
    const std::string_view raw = as<std::string_view>();
    if (raw.empty() || !std::memchr(raw.data(), '\\', raw.size()) ||
        raw.data() != doc_->source.data() + doc_->tape[idx_].offset)
      return raw;
    buffer.clear();
    detail::json_unescape_to(buffer, raw);
    return buffer;
  }

  // try_as<T>(): std::nullopt instead of an exception if the value is no T. Only
  // std::bad_alloc still gets out: out of memory is not "no such value".
  // Constrained to JsonReadable types; ill-formed for unsupported T.
  template <JsonReadable T> std::optional<T> try_as() const {
    try {
      return as<T>();
    } catch (const std::bad_alloc &) {
      throw;
    } catch (...) {
      return std::nullopt;
    }
  }

  // ── Implicit conversion
  //
  // Enables: int age = doc["age"];  std::string name = doc["name"];
  // Restricted to arithmetic types and std::string/string_view to prevent
  // accidental conversions.

  template <JsonReadable T> operator T() const { return as<T>(); }

  // ── Null / validity check

  explicit operator bool() const noexcept { return doc_ != nullptr; }

  // ── Serialization ─────────────────────────────────────────────────────────
  //
  // dump()           — compact JSON string for this value (subtree only)
  // dump(string&)    — buffer-reuse variant
  // dump(int indent) — pretty-printed with 'indent' spaces per level
  //
  // flat-buffer rewrite.
  // Instead of 3 × std::string::append per token (with bounds-check +
  // size-update overhead on every call), we pre-allocate a raw char buffer
  // and write directly via a pointer.  The buffer is large enough to hold
  // compact JSON that is never larger than the pretty-printed source.
  // At the end we create one std::string from the exact byte count.
  //
  // Separator logic uses three 64-bit bit-stacks (max depth 64, sufficient
  // for all real JSON).  All state lives in CPU registers — no stack arrays.
  //   obj_bits  — bit (top): depth is an object (clear = array)
  //   key_bits  — bit (top): next element in object is a key
  //   sep_bits  — bit (top): separator needed (has ≥1 element already)
  // Replaces four bool[1024] arrays (4 KB stack) with 24 bytes.
  std::string dump() const {
    if (!doc_ || doc_->tape.size() == 0)
      return "null";
    // Delegate to structural dump when deletions/additions are present
    if (QBUEM_UNLIKELY(!doc_->deleted_.empty() || !doc_->additions_.empty() ||
                       !doc_->array_insertions_.empty()))
      return dump_changes_();
    // Subtree (non-root): use separate path to avoid polluting the hot loop
    if (QBUEM_UNLIKELY(idx_ != 0))
      return dump_subtree_();
    const char *src = doc_->source.data();
    [[maybe_unused]] const size_t src_sz = doc_->source.size();
    const size_t ntape = doc_->tape.size();

    // separators pre-computed by parser into meta bits 23-16.
    //   sep == 0x00 → no separator   sep == 0x01 → comma   sep == 0x02 → colon
    // Hot path: root dump (idx_==0) — original loop, zero extra overhead.
    size_t mutation_extra = 0;
    for (const auto &[k, m] : doc_->mutations_)
      mutation_extra += m.data.size() * 6 + 16; // *6: worst-case escape growth
    // Account for per-token overhead (quotes, colons, commas) + safety margin
    const size_t buf_cap = doc_->source.size() + (ntape * 2) + 64 + mutation_extra;
    std::string out;
    out.resize(buf_cap);
    char *w = out.data();
    char *w0 = w;

    for (size_t i = 0; i < ntape; ++i) {
      const TapeNode &nd = doc_->tape[i];
      const auto type = nd.type();
      const uint8_t sep = nd.separator();

      // Write pre-computed separator (branch-free for common case)
      // attempt (sep-per-case + StringRaw batch write) REVERTED:
      // moving sep write inside each switch case changed the LTO code layout,
      // causing citm parse to regress from +21% to +4.5% vs yyjson.
      // Root cause: same PGO/LTO cross-contamination pattern as /66-B.
      // The serialize loop and parse code share one LTO unit — any structural
      // change to the serialize switch affects parse I-cache layout.
      // branchless sep write — table lookup + conditional advance.
      // sep=0 writes '\0' harmlessly; switch case always overwrites it.
      // Saves 2 instructions + eliminates 1 branch vs conditional write.
#if QBUEM_ARCH_APPLE_SILICON
      {
        static constexpr char kSepChars[3] = {'\0', ',', ':'};
        *w = kSepChars[sep];
        w += static_cast<size_t>(sep != 0);
      }
#else
      if (sep)
        *w++ = (sep == 0x02u) ? ':' : ',';
#endif

      // Mutation overlay — only paid when mutations_ non-empty (rare path).
      // Separator already written above; write mutated scalar and skip switch.
      if (QBUEM_UNLIKELY(!doc_->mutations_.empty())) {
        auto mit = doc_->mutations_.find(static_cast<uint32_t>(i));
        if (mit != doc_->mutations_.end()) {
          const MutationEntry &m = mit->second;
          switch (m.type) {
          case TapeNodeType::Null:
            std::memcpy(w, "null", 4);
            w += 4;
            break;
          case TapeNodeType::BooleanTrue:
            std::memcpy(w, "true", 4);
            w += 4;
            break;
          case TapeNodeType::BooleanFalse:
            std::memcpy(w, "false", 5);
            w += 5;
            break;
          case TapeNodeType::StringRaw:
            *w++ = '"';
            w = write_escaped_(w, m.data); // escape user-set string content
            *w++ = '"';
            break;
          default: // Integer, Double
            std::memcpy(w, m.data.data(), m.data.size());
            w += m.data.size();
            break;
          }
          continue;
        }
      }

      switch (type) {

      case TapeNodeType::ObjectStart:
        *w++ = '{';
        break;
      case TapeNodeType::ObjectEnd:
        *w++ = '}';
        break;
      case TapeNodeType::ArrayStart:
        *w++ = '[';
        break;
      case TapeNodeType::ArrayEnd:
        *w++ = ']';
        break;

      case TapeNodeType::StringRaw: {
        const uint32_t slen = nd.length();
        const char *sp = src + nd.offset;
        *w++ = '"';
#if QBUEM_HAS_NEON
        // NEON overlapping-pair copy for 17–31-byte strings.
        // For slen in [17,31]: two 16B VLD1Q+VST1Q stores cover all bytes.
        //   Store 1: w[0..15]  (first 16B of string)
        //   Store 2: w[slen-16..slen-1]  (last 16B of string, overlaps)
        // The overlap region is written twice with identical data — correct.
        // Source read: sp+slen-16 ≤ sp+15 < sp+slen (closing '"') — in-bounds.
        // Eliminates the 16B+cascade branch chain for 96%+ of twitter strings.
        //
        // For slen ≤ 16: scalar 8-4-1 cascade (fast for short keys).
        // For slen ≥ 32: std::memcpy (large values, dispatch overhead
        // amortised). : Restructured branch order — slen 1-16 (95%+
        // of citm/twitter) checked FIRST → 2 branches in hot path vs 3 (saves 1
        // branch/string). Code size: ~13 instructions vs ~16 → smaller hot-path
        // I-cache footprint. Generic NEON (non-M1): structure
        // unchanged.
#if QBUEM_ARCH_APPLE_SILICON
        if (QBUEM_LIKELY(slen <= 16)) {
          if (QBUEM_LIKELY(sp + 16 <= src + src_sz)) {
            vst1q_u8(reinterpret_cast<uint8_t *>(w),
                     vld1q_u8(reinterpret_cast<const uint8_t *>(sp)));
            w += slen;
          } else {
            std::memcpy(w, sp, slen);
            w += slen;
          }
        } else if (QBUEM_LIKELY(slen <= 31)) {
          const uint8_t *up = reinterpret_cast<const uint8_t *>(sp);
          uint8_t *uw = reinterpret_cast<uint8_t *>(w);
          vst1q_u8(uw, vld1q_u8(up));
          vst1q_u8(uw + slen - 16, vld1q_u8(up + slen - 16));
          w += slen;
        } else {
          std::memcpy(w, sp, slen);
          w += slen;
        }
#else  // generic NEON (non-Apple-Silicon): structure
        if (QBUEM_LIKELY(slen <= 31)) {
          if (slen >= 17) {
            const uint8_t *up = reinterpret_cast<const uint8_t *>(sp);
            uint8_t *uw = reinterpret_cast<uint8_t *>(w);
            vst1q_u8(uw, vld1q_u8(up));
            vst1q_u8(uw + slen - 16, vld1q_u8(up + slen - 16));
            w += slen;
          } else {
            uint32_t rem = slen;
            if (rem >= 16) {
              uint64_t a, b;
              std::memcpy(&a, sp, 8);
              std::memcpy(&b, sp + 8, 8);
              std::memcpy(w, &a, 8);
              std::memcpy(w + 8, &b, 8);
              sp += 16;
              w += 16;
              rem = 0;
            }
            if (rem >= 8) {
              uint64_t a;
              std::memcpy(&a, sp, 8);
              std::memcpy(w, &a, 8);
              sp += 8;
              w += 8;
              rem -= 8;
            }
            if (rem >= 4) {
              uint32_t a;
              std::memcpy(&a, sp, 4);
              std::memcpy(w, &a, 4);
              sp += 4;
              w += 4;
              rem -= 4;
            }
            while (rem--)
              *w++ = *sp++;
          }
        } else {
          std::memcpy(w, sp, slen);
          w += slen;
        }
#endif // QBUEM_ARCH_APPLE_SILICON
#else
        // Unrolled 16-8-4-1 copy: avoids glibc dispatch overhead
        // for short strings (twitter.json avg 16.9 chars, 84% ≤ 24 chars).
        // attempt: SSE2 overlapping-pair for 17–31B was REVERTED.
        // The SSE2 stores altered the PGO profile (LTO cross-contamination),
        // causing citm parse to regress +14% (598→684μs) for only −5% serialize
        // gain. Scalar 16-8-4-1 preserves parse performance.
        if (QBUEM_LIKELY(slen <= 31)) {
          uint32_t rem = slen;
          if (rem >= 16) {
            uint64_t a, b;
            std::memcpy(&a, sp, 8);
            std::memcpy(&b, sp + 8, 8);
            std::memcpy(w, &a, 8);
            std::memcpy(w + 8, &b, 8);
            sp += 16;
            w += 16;
            rem -= 16;
          }
          if (rem >= 8) {
            uint64_t a;
            std::memcpy(&a, sp, 8);
            std::memcpy(w, &a, 8);
            sp += 8;
            w += 8;
            rem -= 8;
          }
          if (rem >= 4) {
            uint32_t a;
            std::memcpy(&a, sp, 4);
            std::memcpy(w, &a, 4);
            sp += 4;
            w += 4;
            rem -= 4;
          }
          while (rem--)
            *w++ = *sp++;
        } else {
          std::memcpy(w, sp, slen);
          w += slen;
        }
#endif // QBUEM_HAS_NEON
        *w++ = '"';
        break;
      }

      case TapeNodeType::Integer:
      case TapeNodeType::NumberRaw:
      case TapeNodeType::Double: {
        const uint32_t nlen = nd.length();
        std::memcpy(w, src + nd.offset, nlen);
        w += nlen;
        break;
      }

      case TapeNodeType::BooleanTrue:
        std::memcpy(w, "true", 4);
        w += 4;
        break;
      case TapeNodeType::BooleanFalse:
        std::memcpy(w, "false", 5);
        w += 5;
        break;
      case TapeNodeType::Null:
        std::memcpy(w, "null", 4);
        w += 4;
        break;

      default:
        break;
      }
    }

    out.resize(static_cast<size_t>(w - w0));
    return out;
  }

  // Buffer-reuse dump() overload.
  //
  // Serializes into a caller-provided std::string, amortising malloc+free
  // across repeated calls on the same document (streaming, hot loops).
  //
  // Usage:
  //   std::string buf;
  //   for (...) { root.dump(buf); process(buf); }
  //
  // uses last_dump_size_ to resize to the exact output size from
  // the previous call instead of buf_cap.  For a fixed document the output
  // size is constant, so resize(last_dump_size_) is a no-op on the 2nd+
  // call (out.size() already equals last_dump_size_) — zero zero-fill cost.
  // The first call still uses buf_cap to guarantee sufficient capacity.
  //
  // LTO safety: do NOT mark this NOINLINE.  The compiler
  // will inline it at call sites, keeping code layout identical to dump().
  // NOINLINE caused parse regression on x86 PGO/LTO builds.
  void dump(std::string &out) const {
    if (!doc_ || doc_->tape.size() == 0) {
      out.assign("null", 4);
      return;
    }
    if (QBUEM_UNLIKELY(!doc_->deleted_.empty() || !doc_->additions_.empty() ||
                       !doc_->array_insertions_.empty())) {
      out = dump_changes_();
      return;
    }
    // Subtree (non-root): last_dump_size_ is root-only; don't use cache here
    if (QBUEM_UNLIKELY(idx_ != 0)) {
      out = dump_subtree_();
      return;
    }
    const char *src = doc_->source.data();
    [[maybe_unused]] const size_t src_sz = doc_->source.size();
    const size_t ntape = doc_->tape.size();
    size_t mutation_extra2 = 0;
    for (const auto &[k, m] : doc_->mutations_)
      mutation_extra2 += m.data.size() * 6 + 16; // *6: worst-case escape growth
    // + (ntape * 2): the relaxed parser accepts separator-less tokens, so the
    // compact dump can insert separators absent from the source and exceed
    // source.size() (matches the no-arg dump() bound; prevents overflow).
    const size_t buf_cap =
        doc_->source.size() + (ntape * 2) + 64 + mutation_extra2;

    // last_dump_size_ cache — root-only (avoids cross-contamination
    // with subtree dump sizes which would undersize the buffer and overflow).
    const size_t target =
        [&] { const size_t n = doc_->last_dump_size_; return n > 0 ? n : buf_cap; }();
    out.resize(target);
    char *w = out.data();
    char *w0 = w;

    for (size_t i = 0; i < ntape; ++i) {
      const TapeNode &nd = doc_->tape[i];
      const auto type = nd.type();
      const uint8_t sep = nd.separator();

#if QBUEM_ARCH_APPLE_SILICON
      {
        static constexpr char kSepChars[3] = {'\0', ',', ':'};
        *w = kSepChars[sep];
        w += static_cast<size_t>(sep != 0);
      }
#else
      if (sep)
        *w++ = (sep == 0x02u) ? ':' : ',';
#endif

      if (QBUEM_UNLIKELY(!doc_->mutations_.empty())) {
        auto mit = doc_->mutations_.find(static_cast<uint32_t>(i));
        if (mit != doc_->mutations_.end()) {
          const MutationEntry &m = mit->second;
          switch (m.type) {
          case TapeNodeType::Null:
            std::memcpy(w, "null", 4);
            w += 4;
            break;
          case TapeNodeType::BooleanTrue:
            std::memcpy(w, "true", 4);
            w += 4;
            break;
          case TapeNodeType::BooleanFalse:
            std::memcpy(w, "false", 5);
            w += 5;
            break;
          case TapeNodeType::StringRaw:
            *w++ = '"';
            w = write_escaped_(w, m.data); // escape user-set string content
            *w++ = '"';
            break;
          default:
            std::memcpy(w, m.data.data(), m.data.size());
            w += m.data.size();
            break;
          }
          continue;
        }
      }

      switch (type) {

      case TapeNodeType::ObjectStart:
        *w++ = '{';
        break;
      case TapeNodeType::ObjectEnd:
        *w++ = '}';
        break;
      case TapeNodeType::ArrayStart:
        *w++ = '[';
        break;
      case TapeNodeType::ArrayEnd:
        *w++ = ']';
        break;

      case TapeNodeType::StringRaw: {
        const uint32_t slen = nd.length();
        const char *sp = src + nd.offset;
        *w++ = '"';
#if QBUEM_HAS_NEON
        // see dump() above for rationale.
#if QBUEM_ARCH_APPLE_SILICON
        if (QBUEM_LIKELY(slen <= 16)) {
          if (QBUEM_LIKELY(sp + 16 <= src + src_sz)) {
            vst1q_u8(reinterpret_cast<uint8_t *>(w),
                     vld1q_u8(reinterpret_cast<const uint8_t *>(sp)));
            w += slen;
          } else {
            std::memcpy(w, sp, slen);
            w += slen;
          }
        } else if (QBUEM_LIKELY(slen <= 31)) {
          const uint8_t *up = reinterpret_cast<const uint8_t *>(sp);
          uint8_t *uw = reinterpret_cast<uint8_t *>(w);
          vst1q_u8(uw, vld1q_u8(up));
          vst1q_u8(uw + slen - 16, vld1q_u8(up + slen - 16));
          w += slen;
        } else {
          std::memcpy(w, sp, slen);
          w += slen;
        }
#else  // generic NEON (non-Apple-Silicon): structure
        if (QBUEM_LIKELY(slen <= 31)) {
          if (slen >= 17) {
            const uint8_t *up = reinterpret_cast<const uint8_t *>(sp);
            uint8_t *uw = reinterpret_cast<uint8_t *>(w);
            vst1q_u8(uw, vld1q_u8(up));
            vst1q_u8(uw + slen - 16, vld1q_u8(up + slen - 16));
            w += slen;
          } else {
            uint32_t rem = slen;
            if (rem >= 16) {
              uint64_t a, b;
              std::memcpy(&a, sp, 8);
              std::memcpy(&b, sp + 8, 8);
              std::memcpy(w, &a, 8);
              std::memcpy(w + 8, &b, 8);
              sp += 16;
              w += 16;
              rem = 0;
            }
            if (rem >= 8) {
              uint64_t a;
              std::memcpy(&a, sp, 8);
              std::memcpy(w, &a, 8);
              sp += 8;
              w += 8;
              rem -= 8;
            }
            if (rem >= 4) {
              uint32_t a;
              std::memcpy(&a, sp, 4);
              std::memcpy(w, &a, 4);
              sp += 4;
              w += 4;
              rem -= 4;
            }
            while (rem--)
              *w++ = *sp++;
          }
        } else {
          std::memcpy(w, sp, slen);
          w += slen;
        }
#endif // QBUEM_ARCH_APPLE_SILICON
#else
        if (QBUEM_LIKELY(slen <= 31)) {
          uint32_t rem = slen;
          if (rem >= 16) {
            uint64_t a, b;
            std::memcpy(&a, sp, 8);
            std::memcpy(&b, sp + 8, 8);
            std::memcpy(w, &a, 8);
            std::memcpy(w + 8, &b, 8);
            sp += 16;
            w += 16;
            rem -= 16;
          }
          if (rem >= 8) {
            uint64_t a;
            std::memcpy(&a, sp, 8);
            std::memcpy(w, &a, 8);
            sp += 8;
            w += 8;
            rem -= 8;
          }
          if (rem >= 4) {
            uint32_t a;
            std::memcpy(&a, sp, 4);
            std::memcpy(w, &a, 4);
            sp += 4;
            w += 4;
            rem -= 4;
          }
          while (rem--)
            *w++ = *sp++;
        } else {
          std::memcpy(w, sp, slen);
          w += slen;
        }
#endif
        *w++ = '"';
        break;
      }

      case TapeNodeType::Integer:
      case TapeNodeType::NumberRaw:
      case TapeNodeType::Double: {
        const uint32_t nlen = nd.length();
        std::memcpy(w, src + nd.offset, nlen);
        w += nlen;
        break;
      }

      case TapeNodeType::BooleanTrue:
        std::memcpy(w, "true", 4);
        w += 4;
        break;
      case TapeNodeType::BooleanFalse:
        std::memcpy(w, "false", 5);
        w += 5;
        break;
      case TapeNodeType::Null:
        std::memcpy(w, "null", 4);
        w += 4;
        break;

      default:
        break;
      }
    }

    const size_t actual = static_cast<size_t>(w - w0);
    out.resize(actual);
    doc_->last_dump_size_ = actual; // cache for zero-fill-free resize next call
  }

  // ── Pretty-print ──────────────────────────────────────────────────────────
  //
  // dump(indent) — human-readable JSON with 'indent' spaces per level.
  // Uses std::string::append internally (not ultra-fast, but pretty-print
  // is rarely on the hot path).
  std::string dump(int indent) const {
    if (!doc_)
      return "null";
    std::string out;
    out.reserve(doc_->source.size() * 2 + 64);
    dump_pretty_(out, indent, 0);
    return out;
  }

  // ── Structural modification ───────────────────────────────────────────────
  //
  // erase(key)       — delete an object key + its entire value subtree
  // erase(idx)       — delete an array element
  // insert(key, val) — add a key-value pair to an object
  // push_back(val)   — append an element to an array
  //
  // All operations are reflected immediately by dump(), operator[], find(),
  // size(), items(), and elements().

  bool erase(std::string_view key) {
    if (!is_object())
      return false;
    const auto size = static_cast<uint32_t>(doc_->tape.size());
    uint32_t i = idx_ + 1;
    for (; i < size && doc_->tape[i].type() != TapeNodeType::ObjectEnd;
         i = skip_value_(i + 1)) {
      const TapeNode &kn = doc_->tape[i];
      if (std::string_view(doc_->source.data() + kn.offset, kn.length()) == key &&
          !doc_->deleted_.count(i))
        break;
    }
    if (i >= size || doc_->tape[i].type() == TapeNodeType::ObjectEnd)
      i = doc_->has_escapes_() ? escaped_key_(key) : 0;
    if (i == 0)
      return erase_from_additions_(key);
    const uint32_t end = skip_value_(i + 1);
    for (uint32_t k = i; k < end; ++k)
      doc_->edit_().deleted_.insert(k);
    doc_->last_dump_size_ = 0;
    return true;
  }
  bool erase(const char *key) { return erase(std::string_view(key)); }

  bool erase(size_t idx) {
    if (!is_array())
      return false;
    uint32_t i = idx_ + 1;
    const size_t ntape = doc_->tape.size();
    size_t count = 0;
    while (i < ntape) {
      const auto t = doc_->tape[i].type();
      if (t == TapeNodeType::ArrayEnd)
        return false;
      if (QBUEM_UNLIKELY(!doc_->deleted_.empty() && doc_->deleted_.count(i))) {
        i = skip_value_(i);
        continue;
      }
      if (count == idx) {
        doc_->edit_().deleted_.insert(i);
        uint32_t val_end = skip_value_(i);
        for (uint32_t k = i + 1; k < val_end; ++k)
          doc_->edit_().deleted_.insert(k);
        doc_->last_dump_size_ = 0;
        return true;
      }
      i = skip_value_(i);
      ++count;
    }
    return false;
  }
  bool erase(int idx) {
    if (idx >= 0)
      return erase(static_cast<size_t>(idx));
    return false;
  }
  // unsigned int overload — resolves ambiguity between int and size_t
  bool erase(unsigned int idx) { return erase(static_cast<size_t>(idx)); }

  // ── Structural insert API ────────────────────────────────────────────────
  //
  // insert(key, T)       — type-safe: strings are quoted, scalars serialized
  // insert_json(key, sv) — raw JSON (use for nested objects/arrays)
  // push_back(T)         — array append (type-safe)
  // push_back_json(sv)   — raw JSON append

  // insert_json: store a pre-serialized JSON value (raw, no quoting). The key is
  // plain text; it is escaped as needed.
  void insert_json(std::string_view key, std::string_view raw_json) {
    if (!is_object())
      return;
    std::string raw = scalar_to_json_(key);
    insert_raw_(std::string_view(raw).substr(1, raw.size() - 2), raw_json);
  }
  // insert(key, string) — inserts a JSON string (auto-quoted)
  void insert(std::string_view key, std::string_view str_val) {
    insert_json(key, scalar_to_json_(str_val));
  }
  void insert(std::string_view key, const std::string &str_val) {
    insert(key, std::string_view(str_val));
  }
  void insert(std::string_view key, const char *str_val) {
    insert(key, std::string_view(str_val));
  }
  // insert(key, nullptr/bool) — explicit overloads
  void insert(std::string_view key, std::nullptr_t) {
    insert_json(key, "null");
  }
  void insert(std::string_view key, bool b) {
    insert_json(key, b ? "true" : "false");
  }
  // insert(key, numeric) — numeric scalars
  template <JsonInteger T> void insert(std::string_view key, T val) {
    insert_json(key, scalar_to_json_(val));
  }
  template <JsonFloat T> void insert(std::string_view key, T val) {
    insert_json(key, scalar_to_json_(val));
  }
  // insert(key, Value) — serializes the value subtree
  void insert(std::string_view key, const Value &v) {
    insert_json(key, v.dump());
  }

  // push_back_json: raw JSON append
  void push_back_json(std::string_view raw_json) {
    if (!is_array())
      return;
    doc_->edit_().additions_[idx_].emplace_back(std::string(), std::string(raw_json));
    doc_->last_dump_size_ = 0;
  }
  // push_back(string) — auto-quoted
  void push_back(std::string_view str_val) {
    push_back_json(scalar_to_json_(str_val));
  }
  void push_back(const std::string &str_val) {
    push_back(std::string_view(str_val));
  }
  void push_back(const char *str_val) { push_back(std::string_view(str_val)); }
  void push_back(std::nullptr_t) { push_back_json("null"); }
  void push_back(bool b) { push_back_json(b ? "true" : "false"); }
  template <JsonInteger T> void push_back(T val) {
    push_back_json(scalar_to_json_(val));
  }
  template <JsonFloat T> void push_back(T val) {
    push_back_json(scalar_to_json_(val));
  }
  void push_back(const Value &v) { push_back_json(v.dump()); }

  // ── Iteration ─────────────────────────────────────────────────────────────
  //
  // items()    — forward-iterable view over {key, value} pairs of an object.
  //              Skips deleted keys and includes additions.
  // elements() — forward-iterable view over elements of an array.
  //              Skips deleted elements.
  //
  // Usage:
  //   for (auto [k, v] : root["obj"].items())
  //       std::cout << k << " = " << v.dump() << "\n";
  //
  //   for (auto elem : root["arr"].elements())
  //       std::cout << elem.as<int>() << "\n";

  // Shared skip helper — delegates to the canonical skip_value_() instance
  // method. Static so iterator classes (defined before their parent Value
  // closes) can call it.
  static QBUEM_INLINE uint32_t skip_val_s_(DocumentState *doc, uint32_t i) noexcept {
    if (QBUEM_UNLIKELY(!doc))
      return i;
    const uint32_t tsz = static_cast<uint32_t>(doc->tape.size());
    if (QBUEM_UNLIKELY(i >= tsz))
      return i;
    const TapeNode *base = doc->tape.base;
    auto is_open = [](TapeNodeType t) {
      return t == TapeNodeType::ObjectStart || t == TapeNodeType::ArrayStart;
    };
    if (!is_open(base[i].type()))
      return i + 1;
    if (const uint32_t span = base[i].length(); QBUEM_LIKELY(span != 0))
      return i + span;
    return skip_large_(base, tsz, i);
  }
  // Either kind: the relaxed parser lets "[}" through. See TapeArena::close().
  static QBUEM_INLINE bool is_end_(TapeNode nd) noexcept {
    constexpr uint32_t kEnd = static_cast<uint32_t>(TapeNodeType::ArrayEnd);
    static_assert(static_cast<uint32_t>(TapeNodeType::ObjectEnd) == kEnd + 2);
    return (((nd.meta >> 28) - kEnd) & ~2u) == 0;
  }
  // The same for the value at i of a parsed container: nothing to check, because an end
  // node follows, and no branch on the kind of the value.
  static QBUEM_INLINE uint32_t after_(DocumentState *doc, uint32_t i) noexcept {
    const TapeNode *base = doc->tape.base;
    const TapeNode nd = base[i];
    constexpr uint32_t kOpen = static_cast<uint32_t>(TapeNodeType::ArrayStart);
    static_assert(static_cast<uint32_t>(TapeNodeType::ObjectStart) == kOpen + 2);
    const bool open = (((nd.meta >> 28) - kOpen) & ~2u) == 0;
    const uint32_t span = open ? nd.length() : 1;
    if (QBUEM_UNLIKELY(span == 0))
      return skip_large_(base, static_cast<uint32_t>(doc->tape.size()), i);
    return i + span;
  }
  // A container of more than TapeNode::kMaxLength nodes: hop over its children.
  [[gnu::pure]] static QBUEM_NOINLINE uint32_t skip_large_(const TapeNode *base, uint32_t tsz,
                                             uint32_t i) noexcept {
    auto is_open = [](TapeNodeType t) {
      return t == TapeNodeType::ObjectStart || t == TapeNodeType::ArrayStart;
    };
    int depth = 1;
    ++i;
    while (depth > 0 && QBUEM_LIKELY(i < tsz)) {
      const auto t = base[i].type();
      if (is_open(t)) {
        if (const uint32_t span = base[i].length()) {
          i += span;
          continue;
        }
        ++depth;
      } else if (t == TapeNodeType::ObjectEnd || t == TapeNodeType::ArrayEnd) {
        --depth;
      }
      ++i;
    }
    return i;
  }

  // The element an iterator refers to. It lives in the iterator, so that a loop by
  // reference costs no reference count; a copy of the iterator starts with an empty one.
  // (Raw storage, because Value is incomplete here; words and not bytes, because a byte
  // array makes compilers add stack protection to every function with a loop.)
  template <typename T, size_t Size> class Slot {
    mutable uint64_t raw_[Size / 8];

  public:
    QBUEM_INLINE Slot() noexcept {
      static_assert(sizeof(T) <= Size && alignof(T) <= 8);
      ::new (static_cast<void *>(raw_)) T();
    }
    QBUEM_INLINE Slot(const Slot &) noexcept : Slot() {}
    QBUEM_INLINE Slot &operator=(const Slot &) noexcept { return *this; }
    QBUEM_INLINE ~Slot() { get().~T(); }
    QBUEM_INLINE T &get() const noexcept {
      return *std::launder(reinterpret_cast<T *>(raw_));
    }
  };

  // Forward iterator over object key-value pairs. *it is a reference to a
  // std::pair<std::string_view, Value> that is good until the iterator moves:
  //   for (const auto &[key, val] : root["obj"].items()) { ... } // no copies
  //   for (auto [key, val] : root["obj"].items()) { ... }        // val may be kept
  // Iterates original tape keys first, then any inserted additions.
  class ObjectIterator {
    DocumentState *doc_;
    uint32_t key_idx_; // UINT32_MAX = tape exhausted
    // additions_ pointer + index for iterating inserted key-value pairs
    const ::std::vector<::std::pair<::std::string, ::std::string>> *adds_ =
        nullptr;
    size_t add_idx_ = ::std::numeric_limits<size_t>::max(); // max = done
    Slot<std::pair<std::string_view, Value>, 32> slot_;

    // Settles on a live key at or after i; UINT32_MAX when the tape part is done.
    // An invalid Value (null doc) iterates as empty.
    static QBUEM_INLINE uint32_t settle_(DocumentState *doc, uint32_t i) noexcept {
      if (!doc)
        return UINT32_MAX;
      if (QBUEM_UNLIKELY(doc->edited_))
        return settle_deleted_(doc, i);
      return is_end_(doc->tape[i]) ? UINT32_MAX : i;
    }
    [[gnu::pure]] static QBUEM_NOINLINE uint32_t settle_deleted_(DocumentState *doc,
                                                   uint32_t i) noexcept {
      while (i < doc->tape.size() &&
             doc->tape[i].type() != TapeNodeType::ObjectEnd) {
        if (!doc->deleted_.count(i))
          return i;
        i = skip_val_s_(doc, i + 1); // skip deleted key + value
      }
      return UINT32_MAX;
    }
    QBUEM_INLINE void move_to_(uint32_t i) noexcept {
      key_idx_ = settle_(doc_, i);
      // Tape exhausted — transition to additions if available
      if (key_idx_ == UINT32_MAX && QBUEM_UNLIKELY(adds_ != nullptr))
        add_idx_ = 0;
    }
    static QBUEM_NOINLINE std::pair<std::string_view, Value>
    addition_(DocumentState *doc,
              const ::std::pair<::std::string, ::std::string> &p) {
      return {std::string_view(p.first), Value(doc->get_synthetic(p.second), 0)};
    }

  public:
    // value_type uses pair to avoid incomplete-type issue with Value inside
    // Value
    using difference_type = std::ptrdiff_t;
    using value_type = std::pair<std::string_view, Value>;
    using reference = value_type &;
    using pointer = value_type *;
    using iterator_category = std::forward_iterator_tag;

    // End sentinel: key_idx_=UINT32_MAX, add_idx_=SIZE_MAX
    QBUEM_INLINE ObjectIterator() noexcept
        : doc_(nullptr), key_idx_(UINT32_MAX), adds_(nullptr),
          add_idx_(::std::numeric_limits<size_t>::max()) {}
    QBUEM_INLINE ObjectIterator(DocumentState *doc, uint32_t key_idx,
                   const ::std::vector<::std::pair<::std::string,
                                                   ::std::string>> *adds) noexcept
        : doc_(doc), key_idx_(key_idx), adds_(adds),
          add_idx_(::std::numeric_limits<size_t>::max()) {
      move_to_(key_idx);
    }

    QBUEM_INLINE std::pair<std::string_view, Value> &operator*() const & noexcept {
      auto &slot = slot_.get();
      if (QBUEM_LIKELY(key_idx_ != UINT32_MAX)) {
        const TapeNode &kn = doc_->tape[key_idx_];
        slot.first = {doc_->source.data() + kn.offset, static_cast<size_t>(kn.length())};
        slot.second.point_(doc_, key_idx_ + 1);
      } else { // an insertion: parsed on demand into a document of its own
        slot = addition_(doc_, (*adds_)[add_idx_]);
      }
      return slot;
    }
    // A temporary iterator (*items().begin(), *it++) hands out a value.
    std::pair<std::string_view, Value> operator*() const && noexcept {
      return *static_cast<const ObjectIterator &>(*this);
    }
    QBUEM_INLINE std::pair<std::string_view, Value> *operator->() const noexcept {
      return &**this;
    }
    QBUEM_INLINE ObjectIterator &operator++() noexcept {
      if (key_idx_ != UINT32_MAX) {
        move_to_(after_(doc_, key_idx_ + 1)); // skip value
      } else if (adds_ != nullptr &&
                 add_idx_ != ::std::numeric_limits<size_t>::max()) {
        ++add_idx_;
        if (add_idx_ >= adds_->size())
          add_idx_ = ::std::numeric_limits<size_t>::max(); // mark done
      }
      return *this;
    }
    ObjectIterator operator++(int) noexcept {
      auto t = *this;
      ++(*this);
      return t;
    }
    bool operator==(const ObjectIterator &o) const noexcept {
      return key_idx_ == o.key_idx_ && add_idx_ == o.add_idx_;
    }
  };

  // Range-compatible proxy for object iteration (includes additions)
  class ObjectRange : public std::ranges::view_base {
    [[gnu::pure]] static QBUEM_NOINLINE const
        ::std::vector<::std::pair<::std::string, ::std::string>> *
        find_adds_(DocumentState *doc, uint32_t idx) noexcept {
      const auto it = doc->additions_.find(idx);
      return it == doc->additions_.end() ? nullptr : &it->second;
    }
    DocumentState *doc_;
    uint32_t obj_idx_; // ObjectStart tape index
    // Additions appended as synthetic entries after tape traversal
    const ::std::vector<::std::pair<::std::string, ::std::string>> *adds_ =
        nullptr;

  public:
    QBUEM_INLINE ObjectRange(DocumentState *doc, uint32_t idx) noexcept
        : doc_(doc), obj_idx_(idx) {
      if (doc_ && QBUEM_UNLIKELY(doc_->edited_)) adds_ = find_adds_(doc, idx);
    }
    ObjectIterator begin() const noexcept {
      return {doc_, obj_idx_ + 1, adds_};
    }
    QBUEM_INLINE ObjectIterator end() const noexcept { return {}; }
    // additions are accessible via added_items() for legacy callers
    const ::std::vector<::std::pair<::std::string, ::std::string>> *
    added_items() const noexcept {
      return adds_;
    }
  };

  // Forward iterator over array elements
  class ArrayIterator {
    DocumentState *doc_;
    uint32_t elem_idx_; // UINT32_MAX = end
    Slot<Value, 16> slot_;
    // See ObjectIterator::settle_.
    static QBUEM_INLINE uint32_t settle_(DocumentState *doc, uint32_t i) noexcept {
      if (!doc)
        return UINT32_MAX;
      if (QBUEM_UNLIKELY(doc->edited_))
        return settle_deleted_(doc, i);
      return is_end_(doc->tape[i]) ? UINT32_MAX : i;
    }
    [[gnu::pure]] static QBUEM_NOINLINE uint32_t settle_deleted_(DocumentState *doc,
                                                   uint32_t i) noexcept {
      while (i < doc->tape.size() &&
             doc->tape[i].type() != TapeNodeType::ArrayEnd) {
        if (!doc->deleted_.count(i))
          return i;
        i = skip_val_s_(doc, i);
      }
      return UINT32_MAX;
    }

  public:
    using difference_type = std::ptrdiff_t;
    using value_type = Value;
    using reference = Value &;
    using pointer = Value *;
    using iterator_category = std::forward_iterator_tag;

    QBUEM_INLINE ArrayIterator() noexcept : doc_(nullptr), elem_idx_(UINT32_MAX) {}
    QBUEM_INLINE ArrayIterator(DocumentState *doc, uint32_t elem_idx) noexcept
        : doc_(doc), elem_idx_(settle_(doc, elem_idx)) {}

    // See ObjectIterator: a reference that is good until the iterator moves.
    QBUEM_INLINE Value &operator*() const & noexcept {
      Value &slot = slot_.get();
      slot.point_(doc_, elem_idx_);
      return slot;
    }
    Value operator*() const && noexcept { return Value(doc_, elem_idx_); }
    QBUEM_INLINE Value *operator->() const noexcept { return &**this; }
    QBUEM_INLINE ArrayIterator &operator++() noexcept {
      elem_idx_ = settle_(doc_, after_(doc_, elem_idx_));
      return *this;
    }
    ArrayIterator operator++(int) noexcept {
      auto t = *this;
      ++(*this);
      return t;
    }
    bool operator==(const ArrayIterator &o) const noexcept {
      return elem_idx_ == o.elem_idx_;
    }
  };

  class ArrayRange : public std::ranges::view_base {
    DocumentState *doc_;
    uint32_t arr_idx_;

  public:
    ArrayRange(DocumentState *doc, uint32_t idx) noexcept
        : doc_(doc), arr_idx_(idx) {}
    QBUEM_INLINE ArrayIterator begin() const noexcept { return {doc_, arr_idx_ + 1}; }
    QBUEM_INLINE ArrayIterator end() const noexcept { return {}; }
  };

  // ── Iterator adapters for keys(), values(), as_array<T>(), try_as_array<T>()
  //
  // These avoid std::views::transform (which internally uses view_interface<D>)
  // to work around a GCC 12 / libstdc++12 bug where view_interface<D> eagerly
  // evaluates iterator_t<D> during class instantiation, creating a circular
  // constraint dependency that GCC 12 cannot resolve.

  struct KeyIterator {
    ObjectIterator it_;
    using value_type = std::string_view;
    using reference = std::string_view;
    using difference_type = std::ptrdiff_t;
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    KeyIterator() noexcept = default;
    explicit KeyIterator(ObjectIterator it) noexcept : it_(it) {}
    std::string_view operator*() const noexcept { return (*it_).first; }
    KeyIterator &operator++() noexcept {
      ++it_;
      return *this;
    }
    KeyIterator operator++(int) noexcept {
      auto t = *this;
      ++it_;
      return t;
    }
    bool operator==(const KeyIterator &o) const noexcept {
      return it_ == o.it_;
    }
  };
  struct KeysRange {
    ObjectRange r_;
    explicit KeysRange(ObjectRange r) noexcept : r_(r) {}
    KeyIterator begin() const noexcept { return KeyIterator{r_.begin()}; }
    KeyIterator end() const noexcept { return KeyIterator{r_.end()}; }
  };

  struct ObjectValueIterator {
    ObjectIterator it_;
    using value_type = Value;
    using reference = Value;
    using difference_type = std::ptrdiff_t;
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    ObjectValueIterator() noexcept = default;
    explicit ObjectValueIterator(ObjectIterator it) noexcept : it_(it) {}
    Value operator*() const noexcept { return (*it_).second; }
    ObjectValueIterator &operator++() noexcept {
      ++it_;
      return *this;
    }
    ObjectValueIterator operator++(int) noexcept {
      auto t = *this;
      ++it_;
      return t;
    }
    bool operator==(const ObjectValueIterator &o) const noexcept {
      return it_ == o.it_;
    }
  };
  struct ValuesRange {
    ObjectRange r_;
    explicit ValuesRange(ObjectRange r) noexcept : r_(r) {}
    ObjectValueIterator begin() const noexcept {
      return ObjectValueIterator{r_.begin()};
    }
    ObjectValueIterator end() const noexcept {
      return ObjectValueIterator{r_.end()};
    }
  };

  template <JsonReadable T> struct TypedArrayIterator {
    ArrayIterator it_;
    using value_type = T;
    using reference = T;
    using difference_type = std::ptrdiff_t;
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    TypedArrayIterator() noexcept = default;
    explicit TypedArrayIterator(ArrayIterator it) noexcept : it_(it) {}
    T operator*() const { return (*it_).template as<T>(); }
    TypedArrayIterator &operator++() noexcept {
      ++it_;
      return *this;
    }
    TypedArrayIterator operator++(int) noexcept {
      auto t = *this;
      ++it_;
      return t;
    }
    bool operator==(const TypedArrayIterator &o) const noexcept {
      return it_ == o.it_;
    }
  };
  template <JsonReadable T> struct TypedArrayRange {
    ArrayRange r_;
    explicit TypedArrayRange(ArrayRange r) noexcept : r_(r) {}
    TypedArrayIterator<T> begin() const noexcept {
      return TypedArrayIterator<T>{r_.begin()};
    }
    TypedArrayIterator<T> end() const noexcept {
      return TypedArrayIterator<T>{r_.end()};
    }
  };

  template <JsonReadable T> struct OptionalArrayIterator {
    ArrayIterator it_;
    using value_type = std::optional<T>;
    using reference = std::optional<T>;
    using difference_type = std::ptrdiff_t;
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    OptionalArrayIterator() noexcept = default;
    explicit OptionalArrayIterator(ArrayIterator it) noexcept : it_(it) {}
    std::optional<T> operator*() const noexcept {
      return (*it_).template try_as<T>();
    }
    OptionalArrayIterator &operator++() noexcept {
      ++it_;
      return *this;
    }
    OptionalArrayIterator operator++(int) noexcept {
      auto t = *this;
      ++it_;
      return t;
    }
    bool operator==(const OptionalArrayIterator &o) const noexcept {
      return it_ == o.it_;
    }
  };
  template <JsonReadable T> struct OptionalArrayRange {
    ArrayRange r_;
    explicit OptionalArrayRange(ArrayRange r) noexcept : r_(r) {}
    OptionalArrayIterator<T> begin() const noexcept {
      return OptionalArrayIterator<T>{r_.begin()};
    }
    OptionalArrayIterator<T> end() const noexcept {
      return OptionalArrayIterator<T>{r_.end()};
    }
  };

  // ── Public type aliases for use in lambdas ──────────────────────────────
  //
  // Avoids the `template` keyword in generic lambdas over items():
  //   for (auto kv : root.items()) { kv.second.as<int>(); }  // generic lambda:
  //   needs 'template'
  //   [](Value::ObjectItem kv){ kv.second.as<int>(); }       // explicit type:
  //   no 'template'
  //   [](Value::ObjectItem kv){ kv.second.as<int>(); }
  using ObjectItem =
      std::pair<std::string_view, Value>; // key-value pair from items()

  // items() — object iteration
  QBUEM_INLINE ObjectRange items() const noexcept {
    if (!doc_ || !is_object())
      return {nullptr, 0};
    return {doc_, idx_};
  }
  // elements() — array iteration
  QBUEM_INLINE ArrayRange elements() const noexcept {
    if (!doc_ || !is_array())
      return {nullptr, 0};
    return {doc_, idx_};
  }

  // ── contains(key) ─────────────────────────────────────────────────────────
  //
  // Returns true iff the object has the given key (not deleted).
  // Equivalent to find(key).has_value() but reads more naturally.
  //
  // Usage: if (root.contains("name")) { ... }
  bool contains(std::string_view key) const {
    return find(key).has_value();
  }
  bool contains(const char *key) const {
    return contains(std::string_view(key));
  }

  // ── value(key/idx, default) — safe extraction with fallback ───────────────
  //
  // Returns the value at key/index, or `def` if the key is missing or the
  // value's type doesn't match T.  Never throws.
  //
  // Usage:
  //   int  age  = root.value("age",  0);
  //   std::string name = root.value("name", "anonymous");
  //   double x  = root.value(0, 0.0);   // first array element or 0.0

  template <JsonReadable T>
  T value(std::string_view key, T def) const {
    auto opt = find(key);
    if (!opt)
      return def;
    auto r = opt->try_as<T>();
    return r ? *r : def;
  }
  template <JsonReadable T> T value(const char *key, T def) const {
    return value(std::string_view(key), def);
  }
  template <JsonReadable T> T value(size_t idx, T def) const {
    auto v = (*this)[idx];
    if (!v)
      return def;
    auto r = v.try_as<T>();
    return r ? *r : def;
  }
  template <JsonReadable T> T value(int idx, T def) const {
    if (idx < 0)
      return def;
    return value(static_cast<size_t>(idx), def);
  }
  // String literal specializations (const char* → std::string)
  std::string value(std::string_view key, const char *def) const {
    auto opt = find(key);
    if (!opt)
      return std::string(def);
    auto r = opt->try_as<std::string>();
    return r ? *r : std::string(def);
  }
  std::string value(const char *key, const char *def) const {
    return value(std::string_view(key), def);
  }

  // ── type_name() — human-readable type string ──────────────────────────────
  //
  // Returns one of: "null", "bool", "int", "double", "string", "array",
  //                 "object", or "invalid" (when the Value is empty/missing).
  //
  // Usage: std::cout << root["age"].type_name() << "\n";  // "int"
  std::string_view type_name() const noexcept {
    if (!doc_)
      return "invalid";
    switch (effective_type_()) {
    case TapeNodeType::Null:
      return "null";
    case TapeNodeType::BooleanTrue:
    case TapeNodeType::BooleanFalse:
      return "bool";
    case TapeNodeType::Integer:
      return "int";
    case TapeNodeType::Double:
    case TapeNodeType::NumberRaw:
      return "double";
    case TapeNodeType::StringRaw:
      return "string";
    case TapeNodeType::ArrayStart:
      return "array";
    case TapeNodeType::ObjectStart:
      return "object";
    default:
      return "unknown";
    }
  }

  // ── operator| — pipe fallback ─────────────────────────────────────────────
  //
  // Enables: int age = root["age"] | 42;
  //          std::string s = root["name"] | "unknown";
  //          double x = root["x"] | 0.0;
  //
  // Returns try_as<T>() with fallback `def` when the Value is invalid
  // (missing key/index) or the type doesn't match.
  //
  // Defined as non-member friend: the template version takes priority over
  // the built-in int|int (which would require a user-defined conversion),
  // so `root["age"] | 42` correctly calls this operator rather than
  // converting Value to int first.

  template <JsonReadable T> friend T operator|(const Value &v, T def) {
    auto r = v.try_as<T>();
    return r ? *r : def;
  }
  friend std::string operator|(const Value &v, std::string_view def) {
    auto r = v.try_as<std::string>();
    return r ? *r : std::string(def);
  }
  friend std::string operator|(const Value &v, const char *def) {
    auto r = v.try_as<std::string>();
    return r ? *r : std::string(def);
  }

  // ── keys() / values() — object key/value ranges ───────────────────────────
  //
  // DOM-based transform views over items().
  //
  // Usage:
  //   for (std::string_view k : root.keys())   { ... }
  //   for (qbuem::Value     v : root.values()) { ... }
  //   auto first_key = *root.keys().begin();

  KeysRange keys() const noexcept { return KeysRange{items()}; }
  ValuesRange values() const noexcept { return ValuesRange{items()}; }

  // ── as_array<T>() / try_as_array<T>() — typed element views ──────────────
  //
  // DOM-based transform view over elements() yielding each element as T.
  //   as_array<T>()      — throws std::runtime_error on type mismatch
  //   try_as_array<T>()  — yields std::optional<T>, never throws
  //
  // Usage:
  //   for (int id : doc["ids"].as_array<int>()) { ... }
  //   auto sum = std::accumulate(
  //       doc["vals"].as_array<double>().begin(),
  //       doc["vals"].as_array<double>().end(), 0.0);
  //   for (auto maybe : doc["mixed"].try_as_array<int>())
  //       if (maybe) total += *maybe;

  template <JsonReadable T> TypedArrayRange<T> as_array() const {
    return TypedArrayRange<T>{elements()};
  }
  template <JsonReadable T>
  OptionalArrayRange<T> try_as_array() const noexcept {
    return OptionalArrayRange<T>{elements()};
  }

  // ── at(path) — Runtime JSON Pointer (RFC 6901) ────────────────────────────
  //
  // Navigates nested values using a slash-delimited path.
  // Handles RFC 6901 escape sequences: ~1 → '/', ~0 → '~'.
  // Returns invalid Value{} (operator bool() == false) on any missing step.
  // Empty path returns *this (root).
  //
  // Usage:
  //   root.at("/users/0/name")     → "Alice"
  //   root.at("/config/timeout")   → 5000
  //   root.at("")                  → root itself
  //   root.at("/missing/path")     → invalid Value{} (bool == false)

  Value at(std::string_view path) const {
    if (path.empty())
      return *this;
    if (path[0] != '/')
      return {}; // RFC 6901: must start with '/' or be empty
    Value cur = *this;
    size_t pos = 1;
    while (pos <= path.size() && cur) {
      const size_t slash = path.find('/', pos);
      const std::string_view token = (slash == std::string_view::npos)
                                         ? path.substr(pos)
                                         : path.substr(pos, slash - pos);

      if (token.find('~') != std::string_view::npos)
        cur = at_step_(cur, pointer_token_(token));
      else
        cur = at_step_(cur, token);
      pos = (slash == std::string_view::npos) ? path.size() + 1 : slash + 1;
    }
    return cur;
  }

  // ── at<Path>() — Compile-time JSON Pointer ────────────────────────────────
  //
  // Validates the path at compile time (must start with '/' or be empty).
  // At runtime, delegates to at(path) for navigation.
  //
  // Usage:
  //   root.at<"/users/0/name">()   // compile-time validated path
  //   root.at<"">()                // returns root itself
  //   root.at<"no-slash">()        // compile error: "must start with '/'"

  template <size_t N> struct JsonPointerLiteral {
    char data[N]{};
    static constexpr size_t size = N > 0 ? N - 1 : 0; // exclude null terminator
    consteval JsonPointerLiteral(const char (&s)[N]) {
      for (size_t i = 0; i < N; ++i)
        data[i] = s[i];
      // Validate: must start with '/' (RFC 6901) or be the empty document root
      if constexpr (N > 1) {
        if (s[0] != '/')
          throw "qbuem::Value::at<Path>: JSON Pointer must start with '/'";
      }
    }
    std::string_view view() const noexcept { return {data, size}; }
  };

  template <JsonPointerLiteral Path> Value at() const {
    return at(Path.view());
  }

  // ── merge(other) — shallow object merge ───────────────────────────────────
  //
  // Copies all key-value pairs from `other` (object) into this object.
  // Existing keys with the same name are replaced; new keys are appended.
  // `other` must be an object; non-object arguments are silently ignored.
  //
  // Usage:
  //   root["config"].merge(defaults);     // overlay defaults
  //   target.merge(source);               // shallow merge

  void merge(const Value &other) {
    if (!is_object() || !other.is_object())
      return;
    for (const auto &[k, v] : other.items()) {
      const std::string key = detail::json_unescape(k);
      while (erase(key)) {} // every duplicate, inserted ones too
      insert_raw_(k, v.dump());
    }
  }

  void merge_patch(std::string_view patch_json);

  // ── patch(json) — JSON Patch (RFC 6902) ────────────────────────────────────
  //
  // Applies a JSON Patch array of operations to this value.
  // Supported operations: add, remove, replace, move, copy, test.
  // Returns true on success, false if any operation fails (atomic-ish).
  //
  // Usage:
  //   root.patch(R"([{"op":"add", "path":"/a/b", "value":1}])");
  bool patch(std::string_view patch_json);
  bool patch(const Value &patch_array);

  // ── insert(idx, val) — array-at-index insertion ────────────────────────────
  void insert(size_t idx, std::string_view str_val) {
    insert_json(idx, scalar_to_json_(str_val));
  }
  void insert(size_t idx, const Value &v) { insert_json(idx, v.dump()); }
  void insert_json(size_t idx, std::string_view raw_json) {
    if (!is_array())
      return;
    doc_->edit_().array_insertions_[idx_].push_back({idx, std::string(raw_json)});
    doc_->last_dump_size_ = 0;
  }

private:
  // ── Private helpers ────────────────────────────────────────────────────────

  // The text of a JSON Pointer token: ~1 is '/', ~0 is '~'.
  static std::string pointer_token_(std::string_view token) {
    std::string out;
    out.reserve(token.size());
    for (size_t i = 0; i < token.size(); ++i) {
      const char next = token[i] == '~' && i + 1 < token.size() ? token[i + 1] : '\0';
      if (next == '0' || next == '1') {
        out += next == '1' ? '/' : '~';
        ++i;
      } else {
        out += token[i];
      }
    }
    return out;
  }

  // at_step_: advance one JSON Pointer token from cur.
  // Array: token must be a non-negative decimal integer index.
  // Object: token is the key string.
  static Value at_step_(const Value &cur, std::string_view token) {
    if (cur.is_array()) {
      if (token == "-")
        return {}; // RFC 6901: end of array (invalid but representable)
      if (token.empty())
        return {};
      // Handle "0" as single digit, or non-zero starting digits
      if (token.size() > 1 && token[0] == '0')
        return {}; // RFC 6901: leading zeros are not allowed
      size_t idx = 0;
      auto [ptr, ec] =
          std::from_chars(token.data(), token.data() + token.size(), idx);
      if (ec != std::errc{} || ptr != token.data() + token.size())
        return {};
      return cur[idx];
    }
    return cur[token];
  }

  // erase_from_additions_: remove all addition entries with the given key.
  // Called by merge() / merge_patch() before re-inserting a key.
  bool erase_from_additions_(std::string_view key) {
    auto ait = doc_->additions_.find(idx_);
    if (ait == doc_->additions_.end())
      return false;
    auto &vec = ait->second;
    const size_t erased = std::erase_if(
        vec, [&](const auto &p) { return is_key_(p.first, key); });
    if (vec.empty())
      doc_->additions_.erase(ait);
    doc_->last_dump_size_ = 0;
    return erased != 0;
  }

  // Both parts as they are to be written.
  void insert_raw_(std::string_view raw_key, std::string_view raw_json) {
    doc_->edit_().additions_[idx_].emplace_back(std::string(raw_key), std::string(raw_json));
    doc_->last_dump_size_ = 0;
  }

  static std::string merged_(const std::string &target, const Value &patch);
  // merge_patch_impl_: recursive RFC 7396 patch application.
  void merge_patch_impl_(const Value &patch) {
    if (!is_object() || !patch.is_object())
      return;
    for (const auto &[k, v] : patch.items()) {
      const std::string key = detail::json_unescape(k);
      if (v.is_null()) {
        while (erase(key)) {}
      } else {
        Value existing = (*this)[key];
        if (v.is_object() && existing.is_object() && existing.doc_ == doc_) {
          existing.merge_patch_impl_(v); // recursive
        } else {
          const std::string text =
              v.is_object() ? merged_(existing.is_object() ? existing.dump() : "{}", v)
                            : v.dump();
          while (erase(key)) {}
          insert_raw_(k, text); // text, so that it does not depend on the patch
        }
      }
    }
  }

  // Serialize a scalar to its JSON representation.
  static std::string scalar_to_json_(std::nullptr_t) { return "null"; }
  static std::string scalar_to_json_(bool b) { return b ? "true" : "false"; }
  template <JsonInteger T> static std::string scalar_to_json_(T v) {
    char buf[24];
    // Dispatch on signedness so unsigned values above INT64_MAX serialize
    // correctly (static_cast<int64_t>(UINT64_MAX) would emit "-1").
    char *p = std::is_unsigned_v<T>
                  ? detail::qj_nc::to_chars(buf, static_cast<uint64_t>(v))
                  : detail::qj_nc::to_chars(buf, static_cast<int64_t>(v));
    return std::string(buf, p);
  }
  template <JsonFloat T> static std::string scalar_to_json_(T v) {
    char buf[40];
    char *p = detail::qj_nc::to_chars(buf, static_cast<double>(v));
    return std::string(buf, p);
  }
  // Write s as an escaped JSON string body (no surrounding quotes) into w,
  // returning the new write pointer.  Used by the mutation/insert paths so
  // user-supplied bytes containing '"', '\\', or control characters produce
  // valid JSON.  Worst-case expansion is 6x (control char -> \u00XX), which
  // callers must account for when sizing buffers.
  static char *write_escaped_(char *w, std::string_view s) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string repaired;
    if (!kRelaxed && !detail::utf8_ok(s)) s = repaired = detail::utf8_repaired(s);
    for (unsigned char c : s) {
      switch (c) {
      case '"':  *w++ = '\\'; *w++ = '"';  break;
      case '\\': *w++ = '\\'; *w++ = '\\'; break;
      case '\b': *w++ = '\\'; *w++ = 'b';  break;
      case '\f': *w++ = '\\'; *w++ = 'f';  break;
      case '\n': *w++ = '\\'; *w++ = 'n';  break;
      case '\r': *w++ = '\\'; *w++ = 'r';  break;
      case '\t': *w++ = '\\'; *w++ = 't';  break;
      default:
        if (c < 0x20) {
          *w++ = '\\'; *w++ = 'u'; *w++ = '0'; *w++ = '0';
          *w++ = kHex[c >> 4]; *w++ = kHex[c & 0xF];
        } else {
          *w++ = static_cast<char>(c);
        }
      }
    }
    return w;
  }
  static std::string scalar_to_json_(std::string_view s) {
    std::string r(s.size() * 6 + 2, '\0');
    char *w = r.data();
    *w++ = '"';
    w = write_escaped_(w, s);
    *w++ = '"';
    r.resize(static_cast<size_t>(w - r.data()));
    return r;
  }
  static std::string scalar_to_json_(const std::string &s) {
    return scalar_to_json_(std::string_view(s));
  }
  static std::string scalar_to_json_(const char *s) {
    return scalar_to_json_(std::string_view(s));
  }

  // Subtree dump for non-root Values (idx_ != 0).
  // Iterates tape[idx_..skip_value_(idx_)) and suppresses the first node's
  // separator (which encodes position in the parent, not within this subtree).
  // Kept out of the main dump() loop so the root hot-path has zero extra
  // branches.
  std::string dump_subtree_() const {
    const char *src = doc_->source.data();
    const uint32_t end_i = skip_value_(idx_);

    size_t mutation_extra = 0;
    for (const auto &[k, m] : doc_->mutations_)
      mutation_extra += m.data.size() * 6 + 16; // *6: worst-case escape growth
    // Upper bound: subtree content ≤ full source, plus up to 2 chars per tape
    // node for separators/quotes the compact serializer inserts.  The relaxed
    // parser accepts separator-less tokens (e.g. "[1 2 3]" or "2e-3-4"), so the
    // dumped form can be LONGER than the source slice — the (end_i - idx_) * 2
    // term covers those added separators (mirrors the root dump() bound and
    // fixes a heap-buffer-overflow on such inputs).
    std::string out;
    out.resize(doc_->source.size() +
               static_cast<size_t>(end_i - idx_) * 2 + 64 + mutation_extra);
    char *w = out.data();
    char *w0 = w;

    for (uint32_t i = idx_; i < end_i; ++i) {
      const TapeNode &nd = doc_->tape[i];
      const auto type = nd.type();
      // sep for the first node (idx_) is suppressed — it belongs to parent
      // context
      const uint8_t sep =
          (i == idx_) ? 0u : nd.separator();
      if (sep)
        *w++ = (sep == 0x02u) ? ':' : ',';

      if (QBUEM_UNLIKELY(!doc_->mutations_.empty())) {
        auto mit = doc_->mutations_.find(i);
        if (mit != doc_->mutations_.end()) {
          const MutationEntry &m = mit->second;
          switch (m.type) {
          case TapeNodeType::Null:
            std::memcpy(w, "null", 4);
            w += 4;
            break;
          case TapeNodeType::BooleanTrue:
            std::memcpy(w, "true", 4);
            w += 4;
            break;
          case TapeNodeType::BooleanFalse:
            std::memcpy(w, "false", 5);
            w += 5;
            break;
          case TapeNodeType::StringRaw:
            *w++ = '"';
            w = write_escaped_(w, m.data); // escape user-set string content
            *w++ = '"';
            break;
          default:
            std::memcpy(w, m.data.data(), m.data.size());
            w += m.data.size();
            break;
          }
          continue;
        }
      }

      switch (type) {
      case TapeNodeType::ObjectStart:
        *w++ = '{';
        break;
      case TapeNodeType::ObjectEnd:
        *w++ = '}';
        break;
      case TapeNodeType::ArrayStart:
        *w++ = '[';
        break;
      case TapeNodeType::ArrayEnd:
        *w++ = ']';
        break;
      case TapeNodeType::StringRaw: {
        const uint32_t slen = nd.length();
        const size_t src_sz = doc_->source.size();
        const size_t safe_slen =
            (nd.offset < src_sz) ? std::min<size_t>(slen, src_sz - nd.offset)
                                 : 0;
        *w++ = '"';
        std::memcpy(w, src + nd.offset, safe_slen);
        w += safe_slen;
        *w++ = '"';
        break;
      }
      case TapeNodeType::Integer:
      case TapeNodeType::NumberRaw:
      case TapeNodeType::Double: {
        const uint32_t nlen = nd.length();
        const size_t src_sz = doc_->source.size();
        const size_t safe_nlen =
            (nd.offset < src_sz) ? std::min<size_t>(nlen, src_sz - nd.offset)
                                 : 0;
        std::memcpy(w, src + nd.offset, safe_nlen);
        w += safe_nlen;
        break;
      }
      case TapeNodeType::BooleanTrue:
        std::memcpy(w, "true", 4);
        w += 4;
        break;
      case TapeNodeType::BooleanFalse:
        std::memcpy(w, "false", 5);
        w += 5;
        break;
      case TapeNodeType::Null:
        std::memcpy(w, "null", 4);
        w += 4;
        break;
      default:
        break;
      }
    }
    out.resize(static_cast<size_t>(w - w0));
    return out;
  }

  // Write a single mutation entry into a std::string
  static void write_mutation_(std::string &out, const MutationEntry &m) {
    switch (m.type) {
    case TapeNodeType::Null:
      out += "null";
      break;
    case TapeNodeType::BooleanTrue:
      out += "true";
      break;
    case TapeNodeType::BooleanFalse:
      out += "false";
      break;
    case TapeNodeType::StringRaw:
      out += scalar_to_json_(m.data); // quoted + escaped
      break;
    default: // Integer, Double
      out.append(m.data);
      break;
    }
  }

  // Full structural dump — used when deleted_ or additions_ are non-empty.
  // Uses a stack-based separator approach (not pre-computed sep bits, which
  // are invalidated by structural changes).
  std::string dump_changes_() const {
    const char *src = doc_->source.data();
    const size_t ntape = doc_->tape.size();

    // Compute subtree range
    const uint32_t start_c = idx_;
    const uint32_t end_c =
        (idx_ == 0) ? static_cast<uint32_t>(ntape) : skip_value_(idx_);

    std::string out;
    out.reserve(doc_->source.size() + doc_->additions_.size() * 64 + 64);

    // Per-depth separator state.  Sized to the tape Parser's maximum nesting
    // depth (1088): the tape can never be deeper, since parse() rejects past
    // that.  Previously a fixed `Frame stk[64]`, which a document nested deeper
    // than 64 overran (stack-buffer-overflow) once a mutation routed dump()
    // here.  Heap-backed so the deep case adds no stack pressure.
    struct Frame {
      bool is_obj;
      bool has_prev;
      bool next_val;
      uint32_t start_idx;
      size_t arr_idx;
    };
    std::vector<Frame> stk(1088);
    int top = -1;

    uint32_t i = start_c;
    const TapeNodeType initial_type = doc_->tape[start_c].type();

    // Handle initial node if it's an object or array
    if (initial_type == TapeNodeType::ObjectStart) {
      out += '{';
      top++;
      stk[top] = {true, false, false, start_c, 0};
      i++; // Move past the ObjectStart node
    } else if (initial_type == TapeNodeType::ArrayStart) {
      out += '[';
      top++;
      stk[top] = {false, false, false, start_c, 0};
      i++; // Move past the ArrayStart node
    } else {
      // If it's a scalar, just dump it directly without stack logic
      // This path is only taken if idx_ is a scalar and there are
      // mutations/additions on it, which is handled by the mutation overlay. If
      // it's a scalar and no mutations, dump() or dump_subtree_() would have
      // been called. So this case should only happen if a scalar has a
      // mutation.
      auto mit = doc_->mutations_.find(i);
      if (mit != doc_->mutations_.end()) {
        write_mutation_(out, mit->second);
      } else {
        // Fallback for non-mutated scalar (should not be reached if logic is
        // correct) This means a scalar is being dumped via dump_changes_
        // without mutations. This is an edge case, but for completeness, we'll
        // dump the original value.
        const TapeNode &nd = doc_->tape[i];
        const uint32_t len = nd.length();
        const size_t src_sz = doc_->source.size();
        const size_t safe_len = (nd.offset < src_sz)
                                    ? std::min<size_t>(len, src_sz - nd.offset)
                                    : 0;
        if (initial_type == TapeNodeType::StringRaw) {
          out += '"';
          out.append(src + nd.offset, safe_len);
          out += '"';
        } else {
          out.append(src + nd.offset, safe_len);
        }
      }
      return out; // Scalar value, done.
    }

    // Separator helper: update frame after writing one complete element
    auto done_elem = [](Frame &f) {
      if (f.is_obj) {
        f.next_val = !f.next_val;
        if (!f.next_val)
          f.has_prev = true;
      } else {
        f.has_prev = true;
        f.arr_idx++;
      }
    };
    // Write separator before a non-closing node
    auto write_sep = [&](Frame &f) {
      if (f.is_obj) {
        if (f.next_val)
          out += ':';
        else if (f.has_prev)
          out += ',';
      } else {
        if (f.has_prev)
          out += ',';
      }
    };
    // Inject additions before a closing brace/bracket
    // Inject additions BEFORE a closing brace/bracket or AT an array index
    auto inject_array_adds = [&](uint32_t parent_idx, size_t current_idx) {
      if (doc_->array_insertions_.empty())
        return;
      auto ait = doc_->array_insertions_.find(parent_idx);
      if (ait == doc_->array_insertions_.end())
        return;
      for (const auto &ins : ait->second) {
        if (ins.index == current_idx) {
          if (stk[top].has_prev)
            out += ',';
          out += ins.data;
          stk[top].has_prev = true;
        }
      }
    };
    auto inject_adds = [&](uint32_t parent_idx, Frame &f) {
      if (!doc_->additions_.empty()) {
        auto ait = doc_->additions_.find(parent_idx);
        if (ait != doc_->additions_.end()) {
          for (const auto &[k, v] : ait->second) {
            if (f.has_prev)
              out += ',';
            if (f.is_obj) {
              out += '"';
              out += k;
              out += "\":";
            }
            out += v;
            f.has_prev = true;
          }
        }
      }
    };

    while (i < end_c) {
      const TapeNode &nd = doc_->tape[i];
      const TapeNodeType type =
          nd.type();

      // At key position: check if deleted (object member)
      if (top >= 0 && stk[top].is_obj && !stk[top].next_val &&
          type != TapeNodeType::ObjectEnd) {
        if (!doc_->deleted_.empty() && doc_->deleted_.count(i)) {
          i = skip_value_(i + 1); // skip deleted key + value
          continue;
        }
      }
      // At array element: check if deleted or needs insertion
      if (top >= 0 && !stk[top].is_obj && type != TapeNodeType::ArrayEnd) {
        inject_array_adds(stk[top].start_idx, stk[top].arr_idx);
        if (!doc_->deleted_.empty() && doc_->deleted_.count(i)) {
          i = skip_value_(i); // skip deleted element
          stk[top].arr_idx++;
          continue;
        }
      }

      // Write separator (for non-closing nodes, non-root)
      const bool is_close =
          (type == TapeNodeType::ObjectEnd || type == TapeNodeType::ArrayEnd);
      if (top >= 0 && !is_close && !(i == start_c))
        write_sep(stk[top]);

      // Mutation overlay
      if (QBUEM_UNLIKELY(!doc_->mutations_.empty())) {
        auto mit = doc_->mutations_.find(i);
        if (mit != doc_->mutations_.end()) {
          write_mutation_(out, mit->second);
          if (top >= 0)
            done_elem(stk[top]);
          ++i;
          continue;
        }
      }

      switch (type) {
      case TapeNodeType::ObjectStart:
        out += '{';
        ++top;
        stk[top] = {true, false, false, i, 0};
        break;
      case TapeNodeType::ArrayStart:
        out += '[';
        ++top;
        stk[top] = {false, false, false, i, 0};
        break;
      case TapeNodeType::ObjectEnd:
        if (QBUEM_UNLIKELY(top < 0)) {
          out += '}';
          break;
        }
        inject_adds(stk[top].start_idx, stk[top]);
        out += '}';
        --top;
        if (top >= 0)
          done_elem(stk[top]);
        break;
      case TapeNodeType::ArrayEnd:
        if (QBUEM_UNLIKELY(top < 0)) {
          out += ']';
          break;
        }
        inject_adds(stk[top].start_idx, stk[top]);
        out += ']';
        --top;
        if (top >= 0)
          done_elem(stk[top]);
        break;
      case TapeNodeType::StringRaw: {
        const uint32_t slen = nd.length();
        const size_t src_sz = doc_->source.size();
        const size_t safe_slen =
            (nd.offset < src_sz) ? std::min<size_t>(slen, src_sz - nd.offset)
                                 : 0;
        out += '"';
        out.append(src + nd.offset, safe_slen);
        out += '"';
        if (top >= 0)
          done_elem(stk[top]);
        break;
      }
      case TapeNodeType::Integer:
      case TapeNodeType::NumberRaw:
      case TapeNodeType::Double: {
        const uint32_t nlen = nd.length();
        const size_t src_sz = doc_->source.size();
        const size_t safe_nlen =
            (nd.offset < src_sz) ? std::min<size_t>(nlen, src_sz - nd.offset)
                                 : 0;
        out.append(src + nd.offset, safe_nlen);
        if (top >= 0)
          done_elem(stk[top]);
        break;
      }
      case TapeNodeType::BooleanTrue:
        out += "true";
        if (top >= 0)
          done_elem(stk[top]);
        break;
      case TapeNodeType::BooleanFalse:
        out += "false";
        if (top >= 0)
          done_elem(stk[top]);
        break;
      case TapeNodeType::Null:
        out += "null";
        if (top >= 0)
          done_elem(stk[top]);
        break;
      default:
        break;
      }
      ++i;
    }
    return out;
  }

  // Pretty-print recursive helper
  // Returns the tape index just past the value dumped, so callers advance by
  // the recursion's actual consumption rather than a second skip_value_ walk.
  // This single linear pass visits each tape node at most once, preventing the
  // super-linear / exponential output blow-up that skip_value_-per-element
  // advancement caused on relaxed (separator-/bracket-mismatched) tapes — a
  // 449-byte input previously expanded to a 413 MB pretty dump.
  uint32_t dump_pretty_(std::string &out, int indent_size, int depth) const {
    if (!doc_) {
      out += "null";
      return idx_ + 1;
    }
    // Bound recursion: each level adds a C++ stack frame, and the parser permits
    // nesting up to ~1088, which can exhaust a small (worker/embedded) thread
    // stack.  Beyond a generous cap, fall back to the iterative compact dump of
    // this subtree (still valid JSON, just not indented past this point).
    if (QBUEM_UNLIKELY(depth > 500)) {
      out += dump();
      return skip_value_(idx_);
    }
    const TapeNodeType root_type = doc_->tape[idx_].type();

    if (root_type == TapeNodeType::ObjectStart) {
      out += '{';
      bool first = true;
      std::string pad(static_cast<size_t>((depth + 1) * indent_size), ' ');
      std::string close_pad(static_cast<size_t>(depth * indent_size), ' ');
      // tape entries
      uint32_t i = idx_ + 1;
      const size_t ntape = doc_->tape.size();
      while (i < ntape && doc_->tape[i].type() != TapeNodeType::ObjectEnd) {
        if (!doc_->deleted_.empty() && doc_->deleted_.count(i)) {
          i = skip_value_(i + 1);
          continue;
        }
        if (!first)
          out += ',';
        out += '\n';
        out += pad;
        // key
        const TapeNode &kn = doc_->tape[i];
        out += '"';
        out.append(doc_->source.data() + kn.offset, kn.length());
        out += '"';
        out += ": ";
        // Advance by the recursion's own end index (linear, no re-walk).
        i = Value(doc_, i + 1).dump_pretty_(out, indent_size, depth + 1);
        first = false;
      }
      // additions
      if (!doc_->additions_.empty()) {
        auto ait = doc_->additions_.find(idx_);
        if (ait != doc_->additions_.end()) {
          for (const auto &[k, v] : ait->second) {
            if (!first)
              out += ',';
            out += '\n';
            out += pad;
            out += '"';
            out += k;
            out += "\": ";
            out += v;
            first = false;
          }
        }
      }
      if (!first) {
        out += '\n';
        out += close_pad;
      }
      out += '}';
      return (i < ntape) ? i + 1 : i; // index past the ObjectEnd node
    } else if (root_type == TapeNodeType::ArrayStart) {
      out += '[';
      bool first = true;
      std::string pad(static_cast<size_t>((depth + 1) * indent_size), ' ');
      std::string close_pad(static_cast<size_t>(depth * indent_size), ' ');
      uint32_t i = idx_ + 1;
      const size_t ntape = doc_->tape.size();
      while (i < ntape && doc_->tape[i].type() != TapeNodeType::ArrayEnd) {
        if (!doc_->deleted_.empty() && doc_->deleted_.count(i)) {
          i = skip_value_(i);
          continue;
        }
        if (!first)
          out += ',';
        out += '\n';
        out += pad;
        // Advance by the recursion's own end index (linear, no re-walk).
        i = Value(doc_, i).dump_pretty_(out, indent_size, depth + 1);
        first = false;
      }
      // additions
      if (!doc_->additions_.empty()) {
        auto ait = doc_->additions_.find(idx_);
        if (ait != doc_->additions_.end()) {
          for (const auto &[k, v] : ait->second) {
            if (!first)
              out += ',';
            out += '\n';
            out += pad;
            out += v;
            first = false;
          }
        }
      }
      if (!first) {
        out += '\n';
        out += close_pad;
      }
      out += ']';
      return (i < ntape) ? i + 1 : i; // index past the ArrayEnd node
    } else {
      // scalar — just use fast dump()
      out += dump();
      return idx_ + 1;
    }
  }
};

// NEON Structural Scanner utilities
//
// Verified correct via phase19_test.cpp before integration.

// Load 8 bytes without UB
static QBUEM_INLINE uint64_t load64(const char *p) noexcept {
  uint64_t v;
  std::memcpy(&v, p, 8);
  return v;
}

// SWAR action mask: bit 7 of each byte set iff byte is non-WS (>= 0x21)
static QBUEM_INLINE uint64_t swar_action_mask(uint64_t v) noexcept {
  constexpr uint64_t K = 0x0101010101010101ULL;
  constexpr uint64_t H = 0x8080808080808080ULL;
  constexpr uint64_t BROAD = K * 0x21;
  uint64_t sub = v - BROAD;
  uint64_t skip = sub & H;
  return ~skip & H;
}

#if QBUEM_HAS_NEON

// NEON movemask: 16-bit bitmask from 16-byte 0xFF/0x00 vector.
// Bit i set iff byte i was 0xFF.
// Uses vshrq_n_u8 + vmulq_u8 + vpaddlq reduction — zero memory loads.
// kW is a compile-time constant; Clang encodes it as a NEON immediate.
static QBUEM_INLINE uint16_t neon_movemask(uint8x16_t mask) noexcept {
  // Step 1: convert 0xFF→1, 0x00→0 per byte
  uint8x16_t bits = vshrq_n_u8(mask, 7);
  // Step 2: weight each byte by its bit position 2^(i%8)
  // kW is a constexpr literal; no memory load generated by Clang -O2.
  static const uint8_t kW[16] = {1, 2, 4, 8, 16, 32, 64, 128,
                                 1, 2, 4, 8, 16, 32, 64, 128};
  const uint8x16_t wv =
      vld1q_u8(kW); // hoisted to register by compiler since kW is static
  uint8x16_t weighted = vmulq_u8(bits, wv);
  // Step 3: horizontal reduce: 16 bytes → 8 uint16 → 4 uint32 → 2 uint64
  // s64[0] = sum of weighted bytes 0-7 (= low byte of result, bits 0-7)
  // s64[1] = sum of weighted bytes 8-15 (= high byte, bits 8-15)
  uint16x8_t s16 = vpaddlq_u8(weighted);
  uint32x4_t s32 = vpaddlq_u16(s16);
  uint64x2_t s64 = vpaddlq_u32(s32);
  return (uint16_t)(vgetq_lane_u64(s64, 0) | (vgetq_lane_u64(s64, 1) << 8));
}

#endif // QBUEM_HAS_NEON

// Stage 1 AVX-512 Structural Scanner
//
// Scans json[0..len) and writes byte offsets to:
//   '{' '}' '[' ']' ':' ','  — outside strings
//   '"' (opening AND closing quote of every string)
//   value starts (digit, '-', 't', 'f', 'n') — outside strings
//
// Stage 2 (parse_staged) uses this index to:
//   • Skip whitespace scanning entirely (no skip_to_action calls)
//   • Compute string length as O(1): close_offset - open_offset - 1
//
// Uses same escape / in-string algorithm as fill_bitmap() for correctness.
#if QBUEM_HAS_AVX512
QBUEM_INLINE void stage1_scan_avx512(const char *src, size_t len,
                                     Stage1Index &idx) {
  // Upper bound: at most every byte is structural (e.g. "[[[[[")
  idx.reserve(len + 1);
  idx.reset();
  uint32_t *out = idx.positions;
  uint32_t count = 0;

  const char *p = src;
  const char *end = src + len;

  uint64_t prev_in_string = 0; // all-0 = outside string; all-1 = inside string
  bool prev_escaped = false;
  uint64_t prev_non_ws = (1ULL << 63); // treat start as after whitespace

  // Pre-load broadcast constants outside the loop (hoisted to registers).
  const __m512i v_brace_o = _mm512_set1_epi8('{');
  const __m512i v_brace_c = _mm512_set1_epi8('}');
  const __m512i v_bracket_o = _mm512_set1_epi8('[');
  const __m512i v_bracket_c = _mm512_set1_epi8(']');
  const __m512i v_colon = _mm512_set1_epi8(':');
  const __m512i v_comma = _mm512_set1_epi8(',');
  const __m512i v_quote = _mm512_set1_epi8('"');
  const __m512i v_backslash = _mm512_set1_epi8('\\');
  const __m512i v_ws_thresh = _mm512_set1_epi8(0x20);

  while (p + 64 <= end) {
    __m512i v = _mm512_loadu_si512(reinterpret_cast<const __m512i *>(p));

    uint64_t q_bits = _mm512_cmpeq_epi8_mask(v, v_quote);
    uint64_t bs_bits = _mm512_cmpeq_epi8_mask(v, v_backslash);
    // split structural chars into bracket_bits ({}[]) and sep_bits
    // (:,). sep_bits participates in ws_like/vstart computation (so values
    // after :, are still detected as vstart), but is NOT included in the
    // emitted structural bitmask — shrinks positions[] by ~33% for string-heavy
    // files (twitter, citm).
    uint64_t bracket_bits = _mm512_cmpeq_epi8_mask(v, v_brace_o) |
                            _mm512_cmpeq_epi8_mask(v, v_brace_c) |
                            _mm512_cmpeq_epi8_mask(v, v_bracket_o) |
                            _mm512_cmpeq_epi8_mask(v, v_bracket_c);
    uint64_t sep_bits =
        _mm512_cmpeq_epi8_mask(v, v_colon) | _mm512_cmpeq_epi8_mask(v, v_comma);
    uint64_t s_bits = bracket_bits | sep_bits; // used only for ws_like / vstart
    // Signed cmpgt: 0x21-0x7F → 1 (non-ws ASCII). 0x80-0xFF treated as ws,
    // but UTF-8 continuation bytes only appear inside strings (masked by
    // ~inside).
    uint64_t non_ws =
        static_cast<uint64_t>(_mm512_cmpgt_epi8_mask(v, v_ws_thresh));

    // ── Escape propagation (identical to fill_bitmap()) ───────────────────
    uint64_t escaped = 0;
    uint64_t temp_esc = bs_bits;
    if (prev_escaped) {
      escaped |= 1ULL;
      prev_escaped = false;
      if (temp_esc & 1ULL)
        temp_esc &= ~1ULL;
    }
    while (temp_esc) {
      int start = __builtin_ctzll(temp_esc);
      uint64_t mask_from_start = ~0ULL << start;
      uint64_t non_bs_from_start = ~bs_bits & mask_from_start;
      int run_end =
          (non_bs_from_start == 0) ? 64 : __builtin_ctzll(non_bs_from_start);
      int run_len = run_end - start;
      for (int j = start + 1; j < run_end; j += 2)
        escaped |= (1ULL << j);
      if (run_len % 2 != 0) {
        if (run_end < 64)
          escaped |= (1ULL << run_end);
        else
          prev_escaped = true;
      }
      if (run_end == 64)
        break;
      temp_esc &= (~0ULL << run_end);
    }

    uint64_t clean_quotes = q_bits & ~escaped;
    uint64_t in_string = simd::prefix_xor(clean_quotes) ^ prev_in_string;
    uint64_t inside = in_string & ~clean_quotes;

    uint64_t external_non_ws = non_ws & ~inside;
    // Structural chars outside strings + all real quotes (open & close)
    uint64_t external_symbols = (s_bits & ~inside) | clean_quotes;
    uint64_t ws_like = (~non_ws & ~inside) | external_symbols;
    // vstart: first byte of each number/bool/null (non-ws, non-structural,
    // outside strings, following whitespace or a structural character)
    uint64_t vstart = (external_non_ws & ~external_symbols) &
                      (ws_like << 1 | (prev_non_ws >> 63));

    // emit bracket_bits ({[}]) + quotes + vstart — omit sep_bits
    // (:,). sep_bits is still in external_symbols (for correct ws_like/vstart),
    // but Stage 2 (parse_staged) infers context from the push() bit-stack
    // without needing explicit :, position entries.
    uint64_t structural = ((bracket_bits & ~inside) | clean_quotes) | vstart;

    // Write positions to flat array
    uint32_t base = static_cast<uint32_t>(p - src);
    while (structural) {
      int bit = __builtin_ctzll(structural);
      out[count++] = base + static_cast<uint32_t>(bit);
      structural &= structural - 1;
    }

    prev_in_string =
        static_cast<uint64_t>(static_cast<int64_t>(in_string) >> 63);
    prev_non_ws = ws_like;
    p += 64;
  }

  // ── Tail: pad remaining bytes to 64 with spaces ───────────────────────
  size_t remaining = static_cast<size_t>(end - p);
  if (remaining > 0) {
    alignas(64) char buf[64];
    std::memset(buf, ' ', 64);
    std::memcpy(buf, p, remaining);

    __m512i v = _mm512_load_si512(reinterpret_cast<const __m512i *>(buf));

    uint64_t q_bits = _mm512_cmpeq_epi8_mask(v, v_quote);
    uint64_t bs_bits = _mm512_cmpeq_epi8_mask(v, v_backslash);
    uint64_t bracket_bits = _mm512_cmpeq_epi8_mask(v, v_brace_o) |
                            _mm512_cmpeq_epi8_mask(v, v_brace_c) |
                            _mm512_cmpeq_epi8_mask(v, v_bracket_o) |
                            _mm512_cmpeq_epi8_mask(v, v_bracket_c);
    uint64_t sep_bits =
        _mm512_cmpeq_epi8_mask(v, v_colon) | _mm512_cmpeq_epi8_mask(v, v_comma);
    uint64_t s_bits = bracket_bits | sep_bits;
    uint64_t non_ws =
        static_cast<uint64_t>(_mm512_cmpgt_epi8_mask(v, v_ws_thresh));

    // Mask to valid bytes only
    uint64_t m = (remaining >= 64) ? ~0ULL : (1ULL << remaining) - 1;
    q_bits &= m;
    bs_bits &= m;
    bracket_bits &= m;
    sep_bits &= m;
    s_bits &= m;
    non_ws &= m;

    uint64_t escaped = 0;
    uint64_t temp_esc = bs_bits;
    if (prev_escaped) {
      escaped |= 1ULL;
      prev_escaped = false;
      if (temp_esc & 1ULL)
        temp_esc &= ~1ULL;
    }
    while (temp_esc) {
      int start = __builtin_ctzll(temp_esc);
      uint64_t mask_from_start = ~0ULL << start;
      uint64_t non_bs_from_start = ~bs_bits & mask_from_start;
      int run_end =
          (non_bs_from_start == 0) ? 64 : __builtin_ctzll(non_bs_from_start);
      int run_len = run_end - start;
      for (int j = start + 1; j < run_end; j += 2)
        escaped |= (1ULL << j);
      if (run_len % 2 != 0 && run_end < 64)
        escaped |= (1ULL << run_end);
      if (run_end == 64)
        break;
      temp_esc &= (~0ULL << run_end);
    }

    uint64_t clean_quotes = (q_bits & ~escaped) & m;
    uint64_t in_string = simd::prefix_xor(clean_quotes) ^ prev_in_string;
    uint64_t inside = in_string & ~clean_quotes;

    uint64_t external_non_ws = non_ws & ~inside;
    uint64_t external_symbols = (s_bits & ~inside) | clean_quotes;
    uint64_t ws_like = (~non_ws & ~inside) | external_symbols;
    uint64_t vstart = (external_non_ws & ~external_symbols) &
                      (ws_like << 1 | (prev_non_ws >> 63));

    // emit only bracket_bits + quotes + vstart (no :,)
    uint64_t structural =
        (((bracket_bits & ~inside) | clean_quotes) | vstart) & m;

    uint32_t base = static_cast<uint32_t>(p - src);
    while (structural) {
      int bit = __builtin_ctzll(structural);
      out[count++] = base + static_cast<uint32_t>(bit);
      structural &= structural - 1;
    }
  }

  idx.count = count;
}
#elif QBUEM_HAS_NEON
// Stage 1 NEON Structural Scanner
QBUEM_INLINE void stage1_scan_neon(const char *src, size_t len,
                                   Stage1Index &idx) {
  idx.reserve(len + 1);
  idx.reset();
  uint32_t *out = idx.positions;
  uint32_t count = 0;

  const char *p = src;
  const char *end = src + len;

  uint64_t prev_in_string = 0;
  bool prev_escaped = false;
  uint64_t prev_non_ws = (1ULL << 63);

  const uint8x16_t v_brace_o = vdupq_n_u8('{');
  const uint8x16_t v_brace_c = vdupq_n_u8('}');
  const uint8x16_t v_bracket_o = vdupq_n_u8('[');
  const uint8x16_t v_bracket_c = vdupq_n_u8(']');
  const uint8x16_t v_colon = vdupq_n_u8(':');
  const uint8x16_t v_comma = vdupq_n_u8(',');
  const uint8x16_t v_quote = vdupq_n_u8('"');
  const uint8x16_t v_backslash = vdupq_n_u8('\\');
  const uint8x16_t v_ws_thresh = vdupq_n_u8(0x20);

  while (p + 64 <= end) {
    uint64_t q_bits = 0, bs_bits = 0, bracket_bits = 0, sep_bits = 0,
             non_ws = 0;

    for (int i = 0; i < 4; ++i) {
      uint8x16_t chunk =
          vld1q_u8(reinterpret_cast<const uint8_t *>(p + i * 16));

      uint8x16_t m_quo = vceqq_u8(chunk, v_quote);
      uint8x16_t m_esc = vceqq_u8(chunk, v_backslash);

      uint8x16_t m_bracket = vorrq_u8(
          vorrq_u8(vceqq_u8(chunk, v_brace_o), vceqq_u8(chunk, v_brace_c)),
          vorrq_u8(vceqq_u8(chunk, v_bracket_o), vceqq_u8(chunk, v_bracket_c)));
      uint8x16_t m_sep =
          vorrq_u8(vceqq_u8(chunk, v_colon), vceqq_u8(chunk, v_comma));

      uint8x16_t m_not_white = vcgtq_u8(chunk, v_ws_thresh);

      q_bits |= (uint64_t)neon_movemask(m_quo) << (i * 16);
      bs_bits |= (uint64_t)neon_movemask(m_esc) << (i * 16);
      bracket_bits |= (uint64_t)neon_movemask(m_bracket) << (i * 16);
      sep_bits |= (uint64_t)neon_movemask(m_sep) << (i * 16);
      non_ws |= (uint64_t)neon_movemask(m_not_white) << (i * 16);
    }

    uint64_t s_bits = bracket_bits | sep_bits;

    // ── Escape propagation ───────────────────
    uint64_t escaped = 0;
    uint64_t temp_esc = bs_bits;
    if (prev_escaped) {
      escaped |= 1ULL;
      prev_escaped = false;
      if (temp_esc & 1ULL)
        temp_esc &= ~1ULL;
    }
    while (temp_esc) {
      int start = __builtin_ctzll(temp_esc);
      uint64_t mask_from_start = ~0ULL << start;
      uint64_t non_bs_from_start = ~bs_bits & mask_from_start;
      int run_end =
          (non_bs_from_start == 0) ? 64 : __builtin_ctzll(non_bs_from_start);
      int run_len = run_end - start;
      for (int j = start + 1; j < run_end; j += 2)
        escaped |= (1ULL << j);
      if (run_len % 2 != 0) {
        if (run_end < 64)
          escaped |= (1ULL << run_end);
        else
          prev_escaped = true;
      }
      if (run_end == 64)
        break;
      temp_esc &= (~0ULL << run_end);
    }

    uint64_t clean_quotes = q_bits & ~escaped;
    uint64_t in_string = simd::prefix_xor(clean_quotes) ^ prev_in_string;
    uint64_t inside = in_string & ~clean_quotes;

    uint64_t external_non_ws = non_ws & ~inside;
    uint64_t external_symbols = (s_bits & ~inside) | clean_quotes;
    uint64_t ws_like = (~non_ws & ~inside) | external_symbols;

    uint64_t vstart = (external_non_ws & ~external_symbols) &
                      (ws_like << 1 | (prev_non_ws >> 63));

    uint64_t structural = ((bracket_bits & ~inside) | clean_quotes) | vstart;

    // Write positions to flat array
    uint32_t base = static_cast<uint32_t>(p - src);
    while (structural) {
      int bit = __builtin_ctzll(structural);
      out[count++] = base + static_cast<uint32_t>(bit);
      structural &= structural - 1;
    }

    prev_in_string =
        static_cast<uint64_t>(static_cast<int64_t>(in_string) >> 63);
    prev_non_ws = ws_like;
    p += 64;
  }

  // ── Tail: pad remaining bytes to 64 with spaces ───────────────────────
  size_t remaining = static_cast<size_t>(end - p);
  if (remaining > 0) {
    alignas(64) char buf[64];
    std::memset(buf, ' ', 64);
    std::memcpy(buf, p, remaining);

    uint64_t q_bits = 0, bs_bits = 0, bracket_bits = 0, sep_bits = 0,
             non_ws = 0;

    for (int i = 0; i < 4; ++i) {
      uint8x16_t chunk =
          vld1q_u8(reinterpret_cast<const uint8_t *>(buf + i * 16));

      uint8x16_t m_quo = vceqq_u8(chunk, v_quote);
      uint8x16_t m_esc = vceqq_u8(chunk, v_backslash);

      uint8x16_t m_bracket = vorrq_u8(
          vorrq_u8(vceqq_u8(chunk, v_brace_o), vceqq_u8(chunk, v_brace_c)),
          vorrq_u8(vceqq_u8(chunk, v_bracket_o), vceqq_u8(chunk, v_bracket_c)));
      uint8x16_t m_sep =
          vorrq_u8(vceqq_u8(chunk, v_colon), vceqq_u8(chunk, v_comma));

      uint8x16_t m_not_white = vcgtq_u8(chunk, v_ws_thresh);

      q_bits |= (uint64_t)neon_movemask(m_quo) << (i * 16);
      bs_bits |= (uint64_t)neon_movemask(m_esc) << (i * 16);
      bracket_bits |= (uint64_t)neon_movemask(m_bracket) << (i * 16);
      sep_bits |= (uint64_t)neon_movemask(m_sep) << (i * 16);
      non_ws |= (uint64_t)neon_movemask(m_not_white) << (i * 16);
    }

    uint64_t s_bits = bracket_bits | sep_bits;

    // Mask to valid bytes only
    uint64_t m = (remaining >= 64) ? ~0ULL : (1ULL << remaining) - 1;
    q_bits &= m;
    bs_bits &= m;
    bracket_bits &= m;
    sep_bits &= m;
    s_bits &= m;
    non_ws &= m;

    uint64_t escaped = 0;
    uint64_t temp_esc = bs_bits;
    if (prev_escaped) {
      escaped |= 1ULL;
      prev_escaped = false;
      if (temp_esc & 1ULL)
        temp_esc &= ~1ULL;
    }
    while (temp_esc) {
      int start = __builtin_ctzll(temp_esc);
      uint64_t mask_from_start = ~0ULL << start;
      uint64_t non_bs_from_start = ~bs_bits & mask_from_start;
      int run_end =
          (non_bs_from_start == 0) ? 64 : __builtin_ctzll(non_bs_from_start);
      int run_len = run_end - start;
      for (int j = start + 1; j < run_end; j += 2)
        escaped |= (1ULL << j);
      if (run_len % 2 != 0 && run_end < 64)
        escaped |= (1ULL << run_end);
      if (run_end == 64)
        break;
      temp_esc &= (~0ULL << run_end);
    }

    uint64_t clean_quotes = (q_bits & ~escaped) & m;
    uint64_t in_string = simd::prefix_xor(clean_quotes) ^ prev_in_string;
    uint64_t inside = in_string & ~clean_quotes;

    uint64_t external_non_ws = non_ws & ~inside;
    uint64_t external_symbols = (s_bits & ~inside) | clean_quotes;
    uint64_t ws_like = (~non_ws & ~inside) | external_symbols;
    uint64_t vstart = (external_non_ws & ~external_symbols) &
                      (ws_like << 1 | (prev_non_ws >> 63));

    uint64_t structural = ((bracket_bits & ~inside) | clean_quotes) | vstart;

    uint32_t base = static_cast<uint32_t>(p - src);
    while (structural) {
      int bit = __builtin_ctzll(structural);
      out[count++] = base + static_cast<uint32_t>(bit);
      structural &= structural - 1;
    }
  }

  idx.count = count;
}
#endif // QBUEM_HAS_AVX512

// 256-Entry constexpr Action LUT
//
// Replaces the 17-case switch(c) in parse() with an 11-entry
// switch(kActionLut[c]). Fewer cases → better Branch Target Buffer
// utilisation on both M1 (aarch64) and x86_64 out-of-order cores.
// The 256-byte table fits in 4 L1 cache lines and is hoisted to a
// register by the compiler after the first access.
// Architecture-agnostic pure C++ — no SIMD required.

enum ActionId : uint8_t {
  kActNone = 0, // whitespace or unknown — should not reach switch
  kActString = 1,
  kActNumber = 2,
  kActObjOpen = 3,
  kActArrOpen = 4,
  kActClose = 5, // '}' or ']'
  kActColon = 6,
  kActComma = 7,
  kActTrue = 8,
  kActFalse = 9,
  kActNull = 10,
};

static constexpr auto kActionLut = []() consteval {
  std::array<uint8_t, 256> t{}; // zero-initialised: kActNone (0)
  t[static_cast<uint8_t>('"')] = kActString;
  t[static_cast<uint8_t>('-')] = kActNumber;
  // digits '0'..'9'
  t[static_cast<uint8_t>('0')] = kActNumber;
  t[static_cast<uint8_t>('1')] = kActNumber;
  t[static_cast<uint8_t>('2')] = kActNumber;
  t[static_cast<uint8_t>('3')] = kActNumber;
  t[static_cast<uint8_t>('4')] = kActNumber;
  t[static_cast<uint8_t>('5')] = kActNumber;
  t[static_cast<uint8_t>('6')] = kActNumber;
  t[static_cast<uint8_t>('7')] = kActNumber;
  t[static_cast<uint8_t>('8')] = kActNumber;
  t[static_cast<uint8_t>('9')] = kActNumber;
  t[static_cast<uint8_t>('{')] = kActObjOpen;
  t[static_cast<uint8_t>('[')] = kActArrOpen;
  t[static_cast<uint8_t>('}')] = kActClose;
  t[static_cast<uint8_t>(']')] = kActClose;
  t[static_cast<uint8_t>(':')] = kActColon;
  t[static_cast<uint8_t>(',')] = kActComma;
  t[static_cast<uint8_t>('t')] = kActTrue;
  t[static_cast<uint8_t>('f')] = kActFalse;
  t[static_cast<uint8_t>('n')] = kActNull;
  return t;
}();

// Parser — hot loop

class Parser {
  const char *p_;
  const char *end_;
  const char *data_;
  DocumentState *doc_;
  size_t depth_ = 0;

  // compact per-depth context state.
  // Replaces 3×64-bit bit-stacks + overflow array with one byte per depth.
  //   bit0 = is_key  (next push is an object key)
  //   bit1 = in_obj  (current depth is an object, not array)
  //   bit2 = has_elem (≥1 element already pushed at this depth)
  //
  // cur_state_ is register-resident throughout parse() — no memory access per
  // push(). cstate_stack_[d] saves/restores the parent depth's state on
  // open/close bracket events (infrequent: ~8% of tokens in twitter.json).
  // Supports up to depth 1087 (same as old bit-stack + overflow).
  uint8_t cur_state_ = 0;
  // Maximum structural nesting depth.  Inputs nested deeper than this are
  // rejected at parse time.  Without this cap, each '{'/'[' writes
  // cstate_stack_[depth_] with no bound check, so adversarial deeply-nested
  // input (e.g. "[[[[…") overruns the stack array — a stack-buffer-overflow
  // on untrusted input.  1088 is far beyond any real-world JSON nesting.
  static constexpr uint32_t kMaxDepth = 1088;
  uint8_t cstate_stack_[kMaxDepth] = {};
  uint32_t start_stack_[kMaxDepth]; // tape index of each open container

  // Technique 8: local tape_head_ register variable.
  // Kept as a field but initialized from doc_->tape.base in parse().
  // The compiler will register-allocate this across the entire parse() body,
  // eliminating the pointer-chain access doc_->tape.head on every push().
  TapeNode *tape_head_ = nullptr;

  // (The schema-prediction KeyLenCache was removed: its O(1) cache-hit check
  // was unsound and mis-parsed heterogeneous sibling objects — see the note in
  // scan_key_colon_next.  The SIMD/SWAR key scanner is always used.)

  // ── skip_to_action: SWAR-8 + scalar whitespace skip chain ──
  // Returns the first action byte and advances p_ past whitespace.
  // Use the returned char directly in switch(c) — avoids extra *p_ read.
  //
  // NEON path is intentionally disabled here: for twitter.json's whitespace
  // distribution (typically 2-8 consecutive WS bytes between tokens), the
  // vld1q_u8 overhead exceeds the gain vs SWAR-8. NEON accelerates bulk
  // whitespace (>16 consecutive bytes), which is rare here.
  QBUEM_INLINE char skip_to_action() noexcept {
    // Fast path: already on action byte.
    // Guard p_ < end_ before dereferencing: callers may reach here with
    // p_ == end_ (e.g. unterminated array/object like "[").
    if (QBUEM_UNLIKELY(p_ >= end_))
      return 0;
    unsigned char c = static_cast<unsigned char>(*p_);
    if (QBUEM_LIKELY(c > 0x20))
      return static_cast<char>(c);

#if QBUEM_HAS_AVX512
    // ── AVX-512 64B batch whitespace skip ──────────────────────────
    // _mm512_cmpgt_epi8_mask vs 0x20 is 1 op (vs AVX2's 8 ops for 32B).
    // 64B/iter vs SWAR-32's 32B/iter → ~2× throughput for whitespace-heavy
    // JSON.
    //
    // SWAR-8 pre-gate: twitter.json has 2-8 WS bytes between tokens; absorb
    // them here before paying any 512-bit register setup cost (    // lesson).
    // Guard `p_ + 8 <= end_`: load64() reads 8 bytes, and the input is an
    // unpadded caller-supplied string_view, so without this an input ending
    // within 7 bytes of a page boundary reads out of bounds.  When too close
    // to the end, fall through to the scalar tail below.
    if (QBUEM_LIKELY(p_ + 8 <= end_)) {
      uint64_t am = swar_action_mask(load64(p_));
      if (QBUEM_LIKELY(am != 0)) {
        p_ += QBUEM_CTZ(am) >> 3;
        return *p_;
      }
      p_ += 8;
    }
    // Still in whitespace → bulk path: AVX-512 64B/iter for long WS runs.
    if (QBUEM_LIKELY(p_ + 64 <= end_)) {
      const __m512i ws_thresh = _mm512_set1_epi8(0x20);
      do {
        __m512i v = _mm512_loadu_si512(reinterpret_cast<const __m512i *>(p_));
        uint64_t non_ws =
            static_cast<uint64_t>(_mm512_cmpgt_epi8_mask(v, ws_thresh));
        if (QBUEM_LIKELY(non_ws)) {
          p_ += __builtin_ctzll(non_ws);
          return *p_;
        }
        p_ += 64;
      } while (QBUEM_LIKELY(p_ + 64 <= end_));
    }
    // <64B tail: SWAR-8 scalar walk
    while (QBUEM_LIKELY(p_ + 8 <= end_)) {
      uint64_t am = swar_action_mask(load64(p_));
      if (QBUEM_LIKELY(am != 0)) {
        p_ += QBUEM_CTZ(am) >> 3;
        return *p_;
      }
      p_ += 8;
    }
#elif QBUEM_HAS_NEON
    // ── Global AArch64 NEON Loop ──────────────────────────────────
    // SWAR pre-gates are strictly avoided on AArch64 because vector setup
    // (vld1q) and max-reduce (vmaxvq) have significantly lower latency and
    // higher throughput than scalar GPR dependencies on both Apple Silicon
    // and Generic ARM cores.
    while (QBUEM_LIKELY(p_ + 16 <= end_)) {
      uint8x16_t v = vld1q_u8(reinterpret_cast<const uint8_t *>(p_));
      uint8x16_t mask = vcgtq_u8(v, vdupq_n_u8(0x20));
      // vmaxvq returns the max 32-bit element. If any byte was > 0x20,
      // the mask will have 0xFF in that byte, so the max 32-bit element
      // will be != 0.
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(mask)) != 0)) {
        // Find exact position via auto-vectorized loop
        while (static_cast<unsigned char>(*p_) <= 0x20)
          ++p_;
        return *p_;
      }
      p_ += 16;
    }
#else
    // SWAR-32 fallback (no SIMD available)
    while (QBUEM_LIKELY(p_ + 32 <= end_)) {
      uint64_t a0 = swar_action_mask(load64(p_));
      uint64_t a1 = swar_action_mask(load64(p_ + 8));
      uint64_t a2 = swar_action_mask(load64(p_ + 16));
      uint64_t a3 = swar_action_mask(load64(p_ + 24));
      if (QBUEM_LIKELY(a0 | a1 | a2 | a3)) {
        if (a0) {
          p_ += QBUEM_CTZ(a0) >> 3;
          return *p_;
        }
        if (a1) {
          p_ += 8 + (QBUEM_CTZ(a1) >> 3);
          return *p_;
        }
        if (a2) {
          p_ += 16 + (QBUEM_CTZ(a2) >> 3);
          return *p_;
        }
        p_ += 24 + (QBUEM_CTZ(a3) >> 3);
        return *p_;
      }
      p_ += 32;
    }
    while (QBUEM_LIKELY(p_ + 8 <= end_)) {
      uint64_t am = swar_action_mask(load64(p_));
      if (QBUEM_LIKELY(am != 0)) {
        p_ += QBUEM_CTZ(am) >> 3;
        return *p_;
      }
      p_ += 8;
    }
#endif

    // Scalar tail
    while (p_ < end_) {
      c = static_cast<unsigned char>(*p_);
      if (c > 0x20)
        return static_cast<char>(c);
      ++p_;
    }
    return 0;
  }

  // ── Contextual SIMD Gate String Scanner ─────────────
  //
  // Theory: reverted NEON because it added startup overhead on
  // short strings. Root fix: an 8B SWAR gate runs first. Short strings
  // (≤8 chars, ≈36% of twitter.json) exit immediately at ZERO SIMD cost.
  // Only when the string is confirmed > 8 chars do we enter the SIMD loop.
  //
  // Architecture dispatch order:
  //   aarch64 (NEON 16B)  ← PRIMARY   — M1 / ARMv8+
  //   x86_64  (SSE2 16B)  ← SECONDARY — Nehalem+, all modern x86
  //   generic (SWAR-16)   ← FALLBACK
  QBUEM_INLINE const char *scan_string_end(const char *p) noexcept {
    constexpr uint64_t K = 0x0101010101010101ULL;
    constexpr uint64_t H = 0x8080808080808080ULL;
    const uint64_t qm = K * static_cast<uint8_t>('"');
    const uint64_t bsm = K * static_cast<uint8_t>('\\');

    // ── Stage 1: 8B SWAR gate ──────────────────────────────────────
    // Short strings (≤8 chars) exit here with zero SIMD overhead.
    // Backslash-early strings also exit early (benefit escape-heavy JSON).
#if !QBUEM_HAS_NEON
    if (QBUEM_LIKELY(p + 8 <= end_)) {
      uint64_t v0;
      std::memcpy(&v0, p, 8);
      uint64_t hq0 = v0 ^ qm;
      hq0 = (hq0 - K) & ~hq0 & H;
      uint64_t hb0 = v0 ^ bsm;
      hb0 = (hb0 - K) & ~hb0 & H;
      if (QBUEM_UNLIKELY(hq0 | hb0))
        return p + (QBUEM_CTZ(hq0 | hb0) >> 3);
      p += 8; // string confirmed > 8 chars: advance to SIMD
    }
#endif

    // ── Stage 2: SIMD loop (string > 8 chars confirmed) ───────────

#if QBUEM_HAS_NEON
    // aarch64 PRIMARY: NEON 16B. Pinpoint via scalar fallback loop.
    {
      const uint8x16_t vq = vdupq_n_u8('"');
      const uint8x16_t vbs = vdupq_n_u8('\\');
      while (QBUEM_LIKELY(p + 16 <= end_)) {
        uint8x16_t v = vld1q_u8(reinterpret_cast<const uint8_t *>(p));
        uint8x16_t m = vorrq_u8(vceqq_u8(v, vq), vceqq_u8(v, vbs));
        if (QBUEM_UNLIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m)) != 0)) {
          // Pinpoint: AArch64 strongly prefers scalar loop over
          // cross-register extraction latency.
          while (*p != '"' && *p != '\\')
            ++p;
          return p;
        }
        p += 16;
      }
    }
#elif QBUEM_HAS_AVX2
    // x86_64 AVX2/AVX-512: SIMD string scanner.
    // AVX2 32B. : AVX-512 64B outer loop (when available).
    // aarch64 agents: inactive on M1 builds. x86_64: build with -march=native.
#if QBUEM_HAS_AVX512
    // AVX-512 64B per iteration — halves loop count vs AVX2.
    // _mm512_cmpeq_epi8_mask → uint64_t mask directly (no vpor needed).
    {
      const __m512i vq512 = _mm512_set1_epi8('"');
      const __m512i vbs512 = _mm512_set1_epi8('\\');
      while (QBUEM_LIKELY(p + 64 <= end_)) {
        __m512i v = _mm512_loadu_si512(reinterpret_cast<const __m512i *>(p));
        uint64_t mask = _mm512_cmpeq_epi8_mask(v, vq512) |
                        _mm512_cmpeq_epi8_mask(v, vbs512);
        if (QBUEM_UNLIKELY(mask)) {
          p += __builtin_ctzll(mask);
          return p;
        }
        p += 64;
      }
    }
    // Fall through: AVX2 32B handles remaining <64B
#endif
    {
      const __m256i vq = _mm256_set1_epi8('"');
      const __m256i vbs = _mm256_set1_epi8('\\');
      while (QBUEM_LIKELY(p + 32 <= end_)) {
        __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
        uint32_t mask =
            static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_or_si256(
                _mm256_cmpeq_epi8(v, vq), _mm256_cmpeq_epi8(v, vbs))));
        if (QBUEM_UNLIKELY(mask))
          return p + __builtin_ctz(mask);
        p += 32;
      }
    }
    // SSE2 16B tail (handles remaining <32B after AVX2 loop)
    {
      const __m128i vq = _mm_set1_epi8('"');
      const __m128i vbs = _mm_set1_epi8('\\');
      while (QBUEM_LIKELY(p + 16 <= end_)) {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
        int mask = _mm_movemask_epi8(
            _mm_or_si128(_mm_cmpeq_epi8(v, vq), _mm_cmpeq_epi8(v, vbs)));
        if (QBUEM_UNLIKELY(mask))
          return p + __builtin_ctz(mask);
        p += 16;
      }
    }
#elif defined(QBUEM_ARCH_X86_64)
    // x86_64 SECONDARY (SSE2 only, no AVX2): 16B per iteration.
    {
      const __m128i vq = _mm_set1_epi8('"');
      const __m128i vbs = _mm_set1_epi8('\\');
      while (QBUEM_LIKELY(p + 16 <= end_)) {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
        int mask = _mm_movemask_epi8(
            _mm_or_si128(_mm_cmpeq_epi8(v, vq), _mm_cmpeq_epi8(v, vbs)));
        if (QBUEM_UNLIKELY(mask))
          return p + __builtin_ctz(mask);
        p += 16;
      }
    }
#else
    // Generic SWAR-16 fallback (no SIMD available)
    while (p + 16 <= end_) {
      uint64_t v0, v1;
      std::memcpy(&v0, p, 8);
      std::memcpy(&v1, p + 8, 8);
      uint64_t hq0 = v0 ^ qm;
      hq0 = (hq0 - K) & ~hq0 & H;
      uint64_t hb0 = v0 ^ bsm;
      hb0 = (hb0 - K) & ~hb0 & H;
      uint64_t hq1 = v1 ^ qm;
      hq1 = (hq1 - K) & ~hq1 & H;
      uint64_t hb1 = v1 ^ bsm;
      hb1 = (hb1 - K) & ~hb1 & H;
      uint64_t m0 = hq0 | hb0, m1 = hq1 | hb1;
      if (QBUEM_UNLIKELY(m0 | m1)) {
        if (m0)
          return p + (QBUEM_CTZ(m0) >> 3);
        return p + 8 + (QBUEM_CTZ(m1) >> 3);
      }
      p += 16;
    }
#endif

    // ── Tail: 8B SWAR + scalar ─────────────────────────────────────
    if (p + 8 <= end_) {
      uint64_t v;
      std::memcpy(&v, p, 8);
      uint64_t hq = v ^ qm;
      hq = (hq - K) & ~hq & H;
      uint64_t hb = v ^ bsm;
      hb = (hb - K) & ~hb & H;
      uint64_t m = hq | hb;
      if (QBUEM_UNLIKELY(m))
        return p + (QBUEM_CTZ(m) >> 3);
      p += 8;
    }
    while (p < end_ && *p != '"' && *p != '\\')
      ++p;
    return p;
  }

  QBUEM_INLINE const char *skip_string(const char *p) noexcept {
    while (p < end_) {
      p = scan_string_end(p);
      if (p >= end_)
        return end_;
      if (*p == '"')
        return p;
      p += 2;
    }
    return p;
  }

  // ── skip_string_from32
  // ───────────────────────────────────────── Like skip_string(s+32) but
  // skips the SWAR-8 gate in scan_string_end. Called when bytes [s, s+32)
  // are already confirmed clean by kActString's AVX2 inline scan.
  // Saves ~11 scalar instructions per call by using AVX2 directly at p =
  // s+32 (no 8-byte prologue). For strings 32-63 chars: 1 AVX2 op total vs
  // SWAR-8+AVX2 (17 instructions).
  QBUEM_INLINE const char *skip_string_from32(const char *s) noexcept {
    const char *p = s + 32;
#if QBUEM_HAS_AVX2
    const __m256i vq = _mm256_set1_epi8('"');
    const __m256i vbs = _mm256_set1_epi8('\\');
    while (QBUEM_LIKELY(p + 32 <= end_)) {
      __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
      uint32_t mask =
          static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_or_si256(
              _mm256_cmpeq_epi8(v, vq), _mm256_cmpeq_epi8(v, vbs))));
      if (QBUEM_LIKELY(mask != 0)) {
        p += __builtin_ctz(mask);
        if (QBUEM_LIKELY(*p == '"'))
          return p;
        p += 2; // skip escape sequence (backslash + next byte)
        continue;
      }
      p += 32;
    }
    // ── Tail: SSE2 16B (handles remaining <32B) ──────────────────────────
    {
      const __m128i vq128 = _mm_set1_epi8('"');
      const __m128i vbs128 = _mm_set1_epi8('\\');
      while (p + 16 <= end_) {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
        int mask = _mm_movemask_epi8(
            _mm_or_si128(_mm_cmpeq_epi8(v, vq128), _mm_cmpeq_epi8(v, vbs128)));
        if (mask) {
          p += __builtin_ctz(mask);
          if (*p == '"')
            return p;
          p += 2;
          break;
        }
        p += 16;
      }
    }
#endif
    // SWAR-8 + scalar tail (platform-agnostic, handles last <16B)
    while (p < end_) {
      p = scan_string_end(p);
      if (p >= end_)
        return end_;
      if (*p == '"')
        return p;
      p += 2;
    }
    return p;
  }

  // ── skip_string_from64
  // ───────────────────────────────────────── Like skip_string_from32 but
  // starts 64B further (s+64). Called when bytes [s, s+64) are confirmed
  // clean by an AVX-512 inline scan. For strings 64-127 chars: 1 AVX-512 op
  // total vs full scan_string_end().
#if QBUEM_HAS_AVX512
  QBUEM_INLINE const char *skip_string_from64(const char *s) noexcept {
    const char *p = s + 64;
    {
      const __m512i vq512 = _mm512_set1_epi8('"');
      const __m512i vbs512 = _mm512_set1_epi8('\\');
      while (QBUEM_LIKELY(p + 64 <= end_)) {
        __m512i v = _mm512_loadu_si512(reinterpret_cast<const __m512i *>(p));
        uint64_t mask = _mm512_cmpeq_epi8_mask(v, vq512) |
                        _mm512_cmpeq_epi8_mask(v, vbs512);
        if (QBUEM_LIKELY(mask != 0)) {
          p += __builtin_ctzll(mask);
          if (QBUEM_LIKELY(*p == '"'))
            return p;
          p += 2; // skip escape sequence
          continue;
        }
        p += 64;
      }
    }
    // AVX2 32B tail (handles remaining <64B)
    {
      const __m256i vq = _mm256_set1_epi8('"');
      const __m256i vbs = _mm256_set1_epi8('\\');
      while (QBUEM_LIKELY(p + 32 <= end_)) {
        __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
        uint32_t mask =
            static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_or_si256(
                _mm256_cmpeq_epi8(v, vq), _mm256_cmpeq_epi8(v, vbs))));
        if (QBUEM_LIKELY(mask != 0)) {
          p += __builtin_ctz(mask);
          if (QBUEM_LIKELY(*p == '"'))
            return p;
          p += 2;
          continue;
        }
        p += 32;
      }
    }
    // SSE2 16B tail
    {
      const __m128i vq128 = _mm_set1_epi8('"');
      const __m128i vbs128 = _mm_set1_epi8('\\');
      while (p + 16 <= end_) {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
        int mask = _mm_movemask_epi8(
            _mm_or_si128(_mm_cmpeq_epi8(v, vq128), _mm_cmpeq_epi8(v, vbs128)));
        if (mask) {
          p += __builtin_ctz(mask);
          if (*p == '"')
            return p;
          p += 2;
          break;
        }
        p += 16;
      }
    }
    // Scalar tail (platform-agnostic, handles last <16B)
    while (p < end_) {
      p = scan_string_end(p);
      if (p >= end_)
        return end_;
      if (*p == '"')
        return p;
      p += 2;
    }
    return p;
  }
#endif // QBUEM_HAS_AVX512

  // Fused key scanner: scan string end, then consume ':' immediately.
  // For object keys: after closing '"', the next structural char is always
  // ':'. If the char after '"' is already ':', consume it and return the
  // next char. If there's whitespace between '"' and ':', do a normal SWAR
  // skip. Returns the char that follows the ':' (the start of the value, or
  // 0 on error). Also sets p_ to the position of that char.
  //
  // upgrade: SWAR-24 fast path (same as main switch case '"':)
  // covers ≤24-byte keys with no backslash, accounting for 90%+ of
  // twitter.json keys.
  QBUEM_INLINE char scan_key_colon_next(const char *s,
                                        const char **key_end_out) noexcept {
    // s is the char after the opening '"' of the key.
    const char *e;
    // NOTE: the former KeyLenCache "O(1) key-end" fast path was REMOVED — it
    // was unsound.  It assumed sibling objects at the same depth share per-index
    // key lengths and validated a guess with `s[cl]=='"' && s[cl+1]==':'`, but
    // when a real key is shorter than the cached length cl, that pattern can
    // match coincidentally inside the value, mis-detecting the key boundary and
    // mis-parsing valid JSON.  This silently corrupted heterogeneous objects
    // (e.g. compact twitter.json: `user` then `retweeted_status` siblings).
    // There is no sound O(1) check, so the SIMD/SWAR key scan below is always
    // used.
#if QBUEM_HAS_AVX2
#if QBUEM_HAS_AVX512
    // ── AVX-512 64B one-shot key scan
    // ───────────────────────────── Handles keys ≤63 chars in one 512-bit
    // operation.
    if (QBUEM_LIKELY(s + 64 <= end_)) {
      const __m512i _vq512 = _mm512_set1_epi8('"');
      const __m512i _vbs512 = _mm512_set1_epi8('\\');
      __m512i _v512 = _mm512_loadu_si512(reinterpret_cast<const __m512i *>(s));
      uint64_t _mask512 = _mm512_cmpeq_epi8_mask(_v512, _vq512) |
                          _mm512_cmpeq_epi8_mask(_v512, _vbs512);
      if (QBUEM_LIKELY(_mask512 != 0)) {
        e = s + __builtin_ctzll(_mask512);
        if (QBUEM_LIKELY(*e == '"')) {
          goto skn_found;
        }
        goto skn_slow; // backslash → full scanner
      }
      // mask==0: bytes [s, s+64) clean → skip_string_from64
      e = skip_string_from64(s);
      if (QBUEM_UNLIKELY(e >= end_ || *e != '"'))
        return 0;
      goto skn_found;
    }
    // s+64 > end_: fall through to AVX2 32B
#endif
    // ── AVX2 32B key scan
    // ───────────────────────────────────────── Handles keys ≤31 chars in
    // one 256-bit operation. mask==0 or backslash → goto skn_slow directly
    // (no SWAR-24 redundancy).
    if (QBUEM_LIKELY(s + 32 <= end_)) {
      const __m256i _vq = _mm256_set1_epi8('"');
      const __m256i _vbs = _mm256_set1_epi8('\\');
      __m256i _v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(s));
      uint32_t _mask =
          static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_or_si256(
              _mm256_cmpeq_epi8(_v, _vq), _mm256_cmpeq_epi8(_v, _vbs))));
      if (QBUEM_LIKELY(_mask != 0)) {
        e = s + __builtin_ctz(_mask);
        if (QBUEM_LIKELY(*e == '"')) {
          goto skn_found;
        }
        goto skn_slow; // backslash → full scanner
      }
      // ── mask==0 — bytes [s, s+32) are clean ────────────────
      // skip_string_from32 starts AVX2 at s+32 directly, skipping
      // scan_string_end's SWAR-8 gate (~11 instructions saved per call).
      e = skip_string_from32(s);
      if (QBUEM_UNLIKELY(e >= end_ || *e != '"'))
        return 0;
      goto skn_found;
    }
    // ── near end of buffer on AVX2+ → skn_slow directly
    // ────────── SWAR-24 is dead code on AVX2/AVX-512 machines (only
    // reached for keys within the last 31B of input, i.e. essentially never
    // on real files). Removing it shrinks the function → better L1 I-cache
    // utilization.
    goto skn_slow;
#elif QBUEM_HAS_NEON
#if defined(QBUEM_ARCH_APPLE_SILICON)
    // ── / 65-M1: Apple Silicon 3×16B NEON key scanner ────────────
    // M1/M2/M3 characteristics that enable this extension:
    //   - 128B L1/L2 cache lines: 3×16B loads (48B) still within one cache line
    //     on aligned access → 3rd load is effectively free after the 1st miss.
    //   - 576-entry ROB: wider speculative window absorbs the extra branch vs
    //     generic ARM64 (~200 ROB entries) where showed +5.6%
    //     regression.
    //   - Pure NEON: no scalar pre-gates; all loads are vector instructions.
    //
    // Key-length distribution for benchmark files:
    //   twitter.json  : most keys ≤16B → v1 hit in hot path (same as 2×16B)
    //   citm_catalog  : keys up to ~20B → v1/v2 hit; v3 rarely needed
    //   gsoc-2018.json: some keys 30-50B → v3 saves skip_string rescan
    //
    // For keys >48B (all 3 clean): skip_string(s+48) avoids rescanning 48B.
    // For keys 32-48B (v1+v2 clean, gate fails): fall to 2×16B path below.
    // For keys ≤32B (common case): identical hot path to the 2×16B baseline.
    if (QBUEM_LIKELY(s + 48 <= end_)) {
      const uint8x16_t vq = vdupq_n_u8('"');
      const uint8x16_t vbs = vdupq_n_u8('\\');

      uint8x16_t v1 = vld1q_u8(reinterpret_cast<const uint8_t *>(s));
      uint8x16_t m1 = vorrq_u8(vceqq_u8(v1, vq), vceqq_u8(v1, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m1)) != 0)) {
        e = s;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      uint8x16_t v2 = vld1q_u8(reinterpret_cast<const uint8_t *>(s + 16));
      uint8x16_t m2 = vorrq_u8(vceqq_u8(v2, vq), vceqq_u8(v2, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m2)) != 0)) {
        e = s + 16;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      uint8x16_t v3 = vld1q_u8(reinterpret_cast<const uint8_t *>(s + 32));
      uint8x16_t m3 = vorrq_u8(vceqq_u8(v3, vq), vceqq_u8(v3, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m3)) != 0)) {
        e = s + 32;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      // [s, s+48) confirmed clean — skip_string(s+48) bypasses rescanning
      e = skip_string(s + 48);
      if (QBUEM_UNLIKELY(e >= end_ || *e != '"'))
        return 0; // malformed
      goto skn_found;
    }
    // 32 ≤ remaining < 48: 2×16B with skip_string(s+32) bypass
    if (QBUEM_LIKELY(s + 32 <= end_)) {
      const uint8x16_t vq = vdupq_n_u8('"');
      const uint8x16_t vbs = vdupq_n_u8('\\');

      uint8x16_t v1 = vld1q_u8(reinterpret_cast<const uint8_t *>(s));
      uint8x16_t m1 = vorrq_u8(vceqq_u8(v1, vq), vceqq_u8(v1, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m1)) != 0)) {
        e = s;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      uint8x16_t v2 = vld1q_u8(reinterpret_cast<const uint8_t *>(s + 16));
      uint8x16_t m2 = vorrq_u8(vceqq_u8(v2, vq), vceqq_u8(v2, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m2)) != 0)) {
        e = s + 16;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      // [s, s+32) clean → continue from s+32 (avoids rescanning via skn_slow)
      e = skip_string(s + 32);
      if (QBUEM_UNLIKELY(e >= end_ || *e != '"'))
        return 0; // malformed
      goto skn_found;
    }
    goto skn_slow;
#else
    // ── Generic AArch64 Pure NEON 2×16B ────────────────────────────
    // NEON vectorization outperforms scalar SWAR-24 globally across all AArch64
    // generic ARM64 due to wide vector pipelines.
    //
    // Cycle Latency & ILP Analysis vs SWAR:
    // 1. SWAR GPR: ldr(8B) -> eor -> sub -> bic -> and
    //    Dependencies: 4 serial Integer ALU ops. Critical path: ~4-5 cycles/8B.
    // 2. NEON SIMD: vld1q(16B) -> vceqq -> vmaxvq
    //    Dependencies: 2 Vector ALU ops. Critical path: ~5-6 cycles/16B.
    //
    // result (ARM64 pinned, 500 iter):
    //   Pure NEON baseline: 243.7 μs
    //   + 8B scalar while pre-scan: 257.5 μs (+5.6% regression)
    //   Root cause: branch dependency stalls NEON pipeline in ~200-entry ROB.
    //   → Do NOT add scalar pre-gates here; keep purely vectorised.
    //
    // when both 16B checks are clean (key >32B), call
    // skip_string(s+32) instead of goto skn_slow to avoid rescanning [s,s+32).
    if (QBUEM_LIKELY(s + 32 <= end_)) {
      const uint8x16_t vq = vdupq_n_u8('"');
      const uint8x16_t vbs = vdupq_n_u8('\\');

      uint8x16_t v1 = vld1q_u8(reinterpret_cast<const uint8_t *>(s));
      uint8x16_t m1 = vorrq_u8(vceqq_u8(v1, vq), vceqq_u8(v1, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m1)) != 0)) {
        e = s;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      uint8x16_t v2 = vld1q_u8(reinterpret_cast<const uint8_t *>(s + 16));
      uint8x16_t m2 = vorrq_u8(vceqq_u8(v2, vq), vceqq_u8(v2, vbs));
      if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m2)) != 0)) {
        e = s + 16;
        while (*e != '"' && *e != '\\')
          ++e;
        if (QBUEM_LIKELY(*e == '"'))
          goto skn_found;
        goto skn_slow;
      }

      // [s, s+32) confirmed clean — skip_string(s+32) avoids rescanning
      e = skip_string(s + 32);
      if (QBUEM_UNLIKELY(e >= end_ || *e != '"'))
        return 0; // malformed
      goto skn_found;
    }
    goto skn_slow;
#endif // QBUEM_ARCH_APPLE_SILICON vs generic AArch64
#else
    // ── SWAR-24 (non-SIMD fallback: no AVX2, no NEON) ───────────────────────
    // finding: On Apple Silicon, this scalar SWAR path is faster
    // than NEON for short keys due to massive OoO windows and fast predictors.
    // load v0 first; exit immediately for ≤8-char keys (most common
    // twitter.json keys: "id", "text", "user", "lang" etc.) before loading
    // v1/v2.
    {
      constexpr uint64_t K = 0x0101010101010101ULL;
      constexpr uint64_t H = 0x8080808080808080ULL;
      const uint64_t qm = K * static_cast<uint8_t>('"');
      const uint64_t bsm = K * static_cast<uint8_t>('\\');
      if (QBUEM_LIKELY(s + 24 <= end_)) {
        uint64_t v0;
        std::memcpy(&v0, s, 8);
        uint64_t hq0 = v0 ^ qm;
        hq0 = (hq0 - K) & ~hq0 & H;
        uint64_t hb0 = v0 ^ bsm;
        hb0 = (hb0 - K) & ~hb0 & H;
        if (QBUEM_LIKELY(!hb0)) {
          if (hq0) { // ≤8-char key: quote in first chunk, no backslash
            e = s + (QBUEM_CTZ(hq0) >> 3);
            goto skn_found;
          }
          // Key is 9-24 chars: load v1 and v2
          uint64_t v1, v2;
          std::memcpy(&v1, s + 8, 8);
          std::memcpy(&v2, s + 16, 8);
          uint64_t hq1 = v1 ^ qm;
          hq1 = (hq1 - K) & ~hq1 & H;
          uint64_t hb1 = v1 ^ bsm;
          hb1 = (hb1 - K) & ~hb1 & H;
          uint64_t hq2 = v2 ^ qm;
          hq2 = (hq2 - K) & ~hq2 & H;
          uint64_t hb2 = v2 ^ bsm;
          hb2 = (hb2 - K) & ~hb2 & H;
          if (QBUEM_LIKELY(!(hb1 | hb2))) {
            if (hq1)
              e = s + 8 + (QBUEM_CTZ(hq1) >> 3);
            else if (hq2)
              e = s + 16 + (QBUEM_CTZ(hq2) >> 3);
            else
              goto skn_slow;
            goto skn_found;
          }
        }
        // Backslash found → fall through to full scan
      }
    } // end SWAR-24 scope (K/H/qm/bsm)
#endif // QBUEM_HAS_AVX2
  skn_slow:
    e = skip_string(s);
    if (QBUEM_UNLIKELY(e >= end_ || *e != '"'))
      return 0; // malformed
  skn_found:
    // Reject keys that do not fit the length field.
    if (QBUEM_UNLIKELY(static_cast<size_t>(e - s) > TapeNode::kMaxLength))
      return 0;
    if (key_end_out)
      *key_end_out = e;
    push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
         static_cast<uint32_t>(s - data_));
    p_ = e + 1; // advance past closing '"'

    // Now: consume ':' and skip whitespace to the value start.
    // Common case: p_ is already on ':' (no space between key and colon)
    if (QBUEM_LIKELY(p_ < end_ && *p_ == ':')) {
      ++p_;
      // peek at value start
      if (QBUEM_LIKELY(p_ < end_)) {
        unsigned char nc = static_cast<unsigned char>(*p_);
        if (QBUEM_LIKELY(nc > 0x20))
          return static_cast<char>(nc);
        return skip_to_action();
      }
      return 0;
    }
    // Rare: whitespace between key and colon, or missing colon
    char ch = skip_to_action();
    if (ch != ':')
      return ch; // let outer loop handle it
    ++p_;
    return skip_to_action();
  }

  // ── Technique 8: tape push via local register pointer ─
  // tape_head_ is kept in a CPU register across the parse() body.
  // No pointer chain: doc_->tape.head is only synced at the very end.
  // push(): for every token EXCEPT ObjectEnd/ArrayEnd.
  // Computes separator flag from current parse context, stores in meta bits
  // 23-16 so dump() needs no bit-stack at all.
  //   sep = 0  → no separator  (root, first array element, first object
  //   key) sep = 1  → comma         (non-first array element or object key)
  //   sep = 2  → colon         (object value, always)
  QBUEM_INLINE void push(TapeNodeType t, uint32_t l, uint32_t o) noexcept {
    // prefetch tape write slot 16 TapeNodes (192B) ahead — store
    // hint. Hides tape-arena write latency; significant gain on large files
    // (canada).
    __builtin_prefetch(tape_head_ + 16, 1, 1);
    uint8_t sep = 0;
    if (QBUEM_LIKELY(depth_ > 0)) {
      // (x86_64): LUT-based sep+state computation.
      // Replaces 14-instruction bit arithmetic with 2 table loads.
      // Valid states: 0(arr,no-elem), 3(obj,key,no-elem), 4(arr,has-elem),
      //               6(obj,val), 7(obj,key,has-elem).
      // sep_lut  maps cur_state_ → separator byte (0=none, 1=comma, 2=colon)
      // ncs_lut  maps cur_state_ → next cur_state_ after this push()
      // Both tables fit in a single 8-byte pair (trivially L1-resident).
      static constexpr uint8_t sep_lut[8] = {0, 0, 0, 0, 1, 0, 2, 1};
      // ncs_lut[cs] = next cur_state_ after push():
      //   000(0)→100(4): arr, gains has_elem
      //   011(3)→110(6): obj key (no-elem) → obj val (has-elem)
      //   100(4)→100(4): arr, has_elem stays
      //   110(6)→111(7): obj val → obj key (has-elem)
      //   111(7)→110(6): obj key → obj val
      static constexpr uint8_t ncs_lut[8] = {4, 0, 0, 6, 4, 0, 7, 6};
      const uint8_t cs = cur_state_;
      sep = sep_lut[cs];
      cur_state_ = ncs_lut[cs];
    }
    TapeNode *n = tape_head_++;
    n->meta = TapeNode::pack(t, sep, l);
    n->offset = o;
  }

  // push_end(): for ObjectEnd / ArrayEnd — always sep=0, no state update.
  QBUEM_INLINE void push_end(TapeNodeType t, uint32_t o) noexcept {
    TapeNode *n = tape_head_++;
    n->meta = TapeNode::pack(t, 0, 0);
    n->offset = o;
    set_container_span(doc_->tape.base, start_stack_[depth_], tape_size());
  }

  // The relaxed grammar accepts a key without a value before a closing bracket
  // ({"a"}, {"a":}). It reads as null: a bare key on the tape would make iteration
  // run past the object and dump() emit invalid JSON.
  QBUEM_INLINE void fill_missing_value_(uint32_t o) noexcept {
    if (QBUEM_UNLIKELY(cur_state_ == 0b110u))
      push(TapeNodeType::Null, 0, o);
  }

  QBUEM_INLINE uint32_t tape_size() const noexcept {
    return static_cast<uint32_t>(tape_head_ - doc_->tape.base);
  }

public:
  explicit Parser(DocumentState *doc)
      : p_(doc->source.data()), end_(doc->source.data() + doc->source.size()),
        data_(doc->source.data()), doc_(doc),
        tape_head_(doc->tape.base) // initialize local head from arena base
  {}

  // ── main parse loop ──────────────────────────────
  // Key changes vs :
  //   1. char c = skip_to_action()  → switch(c) avoids re-read of *p_
  //   2. tape_head_ is local → no doc_->tape.size() pointer chain
  QBUEM_INLINE const char *get_p() const noexcept { return p_; }
  [[gnu::hot, gnu::flatten]] bool parse(bool allow_trailing = false) {
    // skip_to_action() returns the first action char AND advances p_.
    // We keep 'c' as the dispatch value — no *p_ re-read needed.
    char c = skip_to_action();
    if (QBUEM_UNLIKELY(c == 0)) {
      doc_->tape.head = tape_head_; // sync
      doc_->tape.close();
      return false;
    }

    while (p_ < end_) {
      // / Apple Silicon: prefetch QBUEM_PREFETCH_DISTANCE bytes
      // ahead with L2 locality hint. Distance is arch-tuned at compile time:
      //   Apple Silicon (M1/M2/M3): 512B (4 × 128B cache lines)
      //   Generic ARM64: 256B (4 × 64B; winner)
      //   x86_64: 192B
      QBUEM_PREFETCH(p_ + QBUEM_PREFETCH_DISTANCE);
      // LUT dispatch — 11 ActionId cases vs 17 raw char cases.
      // kActionLut[c] maps every byte to an ActionId in one L1 cache
      // access.
      switch (static_cast<ActionId>(kActionLut[static_cast<uint8_t>(c)])) {

      case kActObjOpen: {
        // Nested objects/arrays are not valid object keys (RFC 8259 §4).
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto fail;
        if (QBUEM_UNLIKELY(depth_ >= kMaxDepth))
          goto fail;
        push(TapeNodeType::ObjectStart, 0, static_cast<uint32_t>(p_ - data_));
        // save parent state, init new object context.
        // cstate_stack_[depth_] saves cur_state_ for restore on close.
        cstate_stack_[depth_] = cur_state_;
        start_stack_[depth_] = tape_size() - 1;
        cur_state_ = 0b011u; // in_obj=1, is_key=1, has_elem=0
        ++depth_;
        ++p_;
        if (QBUEM_LIKELY(p_ < end_)) {
          unsigned char fc = static_cast<unsigned char>(*p_);
          if (QBUEM_LIKELY(fc > 0x20)) {
            c = static_cast<char>(fc);
            continue;
          }
        }
        break;
      }
      case kActArrOpen: {
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto fail;
        if (QBUEM_UNLIKELY(depth_ >= kMaxDepth))
          goto fail;
        push(TapeNodeType::ArrayStart, 0, static_cast<uint32_t>(p_ - data_));
        // save parent state, init new array context.
        cstate_stack_[depth_] = cur_state_;
        start_stack_[depth_] = tape_size() - 1;
        cur_state_ = 0b000u; // in_obj=0, is_key=0, has_elem=0
        ++depth_;
        ++p_;
        if (QBUEM_LIKELY(p_ < end_)) {
          unsigned char fc = static_cast<unsigned char>(*p_);
          if (QBUEM_LIKELY(fc > 0x20)) {
            c = static_cast<char>(fc);
            continue;
          }
        }
        break;
      }
      case kActClose: {
        if (QBUEM_UNLIKELY(depth_ == 0))
          goto fail;
        fill_missing_value_(static_cast<uint32_t>(p_ - data_));
        --depth_;
        // restore parent depth's state (no mask arithmetic).
        cur_state_ = cstate_stack_[depth_];
        push_end(c == '}' ? TapeNodeType::ObjectEnd : TapeNodeType::ArrayEnd,
                 static_cast<uint32_t>(p_ - data_));
        ++p_;
        break;
      }
      case kActString: {
        const char *s = p_ + 1, *e;
        constexpr uint64_t K = 0x0101010101010101ULL;
        constexpr uint64_t H = 0x8080808080808080ULL;
        const uint64_t qm = K * static_cast<uint8_t>('"');
        const uint64_t bsm = K * static_cast<uint8_t>('\\');
#if QBUEM_HAS_AVX2
#if QBUEM_HAS_AVX512
        // ── AVX-512 64B one-shot string scan
        // ────────────────────── One 512-bit load handles ≤63-char strings
        // in a single zmm op. Expected gain: citm (long keys) −5~10%,
        // twitter moderate.
        if (QBUEM_LIKELY(s + 64 <= end_)) {
          const __m512i _vq512 = _mm512_set1_epi8('"');
          const __m512i _vbs512 = _mm512_set1_epi8('\\');
          __m512i _v512 =
              _mm512_loadu_si512(reinterpret_cast<const __m512i *>(s));
          uint64_t _mask512 = _mm512_cmpeq_epi8_mask(_v512, _vq512) |
                              _mm512_cmpeq_epi8_mask(_v512, _vbs512);
          if (QBUEM_LIKELY(_mask512 != 0)) {
            e = s + __builtin_ctzll(_mask512);
            if (QBUEM_LIKELY(*e == '"')) {
              push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                   static_cast<uint32_t>(s - data_));
              p_ = e + 1;
              goto str_done;
            }
            goto str_slow; // backslash first → full scanner
          }
          // mask==0: bytes [s, s+64) clean → skip_string_from64
          e = skip_string_from64(s);
          if (QBUEM_UNLIKELY(e >= end_ || *e != '"' ||
                             static_cast<size_t>(e - s) > TapeNode::kMaxLength))
            goto fail; // bad close, or token > 16-bit length field
          push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
               static_cast<uint32_t>(s - data_));
          p_ = e + 1;
          goto str_done;
        }
        // s+64 > end_: fall through to AVX2 32B
#endif
        // ── AVX2 32B inline string scan
        // ───────────────────────── One 256-bit load handles strings up to
        // 31 chars in 1 SIMD op. twitter.json: 84% of strings ≤24 chars —
        // major hot-path speedup. mask==0 or backslash → goto str_slow
        // directly (no SWAR-24 redundancy).
        if (QBUEM_LIKELY(s + 32 <= end_)) {
          const __m256i _vq = _mm256_set1_epi8('"');
          const __m256i _vbs = _mm256_set1_epi8('\\');
          __m256i _v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(s));
          uint32_t _mask =
              static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_or_si256(
                  _mm256_cmpeq_epi8(_v, _vq), _mm256_cmpeq_epi8(_v, _vbs))));
          if (QBUEM_LIKELY(_mask != 0)) {
            e = s + __builtin_ctz(_mask);
            if (QBUEM_LIKELY(*e == '"')) {
              push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                   static_cast<uint32_t>(s - data_));
              p_ = e + 1;
              goto str_done;
            }
            goto str_slow; // backslash first → full scanner
          }
          // ── mask==0 — bytes [s, s+32) are clean ──────────────
          // skip_string_from32 starts AVX2 at s+32 directly, skipping
          // scan_string_end's SWAR-8 gate (~11 instructions saved per
          // call).
          e = skip_string_from32(s);
          if (QBUEM_UNLIKELY(e >= end_ || *e != '"' ||
                             static_cast<size_t>(e - s) > TapeNode::kMaxLength))
            goto fail; // bad close, or token > 16-bit length field
          push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
               static_cast<uint32_t>(s - data_));
          p_ = e + 1;
          goto str_done;
        }
        // near end of buffer: fall through to SWAR-24
#elif QBUEM_HAS_NEON
        // ── NEON 32B inline value-string scan ─────────────────
        // Mirrors the NEON path in scan_key_colon_next(): two 16B loads
        // cover strings up to 31 chars (the majority of twitter.json
        // value strings: tweet dates, screen names, short URLs).
        // For strings > 31 chars the 32B check is clean → skip_string_from32
        // to avoid rescanning the first 32B (important for long tweet text).
        if (QBUEM_LIKELY(s + 32 <= end_)) {
          const uint8x16_t vq = vdupq_n_u8('"');
          const uint8x16_t vbs = vdupq_n_u8('\\');
          uint8x16_t v1 = vld1q_u8(reinterpret_cast<const uint8_t *>(s));
          uint8x16_t m1 = vorrq_u8(vceqq_u8(v1, vq), vceqq_u8(v1, vbs));
          if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m1)) != 0)) {
            e = s;
            while (*e != '"' && *e != '\\')
              ++e;
            if (QBUEM_LIKELY(*e == '"')) {
              push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                   static_cast<uint32_t>(s - data_));
              p_ = e + 1;
              goto str_done;
            }
            goto str_slow;
          }
          uint8x16_t v2 = vld1q_u8(reinterpret_cast<const uint8_t *>(s + 16));
          uint8x16_t m2 = vorrq_u8(vceqq_u8(v2, vq), vceqq_u8(v2, vbs));
          if (QBUEM_LIKELY(vmaxvq_u32(vreinterpretq_u32_u8(m2)) != 0)) {
            e = s + 16;
            while (*e != '"' && *e != '\\')
              ++e;
            if (QBUEM_LIKELY(*e == '"')) {
              push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                   static_cast<uint32_t>(s - data_));
              p_ = e + 1;
              goto str_done;
            }
            goto str_slow;
          }
          // [s, s+32) clean: long string — skip_string_from32 starts
          // SWAR-8 at s+32, avoiding rescan of the clean first 32B.
          e = skip_string_from32(s);
          if (QBUEM_UNLIKELY(e >= end_ || *e != '"' ||
                             static_cast<size_t>(e - s) > TapeNode::kMaxLength))
            goto fail; // bad close, or token > 16-bit length field
          push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
               static_cast<uint32_t>(s - data_));
          p_ = e + 1;
          goto str_done;
        }
        // near end of buffer: fall through to SWAR-24
#endif
        // SWAR cascaded: load v0 first, early exit for ≤8-char strings
        // (: covers 36% of twitter.json strings without loading
        // v1/v2). twitter.json coverage: ≤8 (36%), ≤16 (64%), ≤24 (84%)
        if (QBUEM_LIKELY(s + 24 <= end_)) {
          uint64_t v0;
          std::memcpy(&v0, s, 8);
          uint64_t hq0 = v0 ^ qm;
          hq0 = (hq0 - K) & ~hq0 & H;
          uint64_t hb0 = v0 ^ bsm;
          hb0 = (hb0 - K) & ~hb0 & H;
          if (QBUEM_LIKELY(!hb0)) {
            if (hq0) { // ≤8-char string, no backslash
              e = s + (QBUEM_CTZ(hq0) >> 3);
              push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                   static_cast<uint32_t>(s - data_));
              p_ = e + 1;
              goto str_done;
            }
            // 9-24 chars: load v1 and v2
            uint64_t v1, v2;
            std::memcpy(&v1, s + 8, 8);
            std::memcpy(&v2, s + 16, 8);
            uint64_t hq1 = v1 ^ qm;
            hq1 = (hq1 - K) & ~hq1 & H;
            uint64_t hb1 = v1 ^ bsm;
            hb1 = (hb1 - K) & ~hb1 & H;
            uint64_t hq2 = v2 ^ qm;
            hq2 = (hq2 - K) & ~hq2 & H;
            uint64_t hb2 = v2 ^ bsm;
            hb2 = (hb2 - K) & ~hb2 & H;
            if (QBUEM_LIKELY(!(hb1 | hb2))) {
              if (hq1) {
                e = s + 8 + (QBUEM_CTZ(hq1) >> 3);
              } else if (hq2) {
                e = s + 16 + (QBUEM_CTZ(hq2) >> 3);
              } else {
                goto str_slow;
              }
              push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                   static_cast<uint32_t>(s - data_));
              p_ = e + 1;
              goto str_done;
            }
          }
        } else if (s + 8 <= end_) {
          uint64_t v;
          std::memcpy(&v, s, 8);
          uint64_t hq = v ^ qm;
          hq = (hq - K) & ~hq & H;
          uint64_t hb = v ^ bsm;
          hb = (hb - K) & ~hb & H;
          if (QBUEM_LIKELY(hq && !hb)) {
            e = s + (QBUEM_CTZ(hq) >> 3);
            push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
                 static_cast<uint32_t>(s - data_));
            p_ = e + 1;
            goto str_done;
          }
        }
      str_slow:
        // Strings >24 bytes or containing backslash — full SWAR-16 scanner
        e = skip_string(s);
        if (QBUEM_UNLIKELY(e >= end_ || *e != '"' ||
                           static_cast<size_t>(e - s) > TapeNode::kMaxLength))
          goto fail; // bad close, or token > 16-bit length field
        push(TapeNodeType::StringRaw, static_cast<uint32_t>(e - s),
             static_cast<uint32_t>(s - data_));
        p_ = e + 1;

      str_done:
        // ── + B1: String Double Pump with fused key scanner ──
        // Strings are almost always followed by ':', ',', '}', or ']'.
        if (QBUEM_LIKELY(p_ < end_)) {
          unsigned char nc = static_cast<unsigned char>(*p_);
          if (nc <= 0x20) {
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            nc = static_cast<unsigned char>(c);
          }
          if (QBUEM_LIKELY(nc == ':')) {
            // After a key: consume ':' and find value start.
            ++p_;
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue; // bypass loop bottom, straight to value
          }
          if (nc == ',') {
            // After a value: consume ',' and find next token.
            ++p_;
            // ── fused val→sep→key scanner ───────────────────
            // If inside an object (cur_state_ in_obj bit set), the next token
            // is a key.
            // Fuse: skip WS + scan key + consume ':' + skip WS in one shot,
            // eliminating one switch dispatch and one extra
            // skip_to_action().
            // in_obj = bit1 of cur_state_ (register-resident)
            if (QBUEM_LIKELY(depth_ > 0 && (cur_state_ & 0b010u))) {
              // In object: expect next key string
              if (QBUEM_LIKELY(p_ < end_)) {
                unsigned char fc = static_cast<unsigned char>(*p_);
                if (fc <= 0x20) {
                  fc = static_cast<unsigned char>(skip_to_action());
                  if (QBUEM_UNLIKELY(p_ >= end_))
                    goto done;
                }
                if (QBUEM_LIKELY(fc == '"')) {
                  // Fused key scan: SWAR-24 + push + ':' consume + WS skip
                  char vc = scan_key_colon_next(p_ + 1, nullptr);
                  if (QBUEM_UNLIKELY(vc == 0))
                    goto fail;
                  if (QBUEM_UNLIKELY(p_ >= end_))
                    goto done;
                  c = vc;
                  continue; // directly to value — no switch for key!
                }
                // fc != '"': end of object or malformed; handle normally
                c = static_cast<char>(fc);
                continue;
              }
              goto done;
            }
            // Not in object (in array): find next element
            if (QBUEM_UNLIKELY(depth_ == 0)) goto done;
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue; // bypass loop bottom, straight to next token!
          }
          if (QBUEM_UNLIKELY(nc == ']' || nc == '}')) {
            if (QBUEM_UNLIKELY(depth_ == 0))
              goto fail;
            fill_missing_value_(static_cast<uint32_t>(p_ - data_));
            --depth_;
            // restore parent state (no mask arithmetic needed)
            cur_state_ = cstate_stack_[depth_];
            push_end(nc == '}' ? TapeNodeType::ObjectEnd
                               : TapeNodeType::ArrayEnd,
                     static_cast<uint32_t>(p_ - data_));
            ++p_;
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue;
          }
        }
        break;
      }
      case kActTrue:
        // Non-string values are illegal as object keys (RFC 8259 §4).
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto fail;
        if (QBUEM_LIKELY(p_ + 4 <= end_ && !std::memcmp(p_, "true", 4))) {
          push(TapeNodeType::BooleanTrue, 4, static_cast<uint32_t>(p_ - data_));
          p_ += 4;
        } else
          goto fail;
        goto bool_null_done;
      case kActFalse:
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto fail;
        if (QBUEM_LIKELY(p_ + 5 <= end_ && !std::memcmp(p_, "false", 5))) {
          push(TapeNodeType::BooleanFalse, 5,
               static_cast<uint32_t>(p_ - data_));
          p_ += 5;
        } else
          goto fail;
        goto bool_null_done;
      case kActNull:
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto fail;
        if (QBUEM_LIKELY(p_ + 4 <= end_ && !std::memcmp(p_, "null", 4))) {
          push(TapeNodeType::Null, 4, static_cast<uint32_t>(p_ - data_));
          p_ += 4;
        } else
          goto fail;
      bool_null_done:
        // ── Double-pump bool/null with fused key scanner ──────
        // true/false/null are values; always followed by ',', ']', or '}'.
        // Mirrors the number fusion: avoid re-entering switch top,
        // and in object context fuse the next key scan after ','.
        if (QBUEM_LIKELY(p_ < end_)) {
          unsigned char nc = static_cast<unsigned char>(*p_);
          if (nc <= 0x20) {
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            nc = static_cast<unsigned char>(c);
          }
          if (QBUEM_LIKELY(nc == ',')) {
            ++p_;
            // in_obj = bit1 of cur_state_
            if (QBUEM_LIKELY(depth_ > 0 && (cur_state_ & 0b010u))) {
              if (QBUEM_LIKELY(p_ < end_)) {
                unsigned char fc = static_cast<unsigned char>(*p_);
                if (fc <= 0x20) {
                  fc = static_cast<unsigned char>(skip_to_action());
                  if (QBUEM_UNLIKELY(p_ >= end_))
                    goto done;
                }
                if (QBUEM_LIKELY(fc == '"')) {
                  char vc = scan_key_colon_next(p_ + 1, nullptr);
                  if (QBUEM_UNLIKELY(vc == 0))
                    goto fail;
                  if (QBUEM_UNLIKELY(p_ >= end_))
                    goto done;
                  c = vc;
                  continue;
                }
                c = static_cast<char>(fc);
                continue;
              }
              goto done;
            }
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue;
          }
          if (QBUEM_LIKELY(nc == ']' || nc == '}')) {
            if (QBUEM_UNLIKELY(depth_ == 0))
              goto fail;
            fill_missing_value_(static_cast<uint32_t>(p_ - data_));
            --depth_;
            // restore parent state
            cur_state_ = cstate_stack_[depth_];
            push_end(nc == '}' ? TapeNodeType::ObjectEnd
                               : TapeNodeType::ArrayEnd,
                     static_cast<uint32_t>(p_ - data_));
            ++p_;
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue;
          }
        }
        break;
      case kActColon:
      case kActComma:
        ++p_;
        break;
      // Numbers: SWAR-8 digit scanner
      case kActNumber: {
        // Numbers are not valid object keys (RFC 8259 §4).
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto fail;
        const char *s = p_;
        if (*p_ == '-')
          ++p_;
        // ── NEON 16B integer scanner ──────────────────────
        // Replaces SWAR-8 (8B/iter) with NEON (16B/iter) on AArch64.
        // canada.json: integer parts are short (1-5 digits) → minimal gain
        //   but consistent with the fractional-part NEON approach below.
        // twitter.json: tweet ID integers (18 digits) → 1 NEON iter vs 3
        //   SWAR-8 iterations → saves ~2 SWAR overhead per ID.
        // Pure NEON: no scalar pre-gate inside the loop; vmaxvq_u32 result
        // drives a single branch identical to scan_string_end's pattern.
#if QBUEM_HAS_NEON
        {
          const uint8x16_t vzero = vdupq_n_u8('0');
          const uint8x16_t vnine = vdupq_n_u8(9);
          while (p_ + 16 <= end_) {
            uint8x16_t vv = vld1q_u8(reinterpret_cast<const uint8_t *>(p_));
            uint8x16_t sub =
                vsubq_u8(vv, vzero); // [0..9]=digit; else wraps ≥10
            uint8x16_t nd = vcgtq_u8(sub, vnine); // 0xFF where non-digit
            if (QBUEM_UNLIKELY(vmaxvq_u32(vreinterpretq_u32_u8(nd)) != 0)) {
              while (static_cast<unsigned>(*p_ - '0') < 10u)
                ++p_;
              goto num_done;
            }
            p_ += 16;
          }
        }
#else
        while (p_ + 8 <= end_) {
          uint64_t v;
          std::memcpy(&v, p_, 8);
          uint64_t shifted = v - 0x3030303030303030ULL;
          uint64_t nondigit = (shifted | ((shifted & 0x7F7F7F7F7F7F7F7FULL) +
                                          0x7676767676767676ULL)) &
                              0x8080808080808080ULL;
          if (nondigit) {
            p_ += QBUEM_CTZ(nondigit) >> 3;
            goto num_done;
          }
          p_ += 8;
        }
#endif
        while (p_ < end_ && static_cast<unsigned>(*p_ - '0') < 10u)
          ++p_;
      num_done:;
        bool flt = false;
        if (QBUEM_UNLIKELY(p_ < end_ &&
                           (*p_ == '.' || *p_ == 'e' || *p_ == 'E'))) {
          flt = true;
          ++p_;
          if (p_ < end_ && (*p_ == '+' || *p_ == '-'))
            ++p_;
          // ── NEON 16B float digit scanner (fractional) ─
          // canada.json: 2.32M floats, avg ~14 fractional digits.
          //   SWAR-8: 2 iterations/float (8B + 6B tail) = 16 ops/float.
          //   NEON-16: 1 iteration/float (14B in 16B chunk) = 8 ops/float.
          // twitter.json: small floats → mostly scalar tail (no change).
          //
          // Correctness: vsubq_u8 wraps (uint8) so bytes < '0' produce
          // values ≥ 246 > 9, correctly flagged as non-digit by vcgtq_u8.
          //
          // Pure NEON: vmaxvq_u32 → branch → scalar pinpoint (identical
          // pattern to scan_string_end NEON; proven safe on all AArch64).
          //
          // FAILED: vgetq_lane_u64 + ctzll in exit path
          // improved canada +8.8% but caused twitter +128% regression
          // even with fresh profdata. Root cause: additional basic blocks
          // in parse() change PGO+LTO code layout → twitter L1 I-cache
          // pressure. Any new code in parse() is forbidden.
#if QBUEM_HAS_NEON
#define QBUEM_SKIP_DIGITS()                                                    \
  do {                                                                         \
    {                                                                          \
      const uint8x16_t _vzero = vdupq_n_u8('0');                               \
      const uint8x16_t _vnine = vdupq_n_u8(9);                                 \
      while (p_ + 16 <= end_) {                                                \
        uint8x16_t _vv = vld1q_u8(reinterpret_cast<const uint8_t *>(p_));      \
        uint8x16_t _sub = vsubq_u8(_vv, _vzero);                               \
        uint8x16_t _nd = vcgtq_u8(_sub, _vnine);                               \
        if (QBUEM_UNLIKELY(vmaxvq_u32(vreinterpretq_u32_u8(_nd)) != 0)) {      \
          while (static_cast<unsigned>(*p_ - '0') < 10u)                       \
            ++p_;                                                              \
          break;                                                               \
        }                                                                      \
        p_ += 16;                                                              \
      }                                                                        \
    }                                                                          \
    while (p_ < end_ && static_cast<unsigned>(*p_ - '0') < 10u)                \
      ++p_;                                                                    \
  } while (0)
#else
#define QBUEM_SKIP_DIGITS()                                                    \
  do {                                                                         \
    while (p_ + 8 <= end_) {                                                   \
      uint64_t _v;                                                             \
      std::memcpy(&_v, p_, 8);                                                 \
      uint64_t _s = _v - 0x3030303030303030ULL;                                \
      uint64_t _nd =                                                           \
          (_s | ((_s & 0x7F7F7F7F7F7F7F7FULL) + 0x7676767676767676ULL)) &      \
          0x8080808080808080ULL;                                               \
      if (_nd) {                                                               \
        p_ += QBUEM_CTZ(_nd) >> 3;                                             \
        break;                                                                 \
      }                                                                        \
      p_ += 8;                                                                 \
    }                                                                          \
    while (p_ < end_ && static_cast<unsigned>(*p_ - '0') < 10u)                \
      ++p_;                                                                    \
  } while (0)
#endif
          QBUEM_SKIP_DIGITS(); // fractional digits
          if (p_ < end_ && (*p_ == 'e' || *p_ == 'E')) {
            ++p_;
            if (p_ < end_ && (*p_ == '+' || *p_ == '-'))
              ++p_;
            QBUEM_SKIP_DIGITS(); // exponent digits
          }
#undef QBUEM_SKIP_DIGITS
        }
        if (QBUEM_UNLIKELY(static_cast<size_t>(p_ - s) > TapeNode::kMaxLength))
          goto fail; // number literal longer than 16-bit length field
        push(flt ? TapeNodeType::NumberRaw : TapeNodeType::Integer,
             static_cast<uint32_t>(p_ - s), static_cast<uint32_t>(s - data_));

        // ── + B1: Double-pump Number Parsing with fused key
        // scanner ─ Numbers are values. They are ALWAYS followed by ',' or
        // ']' or '}'. Instead of falling back to the top of the switch
        // loop, we peek at the next char. If it's ',' in an object, fuse
        // the next key scan.
        if (QBUEM_LIKELY(p_ < end_)) {
          unsigned char nc = static_cast<unsigned char>(*p_);
          if (nc <= 0x20) {
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            nc = static_cast<unsigned char>(c);
          }
          if (QBUEM_LIKELY(nc == ',')) {
            ++p_;
            // + 60-A: fused key scan; in_obj = bit1 of cur_state_
            if (QBUEM_LIKELY(depth_ > 0 && (cur_state_ & 0b010u))) {
              if (QBUEM_LIKELY(p_ < end_)) {
                unsigned char fc = static_cast<unsigned char>(*p_);
                if (fc <= 0x20) {
                  fc = static_cast<unsigned char>(skip_to_action());
                  if (QBUEM_UNLIKELY(p_ >= end_))
                    goto done;
                }
                if (QBUEM_LIKELY(fc == '"')) {
                  char vc = scan_key_colon_next(p_ + 1, nullptr);
                  if (QBUEM_UNLIKELY(vc == 0))
                    goto fail;
                  if (QBUEM_UNLIKELY(p_ >= end_))
                    goto done;
                  c = vc;
                  continue; // directly to value
                }
                c = static_cast<char>(fc);
                continue;
              }
              goto done;
            }
            if (QBUEM_UNLIKELY(depth_ == 0)) goto done;
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue; // bypass loop bottom separator logic, go straight to
                      // next token
          }
          if (QBUEM_LIKELY(nc == ']' || nc == '}')) {
            if (QBUEM_UNLIKELY(depth_ == 0))
              goto fail;
            fill_missing_value_(static_cast<uint32_t>(p_ - data_));
            --depth_;
            // restore parent state
            cur_state_ = cstate_stack_[depth_];
            push_end(nc == '}' ? TapeNodeType::ObjectEnd
                               : TapeNodeType::ArrayEnd,
                     static_cast<uint32_t>(p_ - data_));
            ++p_;
            c = skip_to_action();
            if (QBUEM_UNLIKELY(p_ >= end_))
              goto done;
            continue; // End handled inline!
          }
        }
        break;
      }
      default:
        goto fail;
      } // switch
      if (depth_ == 0) break;

      // ── Inline separator + peek-next optimization ─────────
      // After each token, consume ':' or ',' inline (no switch iteration).
      // After the separator, try a direct *p_ peek before calling
      // skip_to_action. For JSON like "key":value or value,"next", the char
      // after sep is > 0x20.
      c = skip_to_action();
      if (QBUEM_UNLIKELY(p_ >= end_))
        break;
      if (QBUEM_LIKELY(c == ':' || c == ',')) {
        ++p_; // consume separator
        if (QBUEM_UNLIKELY(p_ >= end_))
          break;
        // Peek: if next char is already an action byte, skip
        // skip_to_action()
        unsigned char nc = static_cast<unsigned char>(*p_);
        if (QBUEM_LIKELY(nc > 0x20)) {
          c = static_cast<char>(nc); // direct dispatch, zero function call
        } else {
          c = skip_to_action(); // whitespace present, do SWAR skip
          if (QBUEM_UNLIKELY(p_ >= end_))
            break;
        }
      }

    } // while

    done:
      doc_->tape.head = tape_head_;
      doc_->tape.close();
      if (!allow_trailing) {
        while (p_ < end_) {
          if (static_cast<unsigned char>(*p_) > 0x20)
            return false;
          ++p_;
        }
      }
      return depth_ == 0 && tape_head_ > doc_->tape.base;

  fail:
    doc_->tape.head = tape_head_;
    doc_->tape.close();
    return false;
  }

#if QBUEM_HAS_AVX512 || QBUEM_HAS_NEON
  // ── Stage 2 — index-based parse loop ───────────────────────
  //
  // Key differences from parse():
  //   • No skip_to_action() calls — structural positions pre-computed by
  //   Stage 1 • String length = O(1) lookup: close_offset - open_offset - 1
  //   • No double-pump logic needed — sequential index traversal suffices •
  //   Same push() / push_end() / cur_state_ as parse() for correctness
  //
  // Stage 1 guarantees:
  //   • Every '"' in the index is a real (unescaped) quote
  //   • After each opening '"', the VERY NEXT index entry is the closing
  //   '"' • structural chars inside strings are excluded from the index •
  //   value starts (digit/'-'/'t'/'f'/'n') are marked via vstart
  [[gnu::hot]] bool parse_staged(const Stage1Index &s1, bool allow_trailing = false) noexcept {
    const uint32_t *pos = s1.positions;
    const uint32_t n = s1.count;

    if (QBUEM_UNLIKELY(n == 0)) {
      doc_->tape.head = tape_head_;
      doc_->tape.close();
      return false; // empty / all-whitespace JSON is invalid
    }

    // last_off tracks the byte offset just past the end of the last
    // consumed atom.  After the for-loop we scan [last_off, end_) for stray
    // non- whitespace, which catches things like "nulls" or "true garbage".
    uint32_t last_off = 0;

    for (uint32_t i = 0; i < n;) {
      const uint32_t off = pos[i++];
      const char c = data_[off];

      switch (static_cast<ActionId>(kActionLut[static_cast<uint8_t>(c)])) {

      case kActObjOpen: {
        // A nested object/array is not a valid object key (RFC 8259 §4) —
        // matches parse() so both engines accept/reject identically.
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto s2_fail;
        if (QBUEM_UNLIKELY(depth_ >= kMaxDepth))
          goto s2_fail;
        push(TapeNodeType::ObjectStart, 0, off);
        // save parent state, init new object context.
        cstate_stack_[depth_] = cur_state_;
        start_stack_[depth_] = tape_size() - 1;
        cur_state_ = 0b011u; // in_obj=1, is_key=1, has_elem=0
        ++depth_;
        last_off = off + 1;
        break;
      }

      case kActArrOpen: {
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto s2_fail; // not a valid object key (RFC 8259 §4)
        if (QBUEM_UNLIKELY(depth_ >= kMaxDepth))
          goto s2_fail;
        push(TapeNodeType::ArrayStart, 0, off);
        // save parent state, init new array context.
        cstate_stack_[depth_] = cur_state_;
        start_stack_[depth_] = tape_size() - 1;
        cur_state_ = 0b000u; // in_obj=0, is_key=0, has_elem=0
        ++depth_;
        last_off = off + 1;
        break;
      }

      case kActClose: {
        if (QBUEM_UNLIKELY(depth_ == 0))
          goto s2_fail;
        fill_missing_value_(off);
        --depth_;
        // restore parent state (no mask arithmetic needed).
        cur_state_ = cstate_stack_[depth_];
        push_end(c == '}' ? TapeNodeType::ObjectEnd : TapeNodeType::ArrayEnd,
                 off);
        last_off = off + 1;
        break;
      }

      case kActString: {
        // Stage 1 guarantees: pos[i] is the closing '"' of this string.
        if (QBUEM_UNLIKELY(i >= n))
          goto s2_fail;
        const uint32_t close_off = pos[i++]; // consume closing '"'
        if (QBUEM_UNLIKELY(close_off - off - 1 > TapeNode::kMaxLength))
          goto s2_fail; // string longer than 16-bit length field
        push(TapeNodeType::StringRaw,
             static_cast<uint32_t>(close_off - off - 1),
             off + 1); // offset = first char inside string
        last_off = close_off + 1;
        break;
      }

        // kActColon / kActComma are no longer emitted by
        // stage1_scan_avx512. push() cur_state_ handles key↔value
        // alternation internally.

      case kActNumber: {
        if (QBUEM_UNLIKELY(cur_state_ & 0b001u))
          goto s2_fail; // a number is not a valid object key (RFC 8259 §4)
        // Scan integer/float from data_[off]; push raw token.
        const char *s = data_ + off;
        const char *pn = s;
        if (*pn == '-')
          ++pn;
        // SWAR-8 integer digit scan
        while (pn + 8 <= end_) {
          uint64_t v;
          std::memcpy(&v, pn, 8);
          uint64_t shifted = v - 0x3030303030303030ULL;
          uint64_t nondigit = (shifted | ((shifted & 0x7F7F7F7F7F7F7F7FULL) +
                                          0x7676767676767676ULL)) &
                              0x8080808080808080ULL;
          if (nondigit) {
            pn += QBUEM_CTZ(nondigit) >> 3;
            goto s2_num_done;
          }
          pn += 8;
        }
        while (pn < end_ && static_cast<unsigned>(*pn - '0') < 10u)
          ++pn;
      s2_num_done:;
        bool flt = false;
        if (QBUEM_UNLIKELY(pn < end_ &&
                           (*pn == '.' || *pn == 'e' || *pn == 'E'))) {
          flt = true;
          ++pn;
          if (pn < end_ && (*pn == '+' || *pn == '-'))
            ++pn;
          // SWAR-8 fractional digit scan
          while (pn + 8 <= end_) {
            uint64_t _v;
            std::memcpy(&_v, pn, 8);
            uint64_t _s = _v - 0x3030303030303030ULL;
            uint64_t _nd =
                (_s | ((_s & 0x7F7F7F7F7F7F7F7FULL) + 0x7676767676767676ULL)) &
                0x8080808080808080ULL;
            if (_nd) {
              pn += QBUEM_CTZ(_nd) >> 3;
              break;
            }
            pn += 8;
          }
          while (pn < end_ && static_cast<unsigned>(*pn - '0') < 10u)
            ++pn;
          if (pn < end_ && (*pn == 'e' || *pn == 'E')) {
            ++pn;
            if (pn < end_ && (*pn == '+' || *pn == '-'))
              ++pn;
            while (pn + 8 <= end_) {
              uint64_t _v;
              std::memcpy(&_v, pn, 8);
              uint64_t _s = _v - 0x3030303030303030ULL;
              uint64_t _nd = (_s | ((_s & 0x7F7F7F7F7F7F7F7FULL) +
                                    0x7676767676767676ULL)) &
                             0x8080808080808080ULL;
              if (_nd) {
                pn += QBUEM_CTZ(_nd) >> 3;
                break;
              }
              pn += 8;
            }
            while (pn < end_ && static_cast<unsigned>(*pn - '0') < 10u)
              ++pn;
          }
        }
        if (QBUEM_UNLIKELY(static_cast<size_t>(pn - s) > TapeNode::kMaxLength))
          goto s2_fail; // number literal longer than 16-bit length field
        push(flt ? TapeNodeType::NumberRaw : TapeNodeType::Integer,
             static_cast<uint32_t>(pn - s), off);
        last_off = static_cast<uint32_t>(pn - data_);
        break;
      }

      case kActTrue:
        if (QBUEM_UNLIKELY((cur_state_ & 0b001u) ||
                           off + 4 > static_cast<uint32_t>(end_ - data_) ||
                           std::memcmp(data_ + off, "true", 4)))
          goto s2_fail; // (cur_state_&1): not a valid object key
        push(TapeNodeType::BooleanTrue, 4, off);
        last_off = off + 4;
        break;

      case kActFalse:
        if (QBUEM_UNLIKELY((cur_state_ & 0b001u) ||
                           off + 5 > static_cast<uint32_t>(end_ - data_) ||
                           std::memcmp(data_ + off, "false", 5)))
          goto s2_fail;
        push(TapeNodeType::BooleanFalse, 5, off);
        last_off = off + 5;
        break;

      case kActNull:
        if (QBUEM_UNLIKELY((cur_state_ & 0b001u) ||
                           off + 4 > static_cast<uint32_t>(end_ - data_) ||
                           std::memcmp(data_ + off, "null", 4)))
          goto s2_fail;
        push(TapeNodeType::Null, 4, off);
        last_off = off + 4;
        break;

      default:
        goto s2_fail;
      } // switch
      if (depth_ == 0) break;
    } // for

    if (!allow_trailing) {
      const char *tail = data_ + last_off;
      while (tail < end_) {
        if (static_cast<unsigned char>(*tail) > 0x20)
          goto s2_fail;
        ++tail;
      }
    }

    doc_->tape.head = tape_head_;
    doc_->tape.close();
    // Same empty-tape guard as parse(): require at least one value node.
    return depth_ == 0 && tape_head_ > doc_->tape.base;

  s2_fail:
    doc_->tape.head = tape_head_;
    doc_->tape.close();
    // Record an approximate failure position for diagnostics (offset just past
    // the last successfully consumed atom).  Failure path only — no hot-loop
    // cost.  get_p() is otherwise unused on the staged path.
    p_ = data_ + last_off;
    return false;
  }
#endif // QBUEM_HAS_AVX512
};

// Public API

// Tape node offsets are 32-bit, so the source must fit in a uint32_t index
// space.  Inputs >= 4 GiB would wrap the offset and produce wrong/out-of-bounds
// slices; reject them up front.
inline constexpr size_t kMaxInputSize = 0xFFFFFFFFu;

inline Value parse_partial(DocumentView &handle, std::string_view json, size_t* consumed = nullptr) {
  DocumentState *doc = handle.state();
  if (!doc) return {};
  if (QBUEM_UNLIKELY(json.size() > kMaxInputSize)) return {};
  if constexpr (!kRelaxed)
    if (!rfc8259::value_end_(json)) return {};
  doc->source = json;
  doc->escapes_.store(0, ::std::memory_order_relaxed);
  doc->edited_ = false;
  doc->shared_ = false;
  doc->mutations_.clear(); doc->deleted_.clear(); doc->additions_.clear(); doc->array_insertions_.clear();
  const size_t needed = json.size() + 64;
  if (!doc->tape.base || static_cast<size_t>(doc->tape.cap - doc->tape.base) < needed) doc->tape.reserve(needed); else doc->tape.reset();
  Parser p(doc);
  if (!p.parse(true)) return {};
  if (consumed) *consumed = p.get_p() - json.data();
  return Value(doc, 0);
}
// Zero-copy: the returned Value views into `json`.  Reject rvalue std::string
// at compile time so a temporary buffer cannot become a use-after-free (mirrors
// the Document& overloads).  Keep an lvalue alive, or use read<T>()/fuse<T>().
Value parse_partial(DocumentView &, const ::std::string &&,
                    size_t * = nullptr) = delete;

// ============================================================================
// StrictParser: single-pass RFC 8259 parser
// ============================================================================
//
// The grammar lives in the control flow: at every point only the tokens that are
// legal there are accepted, so strictness costs no separate validation pass. The
// tape is identical to Parser's. parse() == false means "not handled here" (a
// violation, a scalar root, or an over-long token); the caller then runs the
// scalar validator, which owns the diagnostics.
//
// Reads need few bounds checks because parse() first requires the last
// non-whitespace byte to be '}' or ']': whitespace and digit runs stop there.
struct StrictScan {
  static constexpr uint32_t kMaxDepth = 1024; // same bound as the validator
  const char *lim_ = nullptr; // one past the last non-whitespace byte

  // Trims |json|; returns its first byte, or nullptr unless it is bracketed.
  const char *open(std::string_view json) noexcept {
    const char *p = json.data();
    lim_ = p + json.size();
    while (p < lim_ && is_ws(static_cast<unsigned char>(*p)))
      ++p;
    while (lim_ > p && is_ws(static_cast<unsigned char>(lim_[-1])))
      --lim_;
    if (lim_ - p < 2 || (*p != '{' && *p != '[') ||
        (lim_[-1] != '}' && lim_[-1] != ']'))
      return nullptr;
    return p;
  }

  static QBUEM_INLINE bool is_ws(unsigned char c) noexcept {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
  }
  static QBUEM_INLINE bool is_digit(char c) noexcept {
    return static_cast<unsigned char>(c - '0') < 10;
  }

  // Advance to the next byte that is not JSON whitespace.
  QBUEM_INLINE void ws(const char *&p) const noexcept {
    if (QBUEM_LIKELY(static_cast<unsigned char>(*p) > 0x20))
      return;
    if (*p == ' ' && static_cast<unsigned char>(p[1]) > 0x20) { // "key": value
      ++p;
      return;
    }
    // Pretty-printed input: a newline, then indentation.
    if (*p == '\n')
      ++p;
    while (p + 8 <= lim_) {
      uint64_t w;
      std::memcpy(&w, p, 8);
      if (w != 0x2020202020202020ULL)
        break;
      p += 8;
    }
    while (*p == ' ')
      ++p;
    if (QBUEM_LIKELY(static_cast<unsigned char>(*p) > 0x20))
      return;
    // Anything else: tabs, CRLF, blank lines.
#if defined(QBUEM_ARCH_ARM64) && QBUEM_HAS_NEON
    // tbl maps a low nibble to the whitespace byte that has it, so a byte is
    // whitespace exactly when the lookup returns the byte itself. The filler must
    // never equal a byte with that nibble: 0 has nibble 0, which maps to 0x20.
    static constexpr uint8_t kTbl[16] = {0x20, 0, 0, 0, 0, 0, 0, 0,
                                         0, 0x09, 0x0A, 0, 0, 0x0D, 0, 0};
    const uint8x16_t tbl = vld1q_u8(kTbl);
    while (p + 16 <= lim_) {
      const uint8x16_t v = vld1q_u8(reinterpret_cast<const uint8_t *>(p));
      const uint8x16_t eq =
          vceqq_u8(vqtbl1q_u8(tbl, vandq_u8(v, vdupq_n_u8(0x0F))), v);
      if (QBUEM_LIKELY(vminvq_u8(eq) == 0))
        break;
      p += 16;
    }
#elif defined(QBUEM_ARCH_X86_64)
    while (p + 16 <= lim_) {
      const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
      const __m128i eq = _mm_or_si128(
          _mm_or_si128(_mm_cmpeq_epi8(v, _mm_set1_epi8(' ')),
                       _mm_cmpeq_epi8(v, _mm_set1_epi8('\n'))),
          _mm_or_si128(_mm_cmpeq_epi8(v, _mm_set1_epi8('\r')),
                       _mm_cmpeq_epi8(v, _mm_set1_epi8('\t'))));
      if (QBUEM_LIKELY(_mm_movemask_epi8(eq) != 0xFFFF))
        break;
      p += 16;
    }
#endif
    while (is_ws(static_cast<unsigned char>(*p)))
      ++p; // stops at the final bracket
  }

  // Bytes that end a run of plain string characters.
  static constexpr auto kSpecial = [] {
    ::std::array<bool, 256> t{};
    for (int i = 0; i < 256; ++i)
      t[static_cast<size_t>(i)] = i < 0x20 || i >= 0x80 || i == '"' || i == '\\';
    return t;
  }();
  static QBUEM_INLINE bool is_special(char c) noexcept {
    return kSpecial[static_cast<unsigned char>(c)];
  }

  // Positions are found by branching byte by byte, not by counting bits in a SIMD
  // mask: a predicted branch lets the CPU start the next token at once, while a
  // computed position chains every token to the previous load. Short tokens are
  // the common case, and there the latency dominates. SIMD skips the long runs.
  //
  // Skip plain string bytes: stops at '"', '\\', a control byte, a non-ASCII byte
  // or lim_. The signed compare covers "< 0x20" and ">= 0x80" at once.
  QBUEM_INLINE const char *plain(const char *p) const noexcept {
    if (QBUEM_LIKELY(p + 16 <= lim_)) {
#if QBUEM_HAS_V16
      // One bit test for each byte: the branches are still predicted, and nothing after
      // them waits for the mask.
      const uint64_t stop = detail::V16::load(p).stops();
#define QBUEM_STEP_(i) if (stop & (1ULL << ((i) * detail::V16::kStopBits))) return p + (i);
#else
#define QBUEM_STEP_(i) if (QBUEM_UNLIKELY(is_special(p[i]))) return p + (i);
#endif
      QBUEM_STEP_(0) QBUEM_STEP_(1) QBUEM_STEP_(2) QBUEM_STEP_(3)
      QBUEM_STEP_(4) QBUEM_STEP_(5) QBUEM_STEP_(6) QBUEM_STEP_(7)
      QBUEM_STEP_(8) QBUEM_STEP_(9) QBUEM_STEP_(10) QBUEM_STEP_(11)
      QBUEM_STEP_(12) QBUEM_STEP_(13) QBUEM_STEP_(14) QBUEM_STEP_(15)
#undef QBUEM_STEP_
      p += 16;
    }
#if QBUEM_HAS_V16
    // Where a longer string ends is hard to predict: compute it.
    for (; QBUEM_LIKELY(p + 16 <= lim_); p += 16)
      if (const uint64_t stop = detail::V16::load(p).stops())
        return p + (QBUEM_CTZ(stop) / detail::V16::kStopBits);
#endif
    while (p < lim_ && !is_special(*p))
      ++p;
    return p;
  }

  // One escape sequence or a run of multibyte UTF-8 at p; nullptr if malformed.
  // A valid document has a closing quote and a bracket after any character, so
  // fewer than 4 (or 8) remaining bytes is itself a violation.
  const char *special(const char *p) const noexcept {
    if (*p == '\\') {
      if (lim_ - p < 4)
        return nullptr;
      switch (p[1]) {
      case '"': case '\\': case '/': case 'b':
      case 'f': case 'n': case 'r': case 't':
        return p + 2;
      case 'u': {
        if (lim_ - p < 8)
          return nullptr;
        for (int i = 2; i < 6; ++i) {
          const unsigned char h = static_cast<unsigned char>(p[i]);
          if (!is_digit(p[i]) &&
              static_cast<unsigned char>((h | 0x20) - 'a') > 5)
            return nullptr;
        }
        return p + 6;
      }
      default:
        return nullptr;
      }
    }
    if (static_cast<unsigned char>(*p) < 0x80)
      return nullptr; // raw control character
    // Unicode Table 3-7 on a little-endian word. Runs of 3-byte characters (most
    // non-Latin text) get their own loop.
    uint32_t w = 0;
    while (lim_ - p >= 8) {
      std::memcpy(&w, p, 4);
      const uint32_t x = w & 0x0000200Fu; // 0: overlong, 0x200D: surrogate
      if ((w & 0x00C0C0F0u) != 0x008080E0u || x == 0 || x == 0x0000200Du)
        break;
      p += 3;
    }
    while (static_cast<unsigned char>(*p) >= 0x80) {
      if (lim_ - p < 4)
        return nullptr;
      uint32_t u;
      std::memcpy(&u, p, 4);
      if ((u & 0x00C0C0F0u) == 0x008080E0u) { // 3 bytes
        const uint32_t x = u & 0x0000200Fu;
        if (x == 0 || x == 0x0000200Du) // overlong, surrogate
          return nullptr;
        p += 3;
      } else if ((u & 0x0000C0E0u) == 0x000080C0u) { // 2 bytes
        if ((u & 0x1Eu) == 0) // overlong
          return nullptr;
        p += 2;
      } else if ((u & 0xC0C0C0F8u) == 0x808080F0u) { // 4 bytes
        if ((u & 0x00003007u) == 0 ||                    // overlong
            ((u & 0x04u) != 0 && (u & 0x00003003u) != 0)) // > U+10FFFF
          return nullptr;
        p += 4;
      } else {
        return nullptr;
      }
    }
    return p;
  }

  // p is just past the opening quote; returns the closing quote or nullptr.
  // From a multibyte character at p to the next '"', '\\' or control byte; nullptr if
  // there is none at p or the text up to there is not UTF-8. May stop earlier near the end of the input.
  QBUEM_NOINLINE const char *text_end(const char *p) const noexcept {
    if (QBUEM_UNLIKELY(static_cast<unsigned char>(*p) < 0x80))
      return nullptr; // a control byte: the caller must not come back to it
#if QBUEM_HAS_V16
    if (const char *q = detail::checked_text_end(p, lim_)) return q;
    for (const char *q = p; QBUEM_LIKELY(lim_ - q >= 16); q += 16)
      if (const int n = detail::to_escape(detail::V16::load(q)).first(); n < 16) {
        q += n;
        return detail::utf8_ok({p, static_cast<size_t>(q - p)}) ? q : nullptr;
      }
    // No stop byte in the last 16 bytes: the byte-wise way decides.
#endif
    return special(p);
  }

  QBUEM_INLINE const char *string_end(const char *p) const noexcept {
    for (;;) {
      p = plain(p);
      if (QBUEM_UNLIKELY(p >= lim_))
        return nullptr;
      if (QBUEM_LIKELY(*p == '"'))
        return p;
      p = *p == '\\' ? special(p) : text_end(p);
      if (QBUEM_UNLIKELY(p == nullptr))
        return nullptr;
    }
  }

  QBUEM_INLINE const char *digits(const char *p) const noexcept {
    for (int i = 0; i < 4; ++i, ++p)
      if (!is_digit(*p)) // stops at the final bracket at the latest
        return p;
    while (QBUEM_LIKELY(p + 8 <= lim_)) {
      uint64_t w;
      std::memcpy(&w, p, 8);
      w ^= 0x3030303030303030ULL;
      const uint64_t non =
          ((w + 0x0606060606060606ULL) | w) & 0xF0F0F0F0F0F0F0F0ULL;
      if (non != 0)
        return p + (QBUEM_CTZ(non) >> 3);
      p += 8;
    }
    while (is_digit(*p))
      ++p; // stops at the final bracket
    return p;
  }

  // End of the number at p, or nullptr if it breaks the RFC 8259 grammar.
  QBUEM_INLINE const char *number_end(const char *q, bool &integer) const noexcept {
    q += *q == '-';
    if (QBUEM_UNLIKELY(*q == '0')) {
      if (is_digit(*++q))
        return nullptr; // leading zero
    } else if (QBUEM_LIKELY(is_digit(*q))) {
      q = digits(q + 1);
    } else {
      return nullptr;
    }
    integer = true;
    if (*q == '.') {
      integer = false;
      if (QBUEM_UNLIKELY(!is_digit(*++q)))
        return nullptr;
      q = digits(q);
    }
    if (QBUEM_UNLIKELY((*q | 0x20) == 'e')) {
      integer = false;
      ++q;
      if (*q == '+' || *q == '-')
        ++q;
      if (!is_digit(*q))
        return nullptr;
      q = digits(q);
    }
    return q;
  }
  // Length of the literal true / false / null at p, 0 if there is none.
  QBUEM_INLINE uint32_t literal_len(const char *p) const noexcept {
    if (lim_ - p < 5) // four letters and a bracket
      return 0;
    if (std::memcmp(p, "true", 4) == 0 || std::memcmp(p, "null", 4) == 0)
      return 4;
    return lim_ - p >= 6 && std::memcmp(p, "false", 5) == 0 ? 5 : 0;
  }
};

class StrictParser : StrictScan {
  DocumentState *doc_;
  const char *data_;
  uint32_t start_[kMaxDepth];

  QBUEM_INLINE void put(TapeNode *&t, TapeNodeType type, uint32_t sep, size_t len,
                        const char *at) const noexcept {
    t->meta = TapeNode::pack(type, sep, static_cast<uint32_t>(len));
    t->offset = static_cast<uint32_t>(at - data_);
    ++t;
  }

  QBUEM_INLINE bool string(const char *&p, TapeNode *&t, uint32_t sep) const noexcept {
    const char *s = p + 1;
    const char *e = string_end(s);
    if (QBUEM_UNLIKELY(e == nullptr || static_cast<size_t>(e - s) > TapeNode::kMaxLength))
      return false;
    put(t, TapeNodeType::StringRaw, sep, static_cast<size_t>(e - s), s);
    p = e + 1;
    return true;
  }

  QBUEM_INLINE bool number(const char *&p, TapeNode *&t, uint32_t sep) const noexcept {
    bool integer = false;
    const char *q = number_end(p, integer);
    if (QBUEM_UNLIKELY(q == nullptr || static_cast<size_t>(q - p) > TapeNode::kMaxLength))
      return false;
    put(t, integer ? TapeNodeType::Integer : TapeNodeType::NumberRaw, sep,
        static_cast<size_t>(q - p), p);
    p = q;
    return true;
  }

  QBUEM_INLINE bool literal(const char *&p, TapeNode *&t, uint32_t sep) const noexcept {
    const uint32_t n = literal_len(p);
    if (QBUEM_UNLIKELY(n == 0))
      return false;
    put(t, *p == 't'   ? TapeNodeType::BooleanTrue
           : *p == 'f' ? TapeNodeType::BooleanFalse
                       : TapeNodeType::Null,
        sep, n, p);
    p += n;
    return true;
  }

public:
  explicit StrictParser(DocumentState *doc) noexcept
      : doc_(doc), data_(doc->source.data()) {}

  [[gnu::hot]] bool parse() noexcept {
    const char *p = open(doc_->source);
    if (p == nullptr)
      return false;

    TapeNode *const base = doc_->tape.base;
    TapeNode *t = base;
    uint32_t depth = 0;
    uint32_t sep = 0; // 0 none, 1 comma, 2 colon: see Parser::push
    bool in_object;
    if (*p == '[')
      goto open_array;

  open_object:
    if (QBUEM_UNLIKELY(depth >= kMaxDepth))
      return false;
    start_[depth++] = static_cast<uint32_t>(t - base);
    put(t, TapeNodeType::ObjectStart, sep, 0, p);
    ++p;
    ws(p);
    if (*p == '}') {
      in_object = true;
      goto close;
    }
    sep = 0;

  key:
    QBUEM_PREFETCH(p + QBUEM_PREFETCH_DISTANCE);
    if (QBUEM_UNLIKELY(*p != '"') || QBUEM_UNLIKELY(!string(p, t, sep)))
      return false;
    ws(p);
    if (QBUEM_UNLIKELY(*p != ':'))
      return false;
    ++p;
    ws(p);
    sep = 2;
    if (*p == '"') {
      if (QBUEM_UNLIKELY(!string(p, t, 2)))
        return false;
    } else if (*p == '-' || is_digit(*p)) {
      if (QBUEM_UNLIKELY(!number(p, t, 2)))
        return false;
    } else if (*p == '{') {
      goto open_object;
    } else if (*p == '[') {
      goto open_array;
    } else if (QBUEM_UNLIKELY(!literal(p, t, 2))) {
      return false;
    }

  next_member:
    ws(p);
    if (QBUEM_LIKELY(*p == ',')) {
      ++p;
      ws(p);
      sep = 1;
      goto key;
    }
    if (QBUEM_UNLIKELY(*p != '}'))
      return false;
    in_object = true;
    goto close;

  open_array:
    if (QBUEM_UNLIKELY(depth >= kMaxDepth))
      return false;
    start_[depth++] = static_cast<uint32_t>(t - base);
    put(t, TapeNodeType::ArrayStart, sep, 0, p);
    ++p;
    ws(p);
    if (*p == ']') {
      in_object = false;
      goto close;
    }
    sep = 0;

  element:
    QBUEM_PREFETCH(p + QBUEM_PREFETCH_DISTANCE);
    if (*p == '-' || is_digit(*p)) {
      if (QBUEM_UNLIKELY(!number(p, t, sep)))
        return false;
    } else if (*p == '{') {
      goto open_object;
    } else if (*p == '"') {
      if (QBUEM_UNLIKELY(!string(p, t, sep)))
        return false;
    } else if (*p == '[') {
      goto open_array;
    } else if (QBUEM_UNLIKELY(!literal(p, t, sep))) {
      return false;
    }

  next_element:
    ws(p);
    if (QBUEM_LIKELY(*p == ',')) {
      ++p;
      ws(p);
      sep = 1;
      goto element;
    }
    if (QBUEM_UNLIKELY(*p != ']'))
      return false;
    in_object = false;

  close:
    put(t, in_object ? TapeNodeType::ObjectEnd : TapeNodeType::ArrayEnd, 0, 0, p);
    ++p;
    --depth;
    set_container_span(base, start_[depth], static_cast<uint32_t>(t - base));
    if (depth == 0) {
      doc_->tape.head = t;
      doc_->tape.close();
      return p == lim_;
    }
    if (QBUEM_UNLIKELY(p >= lim_))
      return false; // more brackets are open than closed
    if (base[start_[depth - 1]].type() == TapeNodeType::ObjectStart)
      goto next_member;
    goto next_element;
  }
};

// Point |doc| at |json|, drop overlays and make room for the worst-case tape.
inline void reset_document(DocumentState *doc, std::string_view json) {
  if (QBUEM_UNLIKELY(json.size() > kMaxInputSize))
    throw std::runtime_error("qbuem: input exceeds 4 GiB (32-bit offset limit)");
  doc->source = json;
  doc->escapes_.store(0, ::std::memory_order_relaxed);
  // Clear mutation / deletion / addition overlays from any prior parse.
  // These maps reference tape indices that are invalidated when the tape is
  // reset; stale entries would corrupt dump_changes_() on the next call.
  doc->edited_ = false;
  doc->shared_ = false;
  doc->mutations_.clear();
  doc->deleted_.clear();
  doc->additions_.clear();
  doc->array_insertions_.clear();
  // Worst-case tape nodes == json.size() (e.g. "[[[...]]]" produces one
  // node per character). Use json.size() + 64 as a guaranteed upper bound.
  const size_t needed = json.size() + 64;
  if (QBUEM_UNLIKELY(!doc->tape.base ||
                     static_cast<size_t>(doc->tape.cap - doc->tape.base) <
                         needed)) {
    doc->tape.reserve(needed);
  } else {
    doc->tape.reset(); // hot path: head = base (1 instruction)
  }
}

// Accepts more than RFC 8259 and passes malformed UTF-8 through: see kRelaxed.
inline Value parse_relaxed(DocumentView &handle, std::string_view json) {
  DocumentState *doc = handle.state();
  if (!doc)
    return {};
  reset_document(doc, json);
#if defined(QBUEM_ARCH_ARM64)
  // Valid JSON takes the faster single-pass parser, whose tape is identical. The
  // relaxed parser below only sees what that one declines. (x86-64 keeps its
  // AVX paths until this has been benchmarked there.)
  if (QBUEM_LIKELY(StrictParser(doc).parse()))
    return Value(doc, 0);
#endif
#if QBUEM_HAS_AVX512
  // Stage 1+2 is beneficial when the positions array fits in
  // L2/L3 cache and the JSON is string-heavy (e.g. twitter.json,
  // citm.json). Large number-heavy files (canada.json, gsoc-2018.json) have
  // too many positions (~1M+) causing L3 pressure: Stage 1 overhead exceeds
  // savings. Threshold: 2 MB — includes twitter(617KB) and citm(1.65MB);
  // excludes canada(2.15MB) and gsoc(3.3MB).
  static constexpr size_t kStage12MaxSize = 2 * 1024 * 1024; // 2 MB
  if (QBUEM_LIKELY(json.size() <= kStage12MaxSize)) {
    stage1_scan_avx512(json.data(), json.size(), doc->idx);
    Parser parser(doc);
    if (!parser.parse_staged(doc->idx))
      throw_parse_error("Invalid JSON", parser.get_p(), json);
  } else {
    Parser parser(doc);
    if (!parser.parse())
      throw_parse_error("Invalid JSON", parser.get_p(), json);
  }
#else
  Parser parser(doc);
  if (!parser.parse())
    throw_parse_error("Invalid JSON", parser.get_p(), json);
#endif
  return Value(doc, 0);
}
inline Value parse_relaxed(DocumentView &handle, const char *json) {
  return parse_relaxed(handle, std::string_view(json));
}
Value parse_relaxed(DocumentView &, const ::std::string &&) = delete;

inline Value parse_reuse(DocumentView &handle, std::string_view json) {
  if constexpr (kRelaxed) return parse_relaxed(handle, json);
  else return rfc8259::parse_strict(handle, json);
}
// Zero-copy: the returned Value views into `json`.  Reject rvalue std::string at
// compile time so a temporary buffer cannot become a use-after-free (mirrors the
// Document& overload).  Keep an lvalue alive, or use read<T>()/fuse<T>().
Value parse_reuse(DocumentView &, const ::std::string &&) = delete;

// ── Value::merge_patch() out-of-line (needs parse_reuse) ────────────────────
inline std::string Value::merged_(const std::string &target, const Value &patch) {
  DocumentView doc;
  Value root = parse_reuse(doc, target);
  root.merge_patch_impl_(patch);
  return root.dump();
}
inline void Value::merge_patch(std::string_view patch_json) {
  if (!is_object())
    return;
  DocumentView patch_doc;
  Value patch = parse_reuse(patch_doc, patch_json);
  merge_patch_impl_(patch);
}

// ── Value::patch() — RFC 6902 ────────────────────────────────────────────────

inline bool Value::patch(std::string_view patch_json) {
  DocumentView patch_doc;
  Value patch_array = parse_reuse(patch_doc, patch_json);
  return patch(patch_array);
}

inline bool Value::patch(const Value &patch_array) {
  if (!patch_array.is_array())
    return false;

  // Transactional safety: backup current mutation state
  auto saved_deleted = doc_->deleted_;
  auto saved_additions = doc_->additions_;
  auto saved_array_insertions = doc_->array_insertions_;

  auto rollback = [&]() {
    doc_->edit_().deleted_ = std::move(saved_deleted);
    doc_->additions_ = std::move(saved_additions);
    doc_->array_insertions_ = std::move(saved_array_insertions);
    doc_->last_dump_size_ = 0;
    return false;
  };

  for (const Value &op_obj : patch_array.elements()) {
    if (!op_obj.is_object())
      return rollback();
    std::string op = op_obj["op"] | "";
    std::string path = op_obj["path"] | "";
    if (op.empty())
      return rollback();
    if (!path.empty() && path[0] != '/')
      return rollback();

    if (op == "add") {
      Value val = op_obj["value"];
      if (!val)
        return rollback();
      if (path.empty()) {
        doc_->edit_().mutations_[idx_] = {val.type(), val.dump()};
        doc_->last_dump_size_ = 0;
        continue;
      }
      const size_t last_slash = path.find_last_of('/');
      std::string parent_path(path.substr(0, last_slash));
      std::string key = pointer_token_(path.substr(last_slash + 1));
      Value parent = at(parent_path);
      if (!parent)
        return rollback();
      if (parent.is_object()) {
        while (parent.erase(key)) {}
        parent.insert(key, val);
      } else if (parent.is_array()) {
        if (key == "-") {
          parent.push_back(val);
        } else {
          size_t p_idx = 0;
          auto [ptr, ec] =
              std::from_chars(key.data(), key.data() + key.size(), p_idx);
          if (ec != std::errc{})
            return rollback();
          parent.insert(p_idx, val);
        }
      } else
        return rollback();
    } else if (op == "remove") {
      if (path.empty())
        return rollback();
      const size_t last_slash = path.find_last_of('/');
      std::string parent_path(path.substr(0, last_slash));
      std::string key = pointer_token_(path.substr(last_slash + 1));
      Value parent = at(parent_path);
      if (!parent || !parent.erase(key))
        return rollback();
    } else if (op == "replace") {
      Value val = op_obj["value"];
      if (!val || !at(path).is_valid())
        return rollback();
      if (path.empty()) {
        doc_->edit_().mutations_[idx_] = {val.type(), val.dump()};
        doc_->last_dump_size_ = 0;
        continue;
      }
      const size_t last_slash = path.find_last_of('/');
      std::string parent_path(path.substr(0, last_slash));
      std::string key = pointer_token_(path.substr(last_slash + 1));
      Value parent = at(parent_path);
      if (parent.is_object()) {
        if (!parent.erase(key))
          return rollback();
        parent.insert(key, val);
      } else if (parent.is_array()) {
        size_t p_idx = 0;
        auto [ptr, ec] =
            std::from_chars(key.data(), key.data() + key.size(), p_idx);
        if (ec != std::errc{} || !parent.erase(p_idx))
          return rollback();
        parent.insert(p_idx, val);
      } else
        return rollback();
    } else if (op == "move") {
      std::string from = op_obj["from"] | "";
      Value val = at(from);
      if (from.empty() || !val)
        return rollback();
      std::string json = val.dump();
      // Remove from
      const size_t f_slash = from.find_last_of('/');
      Value f_parent = at(from.substr(0, f_slash));
      std::string f_key = pointer_token_(from.substr(f_slash + 1));
      if (f_parent.is_object()) {
        if (!f_parent.erase(f_key))
          return rollback();
      } else if (f_parent.is_array()) {
        size_t idx = 0;
        std::from_chars(f_key.data(), f_key.data() + f_key.size(), idx);
        if (!f_parent.erase(idx))
          return rollback();
      } else
        return rollback();
      // Add to path (recursion-simulated)
      DocumentView temp_doc;
      Value v_new = parse_relaxed(temp_doc, json);
      // Re-use 'add' logic manually or create helper
      const size_t t_slash = path.find_last_of('/');
      Value t_parent = at(path.substr(0, t_slash));
      std::string t_key = pointer_token_(path.substr(t_slash + 1));
      if (t_parent.is_object()) {
        while (t_parent.erase(t_key)) {}
        t_parent.insert(t_key, v_new);
      } else if (t_parent.is_array()) {
        if (t_key == "-")
          t_parent.push_back(v_new);
        else {
          size_t idx = 0;
          std::from_chars(t_key.data(), t_key.data() + t_key.size(), idx);
          t_parent.insert(idx, v_new);
        }
      } else
        return rollback();
    } else if (op == "copy") {
      std::string from = op_obj["from"] | "";
      Value val = at(from);
      if (from.empty() || !val)
        return rollback();
      std::string json = val.dump();
      DocumentView temp_doc;
      Value v_new = parse_relaxed(temp_doc, json);
      const size_t t_slash = path.find_last_of('/');
      Value t_parent = at(path.substr(0, t_slash));
      std::string t_key = pointer_token_(path.substr(t_slash + 1));
      if (t_parent.is_object()) {
        while (t_parent.erase(t_key)) {}
        t_parent.insert(t_key, v_new);
      } else if (t_parent.is_array()) {
        if (t_key == "-")
          t_parent.push_back(v_new);
        else {
          size_t idx = 0;
          std::from_chars(t_key.data(), t_key.data() + t_key.size(), idx);
          t_parent.insert(idx, v_new);
        }
      }
    } else if (op == "test") {
      Value expected = op_obj["value"];
      Value actual = at(path);
      if (expected.dump() != actual.dump())
        return rollback();
    } else {
      return rollback(); // Unknown operation
    }
  }
  return true;
}

// SafeValue — optional-propagating chain proxy
//
// Returned by Value::get(key/idx).  Every subsequent operator[] propagates
// std::nullopt silently: if any step is absent, the entire chain returns
// an empty SafeValue without throwing.
//
// Read path comparison:
//   root["user"]["id"].as<int>()        ← throws on missing key (fast path)
//   root.get("user")["id"].as<int>()    ← std::optional<int>, never throws
//   root.get("user")["id"].value_or(-1) ← int with default, never throws
//
// SafeValue is std::optional<Value>-compatible: has_value(), operator bool,
// operator* and operator-> all work, so existing code using optional<Value>
// patterns compiles unchanged.

/// @brief An optional-propagating proxy for safe JSON navigation.
/// @details `SafeValue` is obtained via `Value::get()`. It propagates absence
/// silently (similar to a monad). Any chained access on an absent `SafeValue`
/// will return another absent `SafeValue` without throwing or crashing.
class SafeValue {
  Value val_; // valid only when has_ == true; default-constructed otherwise
  bool has_ = false;

public:
  SafeValue() noexcept = default;
  explicit SafeValue(Value v) noexcept : val_(v), has_(true) {}

  // ── std::optional-compatible interface ───────────────────────────────────

  bool has_value() const noexcept { return has_; }
  explicit operator bool() const noexcept { return has_; }

  Value &value() {
    if (!has_)
      throw std::bad_optional_access{};
    return val_;
  }
  const Value &value() const {
    if (!has_)
      throw std::bad_optional_access{};
    return val_;
  }
  Value &operator*() { return value(); }
  const Value &operator*() const { return value(); }
  Value *operator->() { return &value(); }
  const Value *operator->() const { return &value(); }

  // ── Type checks — false when absent ──────────────────────────────────────

  bool is_null() const noexcept { return has_ && val_.is_null(); }
  bool is_bool() const noexcept { return has_ && val_.is_bool(); }
  bool is_int() const noexcept { return has_ && val_.is_int(); }
  bool is_double() const noexcept { return has_ && val_.is_double(); }
  bool is_number() const noexcept { return has_ && val_.is_number(); }
  bool is_string() const noexcept { return has_ && val_.is_string(); }
  bool is_object() const noexcept { return has_ && val_.is_object(); }
  bool is_array() const noexcept { return has_ && val_.is_array(); }

  // ── Container size — 0 when absent, never throws ─────────────────────────
  //
  // Avoids the operator->-then-size() antipattern that throws when absent:
  //   sv->size()   ← throws bad_optional_access if absent
  //   sv.size()    ← returns 0 safely when absent
  size_t size() const noexcept { return has_ ? val_.size() : 0; }
  bool empty() const noexcept { return size() == 0; }

  // ── Chaining — absent propagates forward, never throws ───────────────────

  SafeValue operator[](std::string_view key) const {
    if (!has_)
      return {};
    return val_.get(key); // calls Value::get() defined below
  }
  SafeValue operator[](const char *key) const {
    return (*this)[std::string_view(key)];
  }
  SafeValue operator[](size_t idx) const {
    if (!has_)
      return {};
    return val_.get(idx);
  }
  SafeValue operator[](int idx) const {
    if (idx < 0 || !has_)
      return {};
    return val_.get(static_cast<size_t>(idx));
  }
  // unsigned int overload — resolves ambiguity between int and size_t
  SafeValue operator[](unsigned int idx) const {
    return (*this)[static_cast<size_t>(idx)];
  }

  // Alias for further chaining (same as operator[]):
  SafeValue get(std::string_view key) const { return (*this)[key]; }
  SafeValue get(const char *key) const { return (*this)[key]; }
  SafeValue get(size_t idx) const { return (*this)[idx]; }
  SafeValue get(int idx) const { return (*this)[idx]; }
  // unsigned int overload — resolves ambiguity between int and size_t
  SafeValue get(unsigned int idx) const { return (*this)[static_cast<size_t>(idx)]; }

  // ── Terminal: typed extraction ────────────────────────────────────────────

  // as<T>() — returns std::optional<T>; std::nullopt when absent or wrong type
  template <JsonReadable T> std::optional<T> as() const noexcept {
    if (!has_)
      return std::nullopt;
    return val_.try_as<T>();
  }

  // value_or(default) — direct T with fallback; never throws
  template <JsonReadable T> T value_or(T def) const {
    auto r = as<T>();
    return r ? *r : def;
  }

  // dump() — "null" when absent
  std::string dump() const { return has_ ? val_.dump() : "null"; }

  // ── Pipe fallback on SafeValue: safe_val | default ────────────────────────
  //
  // Usage:
  //   int age = root.get("user")["age"] | 0;
  //   std::string s = root.get("name") | "anon";

  template <JsonReadable T>
  friend T operator|(const SafeValue &sv, T def) {
    if (!sv.has_)
      return def;
    auto r = sv.val_.try_as<T>();
    return r ? *r : def;
  }
  friend std::string operator|(const SafeValue &sv, const char *def) {
    if (!sv.has_)
      return std::string(def);
    auto r = sv.val_.try_as<std::string>();
    return r ? *r : std::string(def);
  }

  // ── Monadic operations ────────────────────────────────────────────────────
  //
  // Inspired by the Monad pattern and C++23 std::optional monadic ops.
  // All three propagate the absent state (has_=false) without branching at
  // the call site, keeping transformation pipelines free of if-checks.
  //
  // Example pipeline:
  //
  //   auto price = root["store"]["items"][0]
  //       .and_then([](const Value& v) -> SafeValue {
  //           return v.is_number() ? SafeValue{v} : SafeValue{};
  //       })
  //       .transform([](const Value& v) { return v.as<double>() * 1.1; })
  //       .value_or(0.0);

  // and_then — flatMap: F(Value) -> SafeValue.
  // If absent, returns SafeValue{}.  F is only called when has_value().
  // Use when the transformation can itself fail (returns SafeValue).
  template <std::invocable<const Value &> F>
    requires std::same_as<std::invoke_result_t<F, const Value &>, SafeValue>
  SafeValue and_then(F &&f) const
      noexcept(std::is_nothrow_invocable_v<F, const Value &>) {
    if (!has_)
      return {};
    return std::invoke(std::forward<F>(f), val_);
  }

  // transform — map: F(Value) -> U, result wrapped in std::optional<U>.
  // If absent, returns std::nullopt.  Never throws unless F throws.
  // Use when the transformation always succeeds given a valid Value.
  template <std::invocable<const Value &> F>
  auto transform(F &&f) const
      noexcept(std::is_nothrow_invocable_v<F, const Value &>)
          -> std::optional<std::invoke_result_t<F, const Value &>> {
    if (!has_)
      return std::nullopt;
    return std::invoke(std::forward<F>(f), val_);
  }

  // or_else — fallback: F() -> SafeValue, called only when absent.
  // Use to supply a default SafeValue when the chain is broken.
  template <std::invocable F>
    requires std::same_as<std::invoke_result_t<F>, SafeValue>
  SafeValue or_else(F &&f) const noexcept(std::is_nothrow_invocable_v<F>) {
    if (has_)
      return *this;
    return std::invoke(std::forward<F>(f));
  }
};

// ── DocumentState::get_synthetic out-of-line (Value now complete) ──────────

inline DocumentState *
DocumentState::get_synthetic(const ::std::string &json_str) const {
  if (shared_) { // complete, and nobody changes it: no lock
    const auto it = synthetic_docs_.find(json_str);
    return it != synthetic_docs_.end() ? it->second.get() : nullptr;
  }
  const std::lock_guard<std::mutex> lock(synthetic_mutex_);
  auto it = synthetic_docs_.find(json_str);
  if (it != synthetic_docs_.end())
    return it->second.get();

  // Reserve the cache slot first so the map owns a STABLE copy of the key, and
  // point the synthetic document's `source` view at that stable key — NOT at
  // the `json_str` argument.  The argument is typically a reference to a string
  // stored in additions_/array_insertions_, which erase_from_additions_/merge()
  // can free; since synthetic_docs_ is never invalidated, a source view into
  // the freed argument would dangle (use-after-free).  unordered_map key
  // references are stable across other insert/erase operations.
  auto [slot, inserted] = synthetic_docs_.try_emplace(json_str);
  const std::string &stable_key = slot->first;

  // parse_relaxed throws on unparseable input, which must not escape from a
  // lookup (operator[], dump helpers).  An inserted value can be unparseable when its
  // serialized form exceeds the token limit (e.g. a short string whose
  // escaped \uXXXX expansion crosses it) — return nullptr then, so callers produce
  // an invalid Value.  Whatever is thrown, the reserved slot must not stay behind.
  try {
    DocumentView synth_handle(std::string_view{stable_key});
    parse_relaxed(synth_handle, std::string_view{stable_key});
    DocumentState *s = synth_handle.state();
    // The handle holds one reference; this one is for the shared_ptr, whose
    // constructor gives it back through the deleter if it cannot allocate.
    s->ref();
    slot->second = std::shared_ptr<DocumentState>(
        s, [](DocumentState *ptr) { ptr->deref(); });
    return s;
  } catch (const std::bad_alloc &) {
    synthetic_docs_.erase(slot);
    throw; // out of memory is not "no such value"
  } catch (...) {
    synthetic_docs_.erase(slot);
    return nullptr;
  }
}

// ── Value::get() out-of-line definitions (SafeValue now complete) ──────────

inline SafeValue Value::get(::std::string_view key) const {
  Value v = this->operator[](key);
  if (v.idx_ == 0)
    return {};
  return SafeValue{v};
}

inline SafeValue Value::get(const char *key) const {
  return get(::std::string_view(key));
}

inline SafeValue Value::get(size_t idx) const {
  Value v = this->operator[](idx);
  if (v.idx_ == 0)
    return {};
  return SafeValue{v};
}

inline SafeValue Value::get(int idx) const {
  if (idx < 0)
    return {};
  return get(static_cast<size_t>(idx));
}

// ============================================================================
// qbuem::rfc8259 — RFC 8259 strict validator
// ============================================================================
//
// Validates a JSON string against RFC 8259 (the JSON specification).
// Throws std::runtime_error with a descriptive message on any violation.
//
// Differences from parse_relaxed():
//   • Rejects trailing commas:   [1,2,]  {\"a\":1,}
//   • Rejects leading zeros:     01  007  -01
//   • Rejects trailing decimal:  1.
//   • Rejects empty exponent:    1e  1e+  1E-
//   • Rejects unescaped control chars in strings (U+0000..U+001F)
//   • Rejects invalid escape sequences: \x  \a  \z  etc.
//   • Rejects trailing non-whitespace content after the value
//   • Accepts any JSON value at top level (RFC 8259 §2)
//
// Usage:
//   qbuem::Document doc;
//   qbuem::Value root = qbuem::parse_strict(doc, json);  // throws on violation
//
//   // Or just validate without parsing:
//   qbuem::rfc8259::validate(json);  // throws std::runtime_error on violation
// ============================================================================

namespace rfc8259 {

namespace detail_ {

[[noreturn]] inline void fail(const char *msg, const char *pos,
                              const char *begin) {
  const size_t off = static_cast<size_t>(pos - begin);
  // The prefix [begin, begin+off) is exactly the input up to the failure, so its
  // end position is the failure's line/column.
  const ::qbuem::json::source_position loc =
      ::qbuem::json::compute_source_position(::std::string_view(begin, off), off);
  char buf[160];
  std::snprintf(buf, sizeof(buf),
                "RFC 8259 violation at line %zu column %zu (byte offset %zu): %s",
                loc.line, loc.column, off, msg);
  // parse_error (derived from std::runtime_error) so strict-mode failures carry
  // the same typed offset()/line()/column() as the relaxed parser; existing
  // catch blocks for std::runtime_error / std::exception are unaffected.
  throw ::qbuem::json::parse_error(buf, off, loc.line, loc.column);
}

struct Validator {
  const char *p;
  const char *end;
  const char *begin;
  // Recursive-descent nesting depth.  Without a cap, adversarial deeply-nested
  // input (e.g. "[[[[…") exhausts the native call stack → SIGSEGV.  Mirrors the
  // tape Parser's kMaxDepth bound so all engines reject the same inputs.
  uint32_t depth = 0;
  static constexpr uint32_t kMaxDepth = 1024;

  void ws() noexcept {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
      ++p;
  }

  void expect_literal(const char *lit, size_t len) {
    if (static_cast<size_t>(end - p) < len || std::memcmp(p, lit, len) != 0)
      fail("invalid literal", p, begin);
    p += len;
  }

  void parse_string() {
    ++p; // skip '"'
    while (p < end) {
      unsigned char c = static_cast<unsigned char>(*p++);
      if (c == '"')
        return; // end of string
      if (c == '\\') {
        if (p >= end)
          fail("unterminated escape sequence", p - 1, begin);
        unsigned char esc = static_cast<unsigned char>(*p++);
        if (esc == 'u') {
          if (p + 4 > end)
            fail("incomplete \\uXXXX escape", p - 2, begin);
          for (int i = 0; i < 4; ++i) {
            unsigned char h = static_cast<unsigned char>(*p++);
            bool hex = (h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') ||
                       (h >= 'A' && h <= 'F');
            if (!hex)
              fail("invalid hex digit in \\uXXXX", p - 1, begin);
          }
        } else if (esc != '"' && esc != '\\' && esc != '/' && esc != 'b' &&
                   esc != 'f' && esc != 'n' && esc != 'r' && esc != 't') {
          fail("invalid escape character", p - 1, begin);
        }
      } else if (c < 0x20) {
        fail("unescaped control character in string", p - 1, begin);
      } else if (c >= 0x80) {
        // RFC 8259 §8.1: JSON text MUST be valid UTF-8.  Validate the multibyte
        // sequence against the Unicode "well-formed UTF-8" table (Table 3-7),
        // which rejects overlong encodings, UTF-8-encoded surrogates (U+D800..
        // U+DFFF), code points > U+10FFFF, lone continuation bytes, and
        // truncated sequences.  c is the lead byte; p points at the first
        // continuation.  (Only strict mode validates this — the relaxed parser
        // stays byte-transparent for zero-copy.)
        int extra;          // number of continuation bytes after the lead
        unsigned char lo, hi; // allowed range for the FIRST continuation byte
        if (c >= 0xC2 && c <= 0xDF) {        extra = 1; lo = 0x80; hi = 0xBF; }
        else if (c == 0xE0) {                extra = 2; lo = 0xA0; hi = 0xBF; }
        else if (c >= 0xE1 && c <= 0xEC) {   extra = 2; lo = 0x80; hi = 0xBF; }
        else if (c == 0xED) {                extra = 2; lo = 0x80; hi = 0x9F; }
        else if (c >= 0xEE && c <= 0xEF) {   extra = 2; lo = 0x80; hi = 0xBF; }
        else if (c == 0xF0) {                extra = 3; lo = 0x90; hi = 0xBF; }
        else if (c >= 0xF1 && c <= 0xF3) {   extra = 3; lo = 0x80; hi = 0xBF; }
        else if (c == 0xF4) {                extra = 3; lo = 0x80; hi = 0x8F; }
        else fail("invalid UTF-8 lead byte in string", p - 1, begin); // 80-C1,F5-FF
        // First continuation is range-restricted (this is what rejects overlong
        // encodings, surrogates, and > U+10FFFF).
        if (p >= end || static_cast<unsigned char>(*p) < lo ||
            static_cast<unsigned char>(*p) > hi)
          fail("invalid UTF-8 continuation byte in string", p, begin);
        ++p;
        // Remaining continuation bytes must each be 0x80..0xBF.
        for (int i = 1; i < extra; ++i) {
          if (p >= end || static_cast<unsigned char>(*p) < 0x80 ||
              static_cast<unsigned char>(*p) > 0xBF)
            fail("invalid UTF-8 continuation byte in string", p, begin);
          ++p;
        }
      }
    }
    fail("unterminated string", p, begin);
  }

  void parse_number() {
    // Optional minus
    if (*p == '-')
      ++p;
    if (p >= end)
      fail("unexpected end in number", p, begin);

    // Integer part
    if (*p == '0') {
      ++p;
      // Leading zero: reject if followed by another digit
      if (p < end && static_cast<unsigned char>(*p) >= '0' &&
          static_cast<unsigned char>(*p) <= '9')
        fail("leading zero in number", p - 1, begin);
    } else if (static_cast<unsigned char>(*p) >= '1' &&
               static_cast<unsigned char>(*p) <= '9') {
      while (p < end && static_cast<unsigned char>(*p) >= '0' &&
             static_cast<unsigned char>(*p) <= '9')
        ++p;
    } else {
      fail("invalid number", p, begin);
    }

    // Optional fractional part
    if (p < end && *p == '.') {
      ++p;
      if (p >= end || static_cast<unsigned char>(*p) < '0' ||
          static_cast<unsigned char>(*p) > '9')
        fail("trailing decimal point or missing digits after '.'", p - 1,
             begin);
      while (p < end && static_cast<unsigned char>(*p) >= '0' &&
             static_cast<unsigned char>(*p) <= '9')
        ++p;
    }

    // Optional exponent
    if (p < end && (*p == 'e' || *p == 'E')) {
      ++p;
      if (p < end && (*p == '+' || *p == '-'))
        ++p;
      if (p >= end || static_cast<unsigned char>(*p) < '0' ||
          static_cast<unsigned char>(*p) > '9')
        fail("missing digits in exponent", p - 1, begin);
      while (p < end && static_cast<unsigned char>(*p) >= '0' &&
             static_cast<unsigned char>(*p) <= '9')
        ++p;
    }
  }

  void parse_array() {
    ++p; // skip '['
    ws();
    if (p < end && *p == ']') {
      ++p;
      return;
    } // empty array
    parse_value();
    ws();
    while (p < end && *p == ',') {
      ++p; // skip ','
      ws();
      if (p < end && *p == ']')
        fail("trailing comma in array", p - 1, begin);
      parse_value();
      ws();
    }
    if (p >= end || *p != ']')
      fail("expected ']'", p, begin);
    ++p;
  }

  void parse_object() {
    ++p; // skip '{'
    ws();
    if (p < end && *p == '}') {
      ++p;
      return;
    } // empty object
    if (p >= end || *p != '"')
      fail("expected string key", p, begin);
    parse_string();
    ws();
    if (p >= end || *p != ':')
      fail("expected ':' after key", p, begin);
    ++p;
    parse_value();
    ws();
    while (p < end && *p == ',') {
      ++p; // skip ','
      ws();
      if (p < end && *p == '}')
        fail("trailing comma in object", p - 1, begin);
      if (p >= end || *p != '"')
        fail("expected string key", p, begin);
      parse_string();
      ws();
      if (p >= end || *p != ':')
        fail("expected ':' after key", p, begin);
      ++p;
      parse_value();
      ws();
    }
    if (p >= end || *p != '}')
      fail("expected '}'", p, begin);
    // RFC 8259 §4 says object names SHOULD (not MUST) be unique, so duplicates
    // are valid JSON and are accepted here — rejecting them would make this
    // validator non-conformant (JSONTestSuite y_object_duplicated_key).  The
    // resolution is predictable and documented per engine: relaxed DOM is
    // first-wins, Nexus fuse<T> is last-wins.  See the note on Value::operator[].
    ++p;
  }

  void parse_value() {
    ws();
    if (p >= end)
      fail("unexpected end of input", p, begin);
    char c = *p;
    if (c == '"')
      parse_string();
    else if (c == '{') {
      if (++depth > kMaxDepth)
        fail("nesting too deep", p, begin);
      parse_object();
      --depth;
    } else if (c == '[') {
      if (++depth > kMaxDepth)
        fail("nesting too deep", p, begin);
      parse_array();
      --depth;
    } else if (c == 't')
      expect_literal("true", 4);
    else if (c == 'f')
      expect_literal("false", 5);
    else if (c == 'n')
      expect_literal("null", 4);
    else if (c == '-' || (c >= '0' && c <= '9'))
      parse_number();
    else
      fail("unexpected character", p, begin);
  }

  const char *prefix(std::string_view json) {
    p = json.data();
    end = json.data() + json.size();
    begin = p;
    parse_value();
    return p;
  }
  void run(std::string_view json) {
    prefix(json);
    ws();
    if (p != end)
      fail("trailing content after JSON value", p, begin);
  }
};

} // namespace detail_

/// Validate \p json against RFC 8259.
/// Throws std::runtime_error with offset information on the first violation.
inline void validate(std::string_view json) { detail_::Validator{}.run(json); }

// End of the first value in |json|, or nullptr if it violates RFC 8259.
inline const char *value_end_(std::string_view json) noexcept {
  try {
    return detail_::Validator{}.prefix(json);
  } catch (const std::exception &) {
    return nullptr;
  }
}

/// Parse \p json into \p doc with strict RFC 8259 compliance.
/// Rejects: trailing commas, leading zeros, invalid escapes,
///          unescaped control characters, trailing content, etc.
/// Throws std::runtime_error describing the violation and its byte offset.
inline Value parse_strict(DocumentView &doc, ::std::string_view json) {
  if (DocumentState *state = doc.state()) {
    reset_document(state, json);
    if (QBUEM_LIKELY(StrictParser(state).parse()))
      return Value(state, 0);
  }
  // Violations are diagnosed, and scalar roots handled, by the scalar path.
  rfc8259::validate(json);
  return qbuem::json::parse_relaxed(doc, json);
}
// Zero-copy: the returned Value views into `json`.  Reject rvalue std::string at
// compile time so a temporary buffer cannot become a use-after-free (mirrors the
// Document& overload).  Keep an lvalue alive, or use read<T>()/fuse<T>().
Value parse_strict(DocumentView &, const ::std::string &&) = delete;

} // namespace rfc8259

// ============================================================================
// qbuem::detail — Automatic Serialization / Deserialization Engine
// ============================================================================
//
// Concept-based dispatch: zero user effort for all standard C++ types.
//
//  ┌─────────────────────────────────────────────────────────────────────┐
//  │  Tier 1 — Built-in (automatic, no code needed)                      │
//  │    bool, int, double, float, …       → JSON number/bool             │
//  │    std::string, string_view          → JSON string (escaped)        │
//  │    std::optional<T>                  → null  or  T                  │
//  │    std::vector / list / deque <T>    → JSON array                   │
//  │    std::set / unordered_set <T>      → JSON array                   │
//  │    std::map / unordered_map <str,V>  → JSON object                  │
//  │    std::array<T,N>                   → JSON array (fixed size)      │
//  │    std::pair<A,B>, tuple<Ts…>        → JSON array                   │
//  │    nullptr_t                         → null                         │
//  ├─────────────────────────────────────────────────────────────────────┤
//  │  Tier 2 — One macro line for custom structs                         │
//  │    struct Point { int x, y; };                                      │
//  │    QBUEM_JSON_FIELDS(Point, x, y)    // done!                       │
//  │                                                                     │
//  │    Nested structs, STL containers, optional — all recursive.        │
//  ├─────────────────────────────────────────────────────────────────────┤
//  │  Tier 3 — Manual ADL (complex / polymorphic types)                  │
//  │    void from_qbuem_json(const qbuem::Value&, MyType&);              │
//  │    void to_qbuem_json(qbuem::Value&, const MyType&);                │
//  └─────────────────────────────────────────────────────────────────────┘
// ============================================================================

namespace detail {

// ── SWAR helpers (used by string serialization and Nexus key scanning) ────────
// Returns non-zero if any byte in `v` equals `byte`.
QBUEM_INLINE uint64_t swar_has_byte(uint64_t v, uint8_t byte) noexcept {
  uint64_t x = v ^ (static_cast<uint64_t>(byte) * 0x0101010101010101ULL);
  return (x - 0x0101010101010101ULL) & ~x & 0x8080808080808080ULL;
}
// Returns non-zero if any byte in `v` is less than `threshold` (0x01..0x7F range safe).
QBUEM_INLINE uint64_t swar_has_less(uint64_t v, uint8_t threshold) noexcept {
  return (v - static_cast<uint64_t>(threshold) * 0x0101010101010101ULL) & ~v &
         0x8080808080808080ULL;
}

// ── Type trait helpers

template <typename T, template <typename...> class U>
struct is_specialization_of : std::false_type {};

template <template <typename...> class U, typename... Args>
struct is_specialization_of<U<Args...>, U> : std::true_type {};

// ── Concepts

template <typename T>
concept JsonDetailBool =
    std::is_same_v<T, bool> ||
    std::is_same_v<std::remove_cvref_t<T>, std::vector<bool>::reference> ||
    std::is_same_v<std::remove_cvref_t<T>, std::vector<bool>::const_reference>;
// ── Nexus Core: Pulse Mapping Hashing (FNV-1a)
constexpr uint64_t fnv1a_hash(std::string_view s) {
  uint64_t hash = 0xcbf29ce484222325ULL;
  for (char c : s) {
    hash ^= static_cast<uint64_t>(c);
    hash *= 0x100000001b3ULL;
  }
  return hash;
}

// ── Fast key hash for nexus_pulse field dispatch ─────────────────────────────
// ≤8 bytes  : raw little-endian bytes loaded as uint64 (single load, no multiply)
// 9-16 bytes: XOR first-8 and last-8 bytes, mixed with length
// >16 bytes : FNV-1a fallback
// Compile-time and runtime versions produce identical values on LE platforms.
consteval uint64_t fast_key_hash_ce(const char *s) noexcept {
  size_t n = 0; while (s[n]) ++n;
  if (n == 0) return 0;
  if (n <= 8) {
    uint64_t v = 0;
    for (size_t i = 0; i < n; ++i)
      v |= static_cast<uint64_t>(static_cast<unsigned char>(s[i])) << (i * 8);
    return v;
  }
  if (n <= 16) {
    uint64_t a = 0, b = 0;
    for (size_t i = 0; i < 8; ++i)
      a |= static_cast<uint64_t>(static_cast<unsigned char>(s[i]))     << (i * 8);
    for (size_t i = 0; i < 8; ++i)
      b |= static_cast<uint64_t>(static_cast<unsigned char>(s[n-8+i])) << (i * 8);
    return a ^ b ^ (static_cast<uint64_t>(n) << 56);
  }
  uint64_t h = 0xcbf29ce484222325ULL;
  for (size_t i = 0; i < n; ++i) {
    h ^= static_cast<uint64_t>(static_cast<unsigned char>(s[i]));
    h *= 0x100000001b3ULL;
  }
  return h;
}

// string_view consteval variant — for hashing reflected field names, which are
// non-null-terminated views into __PRETTY_FUNCTION__. Produces the SAME value as
// fast_key_hash_ce(const char*) / fast_key_hash(string_view) for the same bytes.
// A separate name (not an overload) so a string-literal argument to the macro's
// fast_key_hash_ce(...) stays unambiguous.
consteval uint64_t fast_key_hash_ce_sv(std::string_view s) noexcept {
  const size_t n = s.size();
  if (n == 0) return 0;
  if (n <= 8) {
    uint64_t v = 0;
    for (size_t i = 0; i < n; ++i)
      v |= static_cast<uint64_t>(static_cast<unsigned char>(s[i])) << (i * 8);
    return v;
  }
  if (n <= 16) {
    uint64_t a = 0, b = 0;
    for (size_t i = 0; i < 8; ++i)
      a |= static_cast<uint64_t>(static_cast<unsigned char>(s[i]))       << (i * 8);
    for (size_t i = 0; i < 8; ++i)
      b |= static_cast<uint64_t>(static_cast<unsigned char>(s[n - 8 + i])) << (i * 8);
    return a ^ b ^ (static_cast<uint64_t>(n) << 56);
  }
  uint64_t h = 0xcbf29ce484222325ULL;
  for (size_t i = 0; i < n; ++i) {
    h ^= static_cast<uint64_t>(static_cast<unsigned char>(s[i]));
    h *= 0x100000001b3ULL;
  }
  return h;
}

QBUEM_INLINE uint64_t fast_key_hash(std::string_view s) noexcept {
  const size_t n = s.size();
  if (n == 0) return 0;
  if (n <= 8) {
    uint64_t v = 0;
    std::memcpy(&v, s.data(), n);   // LE: byte[0] → LSB (consistent with CE)
    return v;
  }
  if (n <= 16) {
    uint64_t a = 0, b = 0;
    std::memcpy(&a, s.data(),     8);
    std::memcpy(&b, s.data()+n-8, 8);
    return a ^ b ^ (static_cast<uint64_t>(n) << 56);
  }
  return fnv1a_hash(s);
}

template <typename T>
concept JsonDetailArith = std::is_arithmetic_v<T> && !std::is_same_v<T, bool>;

template <typename T>
concept JsonDetailStrLike =
    std::is_same_v<T, std::string> || std::is_same_v<T, std::string_view> ||
    std::is_same_v<T, const char *>;

template <typename T>
concept JsonDetailOptional = is_specialization_of<T, std::optional>::value;

// Sequence: has push_back — vector, list, deque (not string)
template <typename T>
concept JsonDetailSeq = requires(T &t) {
  t.push_back(std::declval<typename T::value_type>());
} && !JsonDetailStrLike<T>;

// Set: has insert, no push_back, no mapped_type — set, unordered_set, multiset
template <typename T>
concept JsonDetailSet =
    requires(T &t) { t.insert(std::declval<typename T::value_type>()); } &&
    !JsonDetailStrLike<T> &&
    !requires(T &t) { t.push_back(std::declval<typename T::value_type>()); } &&
    !requires { typename T::mapped_type; };

// Map: has mapped_type with string-compatible key — map, unordered_map
template <typename T>
concept JsonDetailMap =
    requires {
      typename T::mapped_type;
      typename T::key_type;
    } && (std::is_same_v<typename T::key_type, std::string> ||
          std::is_convertible_v<std::string, typename T::key_type>);

// Fixed array: std::array<T,N> — tuple_size + value_type, no push_back
template <typename T>
concept JsonDetailFixedArr = requires {
  std::tuple_size<T>::value;
  typename T::value_type;
} && !JsonDetailSeq<T> && !JsonDetailSet<T> && !JsonDetailMap<T>;

// Tuple/pair: std::tuple<Ts…> or std::pair<A,B>
template <typename T>
concept JsonDetailTuple = is_specialization_of<T, std::tuple>::value ||
                          is_specialization_of<T, std::pair>::value;

// ADL hooks (user-defined or via QBUEM_JSON_FIELDS)
template <typename T>
concept HasFromQbuemJson =
    requires(const Value &v, T &t) { from_qbuem_json(v, t); };
template <typename T>
concept HasToQbuemJson =
    requires(Value &v, const T &t) { to_qbuem_json(v, t); };
template <typename T>
concept HasAppendQbuemJson =
    requires(std::string &out, const T &t) { append_qbuem_json(out, t); };
template <typename T>
concept HasNexusPulse =
    requires(std::string_view key, const char *&p, const char *end, T &t) {
  nexus_pulse(key, p, end, t);
};
// Fast variant: dispatch on a pre-computed uint64 key hash (skips runtime hash).
// NOTE: the signature here MUST track nexus_pulse_h's real arity — it gained a
// string_view `key` parameter (used to byte-verify the hash match against the
// field name, defeating hash-collision field spoofing).  If this requires-clause
// lags behind, the concept silently evaluates false and NexusScanner::fill()
// falls back to the slow read_key()+separate-hash path (a ~15% fuse<T> regression
// that is functionally correct, so no test catches it).
template <typename T>
concept HasNexusPulseH = requires(uint64_t h, ::std::string_view key,
                                  const char *&p, const char *end, T &t) {
  nexus_pulse_h(h, key, p, end, t);
};

// Generated next to nexus_pulse_h: reads the fields that arrive in declaration
// order; NexusScanner::fill handles whatever is left.
template <typename T>
concept HasNexusOrdered = requires(const char *&p, const char *end, T &t) {
  nexus_fill_ordered_(p, end, t);
};

// ── Enum support ─────────────────────────────────────────────────────────────
// Any `enum`/`enum class` serializes out of the box as its underlying integer.
// Opt into a string representation with QBUEM_JSON_ENUM(E, A, B, ...): it
// generates ADL hooks `qbuem_enum_to_string(E)` / `qbuem_enum_from_string(sv, E&)`
// in the enum's namespace, and then the value round-trips as its name across
// every engine (DOM, fuse, CBOR).  Detection is by ADL (same mechanism as
// QBUEM_JSON_FIELDS), so the macro is invoked at the enum's namespace scope.
template <typename E>
concept JsonDetailStringEnum =
    std::is_enum_v<E> &&
    requires(E e, ::std::string_view s, E &er) {
      { qbuem_enum_to_string(e) } -> ::std::convertible_to<::std::string_view>;
      qbuem_enum_from_string(s, er);
    };

// ── Macro-free aggregate reflection (GCC/Clang only) ─────────────────────────
// Serialize/deserialize a plain *aggregate* struct with NO QBUEM_JSON_FIELDS
// registration: qbuem::write(dto) / read<Dto> just work when Dto is an aggregate
// (no private members, no user-declared constructors, no base classes). A
// QBUEM_JSON_FIELDS / from_qbuem_json registration, if present, always wins — so
// this is purely additive. Field *names* are recovered from __PRETTY_FUNCTION__
// (works on GCC and Clang; the library is GCC/Clang-only by design, so this needs
// no MSVC fallback). Up to kReflectMaxFields fields; beyond that, use the macro.
namespace refl {

// A defined (inline) instance whose subobject addresses are compile-time
// constants; used only to recover field names (never read at runtime). Defining
// it — rather than `extern` — makes it work for types with ANY linkage (including
// anonymous-namespace and function-local aggregates, which an extern of a
// no-linkage type cannot) and for non-constexpr-constructible members (std::map,
// etc.). Requires the type be default-constructible (so does read<T>).
template <class T> inline const T probe_obj{};

// Converts to anything; used only to count fields by aggregate-init probing. The
// conversion is named only in unevaluated requires-expressions, so it is never
// odr-used and needs no definition; the pragma silences the -Wundefined-inline
// note that referencing an undefined inline member would otherwise raise in
// consuming translation units.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wundefined-inline"
#endif
struct any_field {
  template <class U> constexpr operator U() const noexcept;
};
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Double-braced initializers ({any}{any}...) defeat brace elision, so a nested
// aggregate counts as ONE field rather than being flattened into its members.
template <class T, class... A>
concept brace_initable = requires { T{{A{}}...}; };

template <class T, class... A>
constexpr ::std::size_t count_fields_() {
  if constexpr (brace_initable<T, A..., any_field>)
    return count_fields_<T, A..., any_field>();
  else
    return sizeof...(A);
}
template <class T>
constexpr ::std::size_t field_count() {
  return count_fields_<::std::remove_cvref_t<T>>();
}

inline constexpr ::std::size_t kReflectMaxFields = 32;

// One structured-binding ladder: returns a tuple of pointers to each field of the
// referenced object. Used both for values (real object) and, via probe_obj, for
// names (the pointers are constant expressions usable as template arguments).
template <class T>
constexpr auto field_ptrs(T &o) {
  constexpr ::std::size_t n = field_count<T>();
  if constexpr (n == 0) return ::std::make_tuple();
    else if constexpr (n == 1) { auto &[ f0] = o; return ::std::make_tuple( &f0); }
    else if constexpr (n == 2) { auto &[ f0, f1] = o; return ::std::make_tuple( &f0, &f1); }
    else if constexpr (n == 3) { auto &[ f0, f1, f2] = o; return ::std::make_tuple( &f0, &f1, &f2); }
    else if constexpr (n == 4) { auto &[ f0, f1, f2, f3] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3); }
    else if constexpr (n == 5) { auto &[ f0, f1, f2, f3, f4] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4); }
    else if constexpr (n == 6) { auto &[ f0, f1, f2, f3, f4, f5] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5); }
    else if constexpr (n == 7) { auto &[ f0, f1, f2, f3, f4, f5, f6] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6); }
    else if constexpr (n == 8) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7); }
    else if constexpr (n == 9) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8); }
    else if constexpr (n == 10) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9); }
    else if constexpr (n == 11) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10); }
    else if constexpr (n == 12) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11); }
    else if constexpr (n == 13) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12); }
    else if constexpr (n == 14) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13); }
    else if constexpr (n == 15) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14); }
    else if constexpr (n == 16) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15); }
    else if constexpr (n == 17) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16); }
    else if constexpr (n == 18) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17); }
    else if constexpr (n == 19) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18); }
    else if constexpr (n == 20) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19); }
    else if constexpr (n == 21) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20); }
    else if constexpr (n == 22) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21); }
    else if constexpr (n == 23) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22); }
    else if constexpr (n == 24) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23); }
    else if constexpr (n == 25) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24); }
    else if constexpr (n == 26) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25); }
    else if constexpr (n == 27) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25, &f26); }
    else if constexpr (n == 28) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25, &f26, &f27); }
    else if constexpr (n == 29) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25, &f26, &f27, &f28); }
    else if constexpr (n == 30) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25, &f26, &f27, &f28, &f29); }
    else if constexpr (n == 31) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25, &f26, &f27, &f28, &f29, &f30); }
    else if constexpr (n == 32) { auto &[ f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31] = o; return ::std::make_tuple( &f0, &f1, &f2, &f3, &f4, &f5, &f6, &f7, &f8, &f9, &f10, &f11, &f12, &f13, &f14, &f15, &f16, &f17, &f18, &f19, &f20, &f21, &f22, &f23, &f24, &f25, &f26, &f27, &f28, &f29, &f30, &f31); }
    else { static_assert(n <= kReflectMaxFields,
            "qbuem reflection: struct has more than 32 fields; use QBUEM_JSON_FIELDS");
           return ::std::make_tuple(); }
}

template <auto Ptr>
constexpr ::std::string_view pretty_ptr_() { return __PRETTY_FUNCTION__; }

// The field name is the trailing identifier of the NTTP value:
//   Clang: "...pretty_ptr_() [Ptr = &probe_obj.id]"
//   GCC:   "...pretty_ptr_() [with auto Ptr = (& probe_obj<Foo>.Foo::id); ...]"
// The value ends at the first ';' (GCC alias separator) or the final ']'.
constexpr ::std::string_view parse_field_name_(::std::string_view pf) {
  ::std::size_t end = pf.find(';');
  if (end == ::std::string_view::npos) end = pf.rfind(']');
  if (end == ::std::string_view::npos) end = pf.size();
  ::std::size_t i = end;
  while (i > 0 && (pf[i - 1] == ')' || pf[i - 1] == ' ')) --i;
  ::std::size_t e = i;
  auto is_id = [](char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_';
  };
  while (i > 0 && is_id(pf[i - 1])) --i;
  return pf.substr(i, e - i);
}

template <class T, ::std::size_t I>
constexpr ::std::string_view field_name() {
  constexpr auto ptr = ::std::get<I>(field_ptrs(probe_obj<::std::remove_cvref_t<T>>));
  return parse_field_name_(pretty_ptr_<ptr>());
}

// Invoke fn(field_name, field_ref) for each field, in declaration order.
template <class T, class F, ::std::size_t... Is>
constexpr void for_each_field_(T &o, F &&fn, ::std::index_sequence<Is...>) {
  auto ptrs = field_ptrs(o);
  (fn(field_name<T, Is>(), *::std::get<Is>(ptrs)), ...);
}
template <class T, class F>
constexpr void for_each_field(T &o, F &&fn) {
  for_each_field_(o, static_cast<F &&>(fn),
                  ::std::make_index_sequence<field_count<T>()>{});
}

} // namespace refl

// A type qbuem can serialize purely by aggregate reflection: a real aggregate
// (so structured bindings work), not an array/scalar/container, with at least one
// field and no explicit registration (the macro / from_qbuem_json always wins).
template <typename T>
concept ReflectableAggregate =
    ::std::is_aggregate_v<::std::remove_cvref_t<T>> &&
    ::std::is_default_constructible_v<::std::remove_cvref_t<T>> &&
    !::std::is_array_v<::std::remove_cvref_t<T>> &&
    !::std::is_union_v<::std::remove_cvref_t<T>> &&
    // Exclude tuple-like types (std::array / std::tuple / std::pair): they are
    // aggregates too, but their structured binding follows the tuple protocol
    // (N elements) while field_count sees one member — and they have dedicated
    // array/tuple branches. Checked before field_count so it never probes them.
    !requires { ::std::tuple_size<::std::remove_cvref_t<T>>::value; } &&
    (refl::field_count<T>() >= 1) &&
    (refl::field_count<T>() <= refl::kReflectMaxFields);

// ── Forward declarations

template <typename T> void from_json(const Value &v, T &out);
template <typename T> std::string to_json_str(const T &in);
template <typename W, typename T> void append_json(W &out, const T &in);
template <typename T> void append_json(std::string &out, const T &in);

// ── FastWriter forward declarations (full definition later) ──────────────────
struct FastWriter;
QBUEM_INLINE void json_put(std::string &s, char c);
QBUEM_INLINE void json_write(std::string &s, const char *p, size_t n);
QBUEM_INLINE void json_put(FastWriter &w, char c);
QBUEM_INLINE void json_write(FastWriter &w, const char *p, size_t n);

// ── Tuple/pair helpers

template <typename Tup> void from_json_tuple_(const Value &v, Tup &out) {
  std::vector<Value> elems;
  for (const auto &e : v.elements())
    elems.push_back(e);
  std::apply(
      [&](auto &...args) {
        size_t i = 0;
        ((i < elems.size() ? (from_json(elems[i++], args), void())
                           : (++i, void())),
         ...);
      },
      out);
}

template <typename Tup> std::string to_json_str_tuple_(const Tup &in) {
  std::string s = "[";
  bool first = true;
  std::apply(
      [&](const auto &...args) {
        ((s += (std::exchange(first, false) ? "" : ",") + to_json_str(args)),
         ...);
      },
      in);
  return s + ']';
}

template <typename W, typename Tup>
void append_json_tuple_(W &out, const Tup &in) {
  json_put(out, '[');
  bool first = true;
  std::apply(
      [&](const auto &...args) {
        (((first ? (first = false, void()) : (void)json_put(out, ',')),
          append_json(out, args)),
         ...);
      },
      in);
  json_put(out, ']');
}

// ── from_json — concept-dispatched deserialization ───────────────────────────
//
// Precedence (highest to lowest):
//   nullptr_t → bool → arithmetic → string → optional → sequence → set →
//   map → fixed-array → tuple → ADL from_qbuem_json → static_assert

template <typename T> void from_json(const Value &v, T &out) {
  if constexpr (std::is_same_v<T, std::nullptr_t>) {
    // nothing — null is null
  } else if constexpr (JsonDetailBool<T>) {
    out = v.as<bool>();
  } else if constexpr (std::is_enum_v<T>) {
    if constexpr (JsonDetailStringEnum<T>) {
      T tmp{};
      std::string name;
      assign_decoded(name, v.template as<std::string_view>());
      if (qbuem_enum_from_string(name, tmp)) out = tmp;
    } else {
      out = static_cast<T>(v.template as<std::underlying_type_t<T>>());
    }
  } else if constexpr (JsonDetailArith<T>) {
    out = v.as<T>();
  } else if constexpr (std::is_same_v<T, std::string>) {
    // The typed mapping yields the logical value, so write(read(x)) round-trips.
    assign_decoded(out, v.as<std::string_view>());
  } else if constexpr (JsonDetailOptional<T>) {
    if (!v.is_valid() || v.is_null()) {
      out = std::nullopt;
      return;
    }
    typename T::value_type inner{};
    from_json(v, inner);
    out = std::move(inner);
  } else if constexpr (JsonDetailSeq<T>) {
    out.clear();
    if constexpr (requires { out.reserve(size_t{1}); }) out.reserve(v.size());
    for (const auto &elem : v.elements()) {
      if constexpr (requires { requires std::is_same_v<decltype(out.emplace_back()),
                                                       typename T::value_type &>; }) {
        from_json(elem, out.emplace_back());
      } else {
        typename T::value_type item{};
        from_json(elem, item);
        out.push_back(std::move(item));
      }
    }
  } else if constexpr (JsonDetailSet<T>) {
    out.clear();
    for (const auto &elem : v.elements()) {
      typename T::value_type item{};
      from_json(elem, item);
      out.insert(std::move(item));
    }
  } else if constexpr (JsonDetailMap<T>) {
    out.clear();
    for (const auto &[k, val] : v.items()) {
      typename T::mapped_type item{};
      from_json(val, item);
      std::string key;
      assign_decoded(key, k);
      out.emplace(std::move(key), std::move(item));
    }
  } else if constexpr (JsonDetailFixedArr<T>) {
    constexpr size_t N = std::tuple_size_v<T>;
    size_t i = 0;
    for (const auto &elem : v.elements()) {
      if (i >= N)
        break;
      from_json(elem, out[i++]);
    }
  } else if constexpr (JsonDetailTuple<T>) {
    from_json_tuple_(v, out);
  } else if constexpr (HasFromQbuemJson<T>) {
    from_qbuem_json(v, out); // ADL: user-defined or QBUEM_JSON_FIELDS-generated
  } else if constexpr (ReflectableAggregate<T>) {
    // Macro-free: match each reflected field name against the object's members.
    refl::for_each_field(out, [&](::std::string_view _nm, auto &_f) {
      Value _m = v[_nm];
      if (_m.is_valid()) from_json(_m, _f);
    });
  } else {
    static_assert(sizeof(T) == 0,
                  "qbuem::read / from_json: no deserialization for T. "
                  "Use QBUEM_JSON_FIELDS(Type, field...) or define "
                  "from_qbuem_json(const qbuem::Value&, T&).");
  }
}

// Strict deserialization (drives qbuem::read_strict). Identical to from_json
// except that a *missing required field* — a non-std::optional member of a
// reflectable aggregate that is absent from the input — throws parse_error
// instead of being left default-constructed. Recurses through the object
// structure (aggregates and present optionals) so nested DTOs are checked too;
// container elements (vector/map values, array items) fall back to plain
// from_json, so a "required" field inside a list element is not enforced.
template <typename T> void from_json_strict(const Value &v, T &out) {
  if constexpr (ReflectableAggregate<T>) {
    if (!v.is_object())
      throw ::qbuem::json::parse_error("read_strict: expected a JSON object", 0);
    refl::for_each_field(out, [&](::std::string_view _nm, auto &_f) {
      Value _m = v[_nm];
      if (_m.is_valid()) {
        from_json_strict(_m, _f);
      } else if constexpr (!JsonDetailOptional<::std::remove_cvref_t<decltype(_f)>>) {
        throw ::qbuem::json::parse_error(
            ::std::string("read_strict: missing required field '") +
                ::std::string(_nm) + "'",
            0);
      }
    });
  } else if constexpr (JsonDetailOptional<T>) {
    if (!v.is_null()) {
      typename T::value_type _tmp{};
      from_json_strict(v, _tmp);
      out = ::std::move(_tmp);
    }
  } else {
    from_json(v, out); // scalar / string / container leaf — no required concept
  }
}

// ── to_json_str — concept-dispatched serialization ───────────────────────────

template <typename T> std::string to_json_str(const T &in) {
  if constexpr (std::is_same_v<T, std::nullptr_t>) {
    return "null";
  } else if constexpr (JsonDetailBool<T>) {
    return in ? "true" : "false";
  } else if constexpr (std::is_enum_v<T>) {
    if constexpr (JsonDetailStringEnum<T>)
      return to_json_str(std::string_view(qbuem_enum_to_string(in)));
    else
      return to_json_str(static_cast<std::underlying_type_t<T>>(in));
  } else if constexpr (std::is_integral_v<T>) {
    char buf[24];
    char *p;
    if constexpr (std::is_unsigned_v<T>) {
      if constexpr (sizeof(T) <= 4) p = qj_nc::to_chars(buf, static_cast<uint32_t>(in));
      else                          p = qj_nc::to_chars(buf, static_cast<uint64_t>(in));
    } else {
      if constexpr (sizeof(T) <= 4) p = qj_nc::to_chars(buf, static_cast<int32_t>(in));
      else                          p = qj_nc::to_chars(buf, static_cast<int64_t>(in));
    }
    return std::string(buf, p);
  } else if constexpr (std::is_floating_point_v<T>) {
    char buf[40];
    // qj_nc::to_chars handles NaN/Inf → "null" internally
    char *ep = qj_nc::to_chars(buf, static_cast<double>(in));
    return std::string(buf, ep);
  } else if constexpr (std::is_same_v<T, std::string> ||
                       std::is_same_v<T, std::string_view>) {
    if (!kRelaxed && !utf8_ok(in)) return to_json_str(utf8_repaired(in));
    std::string r;
    r.reserve(in.size() + 2);
    r += '"';
    const char *s = in.data(), *e = s + in.size();
    while (s < e) {
      const char *safe = s;
      // SWAR: skip 8 bytes at a time when no byte needs escaping
      while (safe + 8 <= e) {
        uint64_t w; std::memcpy(&w, safe, 8);
        if ((swar_has_less(w, 0x20) | swar_has_byte(w, '"') |
             swar_has_byte(w, '\\')) == 0) { safe += 8; continue; }
        break;
      }
      while (safe < e) {
        unsigned char c = static_cast<unsigned char>(*safe);
        if (c < 0x20 || c == '"' || c == '\\') break;
        ++safe;
      }
      if (safe > s) r.append(s, safe - s);
      s = safe;
      if (s < e) {
        unsigned char c = static_cast<unsigned char>(*s++);
        if (c == '"')       r.append("\\\"", 2);
        else if (c == '\\') r.append("\\\\", 2);
        else if (c == '\n') r.append("\\n",  2);
        else if (c == '\r') r.append("\\r",  2);
        else if (c == '\t') r.append("\\t",  2);
        else {
          static constexpr char hex[] = "0123456789abcdef";
          char esc[6] = {'\\', 'u', '0', '0', hex[c >> 4], hex[c & 15]};
          r.append(esc, 6);
        }
      }
    }
    r += '"';
    return r;
  } else if constexpr (std::is_same_v<T, const char *>) {
    return to_json_str(std::string_view(in ? in : ""));
  } else if constexpr (JsonDetailOptional<T>) {
    if (!in.has_value())
      return "null";
    return to_json_str(*in);
  } else if constexpr (JsonDetailSeq<T> || JsonDetailSet<T>) {
    std::string s = "[";
    bool first = true;
    for (const auto &item : in) {
      if (!first)
        s += ',';
      s += to_json_str(item);
      first = false;
    }
    return s + ']';
  } else if constexpr (JsonDetailMap<T>) {
    std::string s = "{";
    bool first = true;
    for (const auto &[k, val] : in) {
      if (!first)
        s += ',';
      s += to_json_str(k) + ':' + to_json_str(val);
      first = false;
    }
    return s + '}';
  } else if constexpr (JsonDetailFixedArr<T>) {
    constexpr size_t N = std::tuple_size_v<T>;
    std::string s = "[";
    for (size_t i = 0; i < N; ++i) {
      if (i > 0)
        s += ',';
      s += to_json_str(in[i]);
    }
    return s + ']';
  } else if constexpr (JsonDetailTuple<T>) {
    return to_json_str_tuple_(in);
  } else if constexpr (HasAppendQbuemJson<T>) {
    std::string s;
    append_qbuem_json(s, in);
    return s;
  } else if constexpr (HasToQbuemJson<T>) {
    // User-defined: create temp document, call to_qbuem_json, dump
    ::std::string src = "{}";
    DocumentView doc;
    Value root = ::qbuem::json::parse_relaxed(doc, src);
    to_qbuem_json(root, in); // ADL: user-defined or QBUEM_JSON_FIELDS-generated
    return root.dump();
  } else if constexpr (ReflectableAggregate<T>) {
    std::string s; // macro-free aggregate — delegate to the append_json workhorse
    append_json(s, in);
    return s;
  } else {
    static_assert(sizeof(T) == 0,
                  "qbuem::write / to_json_str: no serialization for T. "
                  "Use QBUEM_JSON_FIELDS(Type, field...) or define "
                  "to_qbuem_json(qbuem::Value&, const T&).");
  }
}

// ── FastWriter — direct buffer write (avoids per-call std::string overhead) ─

// FastWriter: stack-buffer accumulator — zero pre-init overhead.
// Accumulates output in a 1 KB on-stack buffer; flushes to std::string
// only on overflow or destruction.  For typical structs (< 1 KB JSON),
// the destructor flush is the ONLY std::string call.
// s.resize(n) without clearing the new bytes where the library allows that.
template <typename Str> void resize_for_write_(Str &s, size_t n) {
  if constexpr (requires { s.resize_and_overwrite(n, [](char *, size_t m) { return m; }); })
    s.resize_and_overwrite(n, [](char *, size_t m) { return m; });
  else if constexpr (requires { s.__resize_default_init(n); }) // libc++
    s.__resize_default_init(n);
  else
    s.resize(n);
}

// Appends to a std::string: short output goes through a buffer on the stack, longer
// output straight into the string, which is oversized until the writer is destroyed.
struct FastWriter {
  static constexpr size_t kBuf = 1024;
  static constexpr size_t kPlain = 64; // longest string for the portable copy_plain
  char        *cur_ = stack_, *end_ = stack_ + kBuf;
  char        *begin_ = stack_; // stack_, or the string's own bytes
  std::string &s;
  char        stack_[kBuf];

  explicit FastWriter(std::string &s) noexcept : s(s) {}
  FastWriter(const FastWriter &) = delete;
  FastWriter &operator=(const FastWriter &) = delete;
  // May throw std::bad_alloc, like the writes; grow() leaves nothing to append then.
  ~FastWriter() noexcept(false) {
    try {
      flush();
    } catch (...) {
      if (std::uncaught_exceptions() == 0) throw; // else another one is on its way
    }
  }
  // Hands everything to the string; what follows starts on the stack again.
  QBUEM_INLINE void flush() {
    const size_t n = static_cast<size_t>(cur_ - begin_);
    if (begin_ == stack_) s.append(stack_, n);
    else s.resize(n);
    cur_ = begin_ = stack_;
    end_ = stack_ + kBuf;
  }

  QBUEM_INLINE void put(char c) {
    if (QBUEM_UNLIKELY(cur_ == end_)) grow(1);
    char *const d = cur_;
    cur_ = d + 1;
    *d = c;
  }
  QBUEM_INLINE void write(const char *src, size_t n) {
    char *const d = room(n);
    cur_ = d + n;
    std::memcpy(d, src, n);
  }
  // Overwrite the last written byte (replaces trailing comma with '}'/'}'.
  QBUEM_INLINE void set_last(char c) noexcept {
    if (QBUEM_LIKELY(cur_ != begin_)) { cur_[-1] = c; return; }
    if (!s.empty()) s.back() = c;
  }

  // Room for n more bytes; pass the new end to commit().
  QBUEM_INLINE char *room(size_t n) {
    if (QBUEM_UNLIKELY(static_cast<size_t>(end_ - cur_) < n)) grow(n);
    return cur_;
  }
  QBUEM_INLINE void commit(char *new_end) noexcept { cur_ = new_end; }
  QBUEM_NOINLINE void grow(size_t n) {
    const bool first = begin_ == stack_;
    const size_t used = static_cast<size_t>(cur_ - begin_);
    const size_t before = first ? s.size() : 0; // text that was there already
    const size_t need = before + used + n;
    size_t size = need + need + kBuf;
    if (size < s.capacity()) size = s.capacity();
    if (first) cur_ = stack_; // if this throws, the destructor must not append
    resize_for_write_(s, size);
    begin_ = s.data();
    if (first) std::memcpy(begin_ + before, stack_, used);
    cur_ = begin_ + before + used;
    end_ = begin_ + size;
  }
  // Writes "in" with its quotes if it is short and needs no escaping. The bytes
  // are copied and checked together, in overlapping blocks (no per-byte loop).
  QBUEM_INLINE bool plain_string(const char *in, size_t n) {
#if !QBUEM_HAS_V16
    if (n > kPlain) return false;
#endif
    char *e = copy_plain(room(n + 18), in, n);
    if (e) commit(e);
    return e != nullptr;
  }
  // First byte in [p, e) that needs escaping, or e. |high| becomes true if a byte
  // before that point may be non-ASCII.
  static const char *plain_end(const char *p, const char *e, bool &high) noexcept {
#if QBUEM_HAS_V16
    for (; e - p >= 16; p += 16) {
      const V16 v = V16::load(p);
      if (to_escape(v).any_high()) break;
      high |= v.any_high();
    }
#endif
    for (; p < e; ++p) {
      const unsigned char c = static_cast<unsigned char>(*p);
      if (c < 0x20 || c == '"' || c == '\\') break;
      high |= c >= 0x80;
    }
    return p;
  }
  // Escapes [s, stop) to d and returns the end; |e| bounds what may be read. Writes up to
  // six bytes per input byte, and eight past that. |seen| collects the bytes copied.
  static QBUEM_INLINE char *escape(char *d, const char *s, const char *stop, const char *e,
                                   uint64_t &seen) noexcept {
    struct Escape { char text[7]; uint8_t len; };
    static constexpr auto kEscape = [] {
      std::array<Escape, 0x5D> t{};
      constexpr char hex[] = "0123456789abcdef";
      for (int c = 0; c < 0x20; ++c)
        t[(size_t)c] = {{'\\', 'u', '0', '0', hex[c >> 4], hex[c & 15]}, 6};
      t['"'] = {{'\\', '"'}, 2};
      t['\\'] = {{'\\', '\\'}, 2};
      t['\n'] = {{'\\', 'n'}, 2};
      t['\r'] = {{'\\', 'r'}, 2};
      t['\t'] = {{'\\', 't'}, 2};
      return t;
    }();
    while (e - s >= 8 && s < stop) { // copy eight, keep those before the first to escape
      uint64_t w;
      std::memcpy(&w, s, 8);
      std::memcpy(d, &w, 8);
      seen |= w;
      const uint64_t hit =
          swar_has_less(w, 0x20) | swar_has_byte(w, '"') | swar_has_byte(w, '\\');
      if (hit == 0) {
        s += 8;
        d += 8;
        continue;
      }
      const size_t k = static_cast<size_t>(QBUEM_CTZ(hit) >> 3);
      const Escape &x = kEscape[static_cast<unsigned char>(s[k])];
      std::memcpy(d + k, x.text, 6);
      d += k + x.len;
      s += k + 1;
    }
    for (; s < stop; ++s) {
      const unsigned char c = static_cast<unsigned char>(*s);
      seen |= c;
      if (c < 0x20 || c == '"' || c == '\\') {
        std::memcpy(d, kEscape[c].text, 6);
        d += kEscape[c].len;
      } else {
        *d++ = static_cast<char>(c);
      }
    }
    return d;
  }
  // Writes "in" with its quotes: any length, escapes and malformed UTF-8 included.
  QBUEM_NOINLINE void any_string(const char *in, size_t n) {
    constexpr size_t kIn = 128;
    constexpr uint64_t kHigh = 0x8080808080808080ULL;
    const char *s = in, *const e = in + n;
    uint64_t seen = 0;
    if (n <= kIn) {
      char *const d = room(6 * kIn + 16);
      char *end = escape(d + 1, s, e, e, seen);
      if (kRelaxed || !(seen & kHigh) || utf8_ok({in, n})) {
        *d = *end = '"';
        commit(end + 1);
        return;
      }
    } else {
      bool high = false;
      s = plain_end(s, e, high);
      if (kRelaxed || !(high || s != e) || utf8_ok({in, n})) {
        put('"');
        write(in, static_cast<size_t>(s - in));
        while (s < e) {
          const char *const stop = static_cast<size_t>(e - s) > kIn ? s + kIn : e;
          commit(escape(room(6 * (kIn + 8) + 8), s, stop, stop, seen));
          s = stop;
        }
        put('"');
        return;
      }
    }
    const std::string fixed = utf8_repaired({in, n});
    any_string(fixed.data(), fixed.size());
  }

  // Writes the quoted string at d and returns its end, or nullptr if it needs
  // escaping or is not UTF-8. Writes up to n + 18 bytes. Without V16, n <= kPlain.
  static QBUEM_INLINE char *copy_plain(char *d, const char *in, size_t n) noexcept {
#if QBUEM_HAS_V16
    if (plain_text(d + 1, in, n) != Plain::Ok) return nullptr;
    d[0] = '"';
    d[n + 1] = '"';
    return d + n + 2;
#else
    auto bad = [](uint64_t w) {
      return swar_has_less(w, 0x20) | swar_has_byte(w, '"') | swar_has_byte(w, '\\');
    };
    char *o = d + 1;
    uint64_t hit = 0, high = 0;
    if (n >= 8) {
      uint64_t w;
      for (size_t i = 0; i + 8 < n; i += 8) {
        std::memcpy(&w, in + i, 8);
        std::memcpy(o + i, &w, 8);
        hit |= bad(w);
        high |= w;
      }
      std::memcpy(&w, in + n - 8, 8);
      std::memcpy(o + n - 8, &w, 8);
      hit |= bad(w);
      high |= w;
    } else if (n >= 4) {
      uint32_t a, b;
      std::memcpy(&a, in, 4);
      std::memcpy(&b, in + n - 4, 4);
      std::memcpy(o, &a, 4);
      std::memcpy(o + n - 4, &b, 4);
      high = a | static_cast<uint64_t>(b) << 32;
      hit = bad(high);
    } else {
      for (size_t i = 0; i < n; ++i) {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        o[i] = in[i];
        hit |= c < 0x20 || c == '"' || c == '\\';
        high |= c;
      }
    }
    if (hit) return nullptr;
    if (!kRelaxed && (high & 0x8080808080808080ULL) && !utf8_ok({in, n})) return nullptr;
    d[0] = '"';
    o[n] = '"';
    return o + n + 1;
#endif
  }
};

// Writer-agnostic adapter helpers
QBUEM_INLINE void json_put(std::string &s, char c) { s += c; }
QBUEM_INLINE void json_write(std::string &s, const char *p, size_t n) { s.append(p, n); }

QBUEM_INLINE void json_put(FastWriter &w, char c) { w.put(c); }
QBUEM_INLINE void json_write(FastWriter &w, const char *p, size_t n) { w.write(p, n); }

// Concept: anything with json_put/json_write adapters
template <typename W>
concept JsonWriter = requires(W &w, char c, const char *p, size_t n) {
  json_put(w, c);
  json_write(w, p, n);
};

// ── Forward-declare HasQbuemJsonFW concept (satisfied after macro expansion) ─
template <typename T, typename W>
concept HasQbuemJsonFW = requires(W &w, const T &t) { qbuem_json_append_fw(w, t); };

// Formats an arithmetic value at |buf| (40 bytes) and returns the end.
template <typename T> QBUEM_INLINE char *put_number_(char *buf, T in) noexcept {
  if constexpr (std::is_same_v<T, bool>) {
    std::memcpy(buf, in ? "true\0" : "false", 5);
    return buf + 5 - in;
  } else if constexpr (std::is_floating_point_v<T>) {
    return qj_nc::to_chars(buf, static_cast<double>(in)); // NaN and Inf give null
  } else if constexpr (std::is_unsigned_v<T>) {
    if constexpr (sizeof(T) <= 4) return qj_nc::to_chars(buf, static_cast<uint32_t>(in));
    else                          return qj_nc::to_chars(buf, static_cast<uint64_t>(in));
  } else {
    if constexpr (sizeof(T) <= 4) return qj_nc::to_chars(buf, static_cast<int32_t>(in));
    else                          return qj_nc::to_chars(buf, static_cast<int64_t>(in));
  }
}

template <typename W, typename T> void append_json(W &out, const T &in);

// One struct member: |key| is the literal "key": with quotes and colon. Numbers
// and short strings go out with their key and comma behind one capacity check.
template <size_t N, typename T>
QBUEM_INLINE void append_field_(FastWriter &w, const char (&key)[N], const T &in) {
  constexpr size_t len = N - 1;
  if constexpr (len <= 256 && std::is_arithmetic_v<T>) {
    char *d = w.room(len + 41);
    std::memcpy(d, key, len);
    d = put_number_(d + len, in);
    *d++ = ',';
    w.commit(d);
    return;
  } else if constexpr (len <= 256 && (std::is_same_v<T, std::string> ||
                                      std::is_same_v<T, std::string_view>)) {
    if (in.size() <= FastWriter::kPlain) {
      char *d = w.room(len + in.size() + 19);
      std::memcpy(d, key, len);
      if (char *e = FastWriter::copy_plain(d + len, in.data(), in.size())) {
        *e++ = ',';
        w.commit(e);
        return;
      }
    }
  }
  w.write(key, len);
  append_json(w, in);
  w.put(',');
}

// ── append_json — zero-allocation concept-dispatched streaming ─────────────

// The members of a plain aggregate, as QBUEM_JSON_FIELDS writes them.
template <typename T, size_t I> struct ReflectedKey {
  static constexpr std::string_view name = refl::field_name<T, I>();
  struct Text { char c[name.size() + 4]; };
  static constexpr Text text = [] { // "name": (an identifier: nothing to escape)
    Text t{};
    size_t n = 0;
    t.c[n++] = '"';
    for (const char c : name) t.c[n++] = c;
    t.c[n++] = '"';
    t.c[n] = ':';
    return t;
  }();
  struct Plain_ { char c[name.size() + 1]; };
  static constexpr Plain_ plain = [] {
    Plain_ t{};
    for (size_t i = 0; i < name.size(); ++i) t.c[i] = name[i];
    return t;
  }();
  static constexpr auto cbor = [] { // text(N), then the name
    constexpr size_t n = name.size(), head = n < 24 ? 1 : 2;
    static_assert(n < 256);
    std::array<char, head + n> k{};
    k[0] = static_cast<char>(n < 24 ? 0x60 | n : 0x78);
    if constexpr (head == 2) k[1] = static_cast<char>(n);
    for (size_t i = 0; i < n; ++i) k[head + i] = name[i];
    return k;
  }();
};
template <typename T, size_t... I>
void append_reflected_(FastWriter &w, const T &in, std::index_sequence<I...>) {
  const auto fields = refl::field_ptrs(in);
  w.put('{');
  (append_field_(w, ReflectedKey<T, I>::text.c, *std::get<I>(fields)), ...);
  w.set_last('}');
}
// Whether these are written member by member, which wants one FastWriter around them.
template <typename T>
concept WrittenInParts = JsonDetailOptional<T> || JsonDetailSeq<T> || JsonDetailSet<T> ||
                         JsonDetailMap<T> || JsonDetailFixedArr<T> || JsonDetailTuple<T>;

template <typename W, typename T> void append_json(W &out, const T &in) {
  if constexpr (std::is_same_v<W, std::string> && WrittenInParts<T> &&
                !std::is_same_v<T, std::string>) {
    FastWriter w(out);
    append_json(w, in);
  } else if constexpr (std::is_same_v<T, std::nullptr_t>) {
    json_write(out, "null", 4);
  } else if constexpr (JsonDetailBool<T>) {
    if (in) json_write(out, "true", 4); else json_write(out, "false", 5);
  } else if constexpr (std::is_enum_v<T>) {
    if constexpr (JsonDetailStringEnum<T>)
      append_json(out, std::string_view(qbuem_enum_to_string(in)));
    else
      append_json(out, static_cast<std::underlying_type_t<T>>(in));
  } else if constexpr (std::is_integral_v<T>) {
    char local[24];
    char *buf = local;
    if constexpr (std::is_same_v<W, FastWriter>) buf = out.room(sizeof local);
    char *ep = put_number_(buf, in);
    if constexpr (std::is_same_v<W, FastWriter>) out.commit(ep);
    else json_write(out, buf, static_cast<size_t>(ep - buf));
  } else if constexpr (std::is_floating_point_v<T>) {
    char local[40];
    char *buf = local;
    if constexpr (std::is_same_v<W, FastWriter>) buf = out.room(sizeof local);
    char *ep = put_number_(buf, in);
    if constexpr (std::is_same_v<W, FastWriter>) out.commit(ep);
    else json_write(out, buf, static_cast<size_t>(ep - buf));
  } else if constexpr (std::is_same_v<T, std::string> ||
                       std::is_same_v<T, std::string_view>) {
    if constexpr (std::is_same_v<W, FastWriter>) {
      if (!out.plain_string(in.data(), in.size())) out.any_string(in.data(), in.size());
    } else {
      FastWriter w(out);
      append_json(w, in);
    }
  } else if constexpr (std::is_same_v<T, const char *>) {
    append_json(out, std::string_view(in ? in : ""));
  } else if constexpr (JsonDetailOptional<T>) {
    if (!in.has_value()) { json_write(out, "null", 4); return; }
    append_json(out, *in);
  } else if constexpr (JsonDetailSeq<T> || JsonDetailSet<T>) {
    json_put(out, '[');
    bool first = true;
    for (const auto &item : in) {
      if (!first) json_put(out, ',');
      append_json(out, item);
      first = false;
    }
    json_put(out, ']');
  } else if constexpr (JsonDetailMap<T>) {
    json_put(out, '{');
    bool first = true;
    for (const auto &[k, val] : in) {
      if (!first) json_put(out, ',');
      append_json(out, k);
      json_put(out, ':');
      append_json(out, val);
      first = false;
    }
    json_put(out, '}');
  } else if constexpr (JsonDetailFixedArr<T>) {
    constexpr size_t N = std::tuple_size_v<T>;
    json_put(out, '[');
    for (size_t i = 0; i < N; ++i) {
      if (i > 0) json_put(out, ',');
      append_json(out, in[i]);
    }
    json_put(out, ']');
  } else if constexpr (JsonDetailTuple<T>) {
    append_json_tuple_(out, in);
  } else if constexpr (HasQbuemJsonFW<T, W>) {
    // Fast path: uses qbuem_json_append_fw (generated by updated macro)
    qbuem_json_append_fw(out, in);
  } else if constexpr (HasAppendQbuemJson<T>) {
    // Legacy path: append_qbuem_json takes std::string
    if constexpr (std::is_same_v<std::remove_cvref_t<W>, std::string>) {
      append_qbuem_json(out, in);
    } else {
      out.flush();
      append_qbuem_json(out.s, in);
    }
  } else if constexpr (HasToQbuemJson<T>) {
    ::std::string src = "{}";
    DocumentView doc;
    Value root = ::qbuem::json::parse_relaxed(doc, src);
    to_qbuem_json(root, in);
    const std::string ds = root.dump();
    json_write(out, ds.data(), ds.size());
  } else if constexpr (ReflectableAggregate<T>) {
    if constexpr (std::is_same_v<W, FastWriter>) {
      append_reflected_(out, in, std::make_index_sequence<refl::field_count<T>()>{});
    } else {
      FastWriter w(out);
      append_json(w, in);
    }
  } else {
    static_assert(sizeof(T) == 0,
                  "qbuem::write / append_json: no serialization for T. "
                  "Use QBUEM_JSON_FIELDS(Type, field...) or define "
                  "append_qbuem_json(std::string&, const T&).");
  }
}

// Backward-compatible std::string overload (called by existing code that
// uses the 2-arg form before the W template was introduced)
template <typename T> void append_json(std::string &out, const T &in) {
  append_json<std::string, T>(out, in);
}

// ── CBOR (RFC 8259's binary sibling, RFC 8949) ───────────────────────────────
// A binary serialization backend that mirrors append_json<W,T> 1:1 and reuses
// the SAME type concepts, so any QBUEM_JSON_FIELDS struct serializes to CBOR with
// no extra per-struct code. Self-describing → any language decodes it (e.g. the
// JS `cbor-x` library) without a shared schema. Output goes through the same
// W writer abstraction (json_put / json_write) used by the JSON path.

// Forward declaration for nested-struct dispatch (defined by QBUEM_JSON_FIELDS).
template <typename T, typename W>
concept HasQbuemJsonAppendCbor = requires(W &w, const T &t) {
  qbuem_json_append_cbor(w, t);
};

// Write a CBOR data-item head: major type (0..7) + argument, smallest encoding.
// The single-byte case (argument < 24) is the overwhelming common one (small
// ints, map/array counts, short string lengths) and stays one append; the
// multi-byte cases are assembled in a stack buffer and flushed in one bulk write
// rather than 2–9 per-byte appends.
template <typename W>
QBUEM_INLINE void cbor_head(W &out, uint8_t major, uint64_t val) {
  const auto mt = static_cast<uint8_t>(major << 5);
  if (val < 24u) {
    json_put(out, static_cast<char>(mt | static_cast<uint8_t>(val)));
    return;
  }
  char b[9];
  int n;
  if (val <= 0xffull) {
    b[0] = static_cast<char>(mt | 24); b[1] = static_cast<char>(val); n = 2;
  } else if (val <= 0xffffull) {
    b[0] = static_cast<char>(mt | 25);
    b[1] = static_cast<char>(val >> 8); b[2] = static_cast<char>(val); n = 3;
  } else if (val <= 0xffffffffull) {
    b[0] = static_cast<char>(mt | 26);
    const uint32_t v = __builtin_bswap32(static_cast<uint32_t>(val));
    std::memcpy(b + 1, &v, 4); n = 5;
  } else {
    b[0] = static_cast<char>(mt | 27);
    const uint64_t v = __builtin_bswap64(val);
    std::memcpy(b + 1, &v, 8); n = 9;
  }
  json_write(out, b, n);
}

// Compile-time CBOR-encoded map key (text header + key bytes) so the struct
// encoder emits each field name with ONE bulk write — the CBOR analogue of the
// JSON FastWriter's precomputed "\"key\":" literal. Field names are short, so the
// header is a single byte; the whole blob lives in .rodata.
template <std::size_t M>
constexpr auto make_cbor_key(const char (&s)[M]) {
  constexpr std::size_t N = M - 1;  // key length, excluding the NUL terminator
  static_assert(N < 256, "CBOR map key (field name) too long for the fast path");
  std::array<char, (N < 24 ? 1 : 2) + N> k{};
  std::size_t o = 0;
  if constexpr (N < 24) {
    k[o++] = static_cast<char>(0x60 | N);  // text(N) — 1-byte head
  } else {
    k[o++] = static_cast<char>(0x78);      // text, 1-byte length follows
    k[o++] = static_cast<char>(N);
  }
  for (std::size_t i = 0; i < N; ++i) k[o++] = s[i];
  return k;
}

template <typename W, typename Tup, size_t... I>
void append_cbor_tuple_(W &out, const Tup &in, std::index_sequence<I...>);

template <typename W, typename T> void append_cbor(W &out, const T &in) {
  if constexpr (std::is_same_v<T, std::nullptr_t>) {
    json_put(out, static_cast<char>(0xf6)); // null
  } else if constexpr (JsonDetailBool<T>) {
    json_put(out, static_cast<char>(in ? 0xf5 : 0xf4)); // true / false
  } else if constexpr (std::is_enum_v<T>) {
    if constexpr (JsonDetailStringEnum<T>)
      append_cbor(out, std::string_view(qbuem_enum_to_string(in)));  // text
    else
      append_cbor(out, static_cast<std::underlying_type_t<T>>(in));   // integer
  } else if constexpr (std::is_integral_v<T>) {
    if constexpr (std::is_unsigned_v<T>) {
      cbor_head(out, 0, static_cast<uint64_t>(in));
    } else {
      const int64_t v = static_cast<int64_t>(in);
      if (v < 0) cbor_head(out, 1, static_cast<uint64_t>(-1 - v)); // negative
      else       cbor_head(out, 0, static_cast<uint64_t>(v));
    }
  } else if constexpr (std::is_floating_point_v<T>) {
    // IEEE-754 double, big-endian (major 7, additional info 27). Assemble the
    // 9-byte item in a stack buffer and flush it in one bulk write.
    const double d = static_cast<double>(in);
    uint64_t bits;
    std::memcpy(&bits, &d, 8);
    bits = __builtin_bswap64(bits); // host (LE) → CBOR big-endian
    char b[9];
    b[0] = static_cast<char>(0xfb);
    std::memcpy(b + 1, &bits, 8);
    json_write(out, b, 9);
  } else if constexpr (std::is_same_v<T, std::string> ||
                       std::is_same_v<T, std::string_view>) {
    cbor_head(out, 3, in.size()); // text string
    json_write(out, in.data(), in.size());
  } else if constexpr (std::is_same_v<T, const char *>) {
    const std::string_view sv(in ? in : "");
    cbor_head(out, 3, sv.size());
    json_write(out, sv.data(), sv.size());
  } else if constexpr (JsonDetailOptional<T>) {
    if (!in.has_value()) json_put(out, static_cast<char>(0xf6));
    else append_cbor(out, *in);
  } else if constexpr (JsonDetailSeq<T> || JsonDetailSet<T>) {
    if constexpr (requires { in.size(); }) {
      cbor_head(out, 4, in.size());                  // definite-length array
      for (const auto &item : in) append_cbor(out, item);
    } else {
      json_put(out, static_cast<char>(0x9f));        // indefinite-length array
      for (const auto &item : in) append_cbor(out, item);
      json_put(out, static_cast<char>(0xff));        // break
    }
  } else if constexpr (JsonDetailMap<T>) {
    cbor_head(out, 5, in.size());
    for (const auto &[k, val] : in) { append_cbor(out, k); append_cbor(out, val); }
  } else if constexpr (JsonDetailFixedArr<T>) {
    constexpr size_t N = std::tuple_size_v<T>;
    cbor_head(out, 4, N);
    for (size_t i = 0; i < N; ++i) append_cbor(out, in[i]);
  } else if constexpr (JsonDetailTuple<T>) {
    constexpr size_t N = std::tuple_size_v<T>;
    cbor_head(out, 4, N);
    append_cbor_tuple_(out, in, std::make_index_sequence<N>{});
  } else if constexpr (HasQbuemJsonAppendCbor<T, W>) {
    qbuem_json_append_cbor(out, in); // nested struct (generated by the macro)
  } else if constexpr (ReflectableAggregate<T>) {
    // Macro-free aggregate: definite-length map of reflected fields, each entry a
    // text key (the field name) + the encoded value.
    cbor_head(out, 5, refl::field_count<T>());
    const auto fields = refl::field_ptrs(in);
    [&]<size_t... I>(std::index_sequence<I...>) {
      ((json_write(out, ReflectedKey<T, I>::cbor.data(), ReflectedKey<T, I>::cbor.size()),
        append_cbor(out, *std::get<I>(fields))),
       ...);
    }(std::make_index_sequence<refl::field_count<T>()>{});
  } else {
    static_assert(sizeof(T) == 0,
                  "qbuem::cbor::encode / append_cbor: no serialization for T. "
                  "Use QBUEM_JSON_FIELDS(Type, field...).");
  }
}

template <typename W, typename Tup, size_t... I>
void append_cbor_tuple_(W &out, const Tup &in, std::index_sequence<I...>) {
  (append_cbor(out, std::get<I>(in)), ...);
}

template <typename T> void append_cbor(std::string &out, const T &in) {
  append_cbor<std::string, T>(out, in);
}

// ── CBOR decode ──────────────────────────────────────────────────────────────
// Type-driven reader: the target C++ type dictates which CBOR data item is
// expected (the inverse of append_cbor). Mirrors the from_json dispatch order so
// any QBUEM_JSON_FIELDS struct round-trips JSON ⇄ CBOR through one field list.
// Reads anything cbor-x / any RFC 8949 encoder emits: definite OR indefinite
// arrays/maps, half/single/double floats, smallest-int encodings. Strings are
// zero-copy views into the input buffer. Every advance is bounds-checked, so a
// truncated or hostile payload throws parse_error rather than reading OOB.

// Sentinel returned by read_*_header() for an indefinite-length item (0x9f/0xbf).
inline constexpr size_t kCborIndef = static_cast<size_t>(-1);

inline int &nexus_depth() noexcept; // defined below; shared recursion counter
// Bounds CBOR nesting to the same depth as the typed JSON path (fuzz safety:
// a recursive schema fed deeply-nested arrays/maps would otherwise blow the
// native stack). Only the array/map/optional/struct branches construct it.
struct CborDepthGuard {
  CborDepthGuard() {
    if (++nexus_depth() > 1024) {
      --nexus_depth();
      throw ::std::runtime_error("CBOR: input nesting too deep");
    }
  }
  ~CborDepthGuard() { --nexus_depth(); }
};

// IEEE-754 binary16 → double (CBOR major 7 / 0xf9).
QBUEM_INLINE double cbor_half_to_double(uint16_t h) noexcept {
  const uint16_t exp = (h >> 10) & 0x1f;
  const uint16_t mant = h & 0x3ff;
  double val;
  if (exp == 0)
    val = ::std::ldexp(static_cast<double>(mant), -24);
  else if (exp != 31)
    val = ::std::ldexp(static_cast<double>(mant + 1024), exp - 25);
  else
    val = (mant == 0) ? ::std::numeric_limits<double>::infinity()
                      : ::std::numeric_limits<double>::quiet_NaN();
  return (h & 0x8000) ? -val : val;
}

struct CborReader {
  const uint8_t *p;
  const uint8_t *begin;
  const uint8_t *end;

  CborReader(const char *data, size_t n) noexcept
      : p(reinterpret_cast<const uint8_t *>(data)), begin(p), end(p + n) {}

  [[noreturn]] void fail(const char *msg) const {
    throw_parse_error(
        msg, reinterpret_cast<const char *>(p),
        ::std::string_view(reinterpret_cast<const char *>(begin),
                           static_cast<size_t>(end - begin)));
  }
  // Guarantee at least n more bytes; otherwise the payload is truncated.
  QBUEM_INLINE void need(size_t n) const {
    if (__builtin_expect(static_cast<size_t>(end - p) < n, 0))
      fail("CBOR: truncated input");
  }

  // Read an initial byte + its finite argument; sets mt to the major type.
  // Rejects additional-info 28..31 (reserved / indefinite — handled by the
  // header readers, never as a plain argument).
  //
  // Hot/cold split: the overwhelmingly common case is a value < 24 packed into
  // the initial byte (every small int, every short key length, every small
  // count). That path stays inline and ~5 instructions; the 1/2/4/8-byte
  // argument assembly is moved out-of-line so it never bloats the caller and the
  // inliner can fold this into the per-field decode loop.
  QBUEM_INLINE uint64_t read_head(uint8_t &mt) {
    need(1);
    const uint8_t ib = *p++;
    mt = static_cast<uint8_t>(ib >> 5);
    const uint8_t ai = ib & 31;
    if (__builtin_expect(ai < 24, 1)) return ai;
    return read_head_big(ai);
  }
  // Cold path: additional-info 24..27 (1/2/4/8 big-endian arg bytes).
  uint64_t read_head_big(uint8_t ai) {
    if (ai == 24) { need(1); return *p++; }
    if (ai == 25) { need(2); uint64_t v = (uint64_t(p[0]) << 8) | p[1]; p += 2; return v; }
    if (ai == 26) {
      need(4); uint32_t v; std::memcpy(&v, p, 4); p += 4;
      return __builtin_bswap32(v);
    }
    if (ai == 27) {
      need(8); uint64_t v; std::memcpy(&v, p, 8); p += 8;
      return __builtin_bswap64(v);
    }
    fail("CBOR: reserved/indefinite additional-info");
  }

  bool read_bool() {
    need(1);
    const uint8_t ib = *p;
    if (ib == 0xf5) { ++p; return true; }
    if (ib == 0xf4) { ++p; return false; }
    fail("CBOR: expected bool");
  }
  bool try_read_null() {
    need(1);
    // Treat both null (0xf6) and undefined (0xf7) as "absent".
    if (*p == 0xf6 || *p == 0xf7) { ++p; return true; }
    return false;
  }
  void read_null() { if (!try_read_null()) fail("CBOR: expected null"); }

  QBUEM_INLINE double read_float() {
    need(1);
    const uint8_t ib = *p;
    if (__builtin_expect(ib == 0xfb, 1)) {       // double — the common encoding
      need(9); ++p; uint64_t b; ::std::memcpy(&b, p, 8); p += 8;
      b = __builtin_bswap64(b);
      double d; ::std::memcpy(&d, &b, 8); return d;
    }
    if (ib == 0xfa) {
      need(5); ++p; uint32_t b; ::std::memcpy(&b, p, 4); p += 4;
      b = __builtin_bswap32(b);
      float f; ::std::memcpy(&f, &b, 4); return static_cast<double>(f);
    }
    if (ib == 0xf9) {
      need(3); ++p; uint16_t h = static_cast<uint16_t>((uint16_t(p[0]) << 8) | p[1]);
      p += 2; return cbor_half_to_double(h);
    }
    // Lenient: accept an integer where a float is expected (cbor-x emits whole
    // numbers as ints), so {score: 3} decodes into a double field.
    uint8_t mt; uint64_t arg = read_head(mt);
    if (mt == 0) return static_cast<double>(arg);
    if (mt == 1) return -1.0 - static_cast<double>(arg);
    fail("CBOR: expected float or integer");
  }

  QBUEM_INLINE ::std::string_view read_text() {
    uint8_t mt; uint64_t n = read_head(mt);
    if (__builtin_expect(mt != 3, 0)) fail("CBOR: expected text string");
    need(static_cast<size_t>(n));
    const char *s = reinterpret_cast<const char *>(p);
    p += n;
    return ::std::string_view(s, static_cast<size_t>(n));
  }

  // Open an array/map. Returns the entry count, or kCborIndef for 0x9f/0xbf.
  QBUEM_INLINE size_t read_array_header() {
    need(1);
    if (__builtin_expect(*p == 0x9f, 0)) { ++p; return kCborIndef; }
    uint8_t mt; uint64_t n = read_head(mt);
    if (__builtin_expect(mt != 4, 0)) fail("CBOR: expected array");
    return static_cast<size_t>(n);
  }
  QBUEM_INLINE size_t read_map_header() {
    need(1);
    if (__builtin_expect(*p == 0xbf, 0)) { ++p; return kCborIndef; }
    uint8_t mt; uint64_t n = read_head(mt);
    if (__builtin_expect(mt != 5, 0)) fail("CBOR: expected map");
    return static_cast<size_t>(n);
  }
  // Non-destructive: is the next item a 1-byte-head text string whose bytes
  // equal `name` (a compile-time field name)? Powers the positional decode fast
  // path — it confirms the expected next key WITHOUT the hash + switch dispatch.
  // A long key (>= 24 B, 2-byte head) or any mismatch returns false, so the
  // caller falls back to the general hash loop. The compare is a FULL byte
  // compare, so it is itself a complete anti-spoof check, independent of the
  // hash. Does not advance p (the entry stays available for the slow path).
  template <std::size_t M>
  QBUEM_INLINE bool peek_key_eq(const char (&name)[M]) const {
    constexpr std::size_t L = M - 1; // field name length (excl. NUL)
    if constexpr (L == 0 || L >= 24) return false;
    if (static_cast<std::size_t>(end - p) < 1 + L) return false;
    if (static_cast<uint8_t>(p[0]) != static_cast<uint8_t>(0x60 | L)) return false;
    return __builtin_memcmp(p + 1, name, L) == 0;
  }
  // Advance past a confirmed 1-byte-head text key of length L (after a true
  // peek_key_eq — bounds already validated there).
  QBUEM_INLINE void skip_short_key(std::size_t L) { p += 1 + L; }

  // For indefinite items: true while more entries remain (i.e. not at break).
  QBUEM_INLINE bool peek_break() { need(1); return *p == 0xff; }
  void consume_break() {
    need(1);
    if (*p != 0xff) fail("CBOR: expected break");
    ++p;
  }
};

// Skip exactly one complete CBOR data item (used for unknown map keys and
// over-long fixed-size targets). Recursion is depth-bounded via CborDepthGuard.
inline void cbor_skip(CborReader &cr) {
  cr.need(1);
  const uint8_t ib = *cr.p;
  const uint8_t mt = static_cast<uint8_t>(ib >> 5);
  const uint8_t ai = ib & 31;
  if (ai == 31 && mt >= 2 && mt <= 5) { // indefinite array/map/byte/text string
    ++cr.p;
    CborDepthGuard g;
    while (!cr.peek_break()) {
      cbor_skip(cr);
      if (mt == 5) cbor_skip(cr); // map: skip the value too
    }
    cr.consume_break();
    return;
  }
  uint8_t m; uint64_t arg = cr.read_head(m);
  switch (m) {
    case 0: case 1: case 7: break; // int / float / simple — arg already consumed
    case 2: case 3:                // byte / text string payload
      cr.need(static_cast<size_t>(arg));
      cr.p += arg;
      break;
    case 4: { CborDepthGuard g; for (uint64_t i = 0; i < arg; ++i) cbor_skip(cr); break; }
    case 5: { CborDepthGuard g; for (uint64_t i = 0; i < arg; ++i) { cbor_skip(cr); cbor_skip(cr); } break; }
    default: cr.fail("CBOR: unsupported major type");
  }
}

template <typename T> void from_cbor(CborReader &cr, T &out);

// ADL hook generated by QBUEM_JSON_FIELDS (decodes a CBOR map into the struct).
template <typename T>
concept HasQbuemJsonReadCbor =
    requires(CborReader &cr, T &t) { qbuem_json_read_cbor(cr, t); };

template <typename T, size_t... I>
void from_cbor_tuple_(CborReader &cr, T &out, std::index_sequence<I...>) {
  (from_cbor(cr, std::get<I>(out)), ...);
}

template <typename T> void from_cbor(CborReader &cr, T &out) {
  if constexpr (std::is_same_v<T, std::nullptr_t>) {
    cr.read_null();
  } else if constexpr (JsonDetailBool<T>) {
    out = cr.read_bool();
  } else if constexpr (std::is_enum_v<T>) {
    if constexpr (JsonDetailStringEnum<T>) {
      T tmp{};
      if (!qbuem_enum_from_string(cr.read_text(), tmp))
        cr.fail("CBOR: unknown enum string");
      out = tmp;
    } else {
      std::underlying_type_t<T> u{};
      from_cbor(cr, u);
      out = static_cast<T>(u);
    }
  } else if constexpr (std::is_integral_v<T>) {
    uint8_t mt; uint64_t arg = cr.read_head(mt);
    if (mt == 0)      out = static_cast<T>(arg);               // unsigned: exact
    else if (mt == 1) out = static_cast<T>(-1 - static_cast<int64_t>(arg));
    else              cr.fail("CBOR: expected integer");
  } else if constexpr (std::is_floating_point_v<T>) {
    out = static_cast<T>(cr.read_float());
  } else if constexpr (std::is_same_v<T, std::string>) {
    out.assign(cr.read_text());
  } else if constexpr (JsonDetailOptional<T>) {
    if (cr.try_read_null()) { out = std::nullopt; return; }
    CborDepthGuard g;
    typename T::value_type inner{};
    from_cbor(cr, inner);
    out = std::move(inner);
  } else if constexpr (JsonDetailSeq<T> || JsonDetailSet<T>) {
    CborDepthGuard g;
    out.clear();
    const size_t n = cr.read_array_header();
    auto take = [&] {
      typename T::value_type item{};
      from_cbor(cr, item);
      if constexpr (JsonDetailSeq<T>) out.push_back(std::move(item));
      else                            out.insert(std::move(item));
    };
    if (n == kCborIndef) { while (!cr.peek_break()) take(); cr.consume_break(); }
    else {
      // Definite length is known — reserve up front to skip the growth reallocs.
      // Cap by the remaining bytes (every element is ≥ 1 byte) so a hostile huge
      // count can't drive a giant allocation.
      if constexpr (requires { out.reserve(n); }) {
        const size_t cap = static_cast<size_t>(cr.end - cr.p);
        out.reserve(n < cap ? n : cap);
      }
      for (size_t i = 0; i < n; ++i) take();
    }
  } else if constexpr (JsonDetailMap<T>) {
    CborDepthGuard g;
    out.clear();
    const size_t n = cr.read_map_header();
    auto take = [&] {
      std::string k(cr.read_text());
      typename T::mapped_type item{};
      from_cbor(cr, item);
      out.emplace(std::move(k), std::move(item));
    };
    if (n == kCborIndef) { while (!cr.peek_break()) take(); cr.consume_break(); }
    else { for (size_t i = 0; i < n; ++i) take(); }
  } else if constexpr (JsonDetailFixedArr<T>) {
    CborDepthGuard g;
    constexpr size_t N = std::tuple_size_v<T>;
    const size_t n = cr.read_array_header();
    if (n == kCborIndef) {
      size_t i = 0;
      while (!cr.peek_break()) {
        if (i < N) from_cbor(cr, out[i++]); else cbor_skip(cr);
      }
      cr.consume_break();
    } else {
      for (size_t i = 0; i < n; ++i) {
        if (i < N) from_cbor(cr, out[i]); else cbor_skip(cr);
      }
    }
  } else if constexpr (JsonDetailTuple<T>) {
    CborDepthGuard g;
    constexpr size_t N = std::tuple_size_v<T>;
    const size_t n = cr.read_array_header();
    from_cbor_tuple_(cr, out, std::make_index_sequence<N>{});
    // Drain any extra elements an oversized encoder may have written.
    if (n == kCborIndef) { while (!cr.peek_break()) cbor_skip(cr); cr.consume_break(); }
    else { for (size_t i = N; i < n; ++i) cbor_skip(cr); }
  } else if constexpr (HasQbuemJsonReadCbor<T>) {
    CborDepthGuard g;
    qbuem_json_read_cbor(cr, out); // nested struct (generated by the macro)
  } else if constexpr (ReflectableAggregate<T>) {
    // Macro-free aggregate: read a map and match each text key against the
    // reflected field names; unknown keys are skipped.
    CborDepthGuard g;
    const size_t n = cr.read_map_header();
    const bool indef = (n == kCborIndef);
    size_t i = 0;
    // Members in declaration order, up to the first that is not.
    const auto fields = refl::field_ptrs(out);
    [&]<size_t... I>(std::index_sequence<I...>) {
      auto step = [&]<size_t J>(std::integral_constant<size_t, J>) {
        if ((indef ? cr.peek_break() : i >= n) || !cr.peek_key_eq(ReflectedKey<T, J>::plain.c)) return false;
        cr.skip_short_key(ReflectedKey<T, J>::name.size());
        from_cbor(cr, *std::get<J>(fields));
        ++i;
        return true;
      };
      (void)(step(std::integral_constant<size_t, I>{}) && ...);
    }(std::make_index_sequence<refl::field_count<T>()>{});
    for (; indef ? !cr.peek_break() : (i < n); ++i) {
      const std::string_view key = cr.read_text();
      bool matched = false;
      refl::for_each_field(out, [&](std::string_view nm, auto &f) {
        if (!matched && nm == key) { matched = true; from_cbor(cr, f); }
      });
      if (!matched) cbor_skip(cr);
    }
    if (indef) cr.consume_break();
  } else {
    static_assert(sizeof(T) == 0,
                  "qbuem::cbor::decode / from_cbor: no deserialization for T. "
                  "Use QBUEM_JSON_FIELDS(Type, field...).");
  }
}

// Verify an incoming CBOR map key against a compile-time field name, AFTER its
// hash already matched the field's switch case. The hash is collision-prone, so
// a verify is mandatory (defends against an attacker routing a forged key into
// the wrong field). But for names ≤ 8 bytes, fast_key_hash IS the raw
// little-endian bytes, so "equal hash + equal length" already proves the bytes
// are identical — a single length compare is a *complete* defense and skips the
// memcmp on every field. Longer names (9+ bytes, where the hash folds/FNVs and
// can genuinely collide) fall back to a full byte compare.
template <std::size_t M>
QBUEM_INLINE bool cbor_key_matches(std::string_view key, const char (&name)[M]) {
  constexpr std::size_t L = M - 1; // exclude NUL
  if constexpr (L <= 8) return key.size() == L;
  else                  return key == std::string_view(name, L);
}

// Position of |name| in a registered field list.
template <size_t N>
consteval unsigned key_index_(const std::string_view (&names)[N], std::string_view name) {
  unsigned i = 0;
  while (names[i] != name) ++i;
  return i;
}

// ── Per-field helpers for QBUEM_JSON_FIELDS

// Finds members for from_qbuem_json. Fields usually arrive in declaration order,
// so each search starts after the last member matched in sequence. Every key
// before that point belongs to another field, hence the first of any duplicate
// keys still wins, as with Value::find.
class FieldCursor {
  const Value &obj_;

public:
  uint32_t next = 0; // tape index of the first unmatched key, 0 = start
  explicit FieldCursor(const Value &obj) noexcept : obj_(obj) {}
  template <typename Fn> void with(std::string_view key, Fn &&fn) {
    obj_.with_member_(key, next, fn);
  }
};

template <typename T>
inline void from_json_field(FieldCursor &cursor, std::string_view key, T &field) {
  cursor.with(key, [&](const Value &v) {
    if constexpr (is_specialization_of<T, std::optional>::value) {
      from_json(v, field);
    } else {
      if (!v.is_null())
        from_json(v, field);
    }
  });
}

template <typename T>
inline void from_json_field(const Value &obj, const char *key, T &field) {
  auto opt = obj.find(key);
  if (!opt)
    return;
  if constexpr (is_specialization_of<T, std::optional>::value) {
    from_json(*opt, field);
  } else {
    if (!opt->is_null())
      from_json(*opt, field);
  }
}

template <typename T>
inline void to_json_field(Value &obj, const char *key, const T &val) {
  obj.insert_json(key, to_json_str(val));
}

} // namespace detail

// ============================================================================
// QBUEM_FOR_EACH — variadic macro
// ============================================================================

#define QBUEM_DETAIL_EXPAND(x) x
#define QBUEM_DETAIL_CONCAT(a, b) a##b
#define QBUEM_DETAIL_CONCAT2(a, b) QBUEM_DETAIL_CONCAT(a, b)
// Strip one layer of parentheses: `QBUEM_DETAIL_UNPAREN (a, b)` → `a, b`. Lets a
// parenthesized macro argument carry internal commas (template parameter lists,
// multi-arg template-ids) through as a single argument.
#define QBUEM_DETAIL_UNPAREN(...) __VA_ARGS__

#define QBUEM_DETAIL_COUNT(...)                                                \
  QBUEM_DETAIL_EXPAND(QBUEM_DETAIL_COUNT_I(                                    \
      __VA_ARGS__, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, \
      17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0))
#define QBUEM_DETAIL_COUNT_I(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11,     \
                             _12, _13, _14, _15, _16, _17, _18, _19, _20, _21, \
                             _22, _23, _24, _25, _26, _27, _28, _29, _30, _31, \
                             _32, N, ...)                                      \
  N

#define QBUEM_DETAIL_FE_1(fn, a) fn(a)
#define QBUEM_DETAIL_FE_2(fn, a, ...) fn(a) QBUEM_DETAIL_FE_1(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_3(fn, a, ...) fn(a) QBUEM_DETAIL_FE_2(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_4(fn, a, ...) fn(a) QBUEM_DETAIL_FE_3(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_5(fn, a, ...) fn(a) QBUEM_DETAIL_FE_4(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_6(fn, a, ...) fn(a) QBUEM_DETAIL_FE_5(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_7(fn, a, ...) fn(a) QBUEM_DETAIL_FE_6(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_8(fn, a, ...) fn(a) QBUEM_DETAIL_FE_7(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_9(fn, a, ...) fn(a) QBUEM_DETAIL_FE_8(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_10(fn, a, ...) fn(a) QBUEM_DETAIL_FE_9(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_11(fn, a, ...) fn(a) QBUEM_DETAIL_FE_10(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_12(fn, a, ...) fn(a) QBUEM_DETAIL_FE_11(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_13(fn, a, ...) fn(a) QBUEM_DETAIL_FE_12(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_14(fn, a, ...) fn(a) QBUEM_DETAIL_FE_13(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_15(fn, a, ...) fn(a) QBUEM_DETAIL_FE_14(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_16(fn, a, ...) fn(a) QBUEM_DETAIL_FE_15(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_17(fn, a, ...) fn(a) QBUEM_DETAIL_FE_16(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_18(fn, a, ...) fn(a) QBUEM_DETAIL_FE_17(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_19(fn, a, ...) fn(a) QBUEM_DETAIL_FE_18(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_20(fn, a, ...) fn(a) QBUEM_DETAIL_FE_19(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_21(fn, a, ...) fn(a) QBUEM_DETAIL_FE_20(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_22(fn, a, ...) fn(a) QBUEM_DETAIL_FE_21(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_23(fn, a, ...) fn(a) QBUEM_DETAIL_FE_22(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_24(fn, a, ...) fn(a) QBUEM_DETAIL_FE_23(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_25(fn, a, ...) fn(a) QBUEM_DETAIL_FE_24(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_26(fn, a, ...) fn(a) QBUEM_DETAIL_FE_25(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_27(fn, a, ...) fn(a) QBUEM_DETAIL_FE_26(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_28(fn, a, ...) fn(a) QBUEM_DETAIL_FE_27(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_29(fn, a, ...) fn(a) QBUEM_DETAIL_FE_28(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_30(fn, a, ...) fn(a) QBUEM_DETAIL_FE_29(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_31(fn, a, ...) fn(a) QBUEM_DETAIL_FE_30(fn, __VA_ARGS__)
#define QBUEM_DETAIL_FE_32(fn, a, ...) fn(a) QBUEM_DETAIL_FE_31(fn, __VA_ARGS__)

#define QBUEM_FOR_EACH(fn, ...)                                                \
  QBUEM_DETAIL_EXPAND(QBUEM_DETAIL_CONCAT2(                                    \
      QBUEM_DETAIL_FE_, QBUEM_DETAIL_COUNT(__VA_ARGS__))(fn, __VA_ARGS__))

// ── Field spec normalization (rename) ────────────────────────────────────────
// A field listed in QBUEM_JSON_FIELDS may be either a bare member name, which
// uses its own identifier as the JSON/CBOR key, or `(member, "jsonKey")` to map
// it to a different wire key (rename — e.g. snake_case C++ ↔ camelCase JSON, or a
// reserved word).  The two helpers below extract the C++ member token and the
// key string-literal from either form.  Skipping a field needs no syntax: omit
// it from the list and it is neither serialized nor read.
//
//   QBUEM_FIELD_CPP(score)            → score        QBUEM_FIELD_KEY(score)            → "score"
//   QBUEM_FIELD_CPP((score, "pts"))   → score        QBUEM_FIELD_KEY((score, "pts"))   → "pts"
#define QBUEM_DETAIL_FIELD_FST(a, ...) a
#define QBUEM_DETAIL_FIELD_SND(a, b) b
// QBUEM_DETAIL_IS_PAREN(x): 1 if x is parenthesized, else 0.
#define QBUEM_DETAIL_CHECK_N(x, n, ...) n
#define QBUEM_DETAIL_CHECK(...) QBUEM_DETAIL_EXPAND(QBUEM_DETAIL_CHECK_N(__VA_ARGS__, 0,))
#define QBUEM_DETAIL_PROBE_PAREN(...) ~, 1,
#define QBUEM_DETAIL_IS_PAREN(x) QBUEM_DETAIL_CHECK(QBUEM_DETAIL_PROBE_PAREN x)
#define QBUEM_DETAIL_IIF(cond) QBUEM_DETAIL_CONCAT2(QBUEM_DETAIL_IIF_, cond)
#define QBUEM_DETAIL_IIF_0(t, f) f
#define QBUEM_DETAIL_IIF_1(t, f) t

#define QBUEM_FIELD_CPP(F)                                                     \
  QBUEM_DETAIL_IIF(QBUEM_DETAIL_IS_PAREN(F))                                   \
  (QBUEM_FIELD_CPP_P, QBUEM_FIELD_CPP_B)(F)
#define QBUEM_FIELD_CPP_B(n) n
#define QBUEM_FIELD_CPP_P(t) QBUEM_DETAIL_FIELD_FST t

#define QBUEM_FIELD_KEY(F)                                                     \
  QBUEM_DETAIL_IIF(QBUEM_DETAIL_IS_PAREN(F))                                   \
  (QBUEM_FIELD_KEY_P, QBUEM_FIELD_KEY_B)(F)
#define QBUEM_FIELD_KEY_B(n) #n
#define QBUEM_FIELD_KEY_P(t) QBUEM_DETAIL_FIELD_SND t

// ============================================================================
// QBUEM_JSON_FIELDS — one-line struct serialization/deserialization
// ============================================================================

#define QBUEM_JSON_DETAIL_READ(f)                                              \
  ::qbuem::json::detail::from_json_field(_bj_c, QBUEM_FIELD_KEY(f),            \
                                         obj.QBUEM_FIELD_CPP(f));
#define QBUEM_JSON_DETAIL_WRITE(f)                                             \
  ::qbuem::json::detail::to_json_field(v, QBUEM_FIELD_KEY(f),                  \
                                       obj.QBUEM_FIELD_CPP(f));
#define QBUEM_JSON_DETAIL_PULSE(f)                                             \
  case ::qbuem::json::detail::fast_key_hash_ce(QBUEM_FIELD_KEY(f)):            \
    /* Verify the actual key bytes — the hash is collision-prone, so without  \
       this an untrusted key could be routed into the wrong field (spoofing / \
       type confusion).  One short compare per object key. */                 \
    if (::qbuem::json::detail::key_matches_hash_(_key, QBUEM_FIELD_KEY(f)))    \
      ::qbuem::json::detail::from_json_direct(p, end, obj.QBUEM_FIELD_CPP(f)); \
    else                                                                       \
      ::qbuem::json::detail::skip_direct(p, end);                              \
    break;

// One step of the declared-order fast path: "key": compared as a constant, then
// the value. A field that is absent just falls through to the next one.
#define QBUEM_JSON_DETAIL_ORDERED(f)                                           \
  {                                                                            \
    static constexpr char _bj_k[] = "\"" QBUEM_FIELD_KEY(f) "\":";             \
    if (::qbuem::json::detail::ordered_key_(p, end, _bj_k)) {                  \
      ::qbuem::json::detail::from_json_direct(p, end, obj.QBUEM_FIELD_CPP(f)); \
      if (!::qbuem::json::detail::ordered_next_(p, end)) return;               \
    }                                                                          \
  }

#define QBUEM_JSON_DETAIL_DIRECT_TYPE(f)                                        \
  &&_f(::std::type_identity<decltype(::std::declval<_T &>().QBUEM_FIELD_CPP(f))>{})
#define QBUEM_JSON_DETAIL_DIRECT_NAME(f) ::std::string_view(QBUEM_FIELD_KEY(f)),
#define QBUEM_JSON_DETAIL_DIRECT_ORDERED(f)                                     \
  {                                                                            \
    static constexpr char _bj_k[] = "\"" QBUEM_FIELD_KEY(f) "\":";             \
    if (_r.key_is(p, _bj_k)) {                                                 \
      constexpr unsigned _bj_i =                                               \
          ::qbuem::json::detail::key_index_(_bj_names, QBUEM_FIELD_KEY(f));    \
      if (!(p = _r.field(p + sizeof(_bj_k) - 1, obj.QBUEM_FIELD_CPP(f))))      \
        return nullptr;                                                        \
      _seen |= ::std::uint64_t(1) << _bj_i;                                    \
      p = _r.space(p);                                                         \
      if (*p != ',') return _r.close_object(p);                                \
      p = _r.space(p + 1);                                                     \
    }                                                                          \
  }
#define QBUEM_JSON_DETAIL_DIRECT_CASE(f)                                        \
  case ::qbuem::json::detail::fast_key_hash_ce(QBUEM_FIELD_KEY(f)): {          \
    constexpr unsigned _bj_i =                                                 \
        ::qbuem::json::detail::key_index_(_bj_names, QBUEM_FIELD_KEY(f));      \
    if (!::qbuem::json::detail::key_matches_hash_(_key, QBUEM_FIELD_KEY(f)))   \
      p = _r.skip(p);                                                          \
    else if (!_r.first(_seen, _bj_i))                                          \
      return nullptr;                                                          \
    else                                                                       \
      p = _r.field(p, obj.QBUEM_FIELD_CPP(f));                                 \
    break;                                                                     \
  }

// Body of the DirectReader hook: fields in declaration order first, then a
// switch on the key hash for whatever is left. Returns the byte after '}'.
#define QBUEM_JSON_DETAIL_DIRECT_BODY(...)                                      \
  static constexpr ::std::string_view _bj_names[] = {                          \
      QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_DIRECT_NAME, __VA_ARGS__)};             \
  ::std::uint64_t _seen = 0;                                                   \
  QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_DIRECT_ORDERED, __VA_ARGS__)                \
  for (;;) {                                                                   \
    ::std::string_view _key;                                                   \
    if (!(p = _r.key(p, _key))) return nullptr;                                \
    switch (::qbuem::json::detail::fast_key_hash(_key)) {                      \
      QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_DIRECT_CASE, __VA_ARGS__)               \
    default:                                                                   \
      p = _r.skip(p);                                                          \
      break;                                                                   \
    }                                                                          \
    if (!p) return nullptr;                                                    \
    p = _r.space(p);                                                           \
    if (*p != ',') return _r.close_object(p);                                  \
    p = _r.space(p + 1);                                                       \
  }

// QBUEM_JSON_DETAIL_APPEND_FW — FastWriter path: zero std::string overhead
#define QBUEM_JSON_DETAIL_APPEND_FW(f)                                         \
  {                                                                            \
    static constexpr char _bj_kf[] = "\"" QBUEM_FIELD_KEY(f) "\":";           \
    ::qbuem::json::detail::append_field_(_bj_fw, _bj_kf,                       \
                                         obj.QBUEM_FIELD_CPP(f));              \
  }

// QBUEM_JSON_DETAIL_APPEND_CBOR — one CBOR map entry: text key + value
#define QBUEM_JSON_DETAIL_APPEND_CBOR(f)                                       \
  {                                                                            \
    static constexpr auto _bck =                                              \
        ::qbuem::json::detail::make_cbor_key(QBUEM_FIELD_KEY(f));              \
    ::qbuem::json::detail::json_write(_bj_w, _bck.data(), _bck.size());        \
  }                                                                            \
  ::qbuem::json::detail::append_cbor(_bj_w, obj.QBUEM_FIELD_CPP(f));

// QBUEM_JSON_DETAIL_CBOR_READ — one switch case routing a CBOR map key to its
// field.  The hash is collision-prone, so the key bytes are verified before the
// field is filled (same spoofing defence as the JSON nexus_pulse path); an
// unmatched key has its value skipped wholesale.
#define QBUEM_JSON_DETAIL_CBOR_READ(f)                                         \
  case ::qbuem::json::detail::fast_key_hash_ce(QBUEM_FIELD_KEY(f)):            \
    if (::qbuem::json::detail::cbor_key_matches(_key, QBUEM_FIELD_KEY(f)))     \
      ::qbuem::json::detail::from_cbor(_cr, obj.QBUEM_FIELD_CPP(f));           \
    else                                                                       \
      ::qbuem::json::detail::cbor_skip(_cr);                                   \
    break;

// QBUEM_JSON_DETAIL_CBOR_FAST — one step of the positional fast path. While the
// map's keys arrive in struct-declaration order (the common case — our own
// encoder, and most others, preserve field order), each field is confirmed with
// a single non-destructive byte compare and decoded directly: no hash, no switch
// indirect branch, no separate verify. The first key that does NOT match the
// expected field flips _bfast off, leaving that (and every later) entry to the
// general hash-dispatch loop below — so reordered / foreign / partial maps stay
// correct, just without the fast path.
#define QBUEM_JSON_DETAIL_CBOR_FAST(f)                                         \
  if (_bfast && (_bindef ? !_cr.peek_break() : (_bi < _bn)) &&                 \
      _cr.peek_key_eq(QBUEM_FIELD_KEY(f))) {                                   \
    _cr.skip_short_key(sizeof(QBUEM_FIELD_KEY(f)) - 1);                        \
    ::qbuem::json::detail::from_cbor(_cr, obj.QBUEM_FIELD_CPP(f));             \
    ++_bi;                                                                     \
  } else {                                                                     \
    _bfast = false;                                                           \
  }

#define QBUEM_JSON_FIELDS(Type, ...)                                           \
  template <typename _F, typename _T = Type>                                   \
  consteval bool qbuem_json_direct_types_(const Type *, _F _f) {               \
    return true QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_DIRECT_TYPE, __VA_ARGS__);    \
  }                                                                            \
  template <typename _R>                                                       \
  const char *qbuem_json_read_direct_(_R &_r, const char *p, Type &obj) {      \
    QBUEM_JSON_DETAIL_DIRECT_BODY(__VA_ARGS__)                                 \
  }                                                                            \
  /* Fast dispatch on pre-computed key hash — primary hot path */              \
  inline void nexus_pulse_h(uint64_t _h, ::std::string_view _key,             \
                            const char *&p, const char *end, Type &obj) {      \
    switch (_h) {                                                              \
      QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_PULSE, __VA_ARGS__)                     \
    default:                                                                   \
      ::qbuem::json::detail::skip_direct(p, end);                              \
      break;                                                                   \
    }                                                                          \
  }                                                                            \
  inline void nexus_fill_ordered_(const char *&p, const char *end, Type &obj) {\
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_ORDERED, __VA_ARGS__)                     \
  }                                                                            \
  /* Backward-compat wrapper: hashes the key then dispatches via nexus_pulse_h */\
  inline void nexus_pulse(::std::string_view key, const char *&p,              \
                          const char *end, Type &obj) {                        \
    nexus_pulse_h(::qbuem::json::detail::fast_key_hash(key), key, p, end,     \
                  obj);                                                        \
  }                                                                            \
  inline void from_qbuem_json(const ::qbuem::json::Value &v, Type &obj) {      \
    ::qbuem::json::detail::FieldCursor _bj_c(v);                               \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_READ, __VA_ARGS__)                        \
  }                                                                            \
  inline void to_qbuem_json(::qbuem::json::Value &v, const Type &obj) {        \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_WRITE, __VA_ARGS__)                       \
  }                                                                            \
  /* FastWriter serialization — zero std::string overhead */                   \
  inline void qbuem_json_append_fw(::qbuem::json::detail::FastWriter &_bj_fw, \
                                   const Type &obj) {                          \
    _bj_fw.put('{');                                                           \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_APPEND_FW, __VA_ARGS__)                   \
    _bj_fw.set_last('}');                                                      \
  }                                                                            \
  inline void qbuem_json_append_fw(std::string &_bj_s, const Type &obj) {     \
    ::qbuem::json::detail::FastWriter _bj_fw(_bj_s);  /* uses spare cap */    \
    qbuem_json_append_fw(_bj_fw, obj);                                         \
  }                                                                            \
  inline void append_qbuem_json(std::string &out, const Type &obj) {           \
    qbuem_json_append_fw(out, obj);                                            \
  }                                                                            \
  /* CBOR serialization — DEFINITE-length map of the registered fields. The   \
     field count is known at compile time, so a definite header (0xA0|N for    \
     N<24, one byte) beats an indefinite map (0xBF … 0xFF): it drops the        \
     trailing break byte and lets the decoder run a counted loop instead of a   \
     per-entry break check. Decoders still accept either form. */              \
  template <typename _W>                                                       \
  inline void qbuem_json_append_cbor(_W &_bj_w, const Type &obj) {             \
    ::qbuem::json::detail::cbor_head(                                          \
        _bj_w, 5, QBUEM_DETAIL_COUNT(__VA_ARGS__)); /* map(N) */              \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_APPEND_CBOR, __VA_ARGS__)                  \
  }                                                                            \
  /* CBOR deserialization — reads a map (definite or indefinite), dispatching  \
     each text key to its field; unknown keys are skipped.  Templated on the    \
     reader (always CborReader) purely so it is instantiated lazily — only      \
     structs actually decoded pay the from_cbor type-check, matching the        \
     append_cbor template above. */                                            \
  template <typename _R>                                                       \
  inline void qbuem_json_read_cbor(_R &_cr, Type &obj) {                        \
    const ::std::size_t _bn = _cr.read_map_header();                           \
    const bool _bindef = (_bn == ::qbuem::json::detail::kCborIndef);           \
    ::std::size_t _bi = 0;                                                      \
    bool _bfast = true;                                                        \
    /* Positional fast path: consume the in-order prefix with direct key       \
       compares (no hash / switch); bails to the loop below on first mismatch. */\
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_CBOR_FAST, __VA_ARGS__)                    \
    (void)_bfast;                                                              \
    /* General path: remaining entries (reordered / unknown / foreign maps). */\
    for (; _bindef ? !_cr.peek_break() : (_bi < _bn); ++_bi) {                  \
      const ::std::string_view _key = _cr.read_text();                         \
      switch (::qbuem::json::detail::fast_key_hash(_key)) {                     \
        QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_CBOR_READ, __VA_ARGS__)                \
      default:                                                                  \
        ::qbuem::json::detail::cbor_skip(_cr);                                  \
        break;                                                                  \
      }                                                                         \
    }                                                                          \
    if (_bindef) _cr.consume_break();                                          \
  }

// ============================================================================
// QBUEM_JSON_FIELDS_TPL — register a CLASS TEMPLATE once for ALL instantiations
// ============================================================================
//
// Same ADL surface as QBUEM_JSON_FIELDS (DOM read/write, Nexus fuse, FastWriter,
// CBOR encode/decode), but emitted as function TEMPLATES so ADL resolves them
// for any instantiation — no need to register each concrete type. Pass the
// template-parameter list and the dependent type each WRAPPED IN PARENTHESES (so
// their internal commas survive as one macro argument), then the field names:
//
//   template <typename T> struct Box { T v; int tag; };
//   QBUEM_JSON_FIELDS_TPL((typename T), (Box<T>), v, tag)
//
//   template <typename A, typename B> struct Pair { A a; B b; };
//   QBUEM_JSON_FIELDS_TPL((typename A, typename B), (Pair<A, B>), a, b)
//
// Must be invoked at namespace scope in the same namespace as the template (ADL).
// Do NOT also register a concrete instantiation of the same template with
// QBUEM_JSON_FIELDS — the two would be an ambiguous overload set.
//
// NB: this mirrors QBUEM_JSON_FIELDS function-for-function (only the template
// heads and the type spelling differ — every per-field detail macro is shared).
// Keep the two in sync if the generated function set changes.
#define QBUEM_JSON_FIELDS_TPL(TParams, Type, ...)                              \
  template <QBUEM_DETAIL_UNPAREN TParams, typename _F,                         \
            typename _T = QBUEM_DETAIL_UNPAREN Type>                           \
  consteval bool qbuem_json_direct_types_(const QBUEM_DETAIL_UNPAREN Type *,   \
                                          _F _f) {                             \
    return true QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_DIRECT_TYPE, __VA_ARGS__);    \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams, typename _R>                         \
  const char *qbuem_json_read_direct_(_R &_r, const char *p,                   \
                                      QBUEM_DETAIL_UNPAREN Type &obj) {        \
    QBUEM_JSON_DETAIL_DIRECT_BODY(__VA_ARGS__)                                 \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void nexus_pulse_h(uint64_t _h, ::std::string_view _key,             \
                            const char *&p, const char *end,                  \
                            QBUEM_DETAIL_UNPAREN Type &obj) {                  \
    switch (_h) {                                                              \
      QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_PULSE, __VA_ARGS__)                     \
    default:                                                                   \
      ::qbuem::json::detail::skip_direct(p, end);                              \
      break;                                                                   \
    }                                                                          \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void nexus_fill_ordered_(const char *&p, const char *end,             \
                                  QBUEM_DETAIL_UNPAREN Type &obj) {            \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_ORDERED, __VA_ARGS__)                     \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void nexus_pulse(::std::string_view key, const char *&p,              \
                          const char *end, QBUEM_DETAIL_UNPAREN Type &obj) {   \
    nexus_pulse_h(::qbuem::json::detail::fast_key_hash(key), key, p, end,      \
                  obj);                                                        \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void from_qbuem_json(const ::qbuem::json::Value &v,                   \
                              QBUEM_DETAIL_UNPAREN Type &obj) {                \
    ::qbuem::json::detail::FieldCursor _bj_c(v);                               \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_READ, __VA_ARGS__)                        \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void to_qbuem_json(::qbuem::json::Value &v,                           \
                            const QBUEM_DETAIL_UNPAREN Type &obj) {            \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_WRITE, __VA_ARGS__)                       \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void qbuem_json_append_fw(::qbuem::json::detail::FastWriter &_bj_fw,  \
                                   const QBUEM_DETAIL_UNPAREN Type &obj) {     \
    _bj_fw.put('{');                                                           \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_APPEND_FW, __VA_ARGS__)                   \
    _bj_fw.set_last('}');                                                      \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void qbuem_json_append_fw(std::string &_bj_s,                        \
                                   const QBUEM_DETAIL_UNPAREN Type &obj) {     \
    ::qbuem::json::detail::FastWriter _bj_fw(_bj_s);                           \
    qbuem_json_append_fw(_bj_fw, obj);                                         \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams>                                      \
  inline void append_qbuem_json(std::string &out,                             \
                                const QBUEM_DETAIL_UNPAREN Type &obj) {        \
    qbuem_json_append_fw(out, obj);                                            \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams, typename _W>                         \
  inline void qbuem_json_append_cbor(_W &_bj_w,                               \
                                     const QBUEM_DETAIL_UNPAREN Type &obj) {   \
    ::qbuem::json::detail::cbor_head(                                          \
        _bj_w, 5, QBUEM_DETAIL_COUNT(__VA_ARGS__)); /* map(N) */              \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_APPEND_CBOR, __VA_ARGS__)                  \
  }                                                                            \
  template <QBUEM_DETAIL_UNPAREN TParams, typename _R>                         \
  inline void qbuem_json_read_cbor(_R &_cr, QBUEM_DETAIL_UNPAREN Type &obj) {  \
    const ::std::size_t _bn = _cr.read_map_header();                           \
    const bool _bindef = (_bn == ::qbuem::json::detail::kCborIndef);           \
    ::std::size_t _bi = 0;                                                      \
    bool _bfast = true;                                                        \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_CBOR_FAST, __VA_ARGS__)                    \
    (void)_bfast;                                                              \
    for (; _bindef ? !_cr.peek_break() : (_bi < _bn); ++_bi) {                  \
      const ::std::string_view _key = _cr.read_text();                         \
      switch (::qbuem::json::detail::fast_key_hash(_key)) {                     \
        QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_CBOR_READ, __VA_ARGS__)                \
      default:                                                                  \
        ::qbuem::json::detail::cbor_skip(_cr);                                  \
        break;                                                                  \
      }                                                                         \
    }                                                                          \
    if (_bindef) _cr.consume_break();                                          \
  }

// ============================================================================
// QBUEM_JSON_ENUM — serialize an enum as its value name (string) everywhere
// ============================================================================
//
// Without this, an enum serializes as its underlying integer (works out of the
// box). With it, the enum round-trips as the value name across every engine
// (DOM, fuse, CBOR). Invoke at the enum's namespace scope (ADL), like
// QBUEM_JSON_FIELDS:
//
//   enum class Color { Red, Green, Blue };
//   QBUEM_JSON_ENUM(Color, Red, Green, Blue)
//
// Unknown strings: on read they leave the field unchanged (DOM) / throw
// (CBOR / strict fuse). Names are the C++ enumerator identifiers; for custom
// wire strings, write the two hooks by hand (qbuem_enum_to_string /
// qbuem_enum_from_string).
#define QBUEM_JSON_DETAIL_ENUM_TO(A)   case _qb_enum_t::A: return #A;
#define QBUEM_JSON_DETAIL_ENUM_FROM(A)                                         \
  if (_qb_s == ::std::string_view(#A)) { _qb_e = _qb_enum_t::A; return true; }

#define QBUEM_JSON_ENUM(EnumType, ...)                                         \
  inline ::std::string_view qbuem_enum_to_string(EnumType _qb_v) noexcept {    \
    using _qb_enum_t = EnumType;                                              \
    switch (_qb_v) {                                                          \
      QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_ENUM_TO, __VA_ARGS__)                   \
    }                                                                          \
    return {};                                                                \
  }                                                                            \
  inline bool qbuem_enum_from_string(::std::string_view _qb_s,                 \
                                     EnumType &_qb_e) noexcept {               \
    using _qb_enum_t = EnumType;                                              \
    QBUEM_FOR_EACH(QBUEM_JSON_DETAIL_ENUM_FROM, __VA_ARGS__)                   \
    return false;                                                              \
  }


} // namespace json
} // namespace qbuem

// ── C++20 ranges support ────────────────────────────────────────────────────
namespace std::ranges {
template <>
inline constexpr bool enable_borrowed_range<qbuem::json::Value::ObjectRange> =
    true;

template <>
inline constexpr bool enable_borrowed_range<qbuem::json::Value::ArrayRange> =
    true;
} // namespace std::ranges

namespace qbuem {

// ---------------------------------------------------------------------------
// Tier 1 — qbuem::core
// ---------------------------------------------------------------------------
namespace core {
using TapeNodeType = json::TapeNodeType;
using TapeNode = json::TapeNode;
using TapeArena = json::TapeArena;
using Stage1Index = json::Stage1Index;
using Parser = json::Parser;
} // namespace core

// ---------------------------------------------------------------------------
// Tier 3 — qbuem:: public facade
// ---------------------------------------------------------------------------

using Document = json::DocumentView;
using Value = json::Value;
using SafeValue = json::SafeValue;
using parse_error = json::parse_error; // thrown by parse*/read/fuse; offset()/line()/column()

// format_error(e, source) — render a parse_error against its original source as a
// human-readable, multi-line message: the failing line plus a caret under the
// column. `source` must be the same buffer that was parsed; if the error carries
// no line info (e.g. a binary/CBOR error) or `source` is empty, returns e.what().
//
//   try { qbuem::read<T>(json); }
//   catch (const qbuem::parse_error& e) { std::cerr << qbuem::format_error(e, json) << '\n'; }
//
//   Invalid JSON at line 3 column 14 (byte 42)
//     "score": 3.5.7,
//                ^
inline ::std::string format_error(const parse_error &e,
                                  ::std::string_view source) {
  ::std::string out = e.what();
  const ::std::size_t line = e.line();
  if (line == 0 || source.empty()) return out; // no positional context

  // Locate the [start, stop) byte range of the offending line.
  ::std::size_t start = 0;
  for (::std::size_t cur = 1; cur < line; ++cur) {
    const ::std::size_t nl = source.find('\n', start);
    if (nl == ::std::string_view::npos) { start = source.size(); break; }
    start = nl + 1;
  }
  ::std::size_t stop = source.find('\n', start);
  if (stop == ::std::string_view::npos) stop = source.size();
  if (stop > start && source[stop - 1] == '\r') --stop; // trim CR of CRLF
  ::std::string_view text = source.substr(start, stop - start);

  // 0-based caret column within the line; clamp into the (possibly windowed) line.
  ::std::size_t caret = e.column() ? e.column() - 1 : 0;

  // Window very long lines so a minified blob doesn't dump everything: keep ~100
  // bytes around the caret, marking elision with a leading "…".
  constexpr ::std::size_t kWindow = 100;
  ::std::string prefix;
  if (text.size() > kWindow && caret > 40) {
    const ::std::size_t from = caret - 40;
    text = text.substr(from, kWindow);
    caret -= from;
    prefix = "…";
  } else if (text.size() > kWindow) {
    text = text.substr(0, kWindow);
  }
  if (caret > text.size()) caret = text.size();

  out += '\n';
  out += "  ";
  out += prefix;
  out.append(text.data(), text.size());
  out += "\n  ";
  out.append(prefix.size() + caret, ' ');
  out += '^';
  return out;
}

namespace rfc8259 = json::rfc8259;

// ── parse* lifetime contract ────────────────────────────────────────────────
// parse/parse_reuse/parse_strict are ZERO-COPY: the returned Value (and the
// Document) holds a non-owning view of `json`.  The input buffer MUST outlive
// the Document and every Value derived from it — nothing is copied.  To make
// the most common misuse a COMPILE error instead of a silent use-after-free,
// the rvalue-`std::string` overloads are deleted, so e.g.
//   auto v = qbuem::parse(doc, get_config_json());   // ERROR: deleted overload
// will not compile.  Pass an lvalue you keep alive (or a string literal), e.g.
//   std::string text = get_config_json();  auto v = qbuem::parse(doc, text);
// If you need an owning value, use read<T>()/fuse<T>() (they copy into T).
//
// Thread-safety / aliasing:
//   • A Document owns mutable parse state; one Document is single-threaded.  Do
//     NOT parse into, mutate, or destroy the same Document from two threads.
//   • Every Value/SafeValue from a Document ALIASES that Document's tape and the
//     input buffer — they are lightweight handles, not copies.  After a read-only
//     parse you MAY hand those handles to multiple threads that only READ
//     concurrently, dump() included, also if it was edited before the threads
//     started (tests/test_threads.cpp checks this with ThreadSanitizer).  As soon as
//     ANY thread mutates (insert/erase/operator[]=/merge_patch) or re-parses the
//     Document, all concurrent access must stop — mutation rewrites shared state.
//   • Distinct Documents share nothing and are fully independent across threads.
inline Value parse(Document &doc, ::std::string_view json) {
  return json::parse_reuse(doc, json);
}
inline Value parse(Document &doc, const char *json) {
  return json::parse_reuse(doc, ::std::string_view(json));
}
Value parse(Document &, const ::std::string &&) = delete;

inline Value parse_reuse(Document &doc, ::std::string_view json) {
  return json::parse_reuse(doc, json);
}
inline Value parse_reuse(Document &doc, const char *json) {
  return json::parse_reuse(doc, ::std::string_view(json));
}
Value parse_reuse(Document &, const ::std::string &&) = delete;

// parse_relaxed — best effort for input that is not quite JSON: trailing or missing
// commas, a key without a value (reads as null), malformed UTF-8 passed through.
using json::parse_relaxed;

inline Value parse_strict(Document &doc, ::std::string_view json) {
  return json::rfc8259::parse_strict(doc, json);
}
inline Value parse_strict(Document &doc, const char *json) {
  return parse_strict(doc, ::std::string_view(json));
}
Value parse_strict(Document &, const ::std::string &&) = delete;

namespace json::detail {

QBUEM_INLINE void ws(const char *&p, const char *end) noexcept {
  // Fast-path for compact JSON (no whitespace between tokens — by far the common case)
  if (p >= end || (unsigned char)*p > 32) [[likely]] return;
  do { ++p; } while (p < end && (unsigned char)*p <= 32);
}

// Second half of the key match, after the hashes compared equal. Keys of up to 8
// bytes ARE their hash, so equal lengths settle it; longer ones compare bytes.
template <size_t N>
QBUEM_INLINE bool key_matches_hash_(std::string_view key, const char (&name)[N]) noexcept {
  constexpr size_t len = N - 1;
  if (key.size() != len) return false;
  if constexpr (len <= 8) return true;
  else return std::memcmp(key.data(), name, len) == 0;
}

// |quoted| is the literal "key": including quotes and colon. On a match p moves
// past it; otherwise p is unchanged (apart from whitespace) and the generic key
// reader takes over, so spacing or escapes in keys only cost the fast path.
template <size_t N>
QBUEM_INLINE bool ordered_key_(const char *&p, const char *end,
                               const char (&quoted)[N]) noexcept {
  constexpr size_t len = N - 1;
  if (p < end && (unsigned char)*p <= 32) ws(p, end);
  if (static_cast<size_t>(end - p) < len || std::memcmp(p, quoted, len) != 0)
    return false;
  p += len;
  return true;
}
QBUEM_INLINE bool ordered_next_(const char *&p, const char *end) noexcept {
  if (p < end && (unsigned char)*p <= 32) ws(p, end);
  if (p >= end || *p != ',') return false;
  ++p;
  return true;
}

struct NexusScanner {
  const char *p;
  const char *end;
  const char *begin = nullptr; // optional: set by fuse()/fuse_strict() for offset reporting
  // Raw bytes of the most recent key scanned by read_key_h(); used to verify
  // the hash-dispatch match against the actual field name (the hash alone is
  // collision-prone, which would let an attacker route an untrusted key into
  // the wrong struct field — field spoofing / type confusion).
  std::string_view last_key_{};

  QBUEM_INLINE void ws() noexcept { detail::ws(p, end); }

  // ── read_key: backward-compat, returns string_view ─────────────────────────
  QBUEM_INLINE std::string_view read_key() noexcept {
    ws();
    if (p >= end || *p != '"') [[unlikely]] return {};
    const char *start = ++p;
    // SIMD fast scan (16 bytes/iter)
#if defined(QBUEM_ARCH_X86_64)
    while (p + 16 <= end) {
      __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
      int mask = _mm_movemask_epi8(_mm_or_si128(
          _mm_cmpeq_epi8(v, _mm_set1_epi8('"')),
          _mm_cmpeq_epi8(v, _mm_set1_epi8('\\'))));
      if (!mask) { p += 16; continue; }
      p += __builtin_ctz(mask); break;
    }
#elif QBUEM_HAS_NEON
    while (p + 16 <= end) {
      uint8x16_t v    = vld1q_u8(reinterpret_cast<const uint8_t *>(p));
      uint8x16_t need = vorrq_u8(vceqq_u8(v, vdupq_n_u8('"')),
                                 vceqq_u8(v, vdupq_n_u8('\\')));
      uint64_t lo = vgetq_lane_u64(vreinterpretq_u64_u8(need), 0);
      uint64_t hi = vgetq_lane_u64(vreinterpretq_u64_u8(need), 1);
      if (!(lo | hi)) { p += 16; continue; }
      p += lo ? (__builtin_ctzll(lo) >> 3) : (8 + (__builtin_ctzll(hi) >> 3));
      break;
    }
#endif
    // SWAR-8 for remaining bytes
    while (p + 8 <= end) {
      uint64_t w; std::memcpy(&w, p, 8);
      uint64_t qm = w ^ 0x2222222222222222ULL;
      uint64_t mq = (qm - 0x0101010101010101ULL) & ~qm & 0x8080808080808080ULL;
      uint64_t bm = w ^ 0x5c5c5c5c5c5c5c5cULL;
      uint64_t mb = (bm - 0x0101010101010101ULL) & ~bm & 0x8080808080808080ULL;
      if ((mq | mb) == 0) { p += 8; continue; }
      break;
    }
    while (p < end && *p != '"') {
      if (*p == '\\') [[unlikely]] {
        if (p + 1 < end) [[likely]] p += 2;
        else { p = end; break; }
      } else {
        ++p;
      }
    }
    std::string_view key(start, static_cast<size_t>(p - start));
    if (p < end) ++p;
    if (p < end && (unsigned char)*p <= 32) [[unlikely]] ws();
    if (p < end && *p == ':') [[likely]] ++p;
    return key;
  }

  // ── read_key_h: scan key AND compute fast_key_hash in one pass ─────────────
  // For keys ≤8 bytes with no escape sequences (the overwhelming common case for
  // struct fields), the hash falls out of the SWAR termination word — zero extra
  // work vs the existing scan.
  QBUEM_INLINE uint64_t read_key_h() noexcept {
    if (p < end && (unsigned char)*p <= 32) [[unlikely]] ws();
    if (p >= end || *p != '"') [[unlikely]] return 0;
    const char *start = ++p;

    // ── Hot path: key ≤8 bytes, no escape ──────────────────────────────────
    if (p + 8 <= end) [[likely]] {
      uint64_t w; std::memcpy(&w, p, 8);
      uint64_t qm = w ^ 0x2222222222222222ULL;
      uint64_t mq = (qm - 0x0101010101010101ULL) & ~qm & 0x8080808080808080ULL;
      if (mq) [[likely]] {
        uint64_t bm = w ^ 0x5c5c5c5c5c5c5c5cULL;
        uint64_t mb = (bm - 0x0101010101010101ULL) & ~bm & 0x8080808080808080ULL;
        if (!mb) [[likely]] {
          // Quote found within 8 bytes, no backslash — key fits in one word
          const int bp = static_cast<int>(__builtin_ctzll(mq) >> 3); // byte pos of '"'
          p += bp + 1;                                                // skip key + '"'
          if (p < end && (unsigned char)*p <= 32) [[unlikely]] ws();
          if (p < end && *p == ':') [[likely]] ++p;
          // Hash = raw bytes [0..bp-1], zero-padded — identical to fast_key_hash_ce
          const uint64_t mask = bp ? ((uint64_t(1) << (bp * 8)) - 1) : uint64_t(0);
          last_key_ = std::string_view(start, static_cast<size_t>(bp));
          return w & mask;
        }
      }
    }

    // ── General path: key >8 bytes or contains escape sequences ────────────
#if defined(QBUEM_ARCH_X86_64)
    while (p + 16 <= end) {
      __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
      int mask = _mm_movemask_epi8(_mm_or_si128(
          _mm_cmpeq_epi8(v, _mm_set1_epi8('"')),
          _mm_cmpeq_epi8(v, _mm_set1_epi8('\\'))));
      if (!mask) { p += 16; continue; }
      p += __builtin_ctz(mask); break;
    }
#elif QBUEM_HAS_NEON
    while (p + 16 <= end) {
      uint8x16_t v    = vld1q_u8(reinterpret_cast<const uint8_t *>(p));
      uint8x16_t need = vorrq_u8(vceqq_u8(v, vdupq_n_u8('"')),
                                 vceqq_u8(v, vdupq_n_u8('\\')));
      uint64_t lo = vgetq_lane_u64(vreinterpretq_u64_u8(need), 0);
      uint64_t hi = vgetq_lane_u64(vreinterpretq_u64_u8(need), 1);
      if (!(lo | hi)) { p += 16; continue; }
      p += lo ? (__builtin_ctzll(lo) >> 3) : (8 + (__builtin_ctzll(hi) >> 3));
      break;
    }
#endif
    while (p + 8 <= end) {
      uint64_t w; std::memcpy(&w, p, 8);
      uint64_t qm = w ^ 0x2222222222222222ULL;
      uint64_t mq = (qm - 0x0101010101010101ULL) & ~qm & 0x8080808080808080ULL;
      uint64_t bm = w ^ 0x5c5c5c5c5c5c5c5cULL;
      uint64_t mb = (bm - 0x0101010101010101ULL) & ~bm & 0x8080808080808080ULL;
      if ((mq | mb) == 0) { p += 8; continue; }
      break;
    }
    while (p < end && *p != '"') {
      if (*p == '\\') [[unlikely]] {
        if (p + 1 < end) [[likely]] p += 2;
        else { p = end; break; }
      } else {
        ++p;
      }
    }
    const size_t n = static_cast<size_t>(p - start);
    if (p < end) ++p;
    if (p < end && (unsigned char)*p <= 32) [[unlikely]] ws();
    if (p < end && *p == ':') [[likely]] ++p;
    last_key_ = std::string_view{start, n};
    return detail::fast_key_hash(std::string_view{start, n});
  }

  template <typename T> inline void fill(T &obj);
};

template <typename T> void from_json_direct_value_(const char *&p, const char *end, T &out);

// Entry point for one typed value. Compact plain integers, the most common
// field, are read inline; everything else takes the general reader.
template <typename T>
QBUEM_INLINE void from_json_direct(const char *&p, const char *end, T &out) {
  if constexpr (JsonDetailArith<T> && std::is_integral_v<T> && sizeof(T) >= 4) {
    const char *q = p;
    const bool neg = std::is_signed_v<T> && q < end && *q == '-';
    q += neg;
    const char *const digits = q;
    uint64_t v = 0;
    while (q < end && (unsigned char)(*q - '0') <= 9 && q - digits < 19)
      v = v * 10 + (unsigned char)(*q++ - '0');
    if (q != digits && q < end && (*q == ',' || *q == '}' || *q == ']') &&
        q - digits < 19 &&
        v <= static_cast<uint64_t>(std::numeric_limits<T>::max())) [[likely]] {
      out = neg ? static_cast<T>(-static_cast<int64_t>(v)) : static_cast<T>(v);
      p = q;
      return;
    }
  }
  from_json_direct_value_(p, end, out);
}

QBUEM_COLD inline void skip_direct(const char *&p, const char *end) {
  rfc8259::detail_::Validator v;
  v.p = p; v.end = end; v.begin = p;
  try { v.parse_value(); p = v.p; } catch (...) { p = end; }
}

// ── Nexus diagnostic helpers ─────────────────────────────────────────────────
// nexus_strict_mode() — returns a reference to the thread-local strict-mode
// flag.  When true, from_json_direct throws on type mismatches instead of
// silently skipping.
//
// Two ways to enable:
//  1. Compile-time: define QBUEM_NEXUS_STRICT before including this header.
//     The flag is permanently true; fuse() and fuse_strict() behave the same.
//  2. Runtime: call fuse_strict<T>() which sets/clears the flag around a
//     single deserialization call.  Zero overhead on the non-strict path.
inline bool &nexus_strict_mode() noexcept {
#ifdef QBUEM_NEXUS_STRICT
  // Compile-time strict: return a reference to a permanently-true thread-local.
  static thread_local bool always_true = true;
  return always_true;
#else
  thread_local bool flag = false;
  return flag;
#endif
}

// Nexus recursion-depth bound.  The typed from_json_direct path recurses through
// nested structs / Optional / Map / Tuple / Seq with no cap; a recursive-typed
// schema (e.g. a tree node) fed deeply-nested untrusted JSON would exhaust the
// native stack (SIGSEGV).  skip_direct is already bounded via the Validator;
// this RAII guard bounds the typed path to the same depth.  Only the recursive
// branches construct it, so scalar fields pay nothing.
inline int &nexus_depth() noexcept {
  thread_local int d = 0;
  return d;
}
struct NexusDepthGuard {
  static constexpr int kMax = 1024;
  NexusDepthGuard() {
    if (++nexus_depth() > kMax) {
      --nexus_depth();
      throw std::runtime_error("Nexus: input nesting too deep");
    }
  }
  ~NexusDepthGuard() { --nexus_depth(); }
};

// Scalars cannot nest, so containers of them need no depth accounting (and no
// thread-local access).
struct NexusNoGuard {};
template <typename T>
using NexusDepthGuardFor =
    std::conditional_t<std::is_arithmetic_v<T> || std::is_enum_v<T> ||
                           std::is_same_v<T, std::string>,
                       NexusNoGuard, NexusDepthGuard>;

// peek_json_type: returns a human-readable label for the JSON token at *p.
// Used in Nexus error messages so callers see "expected number, got string"
// instead of a raw type tag or a silent skip.
QBUEM_COLD inline const char *peek_json_type(const char *p, const char *end) noexcept {
  if (p >= end) return "end-of-input";
  switch (static_cast<unsigned char>(*p)) {
    case '{': return "object";
    case '[': return "array";
    case '"': return "string";
    case 't': case 'f': return "boolean";
    case 'n': return "null";
    case '-':
    case '0': case '1': case '2': case '3': case '4':
    case '5': case '6': case '7': case '8': case '9': return "number";
    default:  return "unknown token";
  }
}

// nexus_type_error: build and throw a runtime_error describing a Nexus type
// mismatch.  |expected| is the C++ side expectation, |p| points to the
// offending JSON token, |begin| (may be nullptr) enables byte-offset reporting.
[[noreturn]] QBUEM_COLD inline void nexus_type_error(
    const char *expected, const char *p, const char *end,
    const char *begin = nullptr)
{
  char buf[160];
  const char *got = peek_json_type(p, end);
  if (begin) {
    const std::ptrdiff_t off = p - begin;
    std::snprintf(buf, sizeof(buf),
                  "Nexus: expected %s, got %s at byte offset %td",
                  expected, got, off);
  } else {
    std::snprintf(buf, sizeof(buf),
                  "Nexus: expected %s, got %s",
                  expected, got);
  }
  throw std::runtime_error(buf);
}

template <typename T> void from_json_direct_value_(const char *&p, const char *end, T &out) {
  if (p >= end) return;
  if constexpr (HasNexusPulse<T>) {
    NexusDepthGuard _g; // bound recursion (nested struct)
    NexusScanner scanner{p, end};
    scanner.fill(out);
    p = scanner.p;
  } else if constexpr (JsonDetailBool<T>) {
    while (p < end && (unsigned char)*p <= 32) ++p;
    if (p + 4 <= end && !std::memcmp(p, "true", 4)) { out = true; p += 4; }
    else if (p + 5 <= end && !std::memcmp(p, "false", 5)) { out = false; p += 5; }
    else {
      if (nexus_strict_mode()) nexus_type_error("boolean", p, end);
      else skip_direct(p, end);
    }
  } else if constexpr (std::is_enum_v<T>) {
    if constexpr (JsonDetailStringEnum<T>) {
      std::string tmp;
      from_json_direct(p, end, tmp);  // reuse the std::string token reader
      T e{};
      if (qbuem_enum_from_string(tmp, e)) out = e;
      else if (nexus_strict_mode()) nexus_type_error("enum", p, end);
    } else {
      std::underlying_type_t<T> u{};
      from_json_direct(p, end, u);    // reuse the integer reader
      out = static_cast<T>(u);
    }
  } else if constexpr (JsonDetailArith<T>) {
    while (p < end && (unsigned char)*p <= 32) ++p;
    // In strict mode, reject any non-number token before scanning digits.
    // Without this check, from_chars silently returns zero on type mismatches.
    {
      const char c = p < end ? *p : '\0';
      const bool looks_numeric = (c >= '0' && c <= '9') || c == '-';
      if (!looks_numeric && nexus_strict_mode()) nexus_type_error("number", p, end);
    }
    const char *start = p;
    auto in_token = [&] { // relaxed: junk made of number characters is one token
      return p < end && ((*p >= '0' && *p <= '9') || *p == '-' || *p == '.' ||
                         *p == 'e' || *p == 'E' || *p == '+');
    };
    if (!in_token()) {
      // The value is not a number (type mismatch).  Strict mode already threw
      // above; in relaxed mode consume the actual token via skip_direct so the
      // cursor stays in sync.  Without this the value's bytes are mis-read as the
      // next key and the rest of the object is silently dropped.
      skip_direct(p, end);
      return;
    }
    if constexpr (std::is_floating_point_v<T>) {
      out = static_cast<T>(json::detail::qj_nc::parse_f64(start, end, &p));
      while (in_token()) ++p;
    } else {
      // Up to 18 digits cannot overflow 64 bits; the rest goes to from_chars.
      const bool neg = std::is_signed_v<T> && *p == '-';
      const char *q = p + neg;
      uint64_t v = 0;
      const char *const digits = q;
      while (q < end && q - digits < 19 && (unsigned char)(*q - '0') <= 9)
        v = v * 10 + (unsigned char)(*q++ - '0');
      const uint64_t max = static_cast<uint64_t>(std::numeric_limits<T>::max());
      if (q != digits && q - digits < 19 && v <= max) [[likely]] {
        out = neg ? static_cast<T>(-static_cast<int64_t>(v)) : static_cast<T>(v);
        p = q;
        while (in_token()) ++p;
      } else {
        while (in_token()) ++p;
        auto [_nxt, _ec] = std::from_chars(start, p, out);
        if (_ec != std::errc{} && nexus_strict_mode())
          throw std::runtime_error("Nexus: integer parse failed (overflow or unexpected digits)");
      }
    }
  } else if constexpr (JsonDetailOptional<T>) {
    [[maybe_unused]] NexusDepthGuardFor<typename T::value_type> _g;
    detail::ws(p, end);
    if (p + 4 <= end && !std::memcmp(p, "null", 4)) {
      out = std::nullopt;
      p += 4;
    } else {
      typename T::value_type inner{};
      from_json_direct(p, end, inner);
      out = std::move(inner);
    }
  } else if constexpr (std::is_same_v<T, std::string>) {
    detail::ws(p, end);
    if (p < end && *p == '"') {
      const char *start = ++p;
      // Short strings: branch byte by byte (see StrictParser::plain for why).
      if (end - p >= 16) {
        for (int i = 0; i < 16; ++i) {
          if (p[i] == '"') {
            out.assign(start, static_cast<size_t>(i));
            p += i + 1;
            return;
          }
          if (p[i] == '\\') break;
        }
      }
      // Fast scan: find first '"' or '\'
      const char *safe = p;
#if defined(QBUEM_ARCH_X86_64)
      {
        const __m128i vq  = _mm_set1_epi8('"');
        const __m128i vbs = _mm_set1_epi8('\\');
        while (safe + 16 <= end) {
          __m128i v    = _mm_loadu_si128(reinterpret_cast<const __m128i *>(safe));
          int     mask = _mm_movemask_epi8(_mm_or_si128(_mm_cmpeq_epi8(v, vq),
                                                        _mm_cmpeq_epi8(v, vbs)));
          if (!mask) { safe += 16; continue; }
          safe += __builtin_ctz(mask);
          break;
        }
      }
#elif defined(QBUEM_HAS_NEON)
      {
        const uint8x16_t vq  = vdupq_n_u8('"');
        const uint8x16_t vbs = vdupq_n_u8('\\');
        while (safe + 16 <= end) {
          uint8x16_t v    = vld1q_u8(reinterpret_cast<const uint8_t *>(safe));
          uint8x16_t need = vorrq_u8(vceqq_u8(v, vq), vceqq_u8(v, vbs));
          uint64_t lo = vgetq_lane_u64(vreinterpretq_u64_u8(need), 0);
          uint64_t hi = vgetq_lane_u64(vreinterpretq_u64_u8(need), 1);
          if (!(lo | hi)) { safe += 16; continue; }
          safe += lo ? (__builtin_ctzll(lo) >> 3) : (8 + (__builtin_ctzll(hi) >> 3));
          break;
        }
      }
#endif
      // SWAR-8 fallback
      {
        const uint64_t kQ  = UINT64_C(0x2222222222222222); // '"' * 0x0101...
        const uint64_t kBS = UINT64_C(0x5C5C5C5C5C5C5C5C); // '\\' * 0x0101...
        while (safe + 8 <= end) {
          uint64_t w; std::memcpy(&w, safe, 8);
          auto has_byte = [](uint64_t v, uint64_t b) -> uint64_t {
            uint64_t x = v ^ b;
            return (x - UINT64_C(0x0101010101010101)) & ~x & UINT64_C(0x8080808080808080);
          };
          if (uint64_t hit = has_byte(w, kQ) | has_byte(w, kBS)) {
            safe += __builtin_ctzll(hit) >> 3; break;
          }
          safe += 8;
        }
      }
      p = safe;
      // No-escape fast path
      if (p < end && *p == '"') {
        out.assign(start, p - start);
        ++p;
      } else {
        // Slow path: handle escape sequences.  A trailing backslash (input
        // ending in '\') must NOT advance past end — "p += 2" there overruns
        // the buffer and out.assign() then reads out of bounds.
        while (p < end && *p != '"') {
          if (*p == '\\') {
            if (p + 1 < end) p += 2; // escape + escaped char
            else { p = end; break; } // dangling backslash at end of input
          } else {
            ++p;
          }
        }
        assign_decoded(out, std::string_view(start, static_cast<size_t>(p - start)));
        if (p < end) ++p;
      }
    } else {
      if (nexus_strict_mode()) nexus_type_error("string", p, end);
      else skip_direct(p, end);
    }
  } else if constexpr (JsonDetailMap<T>) {
    NexusDepthGuard _g; // bound recursion
    out.clear();
    detail::ws(p, end);
    if (p < end && *p == '{') {
      ++p;
      detail::ws(p, end);
      while (p < end && *p != '}') {
        const char *before = p;
        std::string key;
        from_json_direct(p, end, key);
        detail::ws(p, end);
        if (p < end && *p == ':')
          ++p;
        detail::ws(p, end);
        typename T::mapped_type val{};
        from_json_direct(p, end, val);
        out.emplace(std::move(key), std::move(val));
        detail::ws(p, end);
        if (p < end && *p == ',') {
          ++p;
          detail::ws(p, end);
        }
        // Guarantee forward progress on un-consumable input (avoids an
        // infinite emplace loop → OOM).
        if (p == before) break;
      }
      if (p < end)
        ++p;
    } else {
      if (nexus_strict_mode()) nexus_type_error("object", p, end);
      else skip_direct(p, end);
    }
  } else if constexpr (JsonDetailTuple<T>) {
    NexusDepthGuard _g; // bound recursion
    detail::ws(p, end);
    if (p < end && *p == '[') {
      ++p;
      std::apply([&](auto &...args) {
        ((from_json_direct(p, end, args), detail::ws(p, end),
          (p < end && *p == ',' ? ++p : p), detail::ws(p, end)),
         ...);
      }, out);
      while (p < end && *p != ']')
        ++p;
      if (p < end)
        ++p;
    } else {
      if (nexus_strict_mode()) nexus_type_error("array", p, end);
      else skip_direct(p, end);
    }
  } else if constexpr (JsonDetailSeq<T>) {
    [[maybe_unused]] NexusDepthGuardFor<typename T::value_type> _g;
    out.clear();
    while (p < end && (unsigned char)*p <= 32) ++p;
    if (p < end && *p == '[') {
      ++p; while (p < end && (unsigned char)*p <= 32) ++p;
      // Skip the 1 -> 2 -> 4 growth steps of small elements.
      if constexpr (sizeof(typename T::value_type) <= 128 &&
                    requires { out.capacity(); out.reserve(size_t{4}); }) {
        if (p < end && *p != ']' && out.capacity() == 0) out.reserve(4);
      }
      while (p < end && *p != ']') {
        const char *before = p;
        if constexpr (requires { requires std::is_same_v<decltype(out.emplace_back()),
                                                         typename T::value_type &>; }) {
          from_json_direct(p, end, out.emplace_back()); // parse in place
        } else { // e.g. std::vector<bool>
          typename T::value_type item{};
          from_json_direct(p, end, item);
          out.push_back(std::move(item));
        }
        while (p < end && (unsigned char)*p <= 32) ++p;
        if (p < end && *p == ',') { ++p; while (p < end && (unsigned char)*p <= 32) ++p; }
        // Guarantee forward progress: an un-consumable element (e.g. a '"' where
        // an int is expected) would otherwise spin forever, push_back-ing until
        // OOM (small input -> multi-GB vector).
        if (p == before) break;
      }
      if (p < end) ++p;
    } else {
      if (nexus_strict_mode()) nexus_type_error("array", p, end);
      else skip_direct(p, end);
    }
  } else if constexpr (JsonDetailSet<T> || JsonDetailFixedArr<T>) {
    [[maybe_unused]] NexusDepthGuardFor<typename T::value_type> _g;
    detail::ws(p, end);
    if (p < end && *p == '[') {
      ++p;
      detail::ws(p, end);
      if constexpr (JsonDetailSet<T>) out.clear();
      [[maybe_unused]] size_t i = 0;
      while (p < end && *p != ']') {
        const char *before = p;
        typename T::value_type item{};
        from_json_direct(p, end, item);
        if constexpr (JsonDetailSet<T>) out.insert(std::move(item));
        else if (i < std::tuple_size_v<T>) out[i++] = std::move(item);
        detail::ws(p, end);
        if (p < end && *p == ',') { ++p; detail::ws(p, end); }
        if (p == before) break; // guarantee forward progress
      }
      if (p < end) ++p;
    } else {
      if (nexus_strict_mode()) nexus_type_error("array", p, end);
      else skip_direct(p, end);
    }
  } else if constexpr (ReflectableAggregate<T>) {
    // Macro-free nested aggregate: recurse via the same streaming fill (its keys
    // route through nexus_reflect_pulse_). Placed AFTER the container branches so
    // std::array / tuple / map — which are also aggregates — keep their specific
    // handling.
    NexusDepthGuard _g;
    NexusScanner scanner{p, end};
    scanner.fill(out);
    p = scanner.p;
  } else {
    skip_direct(p, end);
  }
}

// Macro-free fuse dispatch: route a scanned key (already hashed by read_key_h) to
// the matching reflected field and stream its value straight into it. Mirrors the
// macro-generated nexus_pulse_h switch — hash match + byte verify, then
// from_json_direct — but built from refl primitives, so a plain aggregate needs no
// QBUEM_JSON_FIELDS. The ladder compares against compile-time field-name hashes (so
// GCC/Clang can fold it); for very wide hot-path structs the macro's switch is still
// the optimal dispatch.
template <typename T>
QBUEM_INLINE void nexus_reflect_pulse_(uint64_t h, ::std::string_view key,
                                       const char *&p, const char *end, T &obj) {
  auto _ptrs = refl::field_ptrs(obj);
  const bool _matched =
      [&]<::std::size_t... I>(::std::index_sequence<I...>) {
        return (((h == fast_key_hash_ce_sv(refl::field_name<T, I>()) &&
                  key == refl::field_name<T, I>())
                     ? (from_json_direct(p, end, *::std::get<I>(_ptrs)), true)
                     : false) ||
                ...);
      }(::std::make_index_sequence<refl::field_count<T>()>{});
  if (!_matched) skip_direct(p, end);
}

template <typename T> inline void NexusScanner::fill(T &obj) {
  ws();
  if (p >= end || *p != '{') [[unlikely]] {
    // Always throw here: passing a non-object root to Nexus fill() is a
    // programming error — the target C++ struct has no way to represent
    // anything other than a JSON object.
    nexus_type_error("object", p, end, begin);
  }
  ++p;
  if (p < end && *p == '}') [[unlikely]] { ++p; return; } // empty object
  if constexpr (HasNexusOrdered<T>) nexus_fill_ordered_(p, end, obj);
  ws();
  while (p < end && *p != '}') {
    if constexpr (HasNexusPulseH<T>) {
      // Fast path: hash computed during key scan — zero extra traversal
      const uint64_t h = read_key_h();
      nexus_pulse_h(h, last_key_, p, end, obj);
    } else if constexpr (HasNexusPulse<T>) {
      nexus_pulse(read_key(), p, end, obj);
    } else if constexpr (ReflectableAggregate<T>) {
      // Macro-free aggregate: same hash dispatch the macro would generate, built
      // from reflected field names instead of a QBUEM_JSON_FIELDS switch.
      const uint64_t h = read_key_h();
      nexus_reflect_pulse_(h, last_key_, p, end, obj);
    } else {
      static_assert(sizeof(T) == 0,
                    "qbuem::fuse<T>: T must be registered with QBUEM_JSON_FIELDS, "
                    "provide a manual nexus_pulse hook, or be a reflectable "
                    "aggregate (GCC/Clang).");
    }
    if (p < end && (unsigned char)*p <= 32) [[unlikely]] ws();
    if (p < end && *p == ',') [[likely]] { ++p; }
    if (p < end && (unsigned char)*p <= 32) [[unlikely]] ws();
  }
  if (p < end) ++p;
}

} // namespace json::detail

// ============================================================================
// DirectReader: strict, tape-free typed reader behind read / fuse / fuse_strict
// ============================================================================
//
// Accepts only well-formed RFC 8259 input whose values fit the C++ types; then its
// result is what the relaxed paths would produce. For anything else it reports
// failure and the caller starts over on those paths, which own the lenient
// behaviour and the diagnostics.
//
// Every function takes the position and returns the new one (nullptr = rejected),
// so the position stays in a register.
namespace json::detail {

enum class DirectMode {
  Read,  // duplicate fields: the first one wins, as in the DOM
  Fuse,  // duplicate fields: the last one wins
  Strict // as Fuse, and null is an error unless the field is a std::optional
};

struct DirectTypeProbe_ {
  template <typename U> constexpr bool operator()(std::type_identity<U>) const {
    return true;
  }
};
template <typename T>
concept HasDirectFields = requires(const T *t) {
  qbuem_json_direct_types_(t, DirectTypeProbe_{});
};
template <typename T>
concept JsonDetailContainer = JsonDetailSeq<T> || JsonDetailSet<T> || JsonDetailMap<T> ||
                              JsonDetailFixedArr<T> || JsonDetailTuple<T>;

// True if DirectReader covers T and everything inside it. A type with a
// hand-written hook must go through that hook. |Seen| stops recursive types.
template <typename T, typename... Seen> consteval bool direct_ok_() {
  if constexpr ((std::is_same_v<T, Seen> || ...)) {
    return true;
  } else if constexpr (std::is_same_v<T, std::nullptr_t> || std::is_arithmetic_v<T> ||
                       std::is_enum_v<T> || std::is_same_v<T, std::string>) {
    return true;
  } else if constexpr (JsonDetailOptional<T>) {
    return direct_ok_<typename T::value_type, Seen...>();
  } else if constexpr (JsonDetailContainer<T>) {
    if constexpr (HasNexusPulse<T> || HasFromQbuemJson<T>) return false;
    else if constexpr (JsonDetailMap<T>)
      return direct_ok_<typename T::mapped_type, Seen...>();
    else if constexpr (JsonDetailTuple<T>)
      return []<size_t... I>(std::index_sequence<I...>) {
        return (direct_ok_<std::tuple_element_t<I, T>, Seen...>() && ...);
      }(std::make_index_sequence<std::tuple_size_v<T>>{});
    else
      return direct_ok_<typename T::value_type, Seen...>();
  } else if constexpr (HasDirectFields<T>) {
    return qbuem_json_direct_types_(
        static_cast<const T *>(nullptr), []<typename U>(std::type_identity<U>) {
          return direct_ok_<U, T, Seen...>();
        });
  } else if constexpr (HasNexusPulse<T> || HasFromQbuemJson<T>) {
    return false;
  } else if constexpr (ReflectableAggregate<T>) {
    if constexpr (refl::field_count<T>() == 0 || refl::field_count<T>() > 64) return false;
    else
      return []<size_t... I>(std::index_sequence<I...>) {
        using P = decltype(refl::field_ptrs(std::declval<T &>()));
        return (direct_ok_<std::remove_pointer_t<std::tuple_element_t<I, P>>, T,
                           Seen...>() && ...);
      }(std::make_index_sequence<refl::field_count<T>()>{});
  } else {
    return false;
  }
}

template <DirectMode M> class DirectReader : StrictScan {
  uint32_t depth_ = 0;
  std::string key_; // decoded form of a key written with escapes

  // Containers may end on the last byte of the input; below the root something
  // must follow. |p| is the byte after the closing bracket.
  QBUEM_INLINE const char *closed(const char *p) noexcept {
    --depth_;
    return p;
  }

public:
  template <typename T> bool run(std::string_view json, T &out) {
    if constexpr (JsonDetailContainer<T> || HasDirectFields<T> ||
                  ReflectableAggregate<T>) {
      const char *p = open(json);
      return p != nullptr && nested(p, out) == lim_;
    } else {
      return false; // scalar root
    }
  }

  // ── Interface of the generated field readers ──────────────────────────────
  QBUEM_INLINE const char *space(const char *p) const noexcept {
    ws(p);
    return p;
  }
  // |quoted| is the literal "key": with quotes and colon.
  template <size_t N>
  QBUEM_INLINE bool key_is(const char *p, const char (&quoted)[N]) const noexcept {
    return static_cast<size_t>(lim_ - p) >= N && std::memcmp(p, quoted, N - 1) == 0;
  }
  QBUEM_INLINE const char *close_object(const char *p) const noexcept {
    return *p == '}' ? p + 1 : nullptr;
  }
  // Key, colon and surrounding space.
  QBUEM_INLINE const char *key(const char *p, std::string_view &out) {
    if (QBUEM_UNLIKELY(*p != '"')) return nullptr;
    const char *s = p + 1;
    p = plain(s);
    if (QBUEM_LIKELY(p < lim_ && *p == '"')) {
      out = std::string_view(s, static_cast<size_t>(p - s));
      ++p;
    } else {
      if (!(p = string(s, key_))) return nullptr;
      out = key_;
    }
    ws(p);
    if (QBUEM_UNLIKELY(*p != ':')) return nullptr;
    return space(p + 1);
  }
  QBUEM_INLINE bool first(uint64_t &seen, unsigned i) const noexcept {
    if constexpr (M == DirectMode::Strict) return true;
    const bool again = (seen >> i & 1) != 0;
    seen |= uint64_t(1) << i;
    return !again;
  }
  // The value of a struct member registered with QBUEM_JSON_FIELDS.
  template <typename T> QBUEM_INLINE const char *field(const char *p, T &out) {
    ws(p);
    if constexpr (!JsonDetailOptional<T> && !std::is_same_v<T, std::nullptr_t>) {
      if (QBUEM_UNLIKELY(*p == 'n')) { // null leaves the member alone
        // The relaxed scanner throws for a nested struct; leave that to it.
        constexpr bool kStruct = !JsonDetailContainer<T> &&
                                 (HasDirectFields<T> || ReflectableAggregate<T>);
        if constexpr (M == DirectMode::Strict || (M == DirectMode::Fuse && kStruct))
          return nullptr;
        return literal(p);
      }
    }
    return value(p, out);
  }
  const char *skip(const char *p) noexcept {
    if (*p == '"') {
      p = string_end(p + 1);
      return p ? p + 1 : nullptr;
    }
    if (*p == '-' || is_digit(*p)) {
      bool integer;
      return number_end(p, integer);
    }
    if (*p != '{' && *p != '[') return literal(p);
    p = skip_container(p);
    return p < lim_ ? p : nullptr; // as nullptr < lim_, a failure passes through
  }
  // True if |json| is one RFC 8259 object or array, checked at parsing speed.
  bool valid(std::string_view json) noexcept {
    const char *p = open(json);
    return p != nullptr && skip_container(p) == lim_;
  }

private:
  const char *skip_container(const char *p) noexcept {
    const bool object = *p == '{';
    const char close = object ? '}' : ']';
    if (++depth_ > kMaxDepth) return nullptr;
    ws(++p);
    if (*p != close) {
      for (;;) {
        if (object) {
          if (*p != '"' || !(p = string_end(p + 1))) return nullptr;
          ws(++p);
          if (*p != ':') return nullptr;
          ws(++p);
        }
        if (!(p = skip(p))) return nullptr;
        ws(p);
        if (*p != ',') break;
        ws(++p);
      }
      if (*p != close) return nullptr;
    }
    return closed(p + 1);
  }

  QBUEM_INLINE const char *literal(const char *p) const noexcept {
    const uint32_t n = literal_len(p);
    return n ? p + n : nullptr;
  }

  // A string value, map key or enum name; see QBUEM_JSON_RAW_STRINGS.
  QBUEM_INLINE const char *text(const char *p, std::string &out) {
    if constexpr (kRawStrings) {
      const char *e = string_end(p);
      if (QBUEM_UNLIKELY(e == nullptr)) return nullptr;
      out.assign(p, static_cast<size_t>(e - p));
      return e + 1;
    } else {
      return string(p, out);
    }
  }

  // p is just past the opening quote; returns the byte after the closing one.
  QBUEM_NOINLINE const char *string(const char *p, std::string &out) {
#if QBUEM_HAS_V16
    if (QBUEM_LIKELY(lim_ - p >= 16)) { // up to 15 bytes in one step, any script
      const V16 v = V16::load(p);
      const int n = to_escape(v).first();
      if (n < 16 && p[n] == '"') {
        const V16 t = first_bytes(v, n);
        if (t.any_high() && QBUEM_UNLIKELY(!utf8_ok_short(t, p, static_cast<size_t>(n))))
          return nullptr;
        out.assign(p, static_cast<size_t>(n));
        return p + n + 1;
      }
    }
#endif
    return long_string(p, out);
  }
#if QBUEM_HAS_V16
  static QBUEM_INLINE V16 first_bytes(V16 v, int n) noexcept { // then zeros
    static constexpr char kLane[17] = "\0\1\2\3\4\5\6\7\10\11\12\13\14\15\16\17";
    return v & V16::load(kLane).below(static_cast<uint8_t>(n));
  }
#endif
  QBUEM_NOINLINE const char *long_string(const char *p, std::string &out) {
    const char *s = p;
#if QBUEM_HAS_V16
    // Find the end in 16-byte steps, any script; then check the UTF-8 if there is any.
    V16 all = V16::of(0);
    bool checked = false;
    while (QBUEM_LIKELY(lim_ - p >= 16)) {
      const V16 v = V16::load(p);
      const int k = to_escape(v).first();
      if (k == 16) {
        all = all | v;
        p += 16;
        continue;
      }
      p += k;
      const size_t n = static_cast<size_t>(p - s);
      if ((all | first_bytes(v, k)).any_high() && QBUEM_UNLIKELY(!utf8_ok({s, n})))
        return nullptr;
      if (QBUEM_LIKELY(*p == '"')) {
        out.assign(s, n);
        return p + 1;
      }
      checked = *p == '\\'; // else a control character
      break;
    }
    if (!checked) p = s; // near the end of the input: byte by byte
#endif
    p = plain(p);
    if (QBUEM_UNLIKELY(p >= lim_)) return nullptr;
    if (QBUEM_UNLIKELY(static_cast<unsigned char>(*p) >= 0x80) && !(p = text_end(p)))
      return nullptr;
    if (QBUEM_LIKELY(*p == '"')) {
      out.assign(s, static_cast<size_t>(p - s));
      return p + 1;
    }
    out.assign(s, static_cast<size_t>(p - s));
    // Escapes and multibyte characters: check, decode and copy in one pass.
    // |buf| always has room for one more step (at most 8 bytes).
    char buf[512];
    char *d = buf;
    for (;;) {
      if (QBUEM_UNLIKELY(d > buf + sizeof(buf) - 16)) {
        out.append(buf, static_cast<size_t>(d - buf));
        d = buf;
      }
      if (QBUEM_LIKELY(lim_ - p >= 8)) { // copy up to the next special byte
        uint64_t w;
        std::memcpy(&w, p, 8);
        std::memcpy(d, &w, 8);
        constexpr uint64_t k01 = 0x0101010101010101ULL, k80 = 0x8080808080808080ULL;
        const uint64_t q = w ^ (k01 * '"'), b = w ^ (k01 * '\\');
        const uint64_t hit =
            ((w - k01 * 0x20) | (q - k01) | (b - k01) | w) & k80;
        // Borrows and the missing "& ~w" only blur bytes above the first hit, and
        // bytes of 0xA0 and up, which are special anyway.
        const int n = hit ? static_cast<int>(QBUEM_CTZ(hit) >> 3) : 8;
        p += n;
        d += n;
        if (n == 8) continue;
      } else if (p >= lim_) {
        return nullptr;
      } else if (!is_special(*p)) {
        *d++ = *p++;
        continue;
      }
      if (*p == '"') {
        out.append(buf, static_cast<size_t>(d - buf));
        return p + 1;
      }
      const char *e = *p == '\\' ? special(p) : text_end(p); // validates
      if (QBUEM_UNLIKELY(e == nullptr)) return nullptr;
      if (*p != '\\') { // a run of multibyte characters
        out.append(buf, static_cast<size_t>(d - buf));
        out.append(p, static_cast<size_t>(e - p));
        d = buf;
        p = e;
        continue;
      }
      if (p[1] != 'u') {
        static constexpr auto kDecoded = [] {
          std::array<char, 256> t{};
          t['"'] = '"'; t['\\'] = '\\'; t['/'] = '/'; t['b'] = '\b';
          t['f'] = '\f'; t['n'] = '\n'; t['r'] = '\r'; t['t'] = '\t';
          return t;
        }();
        *d++ = kDecoded[static_cast<unsigned char>(p[1])];
        p = e;
        continue;
      }
      unsigned cp = hex4(p + 2);
      p = e;
      if (cp >= 0xD800 && cp <= 0xDFFF) { // see json_unescape_to for U+FFFD
        unsigned lo = 0;
        if (cp <= 0xDBFF && p[0] == '\\' && p[1] == 'u' && (e = special(p)))
          lo = hex4(p + 2);
        if (lo >= 0xDC00 && lo <= 0xDFFF) {
          cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          p = e;
        } else {
          cp = 0xFFFD;
        }
      }
      d = put_utf8(d, cp);
    }
  }
  static unsigned hex4(const char *p) noexcept { // digits already validated
    unsigned v = 0;
    for (int i = 0; i < 4; ++i) {
      const unsigned c = static_cast<unsigned char>(p[i]);
      v = v << 4 | (c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
    }
    return v;
  }
  static char *put_utf8(char *d, unsigned cp) noexcept {
    if (cp < 0x80) {
      *d++ = static_cast<char>(cp);
      return d;
    }
    if (cp < 0x800) {
      *d++ = static_cast<char>(0xC0 | cp >> 6);
    } else {
      if (cp < 0x10000) {
        *d++ = static_cast<char>(0xE0 | cp >> 12);
      } else {
        *d++ = static_cast<char>(0xF0 | cp >> 18);
        *d++ = static_cast<char>(0x80 | (cp >> 12 & 0x3F));
      }
      *d++ = static_cast<char>(0x80 | (cp >> 6 & 0x3F));
    }
    *d++ = static_cast<char>(0x80 | (cp & 0x3F));
    return d;
  }

  template <typename T>
  QBUEM_INLINE const char *integer(const char *p, T &out) const noexcept {
    const bool neg = std::is_signed_v<T> && *p == '-';
    p += neg;
    const char *const s = p;
    uint64_t v = 0;
    // Byte by byte lets the CPU go on to the next value before this one is finished, so
    // short numbers keep that; from three digits on, try eight at once.
    if (is_digit(p[0])) {
      v = static_cast<unsigned char>(*p++ - '0');
      if (is_digit(p[0])) {
        v = v * 10 + static_cast<unsigned char>(*p++ - '0');
        if (uint64_t w; is_digit(p[0]) && lim_ - s >= 9) {
          std::memcpy(&w, s, 8);
          w ^= 0x3030303030303030ULL;
          if ((((w + 0x0606060606060606ULL) | w) & 0xF0F0F0F0F0F0F0F0ULL) == 0) {
            w = w * 10 + (w >> 8);
            v = static_cast<uint32_t>(
                (((w & 0x000000FF000000FFULL) * 0x000F424000000064ULL) +
                 (((w >> 16) & 0x000000FF000000FFULL) * 0x0000271000000001ULL)) >> 32);
            p = s + 8;
          }
        }
      }
    }
    while (is_digit(*p)) v = v * 10 + static_cast<unsigned char>(*p++ - '0');
    const ptrdiff_t n = p - s;
    if (QBUEM_UNLIKELY(n == 0 || (n > 1 && *s == '0') || *p == '.' ||
                       (*p | 0x20) == 'e'))
      return nullptr;
    if (QBUEM_UNLIKELY(n > 18)) { // v may have wrapped
      T t{};
      const auto [end, ec] = std::from_chars(s - neg, p, t);
      if (ec != std::errc{}) return nullptr;
      out = t;
      return p;
    }
    if (QBUEM_UNLIKELY(v > static_cast<uint64_t>(std::numeric_limits<T>::max()) + neg))
      return nullptr;
    out = static_cast<T>(neg ? -static_cast<int64_t>(v) : static_cast<int64_t>(v));
    return p;
  }

  template <typename T>
  QBUEM_INLINE const char *real(const char *p, T &out) const noexcept {
    double d;
    if (const char *e = qj_nc::parse_f64_plain(p, lim_, d); QBUEM_LIKELY(e != nullptr)) {
      out = static_cast<T>(d);
      return e;
    }
    // parse_f64 is lenient, so check the places where the grammar is narrower.
    const char *q = p + (*p == '-');
    if (QBUEM_UNLIKELY(!is_digit(*q) || (*q == '0' && is_digit(q[1])))) return nullptr;
    while (is_digit(*++q)) {}
    if (QBUEM_UNLIKELY(*q == '.' && !is_digit(q[1]))) return nullptr;
    const char *stop = p;
    out = static_cast<T>(qj_nc::parse_f64(p, lim_, &stop));
    return QBUEM_LIKELY(is_digit(stop[-1])) ? stop : nullptr;
  }

  // Any value that is not the root. Expects p at its first byte.
  template <typename T> QBUEM_INLINE const char *value(const char *p, T &out) {
    if constexpr (std::is_same_v<T, std::nullptr_t>) {
      return skip(p);
    } else if constexpr (std::is_same_v<T, bool>) {
      const uint32_t n = literal_len(p);
      if (QBUEM_UNLIKELY(n == 0 || *p == 'n')) return nullptr;
      out = *p == 't';
      return p + n;
    } else if constexpr (JsonDetailStringEnum<T>) {
      std::string name;
      if (*p != '"' || !(p = text(p + 1, name))) return nullptr;
      T e{};
      if (qbuem_enum_from_string(name, e)) out = e;
      else if constexpr (M == DirectMode::Strict) return nullptr;
      return p;
    } else if constexpr (std::is_enum_v<T>) {
      std::underlying_type_t<T> u{};
      p = value(p, u);
      if (p) out = static_cast<T>(u);
      return p;
    } else if constexpr (std::is_floating_point_v<T>) {
      return real(p, out);
    } else if constexpr (std::is_integral_v<T>) {
      return integer(p, out);
    } else if constexpr (std::is_same_v<T, std::string>) {
      return QBUEM_LIKELY(*p == '"') ? text(p + 1, out) : nullptr;
    } else if constexpr (JsonDetailOptional<T>) {
      if (*p == 'n') {
        out.reset();
        return literal(p);
      }
      return value(p, out.emplace());
    } else {
      p = nested(p, out);
      return QBUEM_LIKELY(p < lim_) ? p : nullptr; // nullptr stays nullptr
    }
  }

  // [ element, ... ]: |each|(p) reads one element.
  template <typename Fn>
  QBUEM_INLINE const char *elements(const char *p, Fn &&each) {
    for (;;) {
      if (QBUEM_UNLIKELY(!(p = each(p)))) return nullptr;
      ws(p);
      if (*p != ',') break;
      ws(++p);
    }
    return QBUEM_LIKELY(*p == ']') ? closed(p + 1) : nullptr;
  }

  template <typename T> const char *nested(const char *p, T &out) {
    constexpr bool kObject = !JsonDetailContainer<T> || JsonDetailMap<T>;
    if (QBUEM_UNLIKELY(*p != (kObject ? '{' : '[') || ++depth_ > kMaxDepth))
      return nullptr;
    ws(++p);
    if constexpr (requires { out.clear(); } && JsonDetailContainer<T>) out.clear();
    if constexpr (kObject) {
      if (QBUEM_UNLIKELY(*p == '}')) return closed(p + 1);
      if constexpr (JsonDetailMap<T>) {
        for (;;) {
          std::string k;
          if (*p != '"' || !(p = text(p + 1, k))) return nullptr;
          ws(p);
          if (*p != ':') return nullptr;
          ws(++p);
          typename T::mapped_type v{};
          if (!(p = value(p, v))) return nullptr;
          out.emplace(std::move(k), std::move(v)); // first duplicate wins
          ws(p);
          if (*p != ',') break;
          ws(++p);
        }
        p = close_object(p);
      } else if constexpr (HasDirectFields<T>) {
        p = qbuem_json_read_direct_(*this, p, out);
      } else {
        p = reflected(p, out);
      }
      --depth_;
      return p;
    } else {
      if constexpr (JsonDetailTuple<T>) {
        if (*p == ']') return std::tuple_size_v<T> == 0 ? closed(p + 1) : nullptr;
        const bool ok = std::apply(
            [&](auto &...args) {
              size_t left = sizeof...(args);
              return ((p = value(p, args), p && (ws(p), --left == 0 || *p == ',') &&
                                               (left == 0 || (ws(++p), true))) &&
                      ...);
            },
            out);
        return ok && *p == ']' ? closed(p + 1) : nullptr;
      } else if (*p == ']') {
        return closed(p + 1);
      } else if constexpr (JsonDetailSeq<T>) {
        if constexpr (sizeof(typename T::value_type) <= 128 &&
                      requires { out.capacity(); out.reserve(size_t{4}); }) {
          if (out.capacity() == 0) out.reserve(4); // skip the 1 -> 2 -> 4 steps
        }
        return elements(p, [&](const char *q) {
          if constexpr (requires { requires std::is_same_v<decltype(out.emplace_back()),
                                                           typename T::value_type &>; }) {
            return value(q, out.emplace_back());
          } else { // e.g. std::vector<bool>
            typename T::value_type item{};
            q = value(q, item);
            out.push_back(std::move(item));
            return q;
          }
        });
      } else if constexpr (JsonDetailSet<T>) {
        return elements(p, [&](const char *q) {
          typename T::value_type item{};
          q = value(q, item);
          if (q) out.insert(std::move(item));
          return q;
        });
      } else {
        size_t i = 0;
        return elements(p, [&](const char *q) {
          return i < std::tuple_size_v<T> ? value(q, out[i++]) : skip(q);
        });
      }
    }
  }

  // Macro-free aggregates: the same two steps as QBUEM_JSON_DETAIL_DIRECT_BODY.
  template <typename T> const char *reflected(const char *p, T &obj) {
    const auto ptrs = refl::field_ptrs(obj);
    uint64_t seen = 0;
    auto member = [&](const char *q, auto &f) {
      // The DOM path reports null here; leave that to it.
      if constexpr (M == DirectMode::Read) return value(space(q), f);
      else return field(q, f);
    };
    return [&]<size_t... I>(std::index_sequence<I...>) -> const char * {
      // False once the object is over, or not valid: |p| is the answer then.
      auto step = [&]<size_t J>(std::integral_constant<size_t, J>)
                      __attribute__((always_inline)) {
        static constexpr auto quoted = quoted_name_<T, J>();
        if (!key_is(p, quoted.text)) return true;
        const char *q = member(p + sizeof(quoted.text) - 1, *std::get<J>(ptrs));
        if (q) {
          seen |= uint64_t(1) << J;
          q = space(q);
          if (*q == ',') {
            p = space(q + 1);
            return true;
          }
          q = close_object(q);
        }
        p = q;
        return false;
      };
      if (!(step(std::integral_constant<size_t, I>{}) && ...)) return p;
      for (;;) {
        std::string_view k;
        if (!(p = key(p, k))) return nullptr;
        const uint64_t h = fast_key_hash(k);
        const bool known =
            ((h == fast_key_hash_ce_sv(refl::field_name<T, I>()) &&
              k == refl::field_name<T, I>() &&
              (p = first(seen, I) ? member(p, *std::get<I>(ptrs)) : nullptr, true)) ||
             ...);
        if (!known) p = skip(p);
        if (!p) return nullptr;
        p = space(p);
        if (*p != ',') return close_object(p);
        p = space(p + 1);
      }
    }(std::make_index_sequence<refl::field_count<T>()>{});
  }
  template <size_t N> struct Quoted_ {
    char text[N + 4] = {};
  };
  template <typename T, size_t I> static consteval auto quoted_name_() {
    constexpr std::string_view n = refl::field_name<T, I>();
    Quoted_<n.size()> q;
    q.text[0] = '"';
    for (size_t i = 0; i < n.size(); ++i) q.text[i + 1] = n[i];
    q.text[n.size() + 1] = '"';
    q.text[n.size() + 2] = ':';
    return q;
  }
};
} // namespace json::detail

// read / write / fuse helpers
namespace json::detail {
// A document for the duration of one read<T>(), reused per thread so that small
// messages do not pay for its allocations. Nested reads (from a from_qbuem_json
// hook) get their own; a document that is large, or that a Value still refers
// to, is not kept.
class ReadDocument {
  struct Slot {
    DocumentView doc;
    bool busy = false;
  };
  static Slot &slot() {
    thread_local Slot s;
    return s;
  }
  static constexpr size_t kMaxKeptNodes = 128 * 1024; // 1 MiB of tape
  Slot *slot_;
  std::optional<DocumentView> own_;

public:
  ReadDocument() : slot_(&slot()) {
    if (slot_->busy) {
      slot_ = nullptr;
      own_.emplace();
    } else {
      slot_->busy = true;
      if (!slot_->doc) slot_->doc = DocumentView{};
    }
  }
  ReadDocument(const ReadDocument &) = delete;
  ReadDocument &operator=(const ReadDocument &) = delete;
  ~ReadDocument() {
    if (!slot_) return;
    DocumentState *st = slot_->doc.state();
    if (st->ref_count.load(std::memory_order_acquire) != 1 ||
        static_cast<size_t>(st->tape.cap - st->tape.base) > kMaxKeptNodes ||
        !st->synthetic_docs_.empty()) {
      DocumentView gone(std::move(slot_->doc));
    } else {
      st->source = {}; // never keep a view of the caller's buffer
    }
    slot_->busy = false;
  }
  DocumentView &get() noexcept { return slot_ ? slot_->doc : *own_; }
};
} // namespace json::detail

namespace json::detail {
// Throws parse_error unless |json| conforms to RFC 8259.
inline void require_valid_(::std::string_view json) {
  if (!DirectReader<DirectMode::Read>().valid(json))
    rfc8259::validate(json); // scalar roots, and the diagnostics
}
} // namespace json::detail

template <typename T> [[nodiscard]] T read(::std::string_view json) {
  if constexpr (json::detail::direct_ok_<T>()) {
    T obj{};
    if (json::detail::DirectReader<json::detail::DirectMode::Read>().run(json, obj))
      [[likely]] return obj;
  }
  json::detail::ReadDocument doc;
  T obj{};
  {
    const Value root = json::parse_reuse(doc.get(), json);
    ::qbuem::json::detail::from_json(root, obj);
  }
  return obj;
}

// read_strict<T> — like read<T>, but a missing REQUIRED field throws
// qbuem::parse_error instead of silently leaving it default-constructed. For a
// reflectable aggregate, a member is "required" unless it is a std::optional;
// model optional request fields as std::optional<U>. Checks nest through
// aggregates and present optionals (so nested DTOs are validated); it does not
// reach into list/map elements. For renamed/registered structs use read<T> plus
// an explicit check — strict mode is reflection-driven.
//   auto req = qbuem::read_strict<CreateUserReq>(body); // throws if "email" absent
template <typename T> [[nodiscard]] T read_strict(::std::string_view json) {
  static_assert(::qbuem::json::detail::ReflectableAggregate<T>,
                "qbuem::read_strict<T> requires a reflectable aggregate (a plain "
                "struct with no QBUEM_JSON_FIELDS). Use std::optional<U> for "
                "optional fields; non-optional fields are required.");
  Document doc;
  Value root = json::parse_reuse(doc, json);
  T obj{};
  ::qbuem::json::detail::from_json_strict(root, obj);
  return obj;
}

template <typename T> [[nodiscard]] T fuse_strict(::std::string_view json);

template <typename T> [[nodiscard]] T fuse(::std::string_view json) {
#ifdef QBUEM_NEXUS_STRICT
  return fuse_strict<T>(json);
#endif
  if constexpr (json::detail::direct_ok_<T>()) {
    T obj{};
    if (json::detail::DirectReader<json::detail::DirectMode::Fuse>().run(json, obj))
      [[likely]] return obj;
  }
  if constexpr (!json::kRelaxed) json::detail::require_valid_(json);
  T obj{};
  json::detail::NexusScanner scanner{json.data(), json.data() + json.size(), json.data()};
  scanner.fill(obj);
  return obj;
}

/// fuse_strict<T> — zero-tape deserialization with strict type checking.
///
/// Any type mismatch between the JSON value and the target C++ field throws
/// std::runtime_error with a human-readable message of the form:
///
///   "Nexus: expected <type>, got <type> at byte offset <N>"
///
/// Malformed JSON (RFC 8259) and numbers that do not fit their field are errors
/// too. Valid input is read by the same single-pass engine as fuse(), at the same
/// speed; only rejected input is scanned again to produce the message. Safe to use
/// from multiple threads simultaneously.
///
/// Typical usage: use fuse_strict() during development / unit tests, then
/// switch to fuse() once the schema is validated.
/// See docs/guide/nexus-diagnostics.md for a full guide.
template <typename T> [[nodiscard]] T fuse_strict(::std::string_view json) {
  if constexpr (json::detail::direct_ok_<T>()) {
    T obj{};
    if (json::detail::DirectReader<json::detail::DirectMode::Strict>().run(json, obj))
      [[likely]] return obj;
  }
  // Rejected: the scanner below names the first type mismatch.
  json::detail::nexus_strict_mode() = true;
  try {
    T obj{};
    json::detail::NexusScanner scanner{json.data(), json.data() + json.size(), json.data()};
    scanner.fill(obj);
    // Reject trailing content after the root object (matches parse_strict /
    // rfc8259::validate), so "{...}garbage" is an error in strict mode.
    scanner.ws();
    if (scanner.p != scanner.end)
      json::detail::nexus_type_error("end-of-input", scanner.p, scanner.end,
                                     json.data());
    // It is lenient about syntax and number ranges, so settle those here.
    rfc8259::validate(json);
    if constexpr (json::detail::direct_ok_<T>())
      throw ::std::runtime_error("Nexus: a number does not fit its field");
    json::detail::nexus_strict_mode() = false;
    return obj;
  } catch (...) {
    json::detail::nexus_strict_mode() = false;
    throw;
  }
}

template <typename T> [[nodiscard]] ::std::string write(const T &obj) {
  ::std::string out;
  out.reserve(512);
  ::qbuem::json::detail::append_json(out, obj);
  return out;
}

// write(obj, indent) — pretty-printed variant.
// Serializes obj to compact JSON, then re-parses and formats with indent spaces
// per level. Use write(obj) for hot paths; this variant is for human-readable output.
template <typename T> [[nodiscard]] ::std::string write(const T &obj, int indent) {
  ::std::string compact = write(obj);
  Document tmp;
  Value root = json::parse_relaxed(tmp, compact); // own output
  return root.dump(indent);
}

// write_to(buf, obj) — zero-allocation variant for hot loops.
// Appends the compact JSON representation of obj to an existing string buffer.
// Call buf.clear() between iterations; the buffer's heap capacity is reused.
template <typename T> void write_to(::std::string &buf, const T &obj) {
  ::qbuem::json::detail::append_json(buf, obj);
}

// write_to(buf, obj, indent) — pretty-printed buffer-append variant.
template <typename T> void write_to(::std::string &buf, const T &obj, int indent) {
  ::std::string compact;
  compact.reserve(512);
  ::qbuem::json::detail::append_json(compact, obj);
  Document tmp;
  Value root = json::parse_relaxed(tmp, compact); // own output
  buf += root.dump(indent);
}

template <typename T> void from_json(const Value &v, T &out) {
  ::qbuem::json::detail::from_json(v, out);
}

template <typename T>::std::string to_json_str(const T &val) {
  return ::qbuem::json::detail::to_json_str(val);
}

// ── Canonical JSON ───────────────────────────────────────────────────────────
// qbuem::canonicalize(json) → a deterministic serialization: the SAME logical
// document always produces the SAME bytes, so it can be hashed, signed, or
// content-addressed.  Follows the RFC 8785 (JCS) structure: object keys sorted
// lexicographically, no insignificant whitespace, shortest numeric forms,
// minimal string escaping, -0 normalized to 0.
//
// Scope (honest about the two places it diverges from byte-exact RFC 8785):
//   • keys are ordered by Unicode code point (UTF-8 byte order); RFC 8785 uses
//     UTF-16 order, which differs only for keys containing supplementary-plane
//     (non-BMP) characters.
//   • numbers use the library's shortest round-trip format, which matches the
//     RFC 8785 ECMAScript form across the common range; very large/small
//     magnitudes may differ in exponential notation (e.g. "1E21" vs "1e+21").
// For in-toolchain hashing/dedup this is fully deterministic; for cross-impl
// RFC 8785 signing, account for the two notes above.

namespace json::detail {
// Transcode UTF-8 → UTF-16 code units, for RFC 8785 §3.2.3 key ordering (JCS
// sorts member names by UTF-16 code units, which differs from UTF-8/code-point
// order only for supplementary-plane characters — those use surrogate pairs).
inline ::std::u16string canon_utf8_to_utf16_(::std::string_view s) {
  ::std::u16string out;
  ::std::size_t i = 0;
  while (i < s.size()) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    uint32_t cp; int len;
    if (c < 0x80) { cp = c; len = 1; }
    else if ((c >> 5) == 0x6) { cp = c & 0x1F; len = 2; }
    else if ((c >> 4) == 0xE) { cp = c & 0x0F; len = 3; }
    else { cp = c & 0x07; len = 4; }
    for (int k = 1; k < len && i + static_cast<::std::size_t>(k) < s.size(); ++k)
      cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
    i += static_cast<::std::size_t>(len);
    if (cp < 0x10000) out += static_cast<char16_t>(cp);
    else {
      cp -= 0x10000;
      out += static_cast<char16_t>(0xD800 + (cp >> 10));
      out += static_cast<char16_t>(0xDC00 + (cp & 0x3FF));
    }
  }
  return out;
}

// Format a double as RFC 8785 / ECMAScript Number::toString (shortest round-trip,
// with the ECMAScript exponent rules: 'e+NN' / 'e-NN', integers without a point).
inline ::std::string canon_number_(double d) {
  if (d == 0.0) return "0";
  ::std::string s = to_json_str(d); // shortest decimal (Schubfach), maybe with E/.
  bool neg = false; ::std::size_t i = 0;
  if (!s.empty() && s[0] == '-') { neg = true; i = 1; }
  ::std::size_t ep = s.find_first_of("eE", i);
  ::std::string mant = (ep == ::std::string::npos) ? s.substr(i) : s.substr(i, ep - i);
  int exp10 = (ep == ::std::string::npos) ? 0 : ::std::atoi(s.c_str() + ep + 1);
  ::std::size_t dot = mant.find('.');
  ::std::string ipart = (dot == ::std::string::npos) ? mant : mant.substr(0, dot);
  ::std::string fpart = (dot == ::std::string::npos) ? ::std::string() : mant.substr(dot + 1);
  ::std::string digits = ipart + fpart;
  int point = static_cast<int>(ipart.size()) + exp10; // decimal point pos in `digits`
  ::std::size_t lead = 0;
  while (lead + 1 < digits.size() && digits[lead] == '0') { ++lead; --point; }
  digits.erase(0, lead);
  ::std::size_t tlen = digits.size();
  while (tlen > 1 && digits[tlen - 1] == '0') --tlen;
  digits.resize(tlen);
  const int k = static_cast<int>(digits.size());
  const int n = point;
  ::std::string out;
  if (neg) out += '-';
  if (k <= n && n <= 21) { out += digits; out.append(static_cast<::std::size_t>(n - k), '0'); }
  else if (0 < n && n <= 21) { out += digits.substr(0, static_cast<::std::size_t>(n)); out += '.'; out += digits.substr(static_cast<::std::size_t>(n)); }
  else if (-6 < n && n <= 0) { out += "0."; out.append(static_cast<::std::size_t>(-n), '0'); out += digits; }
  else {
    out += digits[0];
    if (k > 1) { out += '.'; out += digits.substr(1); }
    out += 'e';
    int e = n - 1;
    out += (e >= 0) ? '+' : '-';
    out += ::std::to_string(e >= 0 ? e : -e);
  }
  return out;
}

inline void canon_emit_(const json::Value &v, ::std::string &out) {
  if (v.is_object()) {
    ::std::vector<::std::pair<::std::u16string, ::std::pair<::std::string, json::Value>>> items;
    for (const auto &[k, val] : v.items()) {
      ::std::string dk = ::qbuem::json::detail::json_unescape(k);
      // Transcode BEFORE moving dk — argument evaluation order is unspecified, so
      // computing the UTF-16 sort key and std::move(dk) in one call would risk
      // transcoding a moved-from (empty) string.
      ::std::u16string u16 = canon_utf8_to_utf16_(dk);
      items.emplace_back(::std::move(u16), ::std::make_pair(::std::move(dk), val));
    }
    ::std::sort(items.begin(), items.end(),
                [](const auto &a, const auto &b) { return a.first < b.first; });
    out += '{';
    for (::std::size_t i = 0; i < items.size(); ++i) {
      if (i) out += ',';
      out += to_json_str(items[i].second.first); // canonical (minimal) key escaping
      out += ':';
      canon_emit_(items[i].second.second, out);
    }
    out += '}';
  } else if (v.is_array()) {
    out += '[';
    bool first = true;
    for (const auto &e : v.elements()) {
      if (!first) out += ',';
      first = false;
      canon_emit_(e, out);
    }
    out += ']';
  } else if (v.is_string()) {
    out += to_json_str(v.decoded()); // decode then re-escape minimally
  } else if (v.is_bool()) {
    out += v.as<bool>() ? "true" : "false";
  } else if (v.is_int()) {
    out += to_json_str(v.as<int64_t>());
  } else if (v.is_double()) {
    out += canon_number_(v.as<double>()); // RFC 8785 / ECMAScript Number::toString
  } else {
    out += "null";
  }
}
} // namespace json::detail

// Parse `json` and return its canonical form. Uses STRICT parsing (RFC 8259 +
// well-formed UTF-8) — a canonical form is only meaningful for valid input, and
// the signing/hashing use case must reject malformed data rather than silently
// canonicalize a best-effort interpretation. Throws qbuem::parse_error otherwise.
// canonicalize_to(buf, json) — APPEND the canonical form of `json` to `buf`,
// reusing its existing capacity (the caller owns the buffer). Same strict parsing
// and output as canonicalize(); throws qbuem::parse_error on malformed input.
inline void canonicalize_to(::std::string &buf, ::std::string_view json) {
  Document doc;
  Value root = parse_strict(doc, json);
  buf.reserve(buf.size() + json.size());
  json::detail::canon_emit_(root, buf);
}
[[nodiscard]] inline ::std::string canonicalize(::std::string_view json) {
  ::std::string out;
  canonicalize_to(out, json);
  return out;
}

// ── SAX-style event visitor ──────────────────────────────────────────────────
// qbuem::visit(value, handler) walks a parsed Value depth-first and emits an
// event for each node to `handler`, so you can transcode / inspect / fold JSON
// without navigating the DOM by hand.  This is an event walk over the (proven,
// fuzzed) tape parser — not a separate streaming parser; for data larger than
// RAM use NDJSON (read_lines).
//
// Derive a handler from qbuem::sax_handler and override only the events you care
// about; the rest default to no-ops.  Dispatch is static (no virtuals → zero
// overhead).  Every handler method returns bool — return false to ABORT the walk
// early (visit then returns false).  String/key values are the RAW on-the-wire
// slice (escaped, zero-copy), matching Value::as<std::string_view>(); decode with
// the value's own escapes if you need the logical text.
struct sax_handler {
  bool start_object() { return true; }
  bool end_object(::std::size_t /*member_count*/) { return true; }
  bool start_array() { return true; }
  bool end_array(::std::size_t /*element_count*/) { return true; }
  bool key(::std::string_view /*raw*/) { return true; }
  bool string(::std::string_view /*raw*/) { return true; }
  bool integer(int64_t) { return true; }
  bool real(double) { return true; }
  bool boolean(bool) { return true; }
  bool null() { return true; }
};

// Walk `v`, dispatching events to `h`.  Returns false iff a handler aborted.
// Recursion depth is bounded: `v` comes from the tape parser, which rejects input
// nested deeper than kMaxDepth (1024), so this walk cannot overflow the stack on
// adversarial input — the depth cap is enforced at parse time, not here.
template <typename H>
bool visit(const Value &v, H &h) {
  if (v.is_object()) {
    if (!h.start_object()) return false;
    ::std::size_t n = 0;
    for (const auto &[k, val] : v.items()) {
      if (!h.key(k)) return false;
      if (!visit(val, h)) return false;
      ++n;
    }
    return h.end_object(n);
  } else if (v.is_array()) {
    if (!h.start_array()) return false;
    ::std::size_t n = 0;
    for (const auto &e : v.elements()) {
      if (!visit(e, h)) return false;
      ++n;
    }
    return h.end_array(n);
  } else if (v.is_string()) {
    return h.string(v.template as<::std::string_view>());
  } else if (v.is_int()) {
    return h.integer(v.template as<int64_t>());
  } else if (v.is_double()) {
    return h.real(v.template as<double>());
  } else if (v.is_bool()) {
    return h.boolean(v.template as<bool>());
  } else {
    return h.null();
  }
}

// Parse `json` then visit it — the "stream events from text" one-liner. Throws
// qbuem::parse_error on invalid input. Returns false iff a handler aborted.
template <typename H>
bool sax_parse(::std::string_view json, H &h) {
  Document doc;
  Value root = parse(doc, json);
  return visit(root, h);
}

// ── RFC 6902 JSON Patch — functional applier + diff generation ───────────────
// qbuem::apply_patch(doc, patch) applies a JSON Patch and returns the new
// document as a string; qbuem::diff(from, to) computes the patch that takes one
// to the other. Unlike the in-place Value::patch() (overlay-based), this applier
// is purely functional — each op parses the current document and rebuilds it with
// the edit applied, so multi-op patches, array-index removal, pointer-token
// unescaping, and whole-document replacement all behave correctly.

namespace json::detail {

inline bool value_equal(const Value &a, const Value &b); // defined below (diff)

inline void p6902_push_(::std::string &out, bool &first, ::std::string_view j) {
  if (!first) out += ',';
  first = false;
  out.append(j);
}

// Split a JSON Pointer (RFC 6901) into decoded reference tokens.
inline ::std::vector<::std::string> p6902_tokens_(::std::string_view path) {
  ::std::vector<::std::string> toks;
  if (path.empty()) return toks; // whole document
  ::std::size_t i = (path[0] == '/') ? 1 : 0;
  ::std::string cur;
  for (; i <= path.size(); ++i) {
    if (i == path.size() || path[i] == '/') {
      toks.push_back(cur);
      cur.clear();
    } else if (path[i] == '~' && i + 1 < path.size()) {
      cur += (path[i + 1] == '0') ? '~' : (path[i + 1] == '1' ? '/' : path[i + 1]);
      ++i;
    } else {
      cur += path[i];
    }
  }
  return toks;
}

// op: 0=add, 1=remove, 2=replace.  Rebuild `v` to JSON with the node at
// tokens[ti..] edited; `nv` is the new value's JSON (for add/replace).  Returns
// nullopt if the path does not resolve (RFC 6902 failure).
inline ::std::optional<::std::string>
p6902_edit_(const Value &v, const ::std::vector<::std::string> &toks,
            ::std::size_t ti, int op, ::std::string_view nv) {
  if (ti == toks.size()) {
    if (op == 1) return ::std::nullopt; // remove whole document — unsupported
    return ::std::string(nv);           // add/replace whole document
  }
  const ::std::string &tok = toks[ti];
  const bool last = (ti + 1 == toks.size());
  if (v.is_object()) {
    ::std::string out = "{";
    bool first = true, found = false;
    for (const auto &[rawk, child] : v.items()) {
      if (::qbuem::json::detail::json_unescape(rawk) == tok) {
        found = true;
        if (last && op == 1) continue; // remove: drop this member
        ::std::string mv;
        if (last) {
          mv.assign(nv); // add/replace existing key
        } else {
          auto sub = p6902_edit_(child, toks, ti + 1, op, nv);
          if (!sub) return ::std::nullopt;
          mv = ::std::move(*sub);
        }
        if (!first) out += ',';
        first = false;
        out += '"';
        out.append(rawk);
        out += "\":";
        out += mv;
      } else {
        if (!first) out += ',';
        first = false;
        out += '"';
        out.append(rawk);
        out += "\":";
        out += child.dump();
      }
    }
    if (last && op == 0 && !found) { // add a new member
      if (!first) out += ',';
      first = false;
      out += to_json_str(tok);
      out += ':';
      out.append(nv);
      found = true;
    }
    if (!found) return ::std::nullopt; // replace/remove on a missing key, or
                                       // descend into a missing parent
    out += '}';
    return out;
  }
  if (v.is_array()) {
    const ::std::size_t n = v.size();
    const bool dash = (tok == "-");
    ::std::size_t idx = 0;
    if (!dash) {
      const char *b = tok.data(), *e = b + tok.size();
      auto [p, ec] = ::std::from_chars(b, e, idx);
      if (ec != ::std::errc{} || p != e) return ::std::nullopt;
    }
    ::std::string out = "[";
    bool first = true;
    if (!last) {
      if (dash || idx >= n) return ::std::nullopt;
      for (::std::size_t i = 0; i < n; ++i) {
        if (i == idx) {
          auto sub = p6902_edit_(v[i], toks, ti + 1, op, nv);
          if (!sub) return ::std::nullopt;
          p6902_push_(out, first, *sub);
        } else {
          p6902_push_(out, first, v[i].dump());
        }
      }
    } else if (op == 0) { // add/insert
      const ::std::size_t at = dash ? n : idx;
      if (at > n) return ::std::nullopt;
      for (::std::size_t i = 0; i < n; ++i) {
        if (i == at) p6902_push_(out, first, nv);
        p6902_push_(out, first, v[i].dump());
      }
      if (at == n) p6902_push_(out, first, nv);
    } else { // remove / replace at index
      if (dash || idx >= n) return ::std::nullopt;
      for (::std::size_t i = 0; i < n; ++i) {
        if (i == idx) {
          if (op == 1) continue; // remove
          p6902_push_(out, first, nv); // replace
        } else {
          p6902_push_(out, first, v[i].dump());
        }
      }
    }
    out += ']';
    return out;
  }
  return ::std::nullopt; // cannot descend into a scalar
}

// Read the JSON of the value at `path` in already-parsed `root` (for move/copy/
// test sources). nullopt if absent.
inline ::std::optional<::std::string>
p6902_value_at_(const Value &root, ::std::string_view path) {
  Value v = root;
  for (const auto &tok : p6902_tokens_(path)) {
    if (v.is_object()) {
      auto m = v.find(tok); // NB: matches raw key bytes
      if (!m) {
        // fall back to a decoded-key scan for escaped keys
        bool hit = false;
        for (const auto &[rk, cv] : v.items())
          if (::qbuem::json::detail::json_unescape(rk) == tok) { v = cv; hit = true; break; }
        if (!hit) return ::std::nullopt;
      } else {
        v = *m;
      }
    } else if (v.is_array()) {
      ::std::size_t idx = 0;
      const char *b = tok.data(), *e = b + tok.size();
      auto [p, ec] = ::std::from_chars(b, e, idx);
      if (ec != ::std::errc{} || p != e || idx >= v.size()) return ::std::nullopt;
      v = v[idx];
    } else {
      return ::std::nullopt;
    }
  }
  return v.dump();
}

// Apply one RFC 6902 op to `doc_json`, returning the new document JSON.
inline ::std::optional<::std::string>
p6902_apply_one_(::std::string_view doc_json, const Value &op_obj) {
  if (!op_obj.is_object()) return ::std::nullopt;
  const ::std::string op = op_obj["op"] | "";
  const ::std::string path = op_obj["path"] | "";
  if (op.empty() || (!path.empty() && path[0] != '/')) return ::std::nullopt;
  Document doc;
  Value root = ::qbuem::parse(doc, doc_json);
  const auto toks = p6902_tokens_(path);
  if (op == "add" || op == "replace") {
    Value val = op_obj["value"];
    if (!val.is_valid()) return ::std::nullopt;
    return p6902_edit_(root, toks, 0, op == "add" ? 0 : 2, val.dump());
  }
  if (op == "remove") {
    return p6902_edit_(root, toks, 0, 1, "");
  }
  if (op == "copy" || op == "move") {
    const ::std::string from = op_obj["from"] | "";
    if (from.empty() && (op_obj["from"] | "x") == "x") return ::std::nullopt;
    auto src = p6902_value_at_(root, from);
    if (!src) return ::std::nullopt;
    if (op == "move") {
      auto removed = p6902_edit_(root, p6902_tokens_(from), 0, 1, "");
      if (!removed) return ::std::nullopt;
      Document d2;
      Value r2 = ::qbuem::parse(d2, *removed);
      return p6902_edit_(r2, toks, 0, 0, *src);
    }
    return p6902_edit_(root, toks, 0, 0, *src);
  }
  if (op == "test") {
    Value val = op_obj["value"];
    auto cur = p6902_value_at_(root, path);
    if (!cur || !val.is_valid()) return ::std::nullopt;
    Document da, db;
    Value a = ::qbuem::parse(da, *cur);
    if (!value_equal(a, val)) return ::std::nullopt;
    return ::std::string(doc_json); // test passes — document unchanged
  }
  return ::std::nullopt; // unknown op
}
} // namespace json::detail

// Apply a whole RFC 6902 patch to `doc_json`. Throws qbuem::parse_error on
// malformed JSON; throws std::runtime_error if any op fails (per RFC 6902, a
// patch is all-or-nothing).
//
// Complexity: O(ops × docsize) — the functional applier reparses and rebuilds
// the whole document once per op, so a P-op patch over an N-byte document is
// O(P·N). This trades speed for correctness (multi-op patches, array-index
// removal, and pointer unescaping all round-trip); for a one-shot edit of a huge
// document, prefer the in-place Value::patch().
//
// apply_patch_to(buf, doc, patch) APPENDS the patched document to `buf` (the
// caller owns the buffer); apply_patch() is the convenience that returns a fresh
// string.
inline void apply_patch_to(::std::string &buf, ::std::string_view doc_json,
                           ::std::string_view patch_json) {
  Document pdoc;
  Value patch = parse(pdoc, patch_json);
  if (!patch.is_array())
    throw ::std::runtime_error("apply_patch: patch must be a JSON array");
  ::std::string cur(doc_json);
  for (const Value &op : patch.elements()) {
    auto next = json::detail::p6902_apply_one_(cur, op);
    if (!next)
      throw ::std::runtime_error("apply_patch: operation failed (bad path or op)");
    cur = ::std::move(*next); // settle: the next op sees this op's effect
  }
  buf += cur;
}
[[nodiscard]] inline ::std::string apply_patch(::std::string_view doc_json,
                                               ::std::string_view patch_json) {
  ::std::string out;
  apply_patch_to(out, doc_json, patch_json);
  return out;
}

// ── JSON diff (RFC 6902 patch generation) ────────────────────────────────────
// qbuem::diff(from, to) computes a JSON Patch (RFC 6902) that, applied to `from`,
// yields `to` — for sending only the delta (real-time state sync). The inverse of
// apply_patch. Numbers compare by value (1 == 1.0), strings by decoded text.
// Arrays diff element-wise (a length decrease emits one whole-array replace).

// Deep value equality: numbers by numeric value, strings by decoded text.
// Find a member of `obj` whose key equals the (decoded) `raw_key`. Fast path is
// a raw byte match (the common case — both docs escape keys the same way); the
// slow path compares decoded keys so two spellings of the same key (e.g. "a" vs
// "a") are treated as equal.
namespace json::detail {
inline ::std::optional<Value> find_by_decoded_key_(const Value &obj,
                                                   ::std::string_view raw_key) {
  if (auto m = obj.find(raw_key)) return m;
  const ::std::string want = ::qbuem::json::detail::json_unescape(raw_key);
  for (const auto &[rk, v] : obj.items())
    if (::qbuem::json::detail::json_unescape(rk) == want) return v;
  return ::std::nullopt;
}

inline bool value_equal(const Value &a, const Value &b) {
  if (a.is_object() && b.is_object()) {
    ::std::size_t na = 0, nb = 0;
    for (const auto &[k, va] : a.items()) {
      ++na;
      auto ob = find_by_decoded_key_(b, k);
      if (!ob || !value_equal(va, *ob)) return false;
    }
    for (const auto &kv : b.items()) { (void)kv; ++nb; }
    return na == nb;
  }
  if (a.is_array() && b.is_array()) {
    if (a.size() != b.size()) return false;
    for (::std::size_t i = 0; i < a.size(); ++i)
      if (!value_equal(a[i], b[i])) return false;
    return true;
  }
  if (a.is_string() && b.is_string()) return a.decoded() == b.decoded();
  // Integers compare exactly (a double compare would equate e.g. 2^53 and
  // 2^53+1); only mixed/real numbers fall back to a double compare so 1 == 1.0.
  if (a.is_int() && b.is_int())
    return a.template as<int64_t>() == b.template as<int64_t>();
  if (a.is_number() && b.is_number())
    return a.template as<double>() == b.template as<double>();
  if (a.is_bool() && b.is_bool())
    return a.template as<bool>() == b.template as<bool>();
  if (a.is_null() && b.is_null()) return true;
  return false; // differing type
}

inline ::std::string diff_jptr_escape_(::std::string_view k) {
  ::std::string s;
  s.reserve(k.size());
  for (char c : k) {
    if (c == '~') s += "~0";
    else if (c == '/') s += "~1";
    else s += c;
  }
  return s;
}
inline void diff_op_(::std::string &out, bool &first, const char *op,
                     const ::std::string &path) {
  if (!first) out += ',';
  first = false;
  out += R"({"op":")";
  out += op;
  out += R"(","path":)";
  out += to_json_str(path);
  out += '}';
}
inline void diff_op_value_(::std::string &out, bool &first, const char *op,
                           const ::std::string &path, const Value &v) {
  if (!first) out += ',';
  first = false;
  out += R"({"op":")";
  out += op;
  out += R"(","path":)";
  out += to_json_str(path);
  out += R"(,"value":)";
  out += v.dump();
  out += '}';
}
inline void diff_emit_(const Value &from, const Value &to,
                       const ::std::string &path, ::std::string &out,
                       bool &first) {
  if (value_equal(from, to)) return;
  if (from.is_object() && to.is_object()) {
    for (const auto &[k, fv] : from.items()) {
      (void)fv;
      if (!find_by_decoded_key_(to, k)) // key removed (match by decoded name)
        diff_op_(out, first, "remove",
                 path + "/" +
                     diff_jptr_escape_(::qbuem::json::detail::json_unescape(k)));
    }
    for (const auto &[k, tv] : to.items()) {
      const ::std::string p =
          path + "/" + diff_jptr_escape_(::qbuem::json::detail::json_unescape(k));
      auto fv = find_by_decoded_key_(from, k);
      if (!fv) diff_op_value_(out, first, "add", p, tv);
      else diff_emit_(*fv, tv, p, out, first);
    }
  } else if (from.is_array() && to.is_array()) {
    const ::std::size_t la = from.size(), lb = to.size();
    if (lb < la) {
      diff_op_value_(out, first, "replace", path, to); // shrink → whole-array
    } else {
      for (::std::size_t i = 0; i < la; ++i)
        diff_emit_(from[i], to[i], path + "/" + ::std::to_string(i), out, first);
      for (::std::size_t i = la; i < lb; ++i)
        diff_op_value_(out, first, "add", path + "/-", to[i]);
    }
  } else {
    diff_op_value_(out, first, "replace", path, to);
  }
}
} // namespace json::detail

// diff_to(buf, from, to) — APPEND the RFC 6902 patch (a JSON array) taking
// parsed `from` to `to` onto `buf`, reusing its capacity (the caller owns the
// buffer). diff() is the convenience that returns a fresh string.
inline void diff_to(::std::string &buf, const Value &from, const Value &to) {
  buf += '[';
  bool first = true;
  json::detail::diff_emit_(from, to, ::std::string(), buf, first);
  buf += ']';
}
// Parse both JSON strings, then diff them onto `buf`. Throws on invalid input.
inline void diff_to(::std::string &buf, ::std::string_view from_json,
                    ::std::string_view to_json) {
  Document fdoc, tdoc;
  Value f = parse(fdoc, from_json);
  Value t = parse(tdoc, to_json);
  diff_to(buf, f, t);
}
// Returns an RFC 6902 patch (JSON array string) taking parsed `from` to `to`.
[[nodiscard]] inline ::std::string diff(const Value &from, const Value &to) {
  ::std::string out;
  diff_to(out, from, to);
  return out;
}
// Parse both JSON strings and diff them. Throws on invalid input.
[[nodiscard]] inline ::std::string diff(::std::string_view from_json,
                                        ::std::string_view to_json) {
  ::std::string out;
  diff_to(out, from_json, to_json);
  return out;
}

// ── JSONPath (RFC 9535) ──────────────────────────────────────────────────────
// qbuem::query(root, "$.store.book[?@.price<10].title") returns every Value the
// query selects, in document order.  Supported:
//   - segments: root `$`, member access (`.name` / `['name']` / `["name"]`),
//     array index incl. negative (`[0]`, `[-1]`), wildcard (`.*` / `[*]`),
//     recursive descent (`..`), slices (`[start:end:step]`), unions
//     (`[0, 2, 'k']`).
//   - filter selectors `[?<expr>]` (RFC 9535 §2.3.5): comparisons (`==` `!=` `<`
//     `<=` `>` `>=`), existence tests (a bare relative/absolute query is true iff
//     it selects ≥1 node), the logical operators `&&` `||` `!` with parentheses,
//     literals (numbers, `'...'`/`"..."` strings, `true`, `false`, `null`),
//     singular queries (`@.a.b`, `$.x[0]`) as comparison operands, and the
//     non-regex functions `length()`, `count()`, `value()`.
//
// NOT supported, by design: the I-Regexp functions `match()` and `search()` —
// they require a regular-expression engine, which has no place in a single-header
// zero-dependency library; a query using either throws qbuem::parse_error. Pre-
// filter with your own regex if you need them.
//
// A syntactically malformed query throws qbuem::parse_error; a valid query that
// matches nothing returns an empty vector.  Returned Values view into the same
// document as `root`, so that document must outlive them.
namespace json::detail::jsonpath {

struct FilterExpr; // filter-expression AST root (shared_ptr-referenced)
struct JpSegment;  // a path segment (referenced from a filter-query)

struct JpSelector {
  enum class Kind { Name, Wildcard, Index, Slice, Filter };
  Kind kind;
  ::std::string name;                  // Kind::Name
  int64_t index = 0;                   // Kind::Index
  int64_t s_start = 0, s_end = 0, s_step = 1; // Kind::Slice
  bool has_start = false, has_end = false;
  ::std::shared_ptr<FilterExpr> filter; // Kind::Filter
};
struct JpSegment {
  bool descendant = false;             // leading `..`
  bool spaced = false;                 // whitespace inside the brackets
  ::std::vector<JpSelector> selectors; // union of ≥1
};

// ── Filter-expression AST (RFC 9535 §2.3.5) ──────────────────────────────────
// Singular query (`@`/`$` + only name/index steps): selects ≤1 node, usable as a
// comparison operand.
struct SingularQuery {
  bool from_root = false;              // `$` vs `@`
  struct Step { bool is_index; ::std::string name; int64_t index; };
  ::std::vector<Step> steps;
};
// Filter query (`@`/`$` + arbitrary segments): used in existence tests and as the
// argument to count()/value(); may select any number of nodes.
struct FilterQuery {
  bool from_root = false;
  ::std::vector<JpSegment> segs;
};
// A comparison operand or function argument.
struct Comparable {
  enum class T { Null, Bool, Int, Dbl, Str, Singular, Length, Count, Value } t;
  bool b = false;
  int64_t i = 0;
  double d = 0;
  ::std::string s;                          // Str literal
  ::std::shared_ptr<SingularQuery> sq;      // Singular
  ::std::shared_ptr<Comparable> len_arg;    // Length(arg)
  ::std::shared_ptr<FilterQuery> fq;        // Count(query) / Value(query)
};
// A logical-expression node.
struct FilterExpr {
  enum class T { Or, And, Not, Cmp, Exists } t;
  ::std::vector<FilterExpr> kids;           // Or/And operands, or Not's one child
  Comparable lhs, rhs;                      // Cmp
  int op = 0;                               // Cmp op: 0..5 == != < <= > >=
  ::std::shared_ptr<FilterQuery> exists;    // Exists
};

struct JpParser {
  const char *p;
  const char *begin;
  const char *end;
  size_t fdepth = 0; // filter-expression recursion depth (DoS guard)

  // Every level of filter nesting (parentheses, `!`, and nested `[?...]`) passes
  // through parse_unary exactly once; cap the depth so a pathologically nested
  // query string can't overflow the stack (mirrors the tape parser's kMaxDepth).
  static constexpr size_t kFilterMaxDepth = 512;
  struct DepthGuard {
    size_t &d;
    explicit DepthGuard(size_t &x) : d(x) { ++d; }
    ~DepthGuard() { --d; }
  };

  [[noreturn]] void fail(const char *msg) const {
    ::qbuem::json::throw_parse_error(
        msg, p, ::std::string_view(begin, static_cast<size_t>(end - begin)));
  }
  void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p; }

  // Parse a quoted name selector ('...' or "...") per RFC 9535 §2.3.1.1: the JSON
  // string grammar including \uXXXX (and surrogate pairs). Returns the decoded
  // UTF-8 name. Rejects unescaped control characters, invalid escapes, and a
  // backslash-escaped non-matching quote (\" is only legal inside "...", \' only
  // inside '...').
  ::std::string parse_quoted(char q) {
    ::std::string out;
    ++p; // opening quote
    auto hex4 = [&]() -> uint32_t {
      uint32_t v = 0;
      for (int i = 0; i < 4; ++i) {
        if (p >= end) fail("JSONPath: unterminated \\u escape");
        char h = *p++;
        uint32_t d;
        if (h >= '0' && h <= '9') d = static_cast<uint32_t>(h - '0');
        else if (h >= 'a' && h <= 'f') d = static_cast<uint32_t>(h - 'a' + 10);
        else if (h >= 'A' && h <= 'F') d = static_cast<uint32_t>(h - 'A' + 10);
        else { fail("JSONPath: invalid hex digit in \\u escape"); }
        v = (v << 4) | d;
      }
      return v;
    };
    auto emit_cp = [&](uint32_t cp) {
      if (cp <= 0x7F) out += static_cast<char>(cp);
      else if (cp <= 0x7FF) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
      } else if (cp <= 0xFFFF) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
      } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
      }
    };
    while (p < end && *p != q) {
      unsigned char c = static_cast<unsigned char>(*p++);
      if (c == '\\') {
        if (p >= end) fail("JSONPath: unterminated escape");
        char e = *p++;
        switch (e) {
          case 'b': out += '\b'; break;
          case 'f': out += '\f'; break;
          case 'n': out += '\n'; break;
          case 'r': out += '\r'; break;
          case 't': out += '\t'; break;
          case '/': out += '/'; break;
          case '\\': out += '\\'; break;
          case 'u': {
            uint32_t cp = hex4();
            if (cp >= 0xD800 && cp <= 0xDBFF) { // high surrogate: a low MUST follow
              if (!(p + 1 < end && p[0] == '\\' && p[1] == 'u'))
                fail("JSONPath: lone high surrogate in \\u escape");
              p += 2;
              uint32_t lo = hex4();
              if (lo < 0xDC00 || lo > 0xDFFF)
                fail("JSONPath: high surrogate not followed by a low surrogate");
              cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
            } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
              fail("JSONPath: lone low surrogate in \\u escape");
            }
            emit_cp(cp);
            break;
          }
          default:
            if (e == q) out += q;       // \" inside "...", or \' inside '...'
            else fail("JSONPath: invalid escape in string selector");
            break;
        }
      } else if (c <= 0x1F) {
        fail("JSONPath: unescaped control character in string selector");
      } else {
        out += static_cast<char>(c);
      }
    }
    if (p >= end) fail("JSONPath: unterminated string");
    ++p; // closing quote
    return out;
  }

  // Parse an optionally-signed integer; returns it and whether any digit was read.
  // RFC 9535 §2.3.3/§2.3.4 `int`: optional '-' then a single 0 or a non-zero
  // leading digit run. No '+', no leading zeros, no '-0'. The value must be in
  // the I-JSON range ±(2^53 − 1). Returns false (without consuming) otherwise.
  bool parse_int(int64_t &out) {
    ws();
    const char *s = p;
    const bool neg = (p < end && *p == '-');
    if (neg) ++p;
    if (p >= end || *p < '0' || *p > '9') { p = s; return false; } // need a digit
    const char *num = p;
    if (*p == '0') {
      ++p;
      if (p < end && *p >= '0' && *p <= '9') { p = s; return false; } // "01"
      if (neg) { p = s; return false; }                              // "-0"
    } else {
      while (p < end && *p >= '0' && *p <= '9') ++p;
    }
    int64_t mag;
    auto [ptr, ec] = ::std::from_chars(num, p, mag);
    (void)ptr;
    if (ec != ::std::errc{}) { p = s; return false; } // overflow
    constexpr int64_t kMax = 9007199254740991LL; // 2^53 − 1
    if (mag > kMax) { p = s; return false; }
    out = neg ? -mag : mag;
    return true;
  }

  // Parse one selector inside `[...]` (already past `[`, positioned at selector).
  JpSelector parse_bracket_selector() {
    ws();
    if (p >= end) fail("JSONPath: unexpected end of selector");
    if (*p == '?') return parse_filter_selector();
    if (*p == '*') { ++p; return {JpSelector::Kind::Wildcard, {}, 0, 0, 0, 1, false, false, {}}; }
    if (*p == '\'' || *p == '"') {
      JpSelector s; s.kind = JpSelector::Kind::Name; s.name = parse_quoted(*p); return s;
    }
    // index or slice: [int] [: [int] [: [int]]]
    JpSelector s;
    int64_t a;
    bool has_a = parse_int(a);
    ws();
    if (p < end && *p == ':') {
      s.kind = JpSelector::Kind::Slice;
      s.has_start = has_a; if (has_a) s.s_start = a;
      ++p; // ':'
      int64_t b;
      if (parse_int(b)) { s.has_end = true; s.s_end = b; }
      ws();
      if (p < end && *p == ':') {
        ++p;
        int64_t st;
        if (parse_int(st)) s.s_step = st;
      }
      return s;
    }
    if (!has_a) fail("JSONPath: expected name, index, slice, or '*'");
    s.kind = JpSelector::Kind::Index; s.index = a; return s;
  }

  // Parse exactly one segment (`.name` / `..name` / `[selectors]` / `.*` / `..*`)
  // if one starts at the current position; returns false (without consuming) if
  // the next token cannot begin a segment.  Shared by parse() and filter-queries.
  bool parse_one_segment(JpSegment &seg) {
    ws();
    if (p >= end) return false;
    if (*p == '.' && p + 1 < end && p[1] == '.') {
      seg.descendant = true;
      p += 2;
      // `..` may be followed by a name, `*`, or `[selectors]`.
      if (p < end && *p == '[') {
        ++p;
        parse_bracket_list(seg);
      } else if (p < end && *p == '*') {
        ++p; seg.selectors.push_back({JpSelector::Kind::Wildcard, {}, 0, 0, 0, 1, false, false, {}});
      } else {
        JpSelector s; s.kind = JpSelector::Kind::Name; s.name = parse_member_name();
        if (s.name.empty()) fail("JSONPath: expected member name after '..'");
        seg.selectors.push_back(std::move(s));
      }
      return true;
    }
    if (*p == '.') {
      ++p;
      if (p < end && *p == '*') { ++p; seg.selectors.push_back({JpSelector::Kind::Wildcard, {}, 0, 0, 0, 1, false, false, {}}); }
      else {
        JpSelector s; s.kind = JpSelector::Kind::Name; s.name = parse_member_name();
        if (s.name.empty()) fail("JSONPath: expected member name after '.'");
        seg.selectors.push_back(std::move(s));
      }
      return true;
    }
    if (*p == '[') {
      ++p;
      parse_bracket_list(seg);
      return true;
    }
    return false;
  }

  ::std::vector<JpSegment> parse() {
    ::std::vector<JpSegment> segs;
    // RFC 9535: a query has NO leading whitespace (whitespace is only allowed
    // *between* segments) and NO trailing whitespace.
    if (p >= end || *p != '$')
      fail("JSONPath: query must start with '$' (no leading whitespace)");
    ++p;
    while (true) {
      const char *ws_start = p;
      ws();
      if (p >= end) {
        if (p != ws_start) fail("JSONPath: trailing whitespace");
        break;
      }
      JpSegment seg;
      if (!parse_one_segment(seg)) fail("JSONPath: expected '.', '..', or '['");
      segs.push_back(std::move(seg));
    }
    return segs;
  }

  // Parse a comma-separated selector list, consuming the closing `]`.
  void parse_bracket_list(JpSegment &seg) {
    while (true) {
      const char *s = p;
      ws();
      seg.spaced |= p != s;
      seg.selectors.push_back(parse_bracket_selector());
      s = p;
      ws();
      seg.spaced |= p != s;
      if (p < end && *p == ',') { ++p; continue; }
      if (p < end && *p == ']') { ++p; return; }
      fail("JSONPath: expected ',' or ']' in selector list");
    }
  }

  // Dotted member name (unquoted): a run of name chars.  Stops at structural and
  // filter-operator characters so `@.price<10` reads the name as `price`.
  ::std::string parse_member_name() {
    const char *s = p;
    // RFC 9535 member-name-shorthand name-first = ALPHA / "_" / non-ASCII (no
    // digit, no `*`, no operator); name-char adds DIGIT. With QBUEM_JSON_RELAXED
    // the rest is read with a lenient terminator set (so `$.content-type` works;
    // the standard spelling is `$['content-type']`).
    if (p >= end) return {};
    unsigned char f0 = static_cast<unsigned char>(*p);
    if (!((f0 >= 'A' && f0 <= 'Z') || (f0 >= 'a' && f0 <= 'z') || f0 == '_' || f0 >= 0x80))
      return {};
    ++p;
    while (p < end) {
      char c = *p;
      if constexpr (!kRelaxed)
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' ||
              (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80))
          break;
      if (c == '.' || c == '[' || c == ']' || c == ' ' || c == '\t' ||
          c == '\n' || c == '\r' || c == ',' || c == '=' || c == '!' ||
          c == '<' || c == '>' || c == '&' || c == '|' || c == '(' ||
          c == ')')
        break;
      ++p;
    }
    return ::std::string(s, static_cast<size_t>(p - s));
  }

  // ── Filter-expression parsing (RFC 9535 §2.3.5) ────────────────────────────
  void expect_char(char ch, const char *msg) {
    ws();
    if (p >= end || *p != ch) fail(msg);
    ++p;
  }

  // `[?<logical-expr>]` — the `?` is current; the closing `]` is left for the
  // surrounding bracket-list to consume.
  JpSelector parse_filter_selector() {
    ++p; // '?'
    JpSelector s;
    s.kind = JpSelector::Kind::Filter;
    s.filter = ::std::make_shared<FilterExpr>(parse_logical_or());
    return s;
  }

  FilterExpr parse_logical_or() {
    FilterExpr first = parse_logical_and();
    ws();
    if (!(p + 1 < end && p[0] == '|' && p[1] == '|')) return first;
    FilterExpr node;
    node.t = FilterExpr::T::Or;
    node.kids.push_back(::std::move(first));
    while (p + 1 < end && p[0] == '|' && p[1] == '|') {
      p += 2;
      node.kids.push_back(parse_logical_and());
      ws();
    }
    return node;
  }

  FilterExpr parse_logical_and() {
    FilterExpr first = parse_unary();
    ws();
    if (!(p + 1 < end && p[0] == '&' && p[1] == '&')) return first;
    FilterExpr node;
    node.t = FilterExpr::T::And;
    node.kids.push_back(::std::move(first));
    while (p + 1 < end && p[0] == '&' && p[1] == '&') {
      p += 2;
      node.kids.push_back(parse_unary());
      ws();
    }
    return node;
  }

  FilterExpr parse_unary() {
    DepthGuard guard(fdepth);
    if (fdepth > kFilterMaxDepth) fail("JSONPath: filter expression nested too deeply");
    ws();
    if (p < end && *p == '!' && !(p + 1 < end && p[1] == '=')) {
      ++p;
      ws();
      if (!kRelaxed && p < end && *p == '!')
        fail("JSONPath: '!' cannot be repeated; use parentheses");
      FilterExpr node;
      node.t = FilterExpr::T::Not;
      node.kids.push_back(parse_unary());
      return node;
    }
    return parse_primary();
  }

  FilterExpr parse_primary() {
    ws();
    if (p >= end) fail("JSONPath: expected a filter expression");
    if (*p == '(') {
      ++p;
      FilterExpr e = parse_logical_or();
      expect_char(')', "JSONPath: expected ')' in filter expression");
      return e;
    }
    // A query (`@`/`$`) is either a singular-query comparison operand or a
    // filter-query existence test; everything else (literal/function) must be the
    // left operand of a comparison.
    if (*p == '@' || *p == '$') {
      FilterQuery fq = parse_filter_query();
      const int op = parse_comp_op();
      if (op < 0) { // existence test
        FilterExpr e;
        e.t = FilterExpr::T::Exists;
        e.exists = ::std::make_shared<FilterQuery>(::std::move(fq));
        return e;
      }
      FilterExpr e;
      e.t = FilterExpr::T::Cmp;
      e.op = op;
      if (!filter_query_to_singular(fq, e.lhs))
        fail("JSONPath: left side of a comparison must be a singular query");
      e.rhs = parse_comparable();
      return e;
    }
    Comparable lhs = parse_comparable();
    const int op = parse_comp_op();
    if (op < 0)
      fail("JSONPath: expected a comparison operator (a bare literal is not a "
           "valid filter test)");
    FilterExpr e;
    e.t = FilterExpr::T::Cmp;
    e.op = op;
    e.lhs = ::std::move(lhs);
    e.rhs = parse_comparable();
    return e;
  }

  // Comparison operator → 0..5 (== != < <= > >=), or -1 if none is present.
  int parse_comp_op() {
    ws();
    if (p + 1 < end) {
      if (p[0] == '=' && p[1] == '=') { p += 2; return 0; }
      if (p[0] == '!' && p[1] == '=') { p += 2; return 1; }
      if (p[0] == '<' && p[1] == '=') { p += 2; return 3; }
      if (p[0] == '>' && p[1] == '=') { p += 2; return 5; }
    }
    if (p < end && *p == '<') { ++p; return 2; }
    if (p < end && *p == '>') { ++p; return 4; }
    return -1;
  }

  Comparable parse_comparable() {
    ws();
    if (p >= end) fail("JSONPath: expected a value in filter expression");
    const char c = *p;
    if (c == '@' || c == '$') {
      Comparable cv;
      cv.t = Comparable::T::Singular;
      cv.sq = ::std::make_shared<SingularQuery>(parse_singular_query());
      return cv;
    }
    if (c == '\'' || c == '"') {
      Comparable cv;
      cv.t = Comparable::T::Str;
      cv.s = parse_quoted(c);
      return cv;
    }
    if (c == '-' || (c >= '0' && c <= '9')) return parse_number_comparable();
    // identifier: keyword literal (true/false/null) or function call
    const char *s = p;
    while (p < end && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                       (*p >= '0' && *p <= '9') || *p == '_'))
      ++p;
    ::std::string id(s, static_cast<size_t>(p - s));
    if (id == "true") { Comparable cv; cv.t = Comparable::T::Bool; cv.b = true; return cv; }
    if (id == "false") { Comparable cv; cv.t = Comparable::T::Bool; cv.b = false; return cv; }
    if (id == "null") { Comparable cv; cv.t = Comparable::T::Null; return cv; }
    // RFC 9535 function-expr: the name is immediately followed by '(' — NO
    // whitespace between the function name and the opening parenthesis.
    if (p < end && *p == '(') {
      ++p;
      if (id == "length") {
        Comparable cv; cv.t = Comparable::T::Length;
        cv.len_arg = ::std::make_shared<Comparable>(parse_comparable());
        expect_char(')', "JSONPath: expected ')' after length() argument");
        return cv;
      }
      if (id == "count") {
        Comparable cv; cv.t = Comparable::T::Count;
        cv.fq = ::std::make_shared<FilterQuery>(parse_filter_query());
        expect_char(')', "JSONPath: expected ')' after count() argument");
        return cv;
      }
      if (id == "value") {
        Comparable cv; cv.t = Comparable::T::Value;
        cv.fq = ::std::make_shared<FilterQuery>(parse_filter_query());
        expect_char(')', "JSONPath: expected ')' after value() argument");
        return cv;
      }
      if (id == "match" || id == "search")
        fail("JSONPath: match()/search() (I-Regexp) are not supported");
      fail("JSONPath: unknown function in filter expression");
    }
    fail("JSONPath: unexpected token in filter expression");
  }

  // RFC 9535: no whitespace inside the brackets of a singular query.
  void no_space_() {
    const char *s = p;
    ws();
    if (!kRelaxed && p != s)
      fail("JSONPath: whitespace inside the brackets of a singular query");
  }
  // A singular query: `@`/`$` then only single name/index steps (no wildcard,
  // descent, slice, union, or filter).  Selects at most one node.
  SingularQuery parse_singular_query() {
    SingularQuery q;
    ws();
    if (p < end && *p == '$') { q.from_root = true; ++p; }
    else if (p < end && *p == '@') { ++p; }
    else fail("JSONPath: a query must start with '@' or '$'");
    while (true) {
      ws(); // RFC 9535: whitespace is allowed between segments of a query
      if (p < end && *p == '.' && !(p + 1 < end && p[1] == '.')) {
        ++p;
        SingularQuery::Step st; st.is_index = false; st.index = 0;
        st.name = parse_member_name();
        if (st.name.empty()) fail("JSONPath: expected member name in singular query");
        q.steps.push_back(::std::move(st));
      } else if (p < end && *p == '[') {
        ++p;
        no_space_();
        SingularQuery::Step st;
        if (p < end && (*p == '\'' || *p == '"')) {
          st.is_index = false; st.index = 0; st.name = parse_quoted(*p);
        } else {
          int64_t idx;
          if (!parse_int(idx))
            fail("JSONPath: singular query brackets accept only a name or index");
          st.is_index = true; st.index = idx;
        }
        no_space_();
        expect_char(']', "JSONPath: expected ']' in singular query");
        q.steps.push_back(::std::move(st));
      } else {
        break;
      }
    }
    return q;
  }

  // A filter query: `@`/`$` then arbitrary segments.  May select many nodes.
  FilterQuery parse_filter_query() {
    FilterQuery q;
    ws();
    if (p < end && *p == '$') { q.from_root = true; ++p; }
    else if (p < end && *p == '@') { ++p; }
    else fail("JSONPath: a query must start with '@' or '$'");
    JpSegment seg;
    while (parse_one_segment(seg)) {
      q.segs.push_back(::std::move(seg));
      seg = JpSegment{};
    }
    return q;
  }

  // RFC 9535 §2.3.5.2.1 number: (int / "-0") [frac] [exp]. int = "0" / (["-"]
  // [1-9][0-9]*). Strictly rejects leading zeros, a missing fractional digit
  // ("1."), and a missing exponent digit ("1e").
  Comparable parse_number_comparable() {
    const char *s = p;
    if (p < end && *p == '-') ++p;
    if (p >= end || *p < '0' || *p > '9') fail("JSONPath: invalid number literal");
    if (*p == '0') ++p;                              // lone 0 (or -0)
    else while (p < end && *p >= '0' && *p <= '9') ++p;
    if (p < end && *p >= '0' && *p <= '9') fail("JSONPath: leading zero in number");
    bool is_dbl = false;
    if (p < end && *p == '.') {
      is_dbl = true; ++p;
      if (p >= end || *p < '0' || *p > '9') fail("JSONPath: no digit after '.'");
      while (p < end && *p >= '0' && *p <= '9') ++p;
    }
    if (p < end && (*p == 'e' || *p == 'E')) {
      is_dbl = true; ++p;
      if (p < end && (*p == '+' || *p == '-')) ++p;
      if (p >= end || *p < '0' || *p > '9') fail("JSONPath: no digit in exponent");
      while (p < end && *p >= '0' && *p <= '9') ++p;
    }
    Comparable cv;
    if (is_dbl) {
      cv.t = Comparable::T::Dbl;
      cv.d = ::qbuem::json::detail::qj_nc::parse_f64(s, p);
    } else {
      int64_t v;
      auto [ptr, ec] = ::std::from_chars(s, p, v);
      (void)ptr;
      if (ec != ::std::errc{}) { // out of int64 range → fall back to double
        cv.t = Comparable::T::Dbl;
        cv.d = ::qbuem::json::detail::qj_nc::parse_f64(s, p);
      } else {
        cv.t = Comparable::T::Int; cv.i = v;
      }
    }
    return cv;
  }

  // Reinterpret a parsed filter-query as a singular query (name/index steps
  // only); false if any segment is descendant, a union, or a non-name/index
  // selector.
  bool filter_query_to_singular(const FilterQuery &fq, Comparable &out) {
    auto sq = ::std::make_shared<SingularQuery>();
    sq->from_root = fq.from_root;
    for (const JpSegment &seg : fq.segs) {
      if (seg.descendant || seg.selectors.size() != 1) return false;
      if (!kRelaxed && seg.spaced) return false; // see no_space_()
      const JpSelector &s = seg.selectors[0];
      if (s.kind == JpSelector::Kind::Name) {
        sq->steps.push_back({false, s.name, 0});
      } else if (s.kind == JpSelector::Kind::Index) {
        sq->steps.push_back({true, ::std::string(), s.index});
      } else {
        return false;
      }
    }
    out.t = Comparable::T::Singular;
    out.sq = ::std::move(sq);
    return true;
  }
};

// Mutually-recursive evaluator: a filter selector evaluates a filter expression,
// whose existence tests / count() / value() run sub-queries (apply_segments),
// which may themselves apply more filter selectors.
inline ::std::vector<Value> apply_segments(const Value &start,
                                           const ::std::vector<JpSegment> &segs,
                                           const Value &root);
inline bool filter_eval(const FilterExpr &e, const Value &cur, const Value &root);

// Recursion is bounded by the parser's kMaxDepth (1024) — `v` views a parsed
// tape, which cannot be nested deeper than the parser allowed, so `$..` over
// adversarial input can't overflow the stack.
inline void jp_collect_descendants(const Value &v, ::std::vector<Value> &out) {
  out.push_back(v);
  if (v.is_object()) {
    for (const auto &[k, val] : v.items()) { (void)k; jp_collect_descendants(val, out); }
  } else if (v.is_array()) {
    for (const auto &e : v.elements()) jp_collect_descendants(e, out);
  }
}

inline void jp_apply_selector(const Value &v, const JpSelector &s,
                              const Value &root, ::std::vector<Value> &out) {
  using K = JpSelector::Kind;
  if (s.kind == K::Filter) {
    // RFC 9535: a filter selector selects array elements and object member values
    // for which the expression tests true (current node `@` = each child).
    if (v.is_array()) {
      for (const auto &e : v.elements())
        if (filter_eval(*s.filter, e, root)) out.push_back(e);
    } else if (v.is_object()) {
      for (const auto &[k, val] : v.items()) { (void)k; if (filter_eval(*s.filter, val, root)) out.push_back(val); }
    }
    return;
  }
  if (s.kind == K::Name) {
    if (v.is_object()) {
      // Fast path: raw on-the-wire byte match (the common case).
      Value m = v[std::string_view(s.name)];
      if (m.is_valid()) { out.push_back(m); return; }
      // Slow path: the member's key may be escaped on the wire (control chars,
      // \uXXXX, surrogate pairs), so its raw bytes differ from the decoded
      // selector name. Compare decoded keys.
      for (const auto &[rk, val] : v.items())
        if (::qbuem::json::detail::json_unescape(rk) == s.name) { out.push_back(val); return; }
    }
  } else if (s.kind == K::Wildcard) {
    if (v.is_object()) { for (const auto &[k, val] : v.items()) { (void)k; out.push_back(val); } }
    else if (v.is_array()) { for (const auto &e : v.elements()) out.push_back(e); }
  } else if (s.kind == K::Index) {
    if (v.is_array()) {
      const int64_t n = static_cast<int64_t>(v.size());
      int64_t i = s.index < 0 ? n + s.index : s.index;
      if (i >= 0 && i < n) { Value e = v[static_cast<size_t>(i)]; if (e.is_valid()) out.push_back(e); }
    }
  } else { // Slice
    if (!v.is_array()) return;
    const int64_t n = static_cast<int64_t>(v.size());
    const int64_t step = s.s_step;
    if (step == 0) return; // RFC: step 0 selects nothing
    auto norm = [n](int64_t i) { return i >= 0 ? i : n + i; };
    if (step > 0) {
      int64_t lo = s.has_start ? norm(s.s_start) : 0;
      int64_t hi = s.has_end ? norm(s.s_end) : n;
      lo = lo < 0 ? 0 : (lo > n ? n : lo);
      hi = hi < 0 ? 0 : (hi > n ? n : hi);
      for (int64_t i = lo; i < hi; i += step) { Value e = v[static_cast<size_t>(i)]; if (e.is_valid()) out.push_back(e); }
    } else {
      int64_t up = s.has_start ? norm(s.s_start) : n - 1;
      int64_t lo = s.has_end ? norm(s.s_end) : -n - 1;
      up = up < -1 ? -1 : (up > n - 1 ? n - 1 : up);
      lo = lo < -1 ? -1 : (lo > n - 1 ? n - 1 : lo);
      for (int64_t i = up; i > lo; i += step) { Value e = v[static_cast<size_t>(i)]; if (e.is_valid()) out.push_back(e); }
    }
  }
}

// Run a query's segments from `start`, threading the absolute `$` root through so
// nested filter selectors can evaluate `$`-rooted sub-queries.
inline ::std::vector<Value> apply_segments(const Value &start,
                                           const ::std::vector<JpSegment> &segs,
                                           const Value &root) {
  ::std::vector<Value> nodes;
  if (start.is_valid()) nodes.push_back(start);
  for (const JpSegment &seg : segs) {
    ::std::vector<Value> next;
    for (const Value &node : nodes) {
      if (seg.descendant) {
        ::std::vector<Value> desc;
        jp_collect_descendants(node, desc);
        for (const Value &d : desc)
          for (const JpSelector &s : seg.selectors) jp_apply_selector(d, s, root, next);
      } else {
        for (const JpSelector &s : seg.selectors) jp_apply_selector(node, s, root, next);
      }
    }
    nodes = ::std::move(next);
  }
  return nodes;
}

// ── Filter evaluation ────────────────────────────────────────────────────────
// A comparison operand's runtime value. Scalars normalise to a primitive kind;
// arrays/objects stay a Node (deep-equality compare); a query that selects
// nothing is Nothing (distinct from JSON null, per RFC 9535).
struct CmpVal {
  enum class K { Nothing, Null, Bool, Int, Dbl, Str, Node } k = K::Nothing;
  bool b = false;
  int64_t i = 0;
  double d = 0;
  ::std::string s;
  Value node;
};

inline CmpVal cmpval_from_node(const Value &n) {
  CmpVal v;
  if (!n.is_valid()) { v.k = CmpVal::K::Nothing; return v; }
  if (n.is_null()) { v.k = CmpVal::K::Null; return v; }
  if (n.is_bool()) { v.k = CmpVal::K::Bool; v.b = n.template as<bool>(); return v; }
  if (n.is_int()) { v.k = CmpVal::K::Int; v.i = n.template as<int64_t>(); return v; }
  if (n.is_number()) { v.k = CmpVal::K::Dbl; v.d = n.template as<double>(); return v; }
  if (n.is_string()) { v.k = CmpVal::K::Str; v.s = n.decoded(); return v; }
  v.k = CmpVal::K::Node; v.node = n; // array / object
  return v;
}

// Resolve a singular query (name/index steps only) to its one node, or an invalid
// Value (= Nothing) if any step misses.
inline Value resolve_singular(const SingularQuery &q, const Value &cur,
                              const Value &root) {
  Value v = q.from_root ? root : cur;
  for (const auto &st : q.steps) {
    if (!v.is_valid()) return Value{};
    if (st.is_index) {
      if (!v.is_array()) return Value{};
      const int64_t n = static_cast<int64_t>(v.size());
      const int64_t idx = st.index < 0 ? n + st.index : st.index;
      if (idx < 0 || idx >= n) return Value{};
      v = v[static_cast<size_t>(idx)];
    } else {
      if (!v.is_object()) return Value{};
      v = v[::std::string_view(st.name)];
    }
  }
  return v;
}

// length() per RFC 9535 §2.4.4: array elements / object members / string Unicode
// scalar values; -1 (→ Nothing) for anything else.
inline int64_t jp_node_length(const Value &n) {
  if (n.is_array()) return static_cast<int64_t>(n.size());
  if (n.is_object()) { int64_t c = 0; for (const auto &kv : n.items()) { (void)kv; ++c; } return c; }
  return -1;
}
inline int64_t utf8_scalar_count(::std::string_view s) {
  int64_t n = 0;
  for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n; // skip 10xxxxxx continuations
  return n;
}

inline CmpVal eval_comparable(const Comparable &c, const Value &cur,
                              const Value &root) {
  CmpVal v;
  switch (c.t) {
    case Comparable::T::Null: v.k = CmpVal::K::Null; return v;
    case Comparable::T::Bool: v.k = CmpVal::K::Bool; v.b = c.b; return v;
    case Comparable::T::Int: v.k = CmpVal::K::Int; v.i = c.i; return v;
    case Comparable::T::Dbl: v.k = CmpVal::K::Dbl; v.d = c.d; return v;
    case Comparable::T::Str: v.k = CmpVal::K::Str; v.s = c.s; return v;
    case Comparable::T::Singular:
      return cmpval_from_node(resolve_singular(*c.sq, cur, root));
    case Comparable::T::Count:
      v.k = CmpVal::K::Int;
      v.i = static_cast<int64_t>(
          apply_segments(c.fq->from_root ? root : cur, c.fq->segs, root).size());
      return v;
    case Comparable::T::Value: {
      auto nodes = apply_segments(c.fq->from_root ? root : cur, c.fq->segs, root);
      if (nodes.size() == 1) return cmpval_from_node(nodes[0]);
      v.k = CmpVal::K::Nothing; // empty or multiple → Nothing
      return v;
    }
    case Comparable::T::Length: {
      CmpVal a = eval_comparable(*c.len_arg, cur, root);
      if (a.k == CmpVal::K::Str) { v.k = CmpVal::K::Int; v.i = utf8_scalar_count(a.s); return v; }
      if (a.k == CmpVal::K::Node) {
        const int64_t len = jp_node_length(a.node);
        if (len >= 0) { v.k = CmpVal::K::Int; v.i = len; return v; }
      }
      v.k = CmpVal::K::Nothing; // length of a non-string/array/object → Nothing
      return v;
    }
  }
  v.k = CmpVal::K::Nothing;
  return v;
}

inline bool cmpval_is_num(const CmpVal &v) {
  return v.k == CmpVal::K::Int || v.k == CmpVal::K::Dbl;
}
inline double cmpval_as_dbl(const CmpVal &v) {
  return v.k == CmpVal::K::Int ? static_cast<double>(v.i) : v.d;
}

inline bool cmp_eq(const CmpVal &a, const CmpVal &b) {
  if (a.k == CmpVal::K::Nothing || b.k == CmpVal::K::Nothing)
    return a.k == CmpVal::K::Nothing && b.k == CmpVal::K::Nothing;
  if (cmpval_is_num(a) && cmpval_is_num(b)) {
    if (a.k == CmpVal::K::Int && b.k == CmpVal::K::Int) return a.i == b.i;
    return cmpval_as_dbl(a) == cmpval_as_dbl(b);
  }
  if (a.k != b.k) return false; // different non-numeric types are never equal
  switch (a.k) {
    case CmpVal::K::Null: return true;
    case CmpVal::K::Bool: return a.b == b.b;
    case CmpVal::K::Str: return a.s == b.s;
    case CmpVal::K::Node: return value_equal(a.node, b.node);
    default: return false;
  }
}
// Ordering is defined only for number/number and string/string (UTF-8 byte order
// == Unicode code-point order); every other operand pairing yields false.
inline bool cmp_lt(const CmpVal &a, const CmpVal &b) {
  if (cmpval_is_num(a) && cmpval_is_num(b)) {
    if (a.k == CmpVal::K::Int && b.k == CmpVal::K::Int) return a.i < b.i;
    return cmpval_as_dbl(a) < cmpval_as_dbl(b);
  }
  if (a.k == CmpVal::K::Str && b.k == CmpVal::K::Str) return a.s < b.s;
  return false;
}
inline bool cmp_apply(int op, const CmpVal &a, const CmpVal &b) {
  switch (op) {
    case 0: return cmp_eq(a, b);                       // ==
    case 1: return !cmp_eq(a, b);                      // !=
    case 2: return cmp_lt(a, b);                       // <
    case 3: return cmp_lt(a, b) || cmp_eq(a, b);       // <=
    case 4: return cmp_lt(b, a);                       // >
    case 5: return cmp_lt(b, a) || cmp_eq(a, b);       // >=
    default: return false;
  }
}

inline bool filter_eval(const FilterExpr &e, const Value &cur, const Value &root) {
  switch (e.t) {
    case FilterExpr::T::Or:
      for (const FilterExpr &k : e.kids) if (filter_eval(k, cur, root)) return true;
      return false;
    case FilterExpr::T::And:
      for (const FilterExpr &k : e.kids) if (!filter_eval(k, cur, root)) return false;
      return true;
    case FilterExpr::T::Not:
      return !filter_eval(e.kids[0], cur, root);
    case FilterExpr::T::Exists:
      return !apply_segments(e.exists->from_root ? root : cur, e.exists->segs, root).empty();
    case FilterExpr::T::Cmp:
      return cmp_apply(e.op, eval_comparable(e.lhs, cur, root),
                       eval_comparable(e.rhs, cur, root));
  }
  return false;
}

} // namespace json::detail::jsonpath

[[nodiscard]] inline ::std::vector<Value> query(const Value &root,
                                                ::std::string_view path) {
  using namespace json::detail::jsonpath;
  JpParser parser{path.data(), path.data(), path.data() + path.size()};
  const ::std::vector<JpSegment> segs = parser.parse();
  return apply_segments(root, segs, root);
}

// jsonpath(root, path) — the RFC 9535 spelling, an exact alias for query(root,
// path). Returns every Value the path selects, in document order; the Values view
// into the same document as `root`, which must outlive them. (There is no
// string-input overload: it would parse into a temporary Document and return
// dangling views — parse the text yourself, then call jsonpath/query.)
[[nodiscard]] inline ::std::vector<Value> jsonpath(const Value &root,
                                                   ::std::string_view path) {
  return query(root, path);
}

// ── NDJSON / JSON Lines ──────────────────────────────────────────────────────
// Newline-delimited JSON: one JSON value per line (jsonlines.org / ndjson-spec).
// The dominant format for logs, ML datasets, and streamed LLM output. Records
// are decoded one at a time, so a multi-GB document is processed in bounded
// memory. Blank lines are skipped; a trailing '\r' (CRLF) is trimmed. A record
// that fails to parse throws qbuem::parse_error whose line()/column() are
// relative to that record.

// True for a line that is empty or only ASCII whitespace.
namespace json::detail {
inline bool ndjson_blank_(::std::string_view s) noexcept {
  for (char c : s)
    if (static_cast<unsigned char>(c) > ' ') return false;
  return true;
}
} // namespace json::detail

// read_lines<T>(text, fn) — invoke fn(T&&) for each record, in order. fn may be
// any callable taking a T by value/rvalue. Bounded memory: one Document and one
// T are reused across the whole stream.
template <typename T, typename F>
void read_lines(::std::string_view text, F &&fn) {
  Document doc; // reused across lines (no per-record tape allocation)
  ::std::size_t pos = 0;
  const ::std::size_t n = text.size();
  while (pos < n) {
    ::std::size_t nl = text.find('\n', pos);
    ::std::size_t stop = (nl == ::std::string_view::npos) ? n : nl;
    ::std::string_view line = text.substr(pos, stop - pos);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (!json::detail::ndjson_blank_(line)) {
      Value root = json::parse_reuse(doc, line);
      T obj{};
      json::detail::from_json(root, obj);
      fn(static_cast<T &&>(obj));
    }
    pos = (nl == ::std::string_view::npos) ? n : nl + 1;
  }
}

// read_lines<T>(text) — collect every record into a vector.
template <typename T>
[[nodiscard]] ::std::vector<T> read_lines(::std::string_view text) {
  ::std::vector<T> out;
  read_lines<T>(text, [&](T &&v) { out.push_back(static_cast<T &&>(v)); });
  return out;
}

// write_lines(buf, range) — append each element of `range` as one NDJSON record
// (compact JSON + '\n') to buf, reusing its capacity. range is any iterable of a
// serializable T.
template <typename Range>
void write_lines(::std::string &buf, const Range &range) {
  for (const auto &item : range) {
    ::qbuem::json::detail::append_json(buf, item);
    buf += '\n';
  }
}

template <typename Range>
[[nodiscard]] ::std::string write_lines(const Range &range) {
  ::std::string buf;
  write_lines(buf, range);
  return buf;
}

// ── CBOR binary serialization (RFC 8949) ─────────────────────────────────────
// cbor::encode(obj) → compact, self-describing binary that decodes in any
// language (e.g. the JS `cbor-x` library) without a shared schema. Reuses the
// QBUEM_JSON_FIELDS field list — register a field once and it serializes to both
// JSON and CBOR. Bytes are returned in a std::string (a byte container here).
namespace cbor {

template <typename T> void encode_to(::std::string &buf, const T &obj) {
  // Route through FastWriter (1 KB stack buffer, flushes to the string only when
  // full or on destruction) — the same zero-per-append-overhead path the JSON
  // serializer uses. The scope ends the writer, flushing the tail into `buf`.
  ::qbuem::json::detail::FastWriter w(buf);
  ::qbuem::json::detail::append_cbor(w, obj);
}

template <typename T> [[nodiscard]] ::std::string encode(const T &obj) {
  ::std::string buf;
  { ::qbuem::json::detail::FastWriter w(buf);
    ::qbuem::json::detail::append_cbor(w, obj); }
  return buf;
}

// decode<T>(bytes) → T.  Inverse of encode: reads the CBOR data item into a T
// (any QBUEM_JSON_FIELDS struct or supported STL type).  Throws qbuem::parse_error
// on a truncated, malformed, or type-mismatched payload — never reads out of
// bounds, so it is safe on untrusted network input.  Trailing bytes after the
// top-level item are ignored (framed-message friendly).
template <typename T> [[nodiscard]] T decode(::std::string_view bytes) {
  ::qbuem::json::detail::CborReader cr(bytes.data(), bytes.size());
  T obj{};
  ::qbuem::json::detail::from_cbor(cr, obj);
  return obj;
}

template <typename T>
[[nodiscard]] T decode(const ::std::uint8_t *data, ::std::size_t n) {
  return decode<T>(::std::string_view(reinterpret_cast<const char *>(data), n));
}

// decode_into(bytes, obj) — fill an existing object (reuses its heap capacity).
template <typename T> void decode_into(::std::string_view bytes, T &obj) {
  ::qbuem::json::detail::CborReader cr(bytes.data(), bytes.size());
  ::qbuem::json::detail::from_cbor(cr, obj);
}

} // namespace cbor

} // namespace qbuem

#endif // QBUEM_JSON_HPP
