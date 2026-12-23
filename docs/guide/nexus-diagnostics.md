# When JSON Does Not Fit the Struct

`read<T>` throws if a value has the wrong type. `fuse<T>` does not: the member keeps its default, and nobody hears about it. That is
useful when a sender is sloppy and you want what is usable. For everything else there are `read<T>` and `fuse_strict<T>`.

```cpp
struct Settings { int timeout_ms = 1000; bool retry = false; };

std::string text = R"({"timeout_ms": "500", "retry": true})";   // a string, by mistake

qbuem::fuse<Settings>(text).timeout_ms;   // 1000, silently
qbuem::fuse_strict<Settings>(text);       // throws: Nexus: expected number, got string at byte offset 15
qbuem::read<Settings>(text);              // throws: … not an integer (found string at line 1, column 16)
```

`fuse_strict<T>` is as fast as `fuse<T>` when nothing is wrong.

---

## What the messages look like

| The member is | The text | Message of `fuse_strict<T>` |
|:---|:---|:---|
| (the struct itself) | `[1]` | `Nexus: expected object, got array at byte offset 0` |
| `bool retry` | `{"timeout_ms": 5, "retry": 1}` | `Nexus: expected boolean, got number at byte offset 27` |
| `int timeout_ms` | `{"timeout_ms": 1.5}` | `Nexus: expected integer, got number at byte offset 15` |
| `uint8_t flags` | `{"flags": 9999}` | `Nexus: expected integer that fits the field, got number at byte offset 10` |
| a struct | `{"name": "Alice", "address": ["NYC", "US"]}` | `Nexus: expected object, got array at byte offset 29` |
| `double` in a list of structs | `{"trades": [{"symbol": "AAPL", "price": "bad"}]}` | `Nexus: expected number, got string at byte offset 40` |

The offset counts bytes from the start of the text, beginning with 0. These messages are part of the
[tests](https://github.com/qbuem/qbuem-json/blob/main/tests/test_documentation.cpp).

---

## All cases

| In the text | `read<T>` | `fuse<T>` | `fuse_strict<T>` |
|:---|:---|:---|:---|
| Not JSON | throws `parse_error` | throws `parse_error` | throws |
| Not an object | throws | throws | throws |
| Wrong type, or a number that does not fit | throws | keeps the default | throws |
| `1.5` for an integer | cut off to `1` | cut off to `1` | throws |
| `null` for a member that is not optional | keeps the default | keeps the default | throws |
| `null` for a `std::optional` | `std::nullopt` | `std::nullopt` | `std::nullopt` |
| Unknown name for a [string enum](./mapping#enums) | keeps the default | keeps the default | throws |
| Member missing | keeps the default | keeps the default | keeps the default |
| Unknown key | skipped | skipped | skipped |

If missing members should be errors, use [`read_strict<T>`](./mapping#validating-request-dtos).

`parse_error` is a `std::runtime_error`, so one `catch` is enough:

<!-- example: struct Settings { int timeout_ms = 1000; bool retry = false; }; -->
```cpp
std::optional<Settings> settings_from(std::string_view text) {
    try {
        return qbuem::fuse_strict<Settings>(text);
    } catch (const std::runtime_error &e) {
        log_error(e.what());
        return std::nullopt;
    }
}
```

---

## Strict everywhere, for tests

Define `QBUEM_NEXUS_STRICT`, and every `fuse<T>` is a `fuse_strict<T>`. Define it for a whole program, never for some of
its files:

```cmake
target_compile_definitions(my_tests PRIVATE QBUEM_NEXUS_STRICT)
```
