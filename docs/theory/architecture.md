# The Tape: How `parse` Works

qbuem-json reads JSON in two ways. If you know the shape, `read<T>()` fills your struct directly; that is
[another page](/theory/nexus-fusion). This page is about the other case: `parse()` turns any JSON into a
document that you can look around in, change and write again.

---

## One array instead of a tree

Many parsers build a tree: a block of memory for each object, each array, each longer string. qbuem-json
writes one array, the **tape**. Each value, each key and each bracket is a node of eight bytes, in the
order of the text. Step through it:

<TapeFlowDiagram />

Three things to take from it:

1. **Nothing is copied.** A node says *where* a string or number is, not what it is. So the text has to stay
   alive as long as you use the document.
2. **Skipping is one step.** An opening bracket knows how many nodes belong to it. A lookup jumps over a value
   it does not want, whether that is a number or an array with a million elements.
3. **Numbers are converted when you ask,** and each time you ask. Keep the result if you need it twice.

---

## Eight bytes

A node is two 32-bit words. Choose one to see what is in it:

<TapeInspector />

- **Type:** eleven of them. `null`, `true` and `false` need nothing else.
- **Length:** of the token in bytes, or of a container in nodes. 26 bits are 64 MiB for one string; a longer one
  is an error with `parse()`, and works with `read<T>()`.
- **Offset:** 32 bits, so a text can have 4 GB.
- **Separator:** whether `dump()` writes a comma or a colon in front of the node.

A container with more than 2²⁶ nodes does not fit the count. It is then skipped child by child.

---

## One pass, and why that is the check, too

The parser goes through the text once, from left to right. Its place in the code *is* the grammar: after a key it
accepts only `:`, after a value only `,` or the closing bracket. Text that is not valid RFC 8259 JSON therefore never
becomes a document, and there is no second pass that would have to find it.

How it gets over strings and numbers quickly is the subject of [SIMD](/theory/simd).

---

## `Value` is a place, not a value

`parse()` returns a `qbuem::Value`: the document it belongs to and the number of a node, 16 bytes.

- `root["user"]["name"]` compares keys one after the other and returns another place. That costs time for each
  key in front of the one you want; there is no index. If you read most members of an object, a struct is the better tool.
- A `Value` keeps its document alive by counting references, as `std::shared_ptr` does. You may return it from a function
  whose `Document` was local. **The text is not kept alive.** That one is yours.
- `as<std::string_view>()` shows the string as it is written in your text, escapes included. `as<std::string>()` is a
  decoded copy.

---

## Memory

<TreeVsTape />

The tape is one block. `parse()` does not know in advance how many nodes a text has, so it asks for the most there can be:
one for each byte of the text, that is **eight bytes for each byte**. The operating system usually provides only
the part that is written, but where memory is limited strictly, count with the whole block.

Parse the next text into the same `Document` and the block is used again:


```cpp
qbuem::Document doc;
while (auto text = next_message()) {
    auto root = qbuem::parse(doc, *text);   // allocates only if this text is the longest so far
    process(root["event"] | "");
}
```

A block that a large text needed stays with the document. If that happens once a day, use a separate `Document` for it.

---

## Changes stand beside the tape

`root["n"] = 1` does not rewrite the array. The document notes "node 7 is now `1`", and `dump()` merges those notes with the
text. A document that you only read pays nothing for this.

It follows that a few changes to a large document are cheap, and building a large document by thousands of
`push_back` calls is not what it is made for. Fill a struct or a `std::vector` and use `write()`.

---

## What this design is bad at

| Situation | Why | Better |
|:---|:---|:---|
| Reading every number of a document | Each is converted when asked for | A struct, or [yyjson](https://github.com/ibireme/yyjson), which converts while parsing |
| Many lookups in objects with many members | Keys are compared one by one | A struct, or a `std::map` member |
| Three fields of a 10 MB document | The whole text is checked and indexed | [simdjson On-Demand](https://github.com/simdjson/simdjson) |
| Memory limited to a few times the text | Eight bytes are reserved for each byte | `read<T>()`, which needs no tape |

[When to use it](/guide/when-to-use) has the measurements.
