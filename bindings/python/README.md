# qbuem-json for Python

Strict and fast JSON, on top of the C++ library [qbuem-json](https://qbuem.com/qbuem-json/).

```python
import qbuem_json

data = qbuem_json.loads('{"name": "Alice"}')  # str or bytes
text = qbuem_json.dumps(data)                 # dumpb() for bytes

# Checks all of it, but makes objects only of what you look at:
order = qbuem_json.parse(big_text)
price = order["items"][0]["price"]
names = order.query("$..name")  # JSONPath
```

`loads` and `dumps` give what the `json` module gives, with these differences:

| | `json` | `qbuem_json` |
|---|---|---|
| `NaN`, `Infinity` | read and written | an error: they are not JSON |
| Output | ASCII, with spaces | UTF-8, without spaces; `indent=` and `sort_keys=` as usual |
| `"\ud800"`, half a character | a `str` that cannot be encoded | U+FFFD |
| Nesting | until the stack ends | 1088 levels |

A text that is not JSON raises `json.JSONDecodeError`, so existing `except` lines keep working.

There are also `validate`, `canonicalize` (RFC 8785), `diff` and `apply_patch` (RFC 6902).

Linux and macOS, CPython 3.9 or newer. `pip install` of the source package needs a compiler for C++20.
Measurements and more: <https://qbuem.com/qbuem-json/guide/bindings>
