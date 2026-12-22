#include <qbuem_json/qbuem_json.hpp>
#include <gtest/gtest.h>
#include <string_view>

using namespace qbuem;

// NOTE: DOM parser uses a lenient digit scanner: any sequence starting
// with '-' or '0'-'9' is accepted as a number. Leading zeros, trailing
// dots, incomplete exponents are all accepted (no RFC 8259 strict validation).
// Only chars not in the action LUT ('+', '.') fail as value-starts.

static bool dom_ok(std::string_view j) {
  try {
    Document doc;
    parse(doc, j);
    return true;
  } catch (const std::runtime_error &) {
    return false;
  }
}

// Valid RFC 8259 numbers: always accepted
TEST(StrictNumber, ValidNumbersAccepted) {
  EXPECT_TRUE(dom_ok("0"));
  EXPECT_TRUE(dom_ok("123"));
  EXPECT_TRUE(dom_ok("-5"));
  EXPECT_TRUE(dom_ok("3.14"));
  EXPECT_TRUE(dom_ok("1.5e2"));
  EXPECT_TRUE(dom_ok("-0.5"));
  EXPECT_TRUE(dom_ok("1e10"));
  EXPECT_TRUE(dom_ok("-1.5e-3"));
}

// Non-RFC number formats: only parse_relaxed() accepts them
TEST(StrictNumber, MalformedNumbersOnlyRelaxed) {
  for (const char *j : {"01", "007", "1.", "1e"}) {
    EXPECT_FALSE(dom_ok(j)) << j;
    Document doc;
    EXPECT_NO_THROW(parse_relaxed(doc, j)) << j;
  }
}

// Invalid value-start chars: not in action LUT -> parse error
TEST(StrictNumber, InvalidStartCharsRejected) {
  EXPECT_FALSE(dom_ok("+123")); // '+' not in number case
  EXPECT_FALSE(dom_ok(".5"));   // '.' not in number case
}

// Valid negative zero
TEST(StrictNumber, NegativeZeroAccepted) {
  EXPECT_TRUE(dom_ok("-0"));
}

// ── Correct rounding: decimals at or next to the midpoint of two doubles ─────
// The former second stage rounded about 0.3 % of these the wrong way.
TEST(NumberRounding, NearMidpointsMatchStrtod) {
  for (const char *lit :
       {"295337981245719025e-2", "105500034234998690e-1", "1961300586428462625e-3",
        "5496755648588687680e-1", "9007199254740993", "9007199254740992.99999999999999",
        "9007199254740993.00000000000000000001", "2.4703282292062327e-324",
        "2.4703282292062328e-324", "2.2250738585072011e-308", "1.7976931348623158e308",
        "0.500000000000000166533453693773481063544750213623046875",
        "1e-400", "123456789012345678901234567890e-10"}) {
    qbuem::Document doc;
    const std::string json = std::string("[") + lit + "]";
    EXPECT_EQ(qbuem::parse(doc, json)[0].as<double>(), std::strtod(lit, nullptr)) << lit;
  }
}

// ── The single-pass strict parser ────────────────────────────────────────────
TEST(StrictParser, ControlBytesAreNotWhitespace) {
  // Long whitespace runs take the SIMD path; one stray control byte must fail.
  for (int c = 0; c < 0x20; ++c) {
    if (c == '\t' || c == '\n' || c == '\r') continue;
    std::string json = "{\"x\"" + std::string(40, '\t') + ":1}";
    json[12] = static_cast<char>(c);
    qbuem::Document doc;
    EXPECT_THROW((void)qbuem::parse_strict(doc, json), std::runtime_error) << c;
  }
}

TEST(StrictParser, UnclosedContainersFailAtEveryPrefix) {
  const std::string json =
      "{\"a\":[1,-2.5e3,true,false,null,\"\\u00e9\\n\xEA\xB0\x80\"],\"b\":{\"c\":[]}}";
  qbuem::Document doc;
  EXPECT_EQ(qbuem::parse_strict(doc, json).dump(), json);
  for (size_t n = 0; n < json.size(); ++n) {
    const std::string cut = json.substr(0, n);
    EXPECT_THROW((void)qbuem::parse_strict(doc, cut), std::runtime_error) << cut;
  }
}

TEST(StrictParser, SkipsContainersLargerThanTheStoredSpan) {
  // More than 65535 tape nodes: the stored span overflows and readers walk.
  std::string big = "[";
  for (int i = 0; i < 70000; ++i) big += i ? ",[1]" : "[1]";
  big += "]";
  for (const char *tail : {",\"after\":[7,8]}", ",\"after\":[7,8,]}"}) { // strict, relaxed
    const std::string json = "{\"big\":" + big + tail;
    qbuem::Document doc;
    const qbuem::Value root = qbuem::parse_relaxed(doc, json);
    EXPECT_EQ(root["after"][1].as<int>(), 8);
    EXPECT_EQ(root["big"].size(), 70000u);
  }
}

TEST(NumberRounding, WholeWordPathMatchesStrtodForEveryShape) {
  // 1..5 integer digits, 1..20 fraction digits, with and without bytes to spare.
  const std::string digits = "98765432109876543210";
  for (size_t i = 1; i <= 5; ++i)
    for (size_t f = 1; f <= 20; ++f)
      for (const char *sign : {"", "-"})
        for (const char *exp : {"", "e2", "E-7"}) {
          const std::string lit =
              sign + digits.substr(0, i) + "." + digits.substr(20 - f) + exp;
          for (const char *tail : {"]", "                              ]"}) {
            const std::string json = "[" + lit + tail;
            qbuem::Document doc;
            EXPECT_EQ(qbuem::parse(doc, json)[0].as<double>(),
                      std::strtod(lit.c_str(), nullptr)) << json;
          }
        }
}

// ── Long tokens ───────────────────────────────────────────────────────────────

TEST(LongTokens, StringsBeyond64KiB) {
  for (size_t n : {65535u, 65536u, 65537u, 1000003u}) {
    std::string text(n, 'x');
    text[n / 2] = 'y';
    const std::string json = "{\"s\":\"" + text + "\",\"" + text + "\":[1,2],\"k\":3}";
    for (const bool relaxed : {false, true}) {
      qbuem::Document doc;
      auto root = relaxed ? qbuem::parse_relaxed(doc, json) : qbuem::parse(doc, json);
      EXPECT_TRUE(root["s"].as<std::string>() == text) << n;
      EXPECT_EQ(root[text].size(), 2u);
      EXPECT_EQ(root["k"].as<int>(), 3);
      EXPECT_TRUE(root.dump() == json) << n;
      root["k"] = 4; // the other dump path
      EXPECT_TRUE(root.dump() == json.substr(0, json.size() - 2) + "4}") << n;
    }
  }
}
