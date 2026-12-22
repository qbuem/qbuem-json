# Coming from RapidJSON

RapidJSON's DOM works well when every document looks as expected. This page is about
what happens when one does not, and how the same code looks here. Every statement about
RapidJSON was checked by running it (master `24b5e7a`, default settings, `-O2`).

## What changes for you

| Situation | RapidJSON DOM | qbuem-json |
|:---|:---|:---|
| `"id":"abc"` read as `int` | assertion; with `NDEBUG` it returns garbage (we got `6513249`) | throws, or gives your default |
| Missing member, `d["x"]` | assertion; with `NDEBUG` a null value, and `GetInt()` on it is unchecked again | an empty value; `root["x"]["y"] \| 7` gives 7 |
| Two million `[` | stack overflow, the process dies | parse error at depth 1025 |
| Malformed UTF-8 | accepted unless you pass `kParseValidateEncodingFlag` | parse error with line and column |
| Doubles with 17 digits | 13 % of our 200,000 samples were not the nearest double, unless you pass `kParseFullPrecisionFlag` | always the nearest double |
| `a = b` | **moves**: `b` is null afterwards | copies |
| Adding a member | needs the document's allocator, and strings need it as well | `root.insert("k", v)` |
| Memory for the parsed `canada.json` (2.3 MB) | 4.0 MB | 1.8 MB, plus the input text, which you keep |

The RapidJSON column is not a list of bugs: checks are left out on purpose, for speed.
With the checking flags on, parsing takes 4 to 10 times as long as here on the
[machines we measure](./benchmarks).

## The best replacement is often no DOM

Most code around a RapidJSON `Document` copies members into a struct, one check each.
If you know the shape, say so once:

```cpp
struct Item  { std::string sku; int qty = 0; double price = 0; };
struct Order { int64_t id = 0; std::string customer; std::vector<Item> items; };

Order order = qbuem::read<Order>(body);         // plain aggregates need no macro
std::string reply = qbuem::write(order);
```

A field that is not in the JSON keeps its default. To reject that instead, use
`qbuem::read_strict<Order>(body)`.

## Side by side

| Task | RapidJSON | qbuem-json |
|:---|:---|:---|
| Parse | `Document d; d.Parse(s);`<br>`if (d.HasParseError()) …` | `qbuem::Document doc;`<br>`auto root = qbuem::parse(doc, s);` throws `qbuem::parse_error` |
| Read, with a default | `FindMember`, compare with `MemberEnd()`, `IsInt()`, `GetInt()` | `root["n"] \| 0` |
| Read, must exist | the same, and your own error | `root["n"].as<int>()` |
| String | `GetString()`, `GetStringLength()` | `as<std::string>()`, or `decoded(buffer)` without a copy |
| Members | `for (auto &m : d.GetObject())` | `for (const auto &[key, val] : root.items())` |
| Array | `for (auto &v : d["a"].GetArray())` | `for (const auto &v : root["a"].elements())` |
| Change | `d["n"].SetInt(5)` | `root["n"] = 5` |
| Add | `d.AddMember("k", 1, d.GetAllocator())` | `root.insert("k", 1)` |
| Append | `d["a"].PushBack(1, d.GetAllocator())` | `root["a"].push_back(1)` |
| Remove | `d.RemoveMember("k")` | `root.erase("k")` |
| Write | `StringBuffer` + `Writer` + `Accept` | `root.dump()` |
| Pointer | `Pointer("/a/0").Get(d)` | `root.at("/a/0")` |
| Many documents | a new `Document` or pool each time | reuse one `qbuem::Document`; its memory is kept |

## What to watch for

- **Keep the text.** `parse` does not copy its input; the document refers to it. A
  temporary `std::string` is a compile error, but a local that goes out of scope before
  the document is still your mistake. Values themselves keep the document alive.
- **`as<std::string_view>()` shows the string as written**, escapes included.
- **`operator[]` on an array or object walks it.** Loop over `elements()` / `items()`
  instead of calling `a[i]` for every `i`. RapidJSON arrays do have constant-time access.
- **Each document reserves eight times the input size in address space** for the tape and
  uses only what it needs. This matters under a hard `ulimit -v`.
- `insert` does not look for an existing member, like `AddMember`. Assign, or `erase` first.
- A container that you have just inserted is text to the document. Build it completely,
  then insert it; edits made through `root["new"]` afterwards are lost.
- There is no in-situ parsing, no custom character type and no Windows support. If you
  need one of these, stay with RapidJSON.
