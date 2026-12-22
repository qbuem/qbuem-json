#include <qbuem_json/qbuem_json.hpp>
#include <gtest/gtest.h>
#include <string_view>

using namespace qbuem;

// RFC 8259 section 7: control characters in strings must be escaped. parse()
// rejects them, parse_relaxed() passes them through.

static bool dom_ok(std::string_view json) {
  try {
    Document doc;
    parse(doc, json);
    return true;
  } catch (const std::runtime_error &) {
    return false;
  }
}
static bool relaxed_ok(std::string_view json) {
  try {
    Document doc;
    parse_relaxed(doc, json);
    return true;
  } catch (const std::runtime_error &) {
    return false;
  }
}

// Valid strings (no control chars) are accepted
TEST(ControlChar, ValidStringsAccepted) {
  EXPECT_TRUE(dom_ok(R"({"a":"valid"})"));
  EXPECT_TRUE(dom_ok(R"({"a":"hello world"})"));
}

TEST(ControlChar, LiteralNewlineOnlyRelaxed) {
  std::string json = "{\"key\":\"line1\nline2\"}";
  EXPECT_FALSE(dom_ok(json));
  EXPECT_TRUE(relaxed_ok(json));
}

TEST(ControlChar, LiteralTabOnlyRelaxed) {
  std::string json = "{\"key\":\"tab\tchar\"}";
  EXPECT_FALSE(dom_ok(json));
  EXPECT_TRUE(relaxed_ok(json));
}

// Round-trip with JSON escape sequence (not literal control char) is exact.
// Use compact JSON: dump() outputs no whitespace around ':' or ','.
TEST(ControlChar, EscapeSequenceRoundTrip) {
  std::string json = R"({"key":"line1\nline2"})";
  Document doc;
  auto v = parse(doc, json);
  EXPECT_EQ(v.dump(), json);
}
