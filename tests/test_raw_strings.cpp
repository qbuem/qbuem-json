// QBUEM_JSON_RAW_STRINGS: read<T> / fuse<T> keep the raw string bytes of 1.16.
#define QBUEM_JSON_RAW_STRINGS
#define QBUEM_JSON_RELAXED // reaches the fallback scanners too
#include <gtest/gtest.h>
#include <qbuem_json/qbuem_json.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace raw_strings {
struct Doc {
  int id = 0;
  std::string s;
  std::optional<std::string> o;
  std::vector<std::string> v;
  std::map<std::string, std::string> m;
};
QBUEM_JSON_FIELDS(Doc, id, s, o, v, m)

const char *const kJson =
    R"({"id":1,"s":"a\nb\u0041","o":"\"q\"","v":["x\\y","é\t"],"m":{"k\/1":"v\r"}})";

void check(const Doc &d) {
  EXPECT_EQ(d.id, 1);
  EXPECT_EQ(d.s, R"(a\nb\u0041)");
  EXPECT_EQ(d.o, R"(\"q\")");
  EXPECT_EQ(d.v, (std::vector<std::string>{R"(x\\y)", R"(é\t)"}));
  EXPECT_EQ(d.m, (std::map<std::string, std::string>{{R"(k\/1)", R"(v\r)"}}));
}
} // namespace raw_strings
using namespace raw_strings;

TEST(RawStrings, StrictEngine) {
  check(qbuem::read<Doc>(kJson));
  check(qbuem::fuse<Doc>(kJson));
  check(qbuem::fuse_strict<Doc>(kJson));
}

TEST(RawStrings, RelaxedFallback) { // trailing comma: not RFC 8259
  std::string json(kJson);
  json.insert(json.size() - 1, ",");
  check(qbuem::read<Doc>(json));
  check(qbuem::fuse<Doc>(json));
}

TEST(RawStrings, InvalidEscapeStillRejectedByStrict) {
  EXPECT_THROW((void)qbuem::fuse_strict<Doc>(R"({"s":"\x"})"), std::exception);
}
