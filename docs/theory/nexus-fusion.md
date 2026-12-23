# Straight into the Struct

`read<T>()`, `fuse<T>()` and `fuse_strict<T>()` do not build a document. They go through the text once, check it, and
store each value in the member it belongs to. Inside the library this reader is called *Nexus*.

<StructReader />

---

## First by order, then by hash

Programs write the members of an object in the same order each time, and usually in the order of the struct. So the
reader does not ask "which member is this?" It asks "is this the next one?", and that is a single comparison of a few bytes.
A member that is missing costs one comparison, too.

What is left after that, because the order differs or the struct does not know the key, is looked up: the key is hashed,
and the names are compared to rule out a collision. That is slower, but the result is the same.

**What you can do with that:** list the members in the order in which they arrive.

---

## Unknown keys are skipped, not ignored

A key that the struct does not have is normal; senders add fields. Its value is not stored, but it is checked like all
the rest. Malformed JSON is an error even in a part that you never look at, and so are 1025 brackets in one another.

---

## `read`, `fuse`, `fuse_strict`

The three share one engine and differ in what they do with valid JSON that does not fit the struct:

| | `read<T>` | `fuse<T>` | `fuse_strict<T>` |
|:---|:---|:---|:---|
| Malformed JSON | throws | throws | throws |
| `"5"` for an `int` | throws | member keeps its default | throws, with the byte offset |
| Number too large for the member | throws | member keeps its default | throws, with the byte offset |
| Same key twice | first one counts | last one counts | last one counts |
| Missing key | member keeps its default | same | same |

Take `read<T>` if you have no reason for another one. A missing key is an error only with
[`read_strict<T>`](/guide/mapping).

**A rejected text costs far more than a good one.** It is read a second time to produce the message, and throwing an exception in
C++ takes microseconds: on Apple silicon under Linux, 4 to 6 µs against 50 ns for a message with six members, and 40 µs under macOS. If many of your messages are
bad, limit how many a sender may get wrong.

---

## What it allocates

Only what your members need. A struct of numbers, bools and short strings: nothing. A `std::string` with more
characters than fit into the object itself (15 with GCC, 22 with Clang's libc++) and a `std::vector`: one block each, or a few as
the vector grows.

---

## What it needs

- **A plain struct:** public members, no constructor, no base class, at most 32 members. It is read
  without any registration, and as fast as with one.
- **Anything else:** [`QBUEM_JSON_FIELDS`](/guide/mapping), or your own `from_qbuem_json()`. Such a function takes a
  `Value`, so `fuse<T>` parses that member into a small document first, and `read<T>` the whole text.

The compiler generates a reader for each struct. That is where the speed comes from, and also what it costs:
[compile time](/guide/compile-time).
