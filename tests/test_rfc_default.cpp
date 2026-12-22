// Every entry point follows RFC 8259 by default, in both directions.
#include <gtest/gtest.h>
#include <qbuem_json/qbuem_json.hpp>

#include <map>
#include <string>
#include <vector>

namespace rfc_default {
struct Plain { int a = 0; std::string s; };              // macro-free
struct Reg { int a = 0; std::string s; };                // registered
QBUEM_JSON_FIELDS(Reg, a, s)
struct Hook { int a = 0; };                              // hand-written hook
inline void from_qbuem_json(const qbuem::Value &v, Hook &h) { h.a = v["a"].as<int>(); }
struct Counter { size_t n = 0; };

const char *const kBad[] = {
    R"({"a":1,})",       R"({"a":1 "s":"x"})", R"({"a":1,"s":"x")", R"({"a"})",
    R"({"a":})",         R"({"a":01})",        R"({"a":1.})",       R"({"a":1} x)",
    R"({"a":1,"s":"\x"})", R"({"a":1,"z":[1,]})", R"({"a":+1})",      R"({'a':1})",
    "{\"a\":1,\"s\":\"\t\"}", "{\"a\":1,\"s\":\"\xC0\xAF\"}",
    "{\"a\":1,\"z\":\"\xED\xA0\x80\"}", "{\"a\":1/*c*/}", "", "   "};
} // namespace rfc_default
using namespace rfc_default;

TEST(RfcDefault, EveryEntryPointRejectsNonJson) {
  for (const char *bad : kBad) {
    const std::string json = bad;
    qbuem::Document doc;
    EXPECT_THROW((void)qbuem::parse(doc, json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::parse_reuse(doc, json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::read<Plain>(json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::read<Reg>(json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::read<Hook>(json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::read_strict<Plain>(json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::fuse<Plain>(json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::fuse<Reg>(json), qbuem::parse_error) << json;
    if (!json.empty() && json != "   ")
      EXPECT_THROW((void)qbuem::read_lines<Reg>(json + "\n"), qbuem::parse_error) << json;
  }
}

TEST(RfcDefault, TypeMismatchStaysLenient) { // a mapping matter, not a syntax one
  EXPECT_EQ(qbuem::fuse<Reg>(R"({"a":"x","s":"y"})").s, "y");
  EXPECT_EQ(qbuem::fuse<Reg>(R"({"a":1.5,"s":"y"})").a, 1);
  EXPECT_EQ(qbuem::read<Reg>(R"({"a":null,"s":"y"})").s, "y");
}

TEST(RfcDefault, WrittenTextIsAlwaysUtf8) {
  const std::string bad[] = {"\x80", "a\xC0\xAF", "\xED\xA0\x80", "\xF4\x90\x80\x80",
                             "abcdefghij\xE2\x82", std::string(100, 'x') + "\xFF",
                             "\xE2\x82\xAC\xE2\x82", "\xC3\"\n"};
  for (const std::string &s : bad) {
    const Reg r{1, s};
    const std::map<std::string, std::vector<std::string>> m{{s, {s, s}}};
    qbuem::Document doc;
    auto v = qbuem::parse(doc, R"({"k":1})");
    v["k"].set(s);
    for (const std::string &out :
         {qbuem::write(s), qbuem::write(r), qbuem::write(m), v.dump(), qbuem::write(r, 2)})
      EXPECT_NO_THROW(qbuem::rfc8259::validate(out)) << out;
    EXPECT_NE(qbuem::read<std::string>(qbuem::write(s)).find("\xEF\xBF\xBD"),
              std::string::npos);
  }
}

TEST(RfcDefault, WellFormedTextIsUnchanged) {
  for (const std::string s : {"", "\xED\x95\x9C\xEA\xB8\x80", "\xC3\xA9", "\xF0\x9F\x98\x80!",
                              "\xF4\x8F\xBF\xBF", "mixed \xE2\x82\xAC and \xF0\x9D\x84\x9E end",
                              "\xEE\x80\x80\xEF\xBF\xBF\xE0\xA0\x80\xED\x9F\xBF"}) {
    EXPECT_EQ(qbuem::write(s), '"' + s + '"');
    EXPECT_EQ(qbuem::read<std::string>(qbuem::write(s + "\n\"")), s + "\n\"");
  }
}
