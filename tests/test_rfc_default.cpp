// Every entry point follows RFC 8259 by default, in both directions.
#include <gtest/gtest.h>
#include <qbuem_json/qbuem_json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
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

// ── The block-wise UTF-8 code against the byte-wise validator ─────────────────

namespace {
bool reference_ok(const std::string &text) { // byte-wise: rfc8259::validate
  try { qbuem::rfc8259::validate('"' + text + '"'); return true; }
  catch (const std::exception &) { return false; }
}
void compare_utf8(const std::string &text) {
  const bool want = reference_ok(text);
  if (std::none_of(text.begin(), text.end(), [](unsigned char c) { return c < 0x20; })) {
    ASSERT_EQ(qbuem::json::detail::utf8_ok(text), want);
    ASSERT_EQ(qbuem::json::detail::utf8_repaired(text) == text, want);
  }
  const std::string json = "[\"" + text + "\"]";
  std::vector<std::string> out;
  const bool engine = qbuem::json::detail::DirectReader<
      qbuem::json::detail::DirectMode::Read>().run(json, out);
  ASSERT_EQ(engine, want);
  if (want) {
    ASSERT_EQ(out.at(0), text);
  }
  qbuem::Document doc;
  ASSERT_EQ(qbuem::json::StrictParser(
                (doc = qbuem::Document(std::string_view(json)), doc.state()
                 ? (qbuem::json::reset_document(doc.state(), json), doc.state())
                 : nullptr)).parse(), want);
}
} // namespace

TEST(Utf8Blocks, EveryLeadPairAtEveryAlignment) {
  // All 2-byte combinations of non-ASCII bytes with edge-case followers.
  const unsigned char edge[] = {0x41, 0x80, 0x8F, 0x90, 0x9F, 0xA0, 0xBF, 0xC2, 0xE1, 0xF1};
  for (unsigned a = 0x80; a < 0x100; ++a)
    for (unsigned char b : edge)
      for (unsigned char c : edge)
        for (unsigned char d : edge) {
          const char seq[] = {(char)a, (char)b, (char)c, (char)d};
          const size_t pad = (a * 7 + b * 5 + c * 3 + d) % 34;
          compare_utf8(std::string(pad, 'x') + std::string(seq, 4));
          compare_utf8(std::string(pad, 'x') + std::string(seq, 4) + "tail of plain text");
          if (HasFatalFailure()) FAIL() << a << ' ' << +b << ' ' << +c << ' ' << +d;
        }
}

TEST(Utf8Blocks, ControlBytesAroundMultibyteText) { // used to loop forever
  for (const std::string mid : {"", "\xEA\xB0\x80", "\xEA\xB0\x80 plain text, long enough"})
    for (int c = 0; c < 0x20; ++c)
      for (size_t pad = 0; pad < 40; ++pad)
        compare_utf8(mid + std::string(pad, 'x') + (char)c + mid + "tail of plain text");
}

TEST(Utf8Blocks, TruncatedAtEveryLength) {
  const std::string text = "\xEA\xB0\x80\xF0\x9F\x98\x80\xC3\xA9z\xE2\x82\xAC";
  std::string longer;
  while (longer.size() < 200) longer += text;
  for (size_t from = 0; from < 14; ++from)
    for (size_t n = 0; n <= 150; ++n) compare_utf8(longer.substr(from, n));
}

TEST(StringWriter, MatchesByteWiseEscapingAtEveryLength) {
  auto reference = [](const std::string &in) {
    std::string out = "\"";
    for (unsigned char c : in) {
      char b[8];
      if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
      else if (c == '\n') out += "\\n";
      else if (c == '\r') out += "\\r";
      else if (c == '\t') out += "\\t";
      else if (c < 0x20) { std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
      else out += (char)c;
    }
    return out + '"';
  };
  uint32_t rnd = 1;
  auto next = [&] { return rnd = rnd * 1664525 + 1013904223; };
  for (size_t n = 0; n <= 1500; n += n < 300 ? 1 : 37)
    for (int density : {0, 2, 20, 200}) {
      std::string in;
      while (in.size() < n) {
        const uint32_t x = next() >> 8;
        if (density && x % 200 < (uint32_t)density) in += (char)((x >> 9) % 3 ? (x >> 12) % 0x20 : "\"\\"[(x >> 12) % 2]);
        else if (x % 11 == 0 && in.size() + 3 <= n) in += "\xED\x95\x9C";
        else in += (char)('a' + x % 26);
      }
      const Reg r{1, in};
      const std::string want = reference(in);
      ASSERT_EQ(qbuem::write(in), want) << n;
      ASSERT_EQ(qbuem::write(r), "{\"a\":1,\"s\":" + want + "}") << n;
      ASSERT_EQ(qbuem::read<Reg>(qbuem::write(r)).s, in) << n;
    }
}

// ── Doubles: the text reads back to the same bits and has no digit too many ───

TEST(DoubleWriter, ShortestTextThatReadsBack) {
  auto digits_of = [](const std::string &text) { // significant digits
    std::string d;
    for (char c : text) {
      if (c == 'e' || c == 'E') break;
      if (c >= '0' && c <= '9') d += c;
    }
    d.erase(0, d.find_first_not_of('0'));
    while (!d.empty() && d.back() == '0') d.pop_back();
    return d.size();
  };
  auto check = [&](double d) {
    const std::string text = qbuem::write(d);
    const double back = std::strtod(text.c_str(), nullptr);
    ASSERT_EQ(std::memcmp(&back, &d, sizeof d), 0) << text;
    ASSERT_EQ(qbuem::read<std::vector<double>>("[" + text + "]").at(0), d) << text;
    ASSERT_NO_THROW(qbuem::rfc8259::validate(text));
    char buf[40];
    int precision = 1;
    for (; precision < 17; ++precision) {
      std::snprintf(buf, sizeof buf, "%.*e", precision - 1, d);
      if (std::strtod(buf, nullptr) == d) break;
    }
    if (d != 0) {
      ASSERT_LE(digits_of(text), static_cast<size_t>(precision)) << text;
    }
  };
  for (double d : {0.0, -0.0, 1.0, 0.1, 0.0001, 0.00005, 1e-5, 123456.7891, 1e15, 1e16, 1e21,
                   1e22, 9007199254740991.0, 9007199254740992.0, 9007199254740994.0, 5e-324,
                   2.2250738585072014e-308, 1.7976931348623157e308, 99999999999.9999,
                   4503599627370497.5, 0.3, 2.0 / 3, 100.0 / 3}) {
    check(d);
    check(-d);
  }
  uint64_t rnd = 88172645463325252ULL;
  auto next = [&] { rnd ^= rnd << 13; rnd ^= rnd >> 7; return rnd ^= rnd << 17; };
  for (int i = 0; i < 60000; ++i) {
    const uint64_t x = next();
    double any;
    std::memcpy(&any, &x, sizeof any);
    if (std::isfinite(any)) check(any);
    check(static_cast<double>(x >> (x % 64)) / std::pow(10, static_cast<double>(x % 12)));
    check(std::ldexp(static_cast<double>(x >> 11), static_cast<int>(x % 80) - 70));
    if (HasFatalFailure()) return;
  }
}

// ── The writer switches from its stack buffer to the string itself ────────────

TEST(StringWriter, GrowsAtEveryBoundary) {
  const std::string unit = "\xED\x95\x9C" "a\xF0\x9F\x98\x80";
  std::string text;
  while (text.size() < 9000) text += unit;
  for (size_t n : {size_t{0}, size_t{1}, size_t{900}, size_t{1000}, size_t{1005}, size_t{1006},
                   size_t{1007}, size_t{1020}, size_t{1022}, size_t{1023}, size_t{1024},
                   size_t{1025}, size_t{2048}, size_t{4096}, size_t{8192}})
    for (size_t extra = 0; extra < 24; ++extra) {
      const std::string a(n + extra, 'x');
      const std::string b = text.substr(0, (n + extra) / unit.size() * unit.size());
      const std::vector<std::string> v = {a, b, "end", b, a};
      const std::string want = "[\"" + a + "\",\"" + b + "\",\"end\",\"" + b + "\",\"" + a + "\"]";
      ASSERT_EQ(qbuem::write(v), want) << n + extra;
      std::string reused = "kept:"; // write_to appends
      for (int i = 0; i < 3; ++i) {
        qbuem::write_to(reused, v);
        ASSERT_EQ(reused, (i ? "" : "kept:") + want) << n + extra;
        reused.clear();
      }
      ASSERT_EQ(qbuem::read<std::vector<std::string>>(want), v) << n + extra;
      const std::vector<int> ints((n + extra) / 4 + 1, 12345);
      ASSERT_EQ(qbuem::read<std::vector<int>>(qbuem::write(ints)), ints);
    }
}

// The relaxed parser accepts containers that do not match; iterating over what comes out
// has to stay inside the tape. (Run with ASan; found by fuzz_dom.)
TEST(Relaxed, IterationStaysInsideMismatchedContainers) {
  for (const std::string json :
       {"[}", "{]", "[1}", "[[}", "[1", "[", "{", "{\"a\"", "{\"a\"}", "{\"a\":", "{\"a\":1", "[1,",
        "[[1}]", "{\"a\":[}", "[{]", "[[[[", "{\"a\":{\"b\""})
    for (const size_t pad : {size_t{0}, size_t{1}, size_t{61}, size_t{62}, size_t{63}, size_t{64}}) {
      const std::string text = json + std::string(pad, ' ');
      qbuem::Document doc;
      try {
        const qbuem::Value root = qbuem::parse_relaxed(doc, text);
        size_t n = 0;
        for (const auto &e : root.elements()) n += e.is_number() + e.size();
        for (const auto &[k, v] : root.items()) n += k.size() + v.size();
        EXPECT_LE(n, text.size() * 4);
        (void)root.dump();
      } catch (const std::exception &) {
      }
    }
}

// The writers get a buffer whose size the compiler knows. Forming a pointer in front of it
// (for a leading zero) made programs built with _FORTIFY_SOURCE abort, depending on inlining.
TEST(NumberWriter, StaysInsideABufferOfKnownSize) {
  using qbuem::json::detail::qj_nc::to_chars;
  uint64_t rnd = 88172645463325252ULL;
  auto next = [&] { rnd ^= rnd << 13; rnd ^= rnd >> 7; return rnd ^= rnd << 17; };
  for (uint64_t i = 0; i < 300000; ++i) {
    const uint64_t v = i < 100000 ? i : next() >> (next() % 64);
    char a[24], b[24], c[24], d[24];
    ASSERT_EQ(std::string(a, to_chars(a, v)), std::to_string(v));
    ASSERT_EQ(std::string(b, to_chars(b, static_cast<int64_t>(v))), std::to_string(static_cast<int64_t>(v)));
    ASSERT_EQ(std::string(c, to_chars(c, static_cast<uint32_t>(v))), std::to_string(static_cast<uint32_t>(v)));
    ASSERT_EQ(std::string(d, to_chars(d, static_cast<int32_t>(v))), std::to_string(static_cast<int32_t>(v)));
  }
}
