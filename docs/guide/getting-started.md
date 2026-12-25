# Getting Started

One header, C++20, Linux or macOS.

## 📦 Installation

qbuem-json is a **single-header library**. Pick the method that fits your workflow.

### Option A: Single Header Drop-in

No CMake required — just copy the header.

```bash
# Grab the header directly
wget https://raw.githubusercontent.com/qbuem/qbuem-json/v2.0.1/include/qbuem_json/qbuem_json.hpp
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
    GIT_TAG        v2.0.1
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
# in your conanfile: requires = "qbuem-json/2.0.1"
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

## First steps

### 1. You know the shape: a struct

```cpp
#include <qbuem_json/qbuem_json.hpp>

struct User {
    int id = 0;
    std::string name;
    std::vector<std::string> roles;
};

User user = qbuem::read<User>(R"({"id":1,"name":"Alice","roles":["admin"]})");
user.roles.push_back("editor");
std::string text = qbuem::write(user);   // {"id":1,"name":"Alice","roles":["admin","editor"]}
```

Malformed text and wrong types throw; members that are missing keep their default.

### 2. You do not: a document

```cpp
std::string text = R"({"user":{"name":"Alice","age":30}})";
qbuem::Document doc;
qbuem::Value root = qbuem::parse(doc, text);        // text has to stay alive

std::string name = root["user"]["name"].as<std::string>();   // throws if it is no string
int level = root["user"]["level"] | 1;                       // or a default
root["user"].set("active", true);
std::string changed = root.dump();   // {"user":{"name":"Alice","age":30,"active":true}}
```

### 3. Standard containers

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

`-std=c++20 -O2` or `-O3`. `-march=native` may help on x86-64 and ties the program to processors like yours; without it,
AVX2 and AVX-512 are still used for long strings where the processor has them.
