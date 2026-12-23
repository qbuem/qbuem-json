#include <qbuem_json/qbuem_json.hpp>
#include <gtest/gtest.h>
#include <string>

using namespace qbuem;

TEST(Serializer, BasicTypes) {
  std::string json = "[null,true,false,123,-456,3.14,\"hello\"]";
    Document parser(json);
  Value root = parse(parser, json);

  std::string out;
  
  out = root.dump();

  EXPECT_EQ(out, json);
}

TEST(Serializer, Nested) {
  std::string json = "{\"a\":[1,2],\"b\":{\"c\":3}}";
    Document parser(json);
  Value root = parse(parser, json);

  std::string out;
  
  out = root.dump();

  EXPECT_EQ(out, json);
}

TEST(Serializer, DeepNesting) {
  std::string json;
  int depth = 100; // Exceeds 64
  for (int i = 0; i < depth; i++)
    json += "{\"a\":";
  json += "1";
  for (int i = 0; i < depth; i++)
    json += "}";

  Document parser(json);
  Value root = parse(parser, json);

  std::string out;
  
  out = root.dump();

  EXPECT_EQ(out, json);
}

// ── Integers of every length ──────────────────────────────────────────────────

TEST(IntegerText, EveryLengthMatchesToString) {
  auto check = [](uint64_t v) {
    ASSERT_EQ(qbuem::write(v), std::to_string(v));
    const auto s = static_cast<int64_t>(v);
    ASSERT_EQ(qbuem::write(s), std::to_string(s));
    ASSERT_EQ(qbuem::write(static_cast<uint32_t>(v)),
              std::to_string(static_cast<uint32_t>(v)));
    ASSERT_EQ(qbuem::write(static_cast<int32_t>(v)),
              std::to_string(static_cast<int32_t>(v)));
  };
  for (uint64_t v = 0; v < 20000; ++v) check(v);
  for (uint64_t p = 1, n = 0; n < 20; ++n, p *= 10)
    for (uint64_t d = 0; d < 5; ++d) check(p + d), check(p - d), check(p * 9 + d);
  uint64_t x = 88172645463325252ULL;
  for (int i = 0; i < 300000; ++i) {
    x ^= x << 13, x ^= x >> 7, x ^= x << 17;
    check(x >> (i & 63));
  }
}
