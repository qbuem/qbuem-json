# Low-Latency Patterns

For programs in which a late answer is a wrong one: trading, games, real-time control, or simply a service with many small
requests. The idea is always the same: get all memory before it matters, and then use it again.
What allocates and what does not is listed in [Memory](/theory/zero-allocation).

---

## Known shape: a struct and a string

```cpp
struct Quote { std::string symbol; double bid = 0, ask = 0; int64_t ts = 0; };

class Feed {
    std::string out_;
public:
    Feed() { out_.reserve(4096); }

    void on_message(std::string_view text) {
        const Quote q = qbuem::read<Quote>(text);
        out_.clear();
        qbuem::write_to(out_, q);
        send(out_);
    }
};
```

`symbol` does not allocate as long as it fits into the string object itself: 15 characters with GCC, 22 with Clang's libc++.
Put the members in the order in which they arrive; then each key is found with
[one comparison](/theory/nexus-fusion).

## Known shape, long strings: fill the same object

`read<T>` returns a new object, so a vector or a long string in it is new each time. When that shows up in your
measurements, read numbers into a struct and the text through a document:

```cpp
void on_chat(std::string_view text) {
    thread_local qbuem::Document doc;
    thread_local std::string buffer;
    auto root = qbuem::parse(doc, text);
    std::string_view message = root["message"].decoded(buffer);  // copies only if there are escapes
    process(root["room"] | 0, message);
}
```

## Unknown shape: one document for each thread

```cpp
void worker() {
    qbuem::Document doc;
    doc.reserve(16 * 1024);                   // now, not with the first message
    while (auto text = next_message()) {
        try {
            auto root = qbuem::parse(doc, *text);
            process(root["type"] | std::string_view{"unknown"}, root["id"] | 0);
        } catch (const qbuem::parse_error &e) {
            log_error(e.what());
        }
    }
}
```

- `parse()` throws when the text is not JSON. There is no need to test `is_valid()` afterwards.
- Everything that you got from the document before, `string_view`s included, is over with the next `parse()`.
- Use a second document for rare, large texts. A document keeps the memory of the largest one it has seen.

---

## Warm up

The first messages are slower than the rest: code is not in the cache yet, memory not touched. `reserve()` asks for memory but does not
touch it. Send some real messages through the same code before the first one that counts.

## Errors are slow

A rejected message takes microseconds instead of nanoseconds, because C++ exceptions are slow. If bad messages are
frequent, handle them on another thread or limit their senders.

## Measure at the end that matters

An average of a benchmark says little about your slowest message in a thousand. Measure in your program, under load, and look at
percentiles. We publish none, since ours would not be yours.
