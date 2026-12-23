// Prints what the drawings and the error explorer in docs/ show, as the library really does
// it. CI compares the output with docs/.vitepress/theme/data/library.json. To update it:
//   g++ -std=c++20 -O2 -Iinclude -I<nlohmann> tests/docs/page_data.cpp -o page_data
//   ./page_data > docs/.vitepress/theme/data/library.json      (on Linux, with GCC)
#include <qbuem_json/qbuem_json.hpp>

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <map>
#include <new>
#include <string>
#include <vector>

static size_t allocations;
void *operator new(size_t n) {
  ++allocations;
  if (void *p = std::malloc(n)) return p;
  throw std::bad_alloc();
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, size_t) noexcept { std::free(p); }

struct Node { std::string type; unsigned tag, meta, offset, length, separator; };
struct Sample { std::string label, json; std::vector<Node> nodes; };
struct Allocations { size_t bytes, tree, document, document_again, structs, structs_again; };
struct Page {
  size_t value_bytes, node_bytes;
  std::vector<Sample> samples;
  std::map<std::string, std::string> errors;
  Allocations order;
};

struct Item { std::string sku; int qty = 0; double price = 0; };
struct Order { int64_t id = 0; std::string customer; std::vector<Item> items; };
struct Config { int timeout_ms = 0; };

static const char *const kTypes[] = {"Null", "BooleanTrue", "BooleanFalse", "Integer", "Double", "StringRaw",
                                     "NumberRaw", "ArrayStart", "ArrayEnd", "ObjectStart", "ObjectEnd"};

static Sample sample(std::string label, std::string json) {
  Sample s{std::move(label), std::move(json), {}};
  qbuem::Document doc;
  (void)qbuem::parse(doc, s.json);
  const auto &tape = doc.state()->tape;
  for (size_t i = 0; i < tape.size(); ++i) {
    const auto n = tape.base[i];
    const unsigned tag = static_cast<unsigned>(n.type());
    s.nodes.push_back({kTypes[tag], tag, n.meta, n.offset, n.length(), n.separator()});
  }
  return s;
}

template <typename F> static std::string message(F f) {
  try {
    f();
  } catch (const std::exception &e) {
    return e.what();
  }
  std::abort(); // the page says that this fails
}
static std::string parsing(const std::string &json) {
  return message([&] {
    qbuem::Document doc;
    (void)qbuem::parse(doc, json);
  });
}
template <typename F> static size_t count(F f) {
  allocations = 0;
  f();
  return allocations;
}

int main() {
  Page page{sizeof(qbuem::Value), sizeof(qbuem::json::TapeNode), {}, {}, {}};
  page.samples = {sample("Object", R"({ "id": 42, "ok": true })"),
                  sample("Array", R"({ "a": [1, 2, 3], "b": true })"),
                  sample("Text", R"({ "name": "Al\u0069ce" })"),
                  sample("Number", R"({ "ratio": 3.14, "none": null })")};

  auto &e = page.errors;
  e["unterminated"] = parsing(R"({ "name": "Alice })");
  e["trailing-comma"] = parsing(R"({ "a": 1, "b": 2, })");
  e["escape"] = parsing(R"({ "path": "C:\Users" })");
  e["missing-brace"] = parsing(R"({ "a": { "b": 1 })");
  e["utf8"] = parsing("{ \"name\": \"caf\xE9\" }");
  const std::string text = R"({ "name": "Alice", "big": 999999999999999999999 })";
  qbuem::Document doc;
  const auto root = qbuem::parse(doc, text);
  e["overflow"] = message([&] { (void)root["big"].as<int64_t>(); });
  e["type"] = message([&] { (void)root["name"].as<int>(); });
  e["missing"] = message([&] { (void)root["age"].as<int>(); });
  e["assign"] = message([&] { qbuem::Value copy = root; copy["age"] = 30; });
  e["read"] = message([&] { (void)qbuem::read<Config>(R"({ "timeout_ms": "500" })"); });
  e["fuse_strict"] = message([&] { (void)qbuem::fuse_strict<Config>(R"({ "timeout_ms": "500" })"); });

  // The order of the benchmarks: 16 items, about 1.7 KB with longer names.
  Order order{1234567, "Hyunwoo Trading Company Ltd.", {}};
  for (int i = 0; i < 16; ++i) order.items.push_back({"SKU-2026-00000" + std::to_string(100 + i), i, i * 1.25});
  const std::string json = qbuem::write(order);
  auto &a = page.order;
  a.bytes = json.size();
  a.tree = count([&] { const auto tree = nlohmann::json::parse(json); });
  qbuem::Document reused;
  a.document = count([&] { (void)qbuem::parse(reused, json); }) + 1 /* Document */ + 1 /* tape, by malloc */;
  const auto *tape = reused.state()->tape.base;
  a.document_again = count([&] { (void)qbuem::parse(reused, json); }) + (reused.state()->tape.base != tape);
  a.structs = count([&] { (void)qbuem::read<Order>(json); });
  a.structs_again = count([&] { (void)qbuem::read<Order>(json); });
  // What theory/zero-allocation says does not allocate at all.
  std::string out;
  qbuem::write_to(out, order);
  const size_t none = count([&] {
    const auto r = qbuem::parse(reused, json);
    volatile int64_t sink = r["id"].as<int64_t>();
    for (const auto &item : r["items"].elements()) sink = sink + item["qty"].as<int>();
    sink = sink + static_cast<int64_t>(r["customer"].as<std::string_view>().size() + r.contains("x"));
    out.clear();
    qbuem::write_to(out, order);
  });
  if (none) std::abort();
  std::cout << qbuem::write(page, 2) << '\n';
}
