# Debugging Guide

Four things can go wrong: the text is not JSON, it is JSON but not what you expected, it does not fit your struct, or the text
is gone while you still use it. The first three throw, with a message that says where. The fourth does not.

## What the messages mean

<ParseErrorMap />

All of them are `std::runtime_error`. `qbuem::parse_error` is derived from it and also has `offset()`, `line()` and `column()`.

---

## Show the place

`format_error` prints the line with a mark under the fault:

```cpp
try {
    qbuem::Document doc;
    process(qbuem::parse(doc, input));
} catch (const qbuem::parse_error &e) {
    std::cerr << qbuem::format_error(e, input) << "\n";
}
```

```text
RFC 8259 violation at line 3 column 15 (byte offset 34): expected '}'
    "score": 3.5.7,
                ^
```

## Show what was understood

```cpp
std::cerr << root.dump(2) << "\n";                        // all of it, readable
for (const auto &[key, value] : root.items())
    std::cerr << key << ": " << value.type_name() << "\n"; // one word for each member
```

| You see | Often the reason is |
|:---|:---|
| `string` where you expect a number | The sender writes `"5"` with quotes |
| `double` where you expect `int` | `5.0` or `5e0` in the text |
| `invalid` | There is no such key. Mind upper and lower case |
| The value of an earlier member | The key occurs twice, and the first one counts |

---

## Values that change or crash: the text is gone

A document does not copy its text; it [remembers positions in it](/theory/architecture). The text has to live as long as you use the document, its
values, or a `std::string_view` from them.

```cpp
std::string_view wrong(int id) {
    std::string text = R"({"name":"Alice"})";
    qbuem::Document doc;
    return qbuem::parse(doc, text)["name"].as<std::string_view>();   // points into text, which ends here
}

std::string right(int id) {
    std::string text = R"({"name":"Alice"})";
    qbuem::Document doc;
    return qbuem::parse(doc, text)["name"].as<std::string>();        // a copy
}
```

| | |
|:---|:---|
| The **text** ends or changes | All values of the document are invalid |
| The **`Document`** ends or is moved | Nothing happens. Each `Value` keeps what it needs alive |
| Another text is parsed into the same `Document` | Values from before now show the new text: do not use them |
| `parse(doc, make_text())` with a temporary `std::string` | Does not compile |

To hand a document around, keep the two together. Do not move the string afterwards: a short one changes its place in memory.

```cpp
struct Message {
    std::string text;
    qbuem::Document doc;
    qbuem::Value root;
    explicit Message(std::string t) : text(std::move(t)), root(qbuem::parse(doc, text)) {}
    Message(const Message &) = delete;             // so that text stays where it is
};
auto message = std::make_unique<Message>(R"({"id":1})");
```

**AddressSanitizer** finds such faults reliably. Use it for your tests:

```bash
clang++ -std=c++20 -g -O1 -fsanitize=address,undefined my_tests.cpp -o my_tests && ./my_tests
```

It reports `heap-use-after-free` or `stack-use-after-scope`, the line that read, and the line where the memory was freed.

---

## Look at the nodes

You should never need this, but it helps to see how it works. [The tape](/theory/architecture) explains what is in a node.

```cpp
qbuem::Document doc;
std::string text = R"({"a":[1,2]})";
qbuem::parse(doc, text);
const auto &tape = doc.state()->tape;                     // internal, may change
for (size_t i = 0; i < tape.size(); ++i)
    std::cerr << i << ": type " << int(tape.base[i].type()) << ", at " << tape.base[i].offset
              << ", length " << tape.base[i].length() << "\n";
```

---

## Limits

| | |
|:---|:---|
| Nesting | 1024 levels, then `parse_error` |
| Text | 4 GB for `parse()` |
| One string or number | 64 MiB for `parse()`; no such limit for `read<T>` and `fuse<T>` |
| Members of a struct | 32, more with [functions of your own](/api/#large-structs-32-fields) |

---

## Is it a bug in the library?

Try the text with another parser, for example `python3 -m json.tool < message.json`. If the two disagree,
please [report it](https://github.com/qbuem/qbuem-json/issues) with the text. Remove secrets first.
