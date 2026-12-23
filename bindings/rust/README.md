# qbuem-json for Rust

Strict and fast JSON reading, on top of the C++ library
[qbuem-json](https://qbuem.com/qbuem-json/). It works with your `serde` types:

```rust
use serde::Deserialize;

#[derive(Deserialize)]
struct Order<'a> {
    id: u64,
    symbol: &'a str, // borrowed from the text
    price: f64,
}

let text = r#"{"id": 7, "symbol": "AAPL", "price": 189.5}"#;
let order: Order = qbuem_json::from_str(text)?;
assert_eq!((order.id, order.symbol, order.price), (7, "AAPL", 189.5));
# Ok::<(), qbuem_json::Error>(())
```

If you need only a few values, or do not know the shape:

```rust
let doc = qbuem_json::Document::parse(r#"{"user": {"tags": ["a", "b"]}, "n": 5}"#)?;
let root = doc.root();
assert_eq!(root.pointer("/user/tags/1").and_then(|v| v.as_str()).unwrap(), "b");
for (key, value) in root.members() {
    println!("{key} is {value:?}");
}
# Ok::<(), qbuem_json::Error>(())
```

There are also `validate`, `minify`, `prettify`, `canonicalize` (RFC 8785), `query` (JSONPath, RFC 9535),
`diff` and `apply_patch` (RFC 6902). To write JSON, use `serde_json`: it is good at that.

- A `Document` borrows its text and a `Value` its document. The compiler checks that nothing is used
  for too long. All `unsafe` code is in one file, `src/ffi.rs`.
- It reads what `serde_json` reads, which the tests compare. Numbers that no `f64` can hold become
  infinite and half a surrogate pair becomes U+FFFD, where `serde_json` gives an error.
- Without the feature `serde` the crate has no dependencies.
- Linux and macOS, Rust 1.71 or newer. The build needs a compiler for C++20.

Measurements: <https://qbuem.com/qbuem-json/guide/bindings>
