# Introduction

qbuem-json reads and writes JSON in C++20. It is one header without dependencies, and there are two ways to use it.

**You know the shape.** Then a struct is all you need. The text goes straight into its members, and out of them again:

```cpp
struct User { int64_t id = 0; std::string name; };
User user = qbuem::read<User>(json);
std::string text = qbuem::write(user);
```

**You do not.** Then `parse` makes a document to look around in, change and write again:

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, json);
std::string name = root["user"]["name"] | "nobody";
root.set("seen", true);
std::string text = root.dump();
```

The first one is faster, shorter, and the compiler checks the names. How they work: [into the struct](/theory/nexus-fusion),
[the document](/theory/architecture).

---

## What's in the library

- RFC 8259 checked by default, UTF-8 included, in the same pass that builds the result
- Doubles written as the shortest text that reads back as the same value
- Correctly rounded decimal-to-double parsing (Eisel-Lemire, then an exact comparison)
- JSON Pointer (RFC 6901), JSON Patch / diff (RFC 6902), JSONPath (RFC 9535, incl. filter selectors)
- CBOR (RFC 8949) binary codec from the same struct registration — cross-language
- Macro-free struct mapping for plain aggregates; `read_strict` for required-field enforcement

[When to use it](/guide/when-to-use) says what it is good at, and for what another library is the better choice.
If you use RapidJSON today, see [Coming from RapidJSON](/guide/from-rapidjson).

[Getting Started](/guide/getting-started) has the install step and first example.
