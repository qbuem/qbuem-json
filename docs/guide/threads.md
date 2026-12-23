# Threads

qbuem-json starts no threads and has no global state that you have to protect. What you may do:

| | Allowed? |
|---|---|
| Every thread works with its own `Document`, or with `read<T>`, `write`, `cbor::…` | ✅ always |
| Several threads read one parsed document | ✅ call `doc.share()` first, for speed |
| Several threads read one document that was edited before | ✅ the same |
| One thread edits or parses again while others use the same document | ❌ needs a lock of your own |

"Read" is everything that does not change the document: `operator[]`, `find`, `at`, `as<T>()`,
`items()`, `elements()`, `dump()`, `query()`. Creating, copying and destroying `Value`s is fine too.

## One document per thread

This is the fastest way and needs no thought:

```cpp
thread_local qbuem::Document doc; // keeps its memory between requests
auto root = qbuem::parse(doc, body);
```

If the data has a known shape, `read<T>()` gives you a plain C++ object. What holds for the object
in C++ holds here: many threads may read it while nobody writes.

## One document for many threads

A configuration or a price list is often parsed once and then read by everybody:

```cpp
qbuem::Document doc;
auto config = qbuem::parse(doc, text);
doc.share();                 // before the other threads start
// now any number of threads may read "config"
```

It is safe without `share()`, but slow. A `Value` normally keeps the memory of its document alive
by counting references, and all threads would change that one counter. After `share()` nothing is
counted. In exchange, **the `Document` and the text have to outlive every `Value`**, which is good
practice in any case. Editing the document or parsing into it again ends the sharing;
look up your `Value`s again after that.

Time for one pass over a small document (100 objects) on an Apple M1, in microseconds, lower is better:

| Threads | without `share()` | with `share()` | yyjson | simdjson DOM | nlohmann/json |
|---|---|---|---|---|---|
| 1 | 4.0 | 3.8 | 0.8 | 0.7 | 4.5 |
| 8 | 328 | 6.8 | 1.4 | 1.0 | 6.8 |

yyjson and simdjson are faster at looking up members here. They compare keys faster and convert
numbers while parsing; qbuem-json converts them when you ask. An M1 has only four fast cores, so eight
threads slow every library down a little.

## Replacing a shared document

Do not edit in place. Build a new one and swap a pointer:

```cpp
struct Config {
  std::string text;
  qbuem::Document doc;
  qbuem::Value root;
};

std::shared_ptr<const Config> load(std::string text) {
  auto c = std::make_shared<Config>();
  c->text = std::move(text);
  c->root = qbuem::parse(c->doc, c->text);
  c->doc.share();
  return c;
}

std::atomic<std::shared_ptr<const Config>> current;
// readers: auto config = current.load();
```

`std::atomic<std::shared_ptr>` comes with GCC's library, not with libc++ on macOS. There, use a `std::shared_mutex`.

## How other libraries do it

| Library | Own objects per thread | Many threads read one document |
|---|---|---|
| yyjson | ✅ | ✅ immutable documents (`yyjson_doc`); not for `yyjson_mut_doc` |
| simdjson DOM | ✅ one parser per thread | ✅ in our test |
| simdjson On-Demand | ✅ one parser per thread | ❌ a document is an iterator |
| nlohmann/json, RapidJSON | ✅ | ✅ in our test, through `const` references |
| Glaze | ✅ | reads into your own structs |
| **qbuem-json** | ✅ | ✅ also after edits; `share()` for speed |

The yyjson and On-Demand entries are what their documentation says. For the others we ran the same
eight threads under ThreadSanitizer, which found nothing. The tests for qbuem-json are in
[`tests/test_threads.cpp`](https://github.com/qbuem/qbuem-json/blob/main/tests/test_threads.cpp)
and run under ThreadSanitizer on every pull request.
