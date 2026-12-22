// Differential fuzzer for the tape-free typed reader: whatever it accepts must be
// valid RFC 8259 and must equal what the DOM and the relaxed scanner produce.
#include <qbuem_json/qbuem_json.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace {
enum class Color { Red, Green };
QBUEM_JSON_ENUM(Color, Red, Green)

struct Node {
  int64_t a = 0;
  std::string s;
  double d = 0;
  bool b = false;
  std::optional<int> o;
  std::vector<Node> kids;
  std::map<std::string, std::string> m;
};
QBUEM_JSON_FIELDS(Node, a, s, d, b, o, kids, m)

struct Plain { // reflected
  Node a;
  uint8_t s = 0;
  std::array<float, 2> d{};
  std::set<int> b;
  std::tuple<int, std::string> o;
  std::vector<bool> kids;
  Color m = Color::Red;
};

namespace jd = qbuem::json::detail;

bool escaped_key(const qbuem::Value &v) { // only the typed reader decodes those
  if (v.is_object()) {
    for (auto [k, x] : v.items())
      if (k.find('\\') != std::string_view::npos || escaped_key(x)) return true;
  } else if (v.is_array()) {
    for (auto x : v.elements())
      if (escaped_key(x)) return true;
  }
  return false;
}

template <typename T> void check(const std::string &json) {
  T direct{}, fused{}, strict{};
  const bool r = jd::DirectReader<jd::DirectMode::Read>().run(json, direct);
  const bool f = jd::DirectReader<jd::DirectMode::Fuse>().run(json, fused);
  const bool x = jd::DirectReader<jd::DirectMode::Strict>().run(json, strict);
  if (!r && !f && !x) return;
  qbuem::json::rfc8259::validate(json); // throws, i.e. crashes, if invalid
  if (x && f && qbuem::write(strict) != qbuem::write(fused)) std::abort();
  qbuem::Document doc;
  const qbuem::Value root = qbuem::parse_strict(doc, json);
  if (escaped_key(root)) return;
  if (r) {
    T dom{};
    jd::from_json(root, dom);
    if (qbuem::write(dom) != qbuem::write(direct)) std::abort();
  }
  if (f) {
    T old{};
    jd::NexusScanner scanner{json.data(), json.data() + json.size(), json.data()};
    scanner.fill(old);
    if (qbuem::write(old) != qbuem::write(fused)) std::abort();
  }
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string json(reinterpret_cast<const char *>(data), size);
  check<Node>(json);
  check<Plain>(json);
  return 0;
}
