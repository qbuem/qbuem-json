# When to Use It, and When Not

Every library is good at something and bad at something else. This page says which is which for qbuem-json, with the
numbers from the [comparison in CI](./benchmarks): five builds on Intel, AMD, Arm and Apple processors, against yyjson,
simdjson, Glaze, RapidJSON and nlohmann/json. A range covers all machines and inputs.

## In short

| Your program | Take |
|:---|:---|
| Knows the shape of its JSON and reads or writes all of it | **qbuem-json**, or Glaze if you need Windows |
| Gets JSON from people it does not trust | **qbuem-json** |
| Receives unknown JSON, changes a little, sends it on | **qbuem-json** |
| Needs three fields of a large document, on x86-64 | [simdjson On-Demand](https://github.com/simdjson/simdjson) |
| Visits every value of JSON whose shape it does not know | [yyjson](https://github.com/ibireme/yyjson) |
| Writes mostly long texts that are not ASCII | [Glaze](https://github.com/stephenberry/glaze), if you know that they are valid UTF-8 |
| Runs on Windows, or is built with an older C++ | yyjson, RapidJSON, nlohmann/json, simdjson |
| Reads one configuration file at startup | Whichever you know. Speed does not matter there. |

---

## Good: a service with typed requests

The shape is known, the sender is not trusted, and every request is read once and answered once.

```cpp
struct Line   { std::string sku; int qty = 0; double price = 0; };
struct Order  { std::string customer; std::vector<Line> lines; std::optional<std::string> note; };
struct Answer { int status = 200; double total = 0; std::string error; };

std::string handle(std::string_view body) {
    try {
        auto order = qbuem::read_strict<Order>(body);   // a missing member is an error, except note
        double total = 0;
        for (const Line &l : order.lines) total += l.qty * l.price;
        return qbuem::write(Answer{.total = total});
    } catch (const std::runtime_error &e) {             // malformed, wrong type, missing
        return qbuem::write(Answer{.status = 400, .error = e.what()});
    }
}
```

- `read<T>` is **1.1 to 1.8 times** as fast as Glaze and **3.4 to 12.9 times** as fast as a RapidJSON document copied by hand.
  Writing is **1.4 to 2.2 times** as fast as Glaze.
- `read_strict<T>` goes through the document parser, because it has to know what is missing. It is slower than `read<T>`.
  If every microsecond counts, use `read<T>` and check the values yourself.

## Good: many small messages

```cpp
struct Tick { uint64_t seq = 0; double bid = 0, ask = 0; };

void on_message(std::string_view text, std::string &out) {
    Tick tick = qbuem::read<Tick>(text);     // no allocation: numbers only
    tick.ask += 0.01;
    out.clear();
    qbuem::write_to(out, tick);              // none either, once out is large enough
    send(out);
}
```

What helps here is not only the average. Without allocations there is one source of delay less. We publish no
latency percentiles: they depend on your machine and load, so measure them there.

## Good: pass it on with a small change

```cpp
std::string add_trace_id(std::string_view event, std::string_view id) {
    thread_local qbuem::Document doc;        // its memory is used again
    auto root = qbuem::parse(doc, event);
    root.set("trace_id", id);
    return root.dump();                      // members you do not know stay as they are
}
```

Parsing is **1.1 to 3.0 times** as fast as with yyjson, and numbers are copied as they were written, all digits included.

---

## Bad: three fields of a large document

```cpp
qbuem::Document doc;
auto root = qbuem::parse(doc, body);         // checks and indexes all of it
auto first = root["statuses"][0]["id"] | 0;  // to read this
```

simdjson On-Demand goes to the fields directly and does not check what it skips. On x86-64 we have **0.36 to 0.42 times**
its speed. If the document comes from someone you trust, or a fault in an unread part does not matter, use it.

## Bad: visit everything, shape unknown

yyjson converts numbers while it parses; we do it when you ask. If you ask for all of them, we have **0.60 to 1.0 times** its speed.
The same is true for many lookups in one document. With a struct the picture is the opposite one, so this is only about JSON
that you cannot describe.

## Bad: long texts in Korean, Chinese, Emoji …

Reading them is fast. Writing is not: **0.34 to 0.71 times** the speed of Glaze. We check that the text is valid UTF-8, Glaze
copies it. The check is what keeps a broken string in your database from becoming broken JSON at your client.
If you do not need it, you pay for nothing.

## Bad: many invalid messages

On Apple silicon under Linux, a good message with six members takes about 50 ns and a rejected one 4 to 6 µs, since C++ exceptions
are slow; under macOS we measured 40 µs. There is no
interface without exceptions for malformed text. A sender who may send as much garbage as they like should be limited before that.

## Bad: tight memory

`parse()` reserves eight bytes for each byte of the text. Only what is written becomes real memory on Linux and
macOS, but a hard limit such as `ulimit -v` counts all of it. `read<T>()` has no such reservation.

---

## Limits you should know first

- **Linux and macOS, 64 bit, GCC 13+, Clang 18+, Apple Clang.** No Windows, no MSVC, no C++17.
- **A struct can have 32 members** without writing the conversion by hand. Nest structs if you have more.
- `std::variant`, pointers and `std::string_view` members cannot be read.
- `parse()` does not copy the text; [it has to stay alive](./parsing).
- A number such as `1e400` becomes infinity, as RFC 8259 permits.
- If a key occurs twice, `read<T>` and `parse` give the first one and `fuse<T>` the last one.
- The library is younger and has far fewer users than the others named here. It is
  [tested](./correctness) thoroughly, but time in many programs finds what tests do not. Run your own
  messages through it before you rely on it.

---

## Decide with your own data

The ranges are wide because the result depends on the text. The comparison is
[one file](https://github.com/qbuem/qbuem-json/tree/main/benchmarks/compare): put your message and your struct into it, and you have the
answer for your program in a few minutes. If it is not us, use the other one.
