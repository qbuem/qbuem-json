# How the CBOR Codec Works

[CBOR (RFC 8949)](https://www.rfc-editor.org/rfc/rfc8949.html) is a binary format with the same data model as JSON. This page
explains the bytes. How to use it is in the [guide](/guide/cbor).

---

## The first byte says it all

Each value starts with a byte: three bits for the kind, five for a small number.

| Kind | Meaning | Used for |
|:---:|:---|:---|
| 0 | integer from 0 | unsigned and positive integers |
| 1 | negative integer, stored as −1 − *n* | negative integers |
| 3 | text with its length | `std::string`, member names |
| 4 | array with its count | `std::vector`, `std::array`, `std::tuple`, sets |
| 5 | map with its count | structs, `std::map` |
| 7 | `false`, `true`, `null`, floating point | `bool`, empty `std::optional`, `double` |

Numbers below 24 fit into those five bits. Larger ones follow in 1, 2, 4 or 8 bytes, always the fewest possible.

```cpp
struct Point { int x = 0, y = 0; };
std::string bytes = qbuem::cbor::encode(Point{42, -200});
// A2           a map with 2 entries
//    61 78     text of 1 byte: "x"
//    18 2A     42: too large for the first byte, so one more
//    61 79     "y"
//    38 C7     -200, stored as 199
```

Nothing has to be searched for: a reader always knows how long the next value is. JSON has to look for the closing quote.

---

## Names stay in

A struct is written as a map with the names of its members. An array of values would be smaller, but then both sides would have to agree on
the order, and adding a member would break old readers. With names, any CBOR library in any language can read the bytes, and members
that a reader does not know are skipped.

The names with their length are prepared at compile time, so writing one is a copy of a few bytes.

---

## Reading: in order first

The reader does the same as the [JSON reader](/theory/nexus-fusion). It compares the next name with the next member of the struct. From the first
one that does not match, it looks up the remaining names by hash. Both ways give the same result.

---

## Bytes from strangers

Every step checks how many bytes are left before it reads. A length that points past the end, a type that does not fit the
member, or more than 1024 levels of nesting end in `qbuem::parse_error`. A fuzzer runs against this in CI.

Text is not checked for valid UTF-8 when it is decoded.

---

## Is it worth it?

It saves bytes: an order that has 1,703 bytes as JSON has 1,270 as CBOR. It hardly saves time, because our JSON is fast, too.
The [benchmarks](/guide/benchmarks#cbor) have both.
