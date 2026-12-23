# Compile Time

The library is one large header, and it generates a reader and a writer for each of your structs. That makes programs fast and
compilers slow. This page shows how slow, and what helps.

## Measured

One source file with two small structs and two functions, one that reads and one that writes them.
[The program](https://github.com/qbuem/qbuem-json/blob/main/benchmarks/compile_time.py) runs in CI:

Seconds with GCC 14, for the whole file:

| | x86-64, `-O0` | x86-64, `-O2` | Arm64, `-O0` | Arm64, `-O2` |
|:---|---:|---:|---:|---:|
| the structs alone | 0.29 | 0.31 | 0.26 | 0.27 |
| qbuem-json | 3.67 | 6.29 | 3.30 | 5.77 |
| nlohmann/json | 3.51 | 5.12 | 3.34 | 5.06 |
| Glaze | 4.12 | 5.30 | 3.71 | 4.58 |
| RapidJSON | 1.25 | 1.87 | 1.13 | 1.73 |

RapidJSON wins, because it generates nothing: there you write the code that copies each member. **qbuem-json is the slowest of the four libraries
with `-O2`.** Without optimisation it is close to nlohmann/json. Per struct, the cost grows with the number of members.

Your numbers will differ. To see where the time goes: `clang++ -ftime-trace` or `g++ -ftime-report`.

---

## What helps

**1. Include it where JSON is read and written, not in your headers.** This is worth more than everything else. Keep
the structs in a header without the library, and the conversion in one source file:

```cpp
// order.hpp, included everywhere: no trace of JSON
struct Order { int64_t id = 0; std::string customer; };
Order parse_order(std::string_view json);
std::string to_json(const Order &order);

// order_json.cpp, compiled once: includes qbuem_json.hpp
Order parse_order(std::string_view json) { return qbuem::read<Order>(json); }
std::string to_json(const Order &order) { return qbuem::write(order); }
```

This is possible because plain structs need no registration, so nothing about JSON has to stand next to them.

**2. A precompiled header,** if many files need it:

```cmake
target_precompile_headers(my_target PRIVATE <qbuem_json/qbuem_json.hpp>)
```

It saves reading the header again, not generating the code for your structs.

**3. A unity build,** `set_target_properties(my_target PROPERTIES UNITY_BUILD ON)`, reads it once for all files of a target.

---

## Options

Define these for the whole program, never for some of its files:

| Macro | Effect |
|---|---|
| `QBUEM_NEXUS_STRICT` | Every `fuse<T>` is a [`fuse_strict<T>`](./nexus-diagnostics) |
| `QBUEM_JSON_RELAXED` | `parse`, `read<T>` and `fuse<T>` accept what they did in 1.16: trailing commas, leading zeros, text after the end, malformed UTF-8 … |
| `QBUEM_JSON_RAW_STRINGS` | `read<T>`, `fuse<T>` and `as<std::string>()` give strings as they are written, escapes included, as up to 1.16 |

## Compiler flags

`-O2` or `-O3`. `-march=native` is optional: on x86-64 the library finds out at run time whether the processor has AVX2 or
AVX-512 and uses them for long strings. With the flag, the compiler can use them in the rest of the code as well, but the
program may then not start on older processors.
