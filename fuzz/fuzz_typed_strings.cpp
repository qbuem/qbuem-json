// Typed-mapping string fidelity. Two properties:
//   1. Any UTF-8 text -> write -> read / fuse gives the same text back; other bytes
//      come back as U+FFFD, and what is written is valid RFC 8259 either way.
//   2. Hostile JSON: read / fuse never crash, and what they accept is stable
//      (write(read(x)) is a fixed point; read and fuse agree on valid JSON).
#include <qbuem_json/qbuem_json.hpp>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct FuzzStrings {
  std::string a;
  std::optional<std::string> b;
  std::vector<std::string> c;
  std::map<std::string, std::string> d;
  int64_t tail = 0;
};
QBUEM_JSON_FIELDS(FuzzStrings, a, b, c, d, tail)

static void require(bool ok) { if (!ok) std::abort(); }
static bool same(const FuzzStrings &x, const FuzzStrings &y) {
  return x.a == y.a && x.b == y.b && x.c == y.c && x.d == y.d && x.tail == y.tail;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string in(reinterpret_cast<const char *>(data), size);
  if (size < 8192) { // stay below the documented 64 KiB token limit once escaped
    const size_t m = size / 2;
    const FuzzStrings raw{in, in.substr(m), {in.substr(0, m), "", in}, {{in, in.substr(0, m)}}, 7};
    const auto u = qbuem::json::detail::utf8_repaired;
    const std::string all = u(in), head = u(in.substr(0, m));
    const FuzzStrings v{all, u(in.substr(m)), {head, "", all}, {{all, head}}, 7};
    const std::string json = qbuem::write(raw);
    qbuem::rfc8259::validate(json);
    require(same(qbuem::read<FuzzStrings>(json), v));
    require(same(qbuem::fuse<FuzzStrings>(json), v));
  }
  std::optional<FuzzStrings> r, f;
  try { r = qbuem::read<FuzzStrings>(in); } catch (const std::exception &) {}
  try { f = qbuem::fuse<FuzzStrings>(in); } catch (const std::exception &) {}
  if (r) {
    const std::string once = qbuem::write(*r);
    if (once.size() < 60000) require(qbuem::write(qbuem::read<FuzzStrings>(once)) == once);
  }
  if (f) (void)qbuem::write(*f);
  return 0;
}
