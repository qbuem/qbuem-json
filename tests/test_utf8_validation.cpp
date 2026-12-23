#include <qbuem_json/qbuem_json.hpp>
#include <gtest/gtest.h>
#include <string>

using namespace qbuem;

// RFC 8259 section 8.1: JSON text is UTF-8. parse() rejects malformed sequences,
// parse_relaxed() passes them through.

static bool check_parse(std::string_view json) {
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
static bool only_relaxed(std::string_view json) {
  return !check_parse(json) && relaxed_ok(json);
}

// Valid UTF-8: accepted
TEST(Utf8Validation, ASCII)       { EXPECT_TRUE(check_parse(R"({"key": "value"})")); }
TEST(Utf8Validation, Valid2Byte)  { EXPECT_TRUE(check_parse("{\"key\": \"\xC2\xA2\"}")); }
TEST(Utf8Validation, Valid3Byte)  { EXPECT_TRUE(check_parse("{\"key\": \"\xE2\x82\xAC\"}")); }
TEST(Utf8Validation, Valid4Byte)  { EXPECT_TRUE(check_parse("{\"key\": \"\xF0\x9D\x84\x9E\"}")); }

// Invalid UTF-8
TEST(Utf8Validation, InvalidStart0x80)    { EXPECT_TRUE(only_relaxed("{\"key\": \"\x80\"}")); }
TEST(Utf8Validation, Overlong2Byte)       { EXPECT_TRUE(only_relaxed("{\"key\": \"\xC0\xAF\"}")); }
TEST(Utf8Validation, Overlong3Byte)       { EXPECT_TRUE(only_relaxed("{\"key\": \"\xE0\x80\xAF\"}")); }
TEST(Utf8Validation, MissingContinuation) { EXPECT_TRUE(only_relaxed("{\"key\": \"\xE2\x82\"}")); }
TEST(Utf8Validation, BadContinuation)     { EXPECT_TRUE(only_relaxed("{\"key\": \"\xE2\x02\xAC\"}")); }
TEST(Utf8Validation, SurrogateHigh)       { EXPECT_TRUE(only_relaxed("{\"key\": \"\xED\xA0\x80\"}")); }

// Mixed valid UTF-8: accepted
TEST(Utf8Validation, Mixed) { EXPECT_TRUE(check_parse("{\"key\": \"Hello \xF0\x9F\x8C\x8D World\"}")); }

// Structural errors: fail regardless of byte content
TEST(Utf8Validation, MissingCloseBrace)   { EXPECT_FALSE(check_parse("{\"key\": \"value\"")); }
TEST(Utf8Validation, MissingCloseBracket) { EXPECT_FALSE(check_parse("[1, 2, 3")); }
TEST(Utf8Validation, EmptyInput)          { EXPECT_FALSE(check_parse("")); }

// Malformed text in front of an escape, at every distance from the end of the input:
// the typed reader, the DOM and the validator have to agree.
namespace {
struct Text { std::string s; };
} // namespace
TEST(Utf8Typed, MalformedTextBeforeAnEscapeNearTheEnd) {
  for (const char *bad : {"\xff", "\x80", "\xc3", "\xed\xa0\x80"})
    for (const char *tail : {"", "\\n", "\\\\\\\\\\\\\\\\", "x\\\"yz", "abcdefghijklmnopqrst\\n"})
      for (size_t before = 0; before < 36; ++before)
        for (size_t after = 0; after < 36; ++after) {
          const std::string text = std::string(before, 'a') + bad + std::string(after, 'b');
          const std::string json = "{\"s\":\"" + text + tail + "\"}";
          ASSERT_THROW((void)qbuem::read<Text>(json), qbuem::parse_error) << json;
          ASSERT_THROW((void)qbuem::fuse<Text>(json), qbuem::parse_error) << json;
          qbuem::Document doc;
          ASSERT_THROW((void)qbuem::parse(doc, json), qbuem::parse_error) << json;
        }
}

#if QBUEM_HAS_V16
// Every register width against the byte-wise check, at all alignments of the edges.
TEST(Utf8Wide, EveryWidthAgreesWithTheBytewiseCheck) {
  using namespace qbuem::json::detail;
  const char *const parts[] = {"\xED\x95\x9C", "\xC3\xA9", "\xF0\x9F\x98\x80", "a", "\xE4\xB8\xAD",
                               "\xED\x9F\xBF", "\n", "\"", "\\", "\xFF", "\xED\xA0", "\xF4\x90",
                               "\xE0\x80", "\xC0"};
  uint64_t seed = 88172645463325252ULL;
  auto next = [&] { return seed ^= seed << 13, seed ^= seed >> 7, seed ^= seed << 17; };
  int good = 0;
  for (int round = 0; round < 40000; ++round) {
    std::string s;
    const size_t size = 19 + next() % 300, kinds = next() % 4 ? 6 : 14;
    while (s.size() < size) s += parts[next() % kinds];
    if (next() % 4 == 0) s[next() % s.size()] = static_cast<char>(next());
    if (next() % 4 == 0) s.resize(size);
    const std::string exact(s.data(), s.size());
    bool escape = false;
    for (const unsigned char c : exact) escape |= c < 0x20 || c == '"' || c == '\\';
    const bool valid = utf8_ok_scalar(exact);
    const Plain want = escape ? Plain::Escape : valid ? Plain::Ok : Plain::BadUtf8;
    good += want == Plain::Ok;
    auto check = [&](auto copy, auto look) {
      std::string out(exact.size() + 1, '#');
      ASSERT_EQ(copy(out.data(), exact.data(), exact.size()), want);
      ASSERT_EQ(out.back(), '#');
      if (want == Plain::Ok) {
        ASSERT_EQ(out.substr(0, exact.size()), exact);
      }
      ASSERT_EQ(look(nullptr, exact.data(), exact.size()) == Plain::Ok, valid);
    };
    check([](char *d, const char *p, size_t n) { return plain_text(d, p, n); },
          [](char *, const char *p, size_t n) { return utf8_ok({p, n}) ? Plain::Ok : Plain::BadUtf8; });
    check([](char *d, const char *p, size_t n) { return long_text<true, true>(d, p, n); },
          [](char *d, const char *p, size_t n) { return long_text<false, false>(d, p, n); });
#if defined(QBUEM_ARCH_X86_64)
    if (__builtin_cpu_supports("ssse3")) check(text_v16_<true, true>, text_v16_<false, false>);
    if (wide_level() >= 1 && exact.size() >= 35) check(text_avx2_<true, true>, text_avx2_<false, false>);
    if (wide_level() >= 2 && exact.size() >= 67) check(text_avx512_<true, true>, text_avx512_<false, false>);
#endif
  }
  EXPECT_GT(good, 10000);
}
#endif
