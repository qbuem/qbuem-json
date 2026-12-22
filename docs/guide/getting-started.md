# Getting Started

Integrating qbuem-json into your project is designed to be effortless.

## 📦 Installation

qbuem-json is a **single-header library**. Pick the method that fits your workflow.

### Option A: Single Header Drop-in

No CMake required — just copy the header.

```bash
# Grab the header directly
wget https://raw.githubusercontent.com/qbuem/qbuem-json/main/include/qbuem_json/qbuem_json.hpp
# or: cp include/qbuem_json/qbuem_json.hpp /your/project/include/
```

```cpp
#include "qbuem_json.hpp"
```

Compile with C++20:

```bash
g++ -std=c++20 -O3 -march=native main.cpp -o main
```

::: tip -march=native is optional
Strings, UTF-8 checks and number formatting use SSE2 or NEON, which every x86-64 and
AArch64 CPU has, and SSSE3 if the CPU has it at run time. `-march=native` changed parsing by
less than 10 % on the same CPU in our CI. Leave it out if the binary has to run on other machines: with
it, the program crashes on a CPU that lacks one of the instructions.
:::

### Option B: CMake FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(
    qbuem_json
    GIT_REPOSITORY https://github.com/qbuem/qbuem-json
    GIT_TAG        main
)
FetchContent_MakeAvailable(qbuem_json)

target_link_libraries(your_target PRIVATE qbuem_json)
```

### Option C: Clone & Build

```bash
git clone https://github.com/qbuem/qbuem-json.git
cd qbuem-json

cmake -S . -B build \
      -DCMAKE_BUILD_TYPE=Release \
      -DQBUEM_JSON_BUILD_TESTS=ON
cmake --build build -j$(nproc)

# Run tests
ctest --test-dir build --output-on-failure

# Optional: install system-wide
cmake --install build --prefix /usr/local
```

After install, link in your CMakeLists:

```cmake
find_package(qbuem_json CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE qbuem_json::qbuem_json)
```

### Option D: Package managers

**Conan** — a recipe ships in the repo (`conanfile.py`):

```bash
conan create . -s compiler.cppstd=20      # build & test the package locally
# in your conanfile: requires = "qbuem-json/1.16.0"
```

**vcpkg** — an overlay port ships under `ports/qbuem-json/`:

```bash
vcpkg install qbuem-json --overlay-ports=ports
```

Both expose the same target as CMake, so consuming code is identical:

```cmake
find_package(qbuem_json CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE qbuem_json::qbuem_json)
```

### 1. Choice of Engines

qbuem-json offers two main ways to parse JSON data:

#### A. qbuem-json DOM — For Flexible Throughput
Best for general-purpose parsing, large files, or when you need a dynamic DOM.

```cpp
#include <qbuem_json/qbuem_json.hpp>

qbuem::Document doc;
qbuem::Value root = qbuem::parse(doc, json_data);
auto name = root["name"].as<std::string>();
```

#### B. qbuem-json Nexus — For Micro-Latency DTOs
Best for high-frequency objects where every nanosecond counts. It maps JSON **directly** into your struct with **zero intermediate tape**.

```cpp
struct User {
    int id;
    std::string name;
};
QBUEM_JSON_FIELDS(User, id, name)   // ← outside the struct, at namespace scope

// Zero-Tape Fusion
User u = qbuem::fuse<User>(json_data);
```

### 2. High-Performance Serialization

Serialize structs directly using the powerful `QBUEM_JSON_FIELDS` macro.

```cpp
struct Config {
    std::string host;
    int port;
    bool secure;
};

// Registers all fields for automation
QBUEM_JSON_FIELDS(Config, host, port, secure)

Config cfg{"localhost", 8080, true};
std::string out = qbuem::write(cfg);
```

### 3. 🪄 Magic STL Conversions

qbuem-json natively understands standard C++ containers out-of-the-box. No boilerplate, no configuration needed.

```cpp
std::map<std::string, std::vector<int>> data = {
    {"eu-west", {1, 2, 3}},
    {"us-east", {4, 5}}
};

// Serialize directly to string
std::string json = qbuem::write(data);

// Deserialize directly back into your complex STL type
auto parsed = qbuem::read<std::map<std::string, std::vector<int>>>(json);
```

> [!TIP]
> Curious about exactly how C++ types map to JSON schemas? Check out the [Type Mapping Schema](/guide/mapping)!

## 🛠️ Build Configuration

> [!IMPORTANT]
> qbuem-json supports **Linux** and **macOS** only. Windows is not supported.

qbuem-json targets **C++20**. Ensure your compiler flags are set accordingly:

- **GCC**: `-std=c++20 -O3 -march=native`
- **Clang**: `-std=c++20 -O3 -march=native`

For maximum performance on Apple Silicon, use `-mcpu=apple-m1` (or your specific M-series chip).
