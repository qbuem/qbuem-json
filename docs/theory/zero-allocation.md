# Memory: What Is Allocated, and When

Asking the system for memory is usually quick and sometimes not: another thread may hold a lock, or the kernel has to provide
a new page. Programs that must answer in time therefore avoid it where they can. This page says exactly where
qbuem-json allocates.

<TreeVsTape />

| Call | Allocates |
|:---|:---|
| `parse` into a new `Document` | twice: the document (a few hundred bytes) and its tape |
| `parse` into a used `Document` | nothing, unless the text is longer than any before |
| Looking around: `[]`, `find`, loops, `as<int>()`, `as<std::string_view>()` | nothing |
| `as<std::string>()` | what that string needs |
| `read<T>`, `fuse<T>` | what your members need: long strings, vectors, maps |
| `write` | the string it returns, which may grow |
| `write_to` a used string | nothing, unless the output is longer than any before |
| Changes to a document | for each change, and for the tables that hold them |

A test counts the allocations of the first rows, so this table cannot go out of date unnoticed.

---

## Three habits

**1. Keep the document.** One for each thread and purpose:

```cpp
std::string_view event_type(std::string_view text) {
    thread_local qbuem::Document doc;
    return qbuem::parse(doc, text)["type"] | std::string_view{};   // points into text
}
```

**2. Keep the output string.** `clear()` leaves its memory in place:

```cpp
std::string out;
while (auto text = next_message()) {
    out.clear();
    qbuem::write_to(out, qbuem::read<std::vector<int>>(*text));
    send(out);
}
```

**3. Reserve before it matters.** Then not even the first message allocates:

```cpp
qbuem::Document doc;
doc.reserve(64 * 1024);      // for texts of up to 64 KB
std::string out;
out.reserve(64 * 1024);
```

---

## The size of the tape

A text of *n* bytes cannot have more than *n* nodes, and a node has eight bytes. `parse()` reserves that much and 64 nodes more,
so it never has to stop and grow. Usually most of it is never written, and Linux and macOS provide only
the pages that are. For `canada.json` (2.3 MB) it is 1.8 MB of a reservation of 18 MB.

The tape does not shrink. After one very large text, a document keeps that memory until it is destroyed.

---

## What it does not promise

"No allocation" is not "always fast". A text that is ten times as long takes ten times as long, and an exception for a malformed
one allocates. The library starts no threads, takes no locks and makes no system calls other than those behind `malloc`.
