# Memory & Allocators

A `Document` owns one block of memory, the [tape](/theory/architecture), and uses it again for the next text. There is no
parameter for a custom allocator.

## Use a document again

```cpp
#include <qbuem_json/qbuem_json.hpp>

void serve() {
    qbuem::Document doc;
    while (auto text = next_message()) {
        qbuem::Value root = qbuem::parse(doc, *text);   // allocates only for the longest text so far
        process(root["user"]["id"] | 0);
    }                                                   // root must not be used after the next parse()
}
```

`doc.reserve(bytes)` gets the memory for a text of that length in advance.

`read<T>()` and `fuse<T>()` need no document. They allocate what the members of your struct allocate.

## Your own allocators

`std::pmr` strings and containers are types like any other. `read<T>()` creates them with the default resource, so set
that for a whole program or thread of work:

```cpp
std::array<std::byte, 64 * 1024> memory;
std::pmr::monotonic_buffer_resource pool(memory.data(), memory.size());
std::pmr::set_default_resource(&pool);
auto numbers = qbuem::read<std::pmr::vector<int>>("[1, 2, 3]");   // stands in memory
```

The tape itself always comes from `malloc`. To replace that, replace `malloc` for the whole program, for example with
[mimalloc](https://github.com/microsoft/mimalloc) or [jemalloc](https://github.com/jemalloc/jemalloc).

See also [Low-Latency Patterns](./low-latency-patterns).
