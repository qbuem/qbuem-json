/**
 * @file test_stl_exhaustive.cpp
 *
 * Exhaustive coverage of all STL containers, QBUEM_JSON_FIELDS struct
 * round-trips, numeric/string edge cases, and structural mutation correctness.
 *
 * Uses qbuem::write() / qbuem::read<T>() exclusively (public API).
 *
 * NOTE: the typed mapping (read / fuse) decodes JSON escape sequences, so every
 * std::string round-trips through write/read. Only the DOM accessors
 * as<std::string>() / as<std::string_view>() return the raw source bytes.
 */

#include <qbuem_json/qbuem_json.hpp>
#include <gtest/gtest.h>

#include <array>
#include <deque>
#include <limits>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

using namespace qbuem;

// ─── Struct definitions (global namespace for QBUEM_JSON_FIELDS ADL) ─────────

struct Point {
  int x{}, y{};
};
QBUEM_JSON_FIELDS(Point, x, y)

struct Person {
  std::string name;
  int age{};
  std::optional<std::string> email;
  std::vector<int> scores;
};
QBUEM_JSON_FIELDS(Person, name, age, email, scores)

struct GeoPoint {
  Point origin{};
  std::vector<Point> points;
  std::map<std::string, int> labels;
};
QBUEM_JSON_FIELDS(GeoPoint, origin, points, labels)

struct ServerConfig {
  std::string host;
  int port{};
  std::vector<std::string> tags;
  std::map<std::string, std::string> env;
  std::optional<int> timeout;
};
QBUEM_JSON_FIELDS(ServerConfig, host, port, tags, env, timeout)

struct AppConfig {
  std::string name;
  std::vector<ServerConfig> servers;
  ServerConfig primary;
};
QBUEM_JSON_FIELDS(AppConfig, name, servers, primary)

// ─── Struct16: exactly 16 fields — macro boundary ────────────────────────────

struct Struct16 {
  int f1{}, f2{}, f3{}, f4{};
  int f5{}, f6{}, f7{}, f8{};
  int f9{}, f10{}, f11{}, f12{};
  int f13{}, f14{}, f15{}, f16{};
};
QBUEM_JSON_FIELDS(Struct16, f1, f2, f3, f4, f5, f6, f7, f8,
                  f9, f10, f11, f12, f13, f14, f15, f16)

// ─── LargeEvent: 17 fields — manual ADL hooks required ───────────────────────

struct LargeEvent {
  int64_t     seq{};
  int64_t     ts{};
  double      price{};
  double      qty{};
  double      bid{};
  double      ask{};
  double      bid_qty{};
  double      ask_qty{};
  int         side{};
  int         type{};
  bool        is_snapshot{};
  bool        is_last{};
  std::string symbol;
  std::string venue;
  std::string feed;
  std::string session;
  std::string trader_id; // 17th field — exceeds macro limit
};

inline void from_qbuem_json(const qbuem::json::Value& v, LargeEvent& o) {
  ::qbuem::json::detail::from_json_field(v, "seq",         o.seq);
  ::qbuem::json::detail::from_json_field(v, "ts",          o.ts);
  ::qbuem::json::detail::from_json_field(v, "price",       o.price);
  ::qbuem::json::detail::from_json_field(v, "qty",         o.qty);
  ::qbuem::json::detail::from_json_field(v, "bid",         o.bid);
  ::qbuem::json::detail::from_json_field(v, "ask",         o.ask);
  ::qbuem::json::detail::from_json_field(v, "bid_qty",     o.bid_qty);
  ::qbuem::json::detail::from_json_field(v, "ask_qty",     o.ask_qty);
  ::qbuem::json::detail::from_json_field(v, "side",        o.side);
  ::qbuem::json::detail::from_json_field(v, "type",        o.type);
  ::qbuem::json::detail::from_json_field(v, "is_snapshot", o.is_snapshot);
  ::qbuem::json::detail::from_json_field(v, "is_last",     o.is_last);
  ::qbuem::json::detail::from_json_field(v, "symbol",      o.symbol);
  ::qbuem::json::detail::from_json_field(v, "venue",       o.venue);
  ::qbuem::json::detail::from_json_field(v, "feed",        o.feed);
  ::qbuem::json::detail::from_json_field(v, "session",     o.session);
  ::qbuem::json::detail::from_json_field(v, "trader_id",   o.trader_id);
}

inline void to_qbuem_json(qbuem::json::Value& v, const LargeEvent& o) {
  ::qbuem::json::detail::to_json_field(v, "seq",         o.seq);
  ::qbuem::json::detail::to_json_field(v, "ts",          o.ts);
  ::qbuem::json::detail::to_json_field(v, "price",       o.price);
  ::qbuem::json::detail::to_json_field(v, "qty",         o.qty);
  ::qbuem::json::detail::to_json_field(v, "bid",         o.bid);
  ::qbuem::json::detail::to_json_field(v, "ask",         o.ask);
  ::qbuem::json::detail::to_json_field(v, "bid_qty",     o.bid_qty);
  ::qbuem::json::detail::to_json_field(v, "ask_qty",     o.ask_qty);
  ::qbuem::json::detail::to_json_field(v, "side",        o.side);
  ::qbuem::json::detail::to_json_field(v, "type",        o.type);
  ::qbuem::json::detail::to_json_field(v, "is_snapshot", o.is_snapshot);
  ::qbuem::json::detail::to_json_field(v, "is_last",     o.is_last);
  ::qbuem::json::detail::to_json_field(v, "symbol",      o.symbol);
  ::qbuem::json::detail::to_json_field(v, "venue",       o.venue);
  ::qbuem::json::detail::to_json_field(v, "feed",        o.feed);
  ::qbuem::json::detail::to_json_field(v, "session",     o.session);
  ::qbuem::json::detail::to_json_field(v, "trader_id",   o.trader_id);
}

inline void append_qbuem_json(std::string& out, const LargeEvent& o) {
  out += '{';
  size_t prev_len = out.size();
#define QBUEM_TEST_APPEND(key, val) \
  out += "\"" key "\":"; ::qbuem::json::detail::append_json(out, val); out += ',';
  QBUEM_TEST_APPEND("seq",         o.seq)
  QBUEM_TEST_APPEND("ts",          o.ts)
  QBUEM_TEST_APPEND("price",       o.price)
  QBUEM_TEST_APPEND("qty",         o.qty)
  QBUEM_TEST_APPEND("bid",         o.bid)
  QBUEM_TEST_APPEND("ask",         o.ask)
  QBUEM_TEST_APPEND("bid_qty",     o.bid_qty)
  QBUEM_TEST_APPEND("ask_qty",     o.ask_qty)
  QBUEM_TEST_APPEND("side",        o.side)
  QBUEM_TEST_APPEND("type",        o.type)
  QBUEM_TEST_APPEND("is_snapshot", o.is_snapshot)
  QBUEM_TEST_APPEND("is_last",     o.is_last)
  QBUEM_TEST_APPEND("symbol",      o.symbol)
  QBUEM_TEST_APPEND("venue",       o.venue)
  QBUEM_TEST_APPEND("feed",        o.feed)
  QBUEM_TEST_APPEND("session",     o.session)
  QBUEM_TEST_APPEND("trader_id",   o.trader_id)
#undef QBUEM_TEST_APPEND
  if (out.size() > prev_len) out.pop_back(); // remove trailing comma
  out += '}';
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

template <typename T> static T roundtrip(const T &val) {
  return qbuem::read<T>(qbuem::write(val));
}

// ─── QBUEM_JSON_FIELDS: Point
// ─────────────────────────────────────────────────

TEST(QbuemJsonFields, PointRoundTrip) {
  Point p{3, 7};
  std::string json = qbuem::write(p);
  EXPECT_NE(json.find("\"x\":3"), std::string::npos);
  EXPECT_NE(json.find("\"y\":7"), std::string::npos);

  Point p2 = qbuem::read<Point>(json);
  EXPECT_EQ(p2.x, 3);
  EXPECT_EQ(p2.y, 7);
}

TEST(QbuemJsonFields, PersonRoundTrip) {
  Person p;
  p.name = "Alice";
  p.age = 30;
  p.email = "alice@example.com";
  p.scores = {10, 20, 30};

  auto p2 = roundtrip(p);
  EXPECT_EQ(p2.name, "Alice");
  EXPECT_EQ(p2.age, 30);
  ASSERT_TRUE(p2.email.has_value());
  EXPECT_EQ(*p2.email, "alice@example.com");
  ASSERT_EQ(p2.scores.size(), 3u);
  EXPECT_EQ(p2.scores[1], 20);
}

TEST(QbuemJsonFields, PersonOptionalAbsent) {
  Person p;
  p.name = "Bob";
  p.age = 25;
  p.scores = {5};

  auto p2 = roundtrip(p);
  EXPECT_EQ(p2.name, "Bob");
  EXPECT_FALSE(p2.email.has_value());
  EXPECT_EQ(p2.scores[0], 5);
}

TEST(QbuemJsonFields, NestedStructRoundTrip) {
  GeoPoint n;
  n.origin = {0, 0};
  n.points = {{1, 2}, {3, 4}, {5, 6}};
  n.labels = {{"a", 1}, {"b", 2}};

  auto n2 = roundtrip(n);
  EXPECT_EQ(n2.origin.x, 0);
  ASSERT_EQ(n2.points.size(), 3u);
  EXPECT_EQ(n2.points[1].x, 3);
  EXPECT_EQ(n2.points[1].y, 4);
  EXPECT_EQ(n2.labels["a"], 1);
}

// ─── STL: vector ─────────────────────────────────────────────────────────────

TEST(STLVector, IntRoundTrip) {
  std::vector<int> v = {1, 2, 3, 4, 5};
  EXPECT_EQ(roundtrip(v), v);
}

TEST(STLVector, StringRoundTrip) {
  // Use strings that don't require JSON escaping
  std::vector<std::string> v = {"alpha", "beta", "gamma"};
  EXPECT_EQ(roundtrip(v), v);
}

TEST(STLVector, OfVectors) {
  std::vector<std::vector<int>> v = {{1, 2}, {3, 4}};
  auto v2 = roundtrip(v);
  ASSERT_EQ(v2.size(), 2u);
  EXPECT_EQ(v2[0][1], 2);
  EXPECT_EQ(v2[1][0], 3);
}

TEST(STLVector, Empty) {
  std::vector<int> v = {};
  EXPECT_EQ(qbuem::write(v), "[]");
  EXPECT_EQ(roundtrip(v), v);
}

TEST(STLVector, VectorBool) {
  std::vector<bool> v = {true, false, true};
  EXPECT_EQ(qbuem::write(v), "[true,false,true]");
  auto v2 = qbuem::read<std::vector<bool>>("[true,false,true]");
  ASSERT_EQ(v2.size(), 3u);
  EXPECT_EQ(v2[0], true);
  EXPECT_EQ(v2[1], false);
}

// ─── STL: list ───────────────────────────────────────────────────────────────

TEST(STLList, RoundTrip) {
  std::list<int> l = {10, 20, 30};
  EXPECT_EQ(qbuem::write(l), "[10,20,30]");
  EXPECT_EQ(roundtrip(l), l);
}

TEST(STLList, StringList) {
  std::list<std::string> l = {"x", "y"};
  EXPECT_EQ(roundtrip(l), l);
}

// ─── STL: deque ──────────────────────────────────────────────────────────────

TEST(STLDeque, RoundTrip) {
  std::deque<int> d = {1, 2, 3};
  EXPECT_EQ(qbuem::write(d), "[1,2,3]");
  EXPECT_EQ(roundtrip(d), d);
}

// ─── STL: set / unordered_set ────────────────────────────────────────────────

TEST(STLSet, IntSet) {
  std::set<int> s = {3, 1, 2};
  EXPECT_EQ(qbuem::write(s), "[1,2,3]"); // sorted iteration
  EXPECT_EQ(roundtrip(s), s);
}

TEST(STLSet, StringSet) {
  std::set<std::string> s = {"banana", "apple", "cherry"};
  EXPECT_EQ(roundtrip(s), s);
}

TEST(STLSet, UnorderedSet) {
  std::unordered_set<int> s = {5, 10, 15};
  EXPECT_EQ(roundtrip(s), s);
}

// ─── STL: map / unordered_map ────────────────────────────────────────────────

TEST(STLMap, BasicRoundTrip) {
  std::map<std::string, int> m = {{"a", 1}, {"b", 2}};
  auto m2 = roundtrip(m);
  EXPECT_EQ(m2["a"], 1);
  EXPECT_EQ(m2["b"], 2);
}

TEST(STLMap, MapOfVectors) {
  std::map<std::string, std::vector<int>> m = {{"evens", {2, 4, 6}},
                                               {"odds", {1, 3, 5}}};
  auto m2 = roundtrip(m);
  EXPECT_EQ(m2["evens"][1], 4);
  EXPECT_EQ(m2["odds"][0], 1);
}

TEST(STLMap, UnorderedMap) {
  std::unordered_map<std::string, double> m = {{"pi", 3.14}, {"e", 2.71}};
  auto m2 = roundtrip(m);
  EXPECT_NEAR(m2["pi"], 3.14, 1e-9);
  EXPECT_NEAR(m2["e"], 2.71, 1e-9);
}

TEST(STLMap, NestedMap) {
  std::map<std::string, std::map<std::string, int>> m = {
      {"outer", {{"inner", 42}}}};
  auto m2 = roundtrip(m);
  EXPECT_EQ(m2["outer"]["inner"], 42);
}

// ─── STL: std::array<T,N> ────────────────────────────────────────────────────

TEST(STLArray, FixedIntArray) {
  std::array<int, 3> a = {10, 20, 30};
  EXPECT_EQ(qbuem::write(a), "[10,20,30]");
  EXPECT_EQ(roundtrip(a), a);
}

TEST(STLArray, FixedStringArray) {
  std::array<std::string, 2> a = {"hello", "world"};
  auto a2 = roundtrip(a);
  EXPECT_EQ(a2[0], "hello");
  EXPECT_EQ(a2[1], "world");
}

// ─── STL: pair / tuple ───────────────────────────────────────────────────────

TEST(STLPair, IntStringPair) {
  std::pair<int, std::string> p = {42, "beast"};
  EXPECT_EQ(qbuem::write(p), "[42,\"beast\"]");
  auto p2 = roundtrip(p);
  EXPECT_EQ(p2.first, 42);
  EXPECT_EQ(p2.second, "beast");
}

TEST(STLTuple, ThreeElementTuple) {
  std::tuple<int, double, std::string> t = {1, 3.14, "hi"};
  std::string json = qbuem::write(t);
  Document doc;
  auto root = parse(doc, json);
  EXPECT_TRUE(root.is_array());
  EXPECT_EQ(root.size(), 3u);
  EXPECT_EQ(root[0].as<int>(), 1);
  EXPECT_NEAR(root[1].as<double>(), 3.14, 1e-9);
  EXPECT_EQ(root[2].as<std::string>(), "hi");
}

TEST(STLTuple, EmptyTuple) { EXPECT_EQ(qbuem::write(std::tuple<>{}), "[]"); }

// ─── std::optional ───────────────────────────────────────────────────────────

TEST(STLOptional, SomeInt) {
  std::optional<int> o = 42;
  EXPECT_EQ(qbuem::write(o), "42");
  auto o2 = roundtrip(o);
  ASSERT_TRUE(o2.has_value());
  EXPECT_EQ(*o2, 42);
}

TEST(STLOptional, None) {
  std::optional<int> o = std::nullopt;
  EXPECT_EQ(qbuem::write(o), "null");
  auto o2 = roundtrip(o);
  EXPECT_FALSE(o2.has_value());
}

TEST(STLOptional, SomeString) {
  std::optional<std::string> o = "hello";
  auto o2 = roundtrip(o);
  ASSERT_TRUE(o2.has_value());
  EXPECT_EQ(*o2, "hello");
}

TEST(STLOptional, SomeVector) {
  std::optional<std::vector<int>> o = std::vector<int>{1, 2, 3};
  auto o2 = roundtrip(o);
  ASSERT_TRUE(o2.has_value());
  EXPECT_EQ(*o2, (std::vector<int>{1, 2, 3}));
}

// ─── std::variant: via explicit Value mutation
// ────────────────────────────────

TEST(STLVariant, IntViaValueSet) {
  Document doc;
  auto root = parse(doc, R"({"n":0,"s":"","d":0.0})");

  json::Value nv = root["n"];
  nv.set(42);
  EXPECT_EQ(nv.as<int>(), 42);

  json::Value sv = root["s"];
  sv.set("hello");
  EXPECT_EQ(sv.as<std::string>(), "hello");

  json::Value dv = root["d"];
  dv.set(3.14);
  EXPECT_NEAR(dv.as<double>(), 3.14, 1e-9);
}

// ─── Numeric Edge Cases
// ───────────────────────────────────────────────────────

TEST(NumericEdge, IntMin) {
  int64_t v = std::numeric_limits<int64_t>::min();
  EXPECT_EQ(roundtrip(v), v);
}

TEST(NumericEdge, IntMax) {
  int64_t v = std::numeric_limits<int64_t>::max();
  EXPECT_EQ(roundtrip(v), v);
}

TEST(NumericEdge, ZeroFloat) { EXPECT_DOUBLE_EQ(roundtrip(0.0), 0.0); }

TEST(NumericEdge, NegativeZero) {
  auto json = qbuem::write(-0.0);
  Document doc;
  EXPECT_DOUBLE_EQ(parse(doc, json).as<double>(), 0.0);
}

TEST(NumericEdge, NaNIsNull) {
  EXPECT_EQ(qbuem::write(std::numeric_limits<double>::quiet_NaN()), "null");
}

TEST(NumericEdge, InfIsNull) {
  EXPECT_EQ(qbuem::write(std::numeric_limits<double>::infinity()), "null");
}

TEST(NumericEdge, NegInfIsNull) {
  EXPECT_EQ(qbuem::write(-std::numeric_limits<double>::infinity()), "null");
}

TEST(NumericEdge, MaxDouble) {
  auto json = qbuem::write(std::numeric_limits<double>::max());
  Document doc;
  EXPECT_GT(parse(doc, json).as<double>(), 0.0);
}

TEST(NumericEdge, FloatPrecision) {
  auto json = qbuem::write(1.5f);
  Document doc;
  EXPECT_NEAR(parse(doc, json).as<double>(), 1.5, 1e-6);
}

TEST(NumericEdge, LargeNegativeInt64) {
  EXPECT_EQ(roundtrip(int64_t{-9000000000LL}), int64_t{-9000000000LL});
}

TEST(NumericEdge, UInt32Max) {
  EXPECT_EQ(roundtrip(uint64_t{4294967295ULL}), uint64_t{4294967295ULL});
}

// ─── String: serialization-level checks (qbuem::write escaping)
// ─────────────── These tests verify the ESCAPING behavior of write(); decoding
// on the way back in is covered by StringDecode below.

TEST(StringEdge, EmptyStringSerializes) {
  EXPECT_EQ(qbuem::write(std::string("")), "\"\"");
}

TEST(StringEdge, SimpleStringRoundtrip) {
  // string without special chars round-trips exactly
  std::string s = "hello world";
  EXPECT_EQ(roundtrip(s), s);
}

TEST(StringEdge, EmbeddedQuoteEscaped) {
  std::string s = "say \"hello\"";
  auto json = qbuem::write(s);
  // Verify the JSON contains escaped quotes
  EXPECT_NE(json.find("\\\""), std::string::npos);
  // Verify the JSON is valid (parsable)
  Document doc;
  auto v = parse(doc, json);
  EXPECT_TRUE(v.is_string());
}

TEST(StringEdge, EmbeddedBackslashEscaped) {
  std::string s = "path\\file";
  auto json = qbuem::write(s);
  EXPECT_NE(json.find("\\\\"), std::string::npos);
  Document doc;
  EXPECT_TRUE(parse(doc, json).is_string());
}

TEST(StringEdge, NewlineEscaped) {
  std::string s = "line1\nline2";
  auto json = qbuem::write(s);
  EXPECT_NE(json.find("\\n"), std::string::npos);
  // The raw character must not appear in the JSON output
  EXPECT_EQ(json.find('\n'), std::string::npos);
}

TEST(StringEdge, TabEscaped) {
  std::string s = "col1\tcol2";
  auto json = qbuem::write(s);
  EXPECT_NE(json.find("\\t"), std::string::npos);
  EXPECT_EQ(json.find('\t'), std::string::npos);
}

TEST(StringEdge, ControlCharsEscaped) {
  for (unsigned char c = 1; c < 0x20; ++c) {
    if (c == '\n' || c == '\r' || c == '\t')
      continue;
    std::string s(1, static_cast<char>(c));
    auto json = qbuem::write(s);
    EXPECT_EQ(json.find(c), std::string::npos)
        << "Char 0x" << std::hex << (int)c << " not escaped in: " << json;
  }
}

TEST(StringEdge, UTF8EuroSignPreserved) {
  // U+20AC → E2 82 AC — no JSON escaping needed for multibyte UTF-8
  std::string s = "\xE2\x82\xAC";
  EXPECT_EQ(roundtrip(s), s);
}

TEST(StringEdge, UTF8EmojiPreserved) {
  // U+1F680 Rocket → F0 9F 9A 80
  std::string s = "\xF0\x9F\x9A\x80";
  EXPECT_EQ(roundtrip(s), s);
}

TEST(StringEdge, VeryLongSimpleString) {
  // Use a large but reasonable string to test the serialization fast path
  std::string s(10000, 'x');
  EXPECT_EQ(roundtrip(s), s);
}

TEST(StringEdge, AllPrintableASCII) {
  std::string s;
  for (char c = 0x20; c < 0x7f; ++c) {
    if (c == '"' || c == '\\')
      continue; // skip JSON-escaped chars
    s += c;
  }
  EXPECT_EQ(roundtrip(s), s);
}

// ─── String: read / fuse decode what write escapes ───────────────────────────

struct DecodeRec {
  std::string text;
  std::optional<std::string> opt;
  std::vector<std::string> list;
  std::map<std::string, std::string> map;
  int after = 0;
};
QBUEM_JSON_FIELDS(DecodeRec, text, opt, list, map, after)

struct DecodePlain { // no macro: reflection path
  std::string text;
  int after = 0;
};

TEST(StringDecode, EveryByteRoundtrips) {
  std::string s;
  for (int c = 0; c < 0x80; ++c) s += static_cast<char>(c);
  s += "\xEC\x95\x88\xF0\x9F\x9A\x80";
  EXPECT_EQ(roundtrip(s), s);
  const DecodeRec in{s, s, {s, "plain", ""}, {{s, s}}, 7};
  const std::string json = qbuem::write(in);
  for (const DecodeRec &out : {qbuem::read<DecodeRec>(json), qbuem::fuse<DecodeRec>(json),
                               qbuem::fuse_strict<DecodeRec>(json)}) {
    EXPECT_EQ(out.text, s);
    EXPECT_EQ(out.opt, s);
    EXPECT_EQ(out.list, in.list);
    EXPECT_EQ(out.map, in.map);
    EXPECT_EQ(out.after, 7);
    EXPECT_EQ(qbuem::write(out), json); // stable: no escape growth per cycle
  }
}

TEST(StringDecode, UnicodeEscapes) {
  const char *json = R"({"text":"\uc548\ub155 \ud83d\ude80 \ud800 a\/b","after":3})";
  const std::string want = "\xEC\x95\x88\xEB\x85\x95 \xF0\x9F\x9A\x80 \xEF\xBF\xBD a/b";
  for (const DecodePlain &out : {qbuem::read<DecodePlain>(json), qbuem::fuse<DecodePlain>(json),
                                 qbuem::read_strict<DecodePlain>(json)}) {
    EXPECT_EQ(out.text, want);
    EXPECT_EQ(out.after, 3);
  }
}

TEST(StringDecode, DomAccessorsStayRaw) {
  Document doc;
  auto v = parse(doc, R"({"k":"a\nb"})");
  EXPECT_EQ(v["k"].as<std::string>(), "a\\nb");
  EXPECT_EQ(v["k"].decoded(), "a\nb");
}

// ─── Structural Mutation
// ──────────────────────────────────────────────────────

TEST(StructuralMutation2, InsertNewKey) {
  Document doc;
  auto root = parse(doc, R"({"a":1})");
  root.insert("b", 2);
  // Original key intact
  EXPECT_EQ(root["a"].as<int>(), 1);
  // Inserted key accessible
  EXPECT_EQ(root["b"].as<int>(), 2);
}

// NOTE: erase() only works on keys from the original parsed JSON.
// Inserting a key then erasing it is not fully supported — the key appears
// in insert buffer which erase doesn't remove. This tests the safe no-crash
// behavior.
TEST(StructuralMutation2, InsertNewKeyAppearsInDump) {
  Document doc;
  auto root = parse(doc, R"({"a":1})");
  root.insert("b", 2);
  // Inserted key appears in dump
  EXPECT_NE(root.dump().find("\"b\":2"), std::string::npos);
  // Original key intact
  EXPECT_EQ(root["a"].as<int>(), 1);
}

TEST(StructuralMutation2, EraseOriginalKey) {
  Document doc;
  auto root = parse(doc, R"({"a":1,"b":2})");
  root.erase("a");
  EXPECT_EQ(root.dump(), R"({"b":2})");
}

// NOTE: push_back() appends to dump() output but subscript access only
// covers the original parsed tape — root[3] after push_back(4) may throw.
TEST(StructuralMutation2, PushBackAppearsInDump) {
  Document doc;
  auto root = parse(doc, "[1,2,3]");
  EXPECT_EQ(root.size(), 3u);
  root.push_back(4);
  root.push_back(5);
  // Newly pushed elements are visible in the serialized JSON
  EXPECT_EQ(root.dump(), "[1,2,3,4,5]");
}

// NOTE: insert_json() (array) inserts into the insertion buffer for dump(),
// but the original tape indices are NOT shifted — root[1] still → 20
// (original).
TEST(StructuralMutation2, ArrayInsertJsonInDump) {
  Document doc;
  auto root = parse(doc, "[10,20,30]");
  root.insert_json(static_cast<size_t>(1), "15");
  // Original tape subscripts unchanged
  EXPECT_EQ(root[0].as<int>(), 10);
  EXPECT_EQ(root[1].as<int>(), 20); // original idx 1 still points to 20
  // But dump() shows the inserted value
  EXPECT_EQ(root.dump(), "[10,15,20,30]");
}

TEST(StructuralMutation2, ArrayMidEraseShift) {
  Document doc;
  auto root = parse(doc, "[10,20,30,40]");
  root.erase(static_cast<size_t>(1));
  EXPECT_EQ(root[0].as<int>(), 10);
  EXPECT_EQ(root[1].as<int>(), 30);
  EXPECT_EQ(root[2].as<int>(), 40);
  EXPECT_EQ(root.dump(), "[10,30,40]");
}

// ─── Iterator Correctness
// ─────────────────────────────────────────────────────

TEST(IteratorCorrectness, ItemsFromParsedObject) {
  Document doc;
  auto root = parse(doc, R"({"a":1,"b":2,"c":3})");

  std::map<std::string, int> got;
  for (auto [k, v] : root.items())
    got[std::string(k)] = v.as<int>();

  EXPECT_EQ(got.size(), 3u);
  EXPECT_EQ(got["a"], 1);
  EXPECT_EQ(got["b"], 2);
  EXPECT_EQ(got["c"], 3);
}

TEST(IteratorCorrectness, ItemsSkipsErased) {
  Document doc;
  auto root = parse(doc, R"({"a":1,"b":2,"c":3})");
  root.erase("b");

  std::vector<std::string> keys;
  for (auto [k, v] : root.items())
    keys.emplace_back(k);

  ASSERT_EQ(keys.size(), 2u);
  EXPECT_EQ(keys[0], "a");
  EXPECT_EQ(keys[1], "c");
}

// NOTE: elements() iterates the original parsed tape only.
// push_back() results appear in dump() but NOT in elements().
TEST(IteratorCorrectness, ElementsReflectsOriginalAfterErase) {
  Document doc;
  auto root = parse(doc, "[1,2,3]");
  root.push_back(4);
  root.erase(static_cast<size_t>(0));

  // dump() reflects all mutations
  EXPECT_EQ(root.dump(), "[2,3,4]");

  // elements() only covers original tape (index 0 erased → [2,3] remain)
  std::vector<int> got;
  for (auto v : root.elements())
    got.push_back(v.as<int>());

  ASSERT_EQ(got.size(), 2u); // indices 1&2 from original tape
  EXPECT_EQ(got[0], 2);
  EXPECT_EQ(got[1], 3);
}

TEST(IteratorCorrectness, ItemsAfterInsert) {
  Document doc;
  auto root = parse(doc, R"({"a":1,"b":2,"c":3})");
  root.insert("d", 4);
  root.erase("b");

  // Verify via dump that structure is correct
  std::string out = root.dump();
  EXPECT_NE(out.find("\"a\":1"), std::string::npos);
  EXPECT_EQ(out.find("\"b\""), std::string::npos); // erased
  EXPECT_NE(out.find("\"c\":3"), std::string::npos);
  EXPECT_NE(out.find("\"d\":4"), std::string::npos);
}

// ─── Deep Struct Round-trip
// ───────────────────────────────────────────────────

TEST(DeepStruct, AppConfigRoundTrip) {
  AppConfig cfg;
  cfg.name = "my_app";

  ServerConfig c1;
  c1.host = "127.0.0.1";
  c1.port = 8080;
  c1.tags = {"web", "api"};
  c1.env = {{"ENV", "prod"}};
  c1.timeout = 30;

  ServerConfig c2;
  c2.host = "10.0.0.1";
  c2.port = 9090;
  c2.timeout = std::nullopt;

  cfg.servers = {c1, c2};
  cfg.primary = c1;

  auto cfg2 = roundtrip(cfg);
  EXPECT_EQ(cfg2.name, "my_app");
  ASSERT_EQ(cfg2.servers.size(), 2u);
  EXPECT_EQ(cfg2.servers[0].host, "127.0.0.1");
  EXPECT_EQ(cfg2.servers[0].port, 8080);
  ASSERT_EQ(cfg2.servers[0].tags.size(), 2u);
  EXPECT_EQ(cfg2.servers[0].tags[0], "web");
  EXPECT_EQ(cfg2.servers[0].env["ENV"], "prod");
  ASSERT_TRUE(cfg2.servers[0].timeout.has_value());
  EXPECT_EQ(*cfg2.servers[0].timeout, 30);
  EXPECT_FALSE(cfg2.servers[1].timeout.has_value());
  EXPECT_EQ(cfg2.primary.host, "127.0.0.1");
}

// ─── Top-level API sanity
// ─────────────────────────────────────────────────────

TEST(TopLevelAPI, WriteNull) { EXPECT_EQ(qbuem::write(nullptr), "null"); }

TEST(TopLevelAPI, WriteBooleans) {
  EXPECT_EQ(qbuem::write(true), "true");
  EXPECT_EQ(qbuem::write(false), "false");
}

TEST(TopLevelAPI, WriteInts) {
  EXPECT_EQ(qbuem::write(0), "0");
  EXPECT_EQ(qbuem::write(-1), "-1");
  EXPECT_EQ(qbuem::write(int64_t{9007199254740992LL}), "9007199254740992");
}

TEST(TopLevelAPI, WriteString) {
  EXPECT_EQ(qbuem::write(std::string("hi")), "\"hi\"");
  EXPECT_EQ(qbuem::write(std::string_view("sv")), "\"sv\"");
}

TEST(TopLevelAPI, WriteOptional) {
  EXPECT_EQ(qbuem::write(std::optional<int>{42}), "42");
  EXPECT_EQ(qbuem::write(std::optional<int>{}), "null");
}

TEST(TopLevelAPI, ReadWriteRoundtrip) {
  EXPECT_EQ(qbuem::read<int>("42"), 42);
  EXPECT_EQ(qbuem::read<std::string>("\"hello\""), "hello");
  EXPECT_EQ(qbuem::read<bool>("true"), true);
  EXPECT_NEAR(qbuem::read<double>("3.14"), 3.14, 1e-9);
}

TEST(TopLevelAPI, WriteVectorAndRead) {
  std::vector<int> v = {1, 2, 3};
  EXPECT_EQ(qbuem::write(v), "[1,2,3]");
  EXPECT_EQ(qbuem::read<std::vector<int>>("[1,2,3]"), v);
}

TEST(TopLevelAPI, WriteMapAndRead) {
  std::map<std::string, int> m = {{"x", 42}};
  auto json = qbuem::write(m);
  auto m2 = qbuem::read<std::map<std::string, int>>(json);
  EXPECT_EQ(m2["x"], 42);
}

TEST(TopLevelAPI, WritePairAndCheckStructure) {
  auto json = qbuem::write(std::pair<int, bool>{7, true});
  Document doc;
  auto root = parse(doc, json);
  EXPECT_TRUE(root.is_array());
  EXPECT_EQ(root[0].as<int>(), 7);
  EXPECT_TRUE(root[1].as<bool>());
}

// ─── QBUEM_JSON_FIELDS: 16-field boundary ────────────────────────────────────

// Verify the macro works at its maximum capacity (16 fields).
TEST(QbuemJsonFields, Struct16BoundaryRoundTrip) {
  Struct16 s;
  s.f1 = 1; s.f2 = 2; s.f3 = 3; s.f4 = 4;
  s.f5 = 5; s.f6 = 6; s.f7 = 7; s.f8 = 8;
  s.f9 = 9; s.f10 = 10; s.f11 = 11; s.f12 = 12;
  s.f13 = 13; s.f14 = 14; s.f15 = 15; s.f16 = 16;

  auto s2 = roundtrip(s);
  EXPECT_EQ(s2.f1,  1);
  EXPECT_EQ(s2.f8,  8);
  EXPECT_EQ(s2.f16, 16);
}

// All 16 keys appear in the serialized JSON.
TEST(QbuemJsonFields, Struct16AllKeysPresent) {
  Struct16 s;
  s.f1 = 10; s.f16 = 160;
  std::string json = qbuem::write(s);

  for (int i = 1; i <= 16; ++i) {
    std::string key = "\"f" + std::to_string(i) + "\":";
    EXPECT_NE(json.find(key), std::string::npos) << "Missing key: " << key;
  }
}

// Default-constructed struct serializes all fields as 0.
TEST(QbuemJsonFields, Struct16DefaultValues) {
  Struct16 s{};
  auto s2 = roundtrip(s);
  EXPECT_EQ(s2.f1,  0);
  EXPECT_EQ(s2.f9,  0);
  EXPECT_EQ(s2.f16, 0);
}

// Missing JSON fields keep C++ default values (not an error).
TEST(QbuemJsonFields, Struct16MissingFieldsKeepDefaults) {
  // Only f1 and f16 present in JSON; all others must remain 0.
  Struct16 s = qbuem::read<Struct16>(R"({"f1":99,"f16":88})");
  EXPECT_EQ(s.f1,  99);
  EXPECT_EQ(s.f16, 88);
  EXPECT_EQ(s.f2,  0);
  EXPECT_EQ(s.f8,  0);
}

// ─── Manual ADL hooks: LargeEvent (17 fields) ────────────────────────────────

// Basic roundtrip via qbuem::write / qbuem::read.
TEST(LargeStructADL, RoundTripAllFields) {
  LargeEvent e;
  e.seq        = 1001;
  e.ts         = 1700000000000LL;
  e.price      = 42500.5;
  e.qty        = 1.5;
  e.bid        = 42500.0;
  e.ask        = 42501.0;
  e.bid_qty    = 10.0;
  e.ask_qty    = 5.0;
  e.side       = 1;
  e.type       = 0;
  e.is_snapshot = true;
  e.is_last    = false;
  e.symbol     = "BTCUSDT";
  e.venue      = "binance";
  e.feed       = "spot";
  e.session    = "regular";
  e.trader_id  = "trader_42";

  auto e2 = roundtrip(e);
  EXPECT_EQ(e2.seq,         1001);
  EXPECT_EQ(e2.ts,          1700000000000LL);
  EXPECT_NEAR(e2.price,     42500.5, 1e-9);
  EXPECT_NEAR(e2.qty,       1.5, 1e-9);
  EXPECT_EQ(e2.side,        1);
  EXPECT_EQ(e2.type,        0);
  EXPECT_TRUE(e2.is_snapshot);
  EXPECT_FALSE(e2.is_last);
  EXPECT_EQ(e2.symbol,      "BTCUSDT");
  EXPECT_EQ(e2.venue,       "binance");
  EXPECT_EQ(e2.feed,        "spot");
  EXPECT_EQ(e2.session,     "regular");
  EXPECT_EQ(e2.trader_id,   "trader_42");
}

// All 17 keys must appear in the flat JSON output (no nesting).
TEST(LargeStructADL, FlatJSONLayoutAllKeysPresent) {
  LargeEvent e;
  e.symbol    = "ETHUSDT";
  e.trader_id = "t1";
  std::string json = qbuem::write(e);

  for (const char* key : {"\"seq\":", "\"ts\":", "\"price\":", "\"qty\":",
                           "\"bid\":", "\"ask\":", "\"bid_qty\":", "\"ask_qty\":",
                           "\"side\":", "\"type\":", "\"is_snapshot\":", "\"is_last\":",
                           "\"symbol\":", "\"venue\":", "\"feed\":",
                           "\"session\":", "\"trader_id\":"}) {
    EXPECT_NE(json.find(key), std::string::npos) << "Missing key: " << key;
  }
}

// write_to buffer-reuse path exercises append_qbuem_json.
TEST(LargeStructADL, WriteToBufferReuse) {
  LargeEvent e;
  e.seq    = 7;
  e.symbol = "SOLUSDT";

  std::string buf;
  buf.reserve(512);

  qbuem::write_to(buf, e);
  EXPECT_NE(buf.find("\"seq\":7"),          std::string::npos);
  EXPECT_NE(buf.find("\"symbol\":\"SOLUSDT\""), std::string::npos);

  // Reuse the buffer — clear and write again.
  buf.clear();
  e.seq = 8;
  qbuem::write_to(buf, e);
  EXPECT_NE(buf.find("\"seq\":8"), std::string::npos);
}

// Missing fields in JSON keep zero/default values.
TEST(LargeStructADL, MissingFieldsKeepDefaults) {
  LargeEvent e = qbuem::read<LargeEvent>(R"({"seq":5,"symbol":"XRPUSDT"})");
  EXPECT_EQ(e.seq,       5);
  EXPECT_EQ(e.symbol,    "XRPUSDT");
  EXPECT_NEAR(e.price,   0.0, 1e-12);
  EXPECT_EQ(e.side,      0);
  EXPECT_FALSE(e.is_snapshot);
  EXPECT_EQ(e.trader_id, "");
}

// ── Fast paths of the typed mapping ──────────────────────────────────────────
struct FastPath {
  int64_t id = 0;
  std::string name;
  double price = 0;
  std::vector<std::string> tags;
  std::optional<int> opt;
};
QBUEM_JSON_FIELDS(FastPath, id, name, price, tags, opt)

static void expect_fast_path(const FastPath &v, const std::string &json) {
  EXPECT_EQ(v.id, 7) << json;
  EXPECT_EQ(v.name, "n") << json;
  EXPECT_EQ(v.price, 1.25) << json;
  EXPECT_EQ(v.tags, (std::vector<std::string>{"a", "b"})) << json;
  EXPECT_EQ(v.opt, std::optional<int>(3)) << json;
}

TEST(FieldOrder, EveryPermutationSpacingAndUnknownKey) {
  std::vector<std::string> f = {R"("id":7)", R"("name":"n")", R"("opt":3)",
                                R"("price":1.25)", R"("tags":["a","b"])"};
  std::sort(f.begin(), f.end());
  do {
    for (const char *sep : {",", ", ", ",\n  ", R"(,"x":{"id":[1,"}"]},)"}) {
      std::string json = "{";
      for (size_t i = 0; i < f.size(); ++i) json += (i ? sep : "") + f[i];
      json += "}";
      expect_fast_path(qbuem::fuse<FastPath>(json), json);
      expect_fast_path(qbuem::read<FastPath>(json), json);
    }
  } while (std::next_permutation(f.begin(), f.end()));
}

TEST(FieldOrder, MissingAndDuplicateFields) {
  const std::string missing = R"({"id":7,"price":1.25})";
  for (const FastPath &v : {qbuem::fuse<FastPath>(missing), qbuem::read<FastPath>(missing)}) {
    EXPECT_EQ(v.id, 7);
    EXPECT_EQ(v.price, 1.25);
    EXPECT_TRUE(v.name.empty() && v.tags.empty() && !v.opt);
  }
  // Documented: the DOM keeps the first duplicate, fuse the last one.
  const std::string dup = R"({"id":1,"name":"a","id":2,"name":"b"})";
  EXPECT_EQ(qbuem::read<FastPath>(dup).id, 1);
  EXPECT_EQ(qbuem::read<FastPath>(dup).name, "a");
  EXPECT_EQ(qbuem::fuse<FastPath>(dup).id, 2);
  EXPECT_EQ(qbuem::fuse<FastPath>(dup).name, "b");
}

TEST(StringWrite, EveryLengthAndSpecialPosition) {
  // Short strings are copied and checked in overlapping blocks; compare each one
  // with the reference escaping, across the 1024-byte writer buffer boundary.
  for (size_t len = 0; len <= 70; ++len) {
    for (size_t at = 0; at <= len; ++at) {
      for (const char special : {'"', '\\', '\n', '\x01', '\x1f'}) {
        std::string s(len, 'x'), want(len, 'x');
        if (at < len) {
          s[at] = special;
          const std::string esc = special == '"'    ? "\\\""
                                  : special == '\\' ? "\\\\"
                                  : special == '\n' ? "\\n"
                                  : special == 1    ? "\\u0001"
                                                    : "\\u001f";
          want.replace(at, 1, esc);
        }
        const FastPath v{7, s, 1.25, {std::string(900 + len, 'p'), s}, 3};
        const std::string json = qbuem::write(v);
        ASSERT_NE(json.find("\"name\":\"" + want + "\""), std::string::npos) << json;
        ASSERT_NE(json.find(",\"" + want + "\"]"), std::string::npos) << json;
        ASSERT_EQ(qbuem::fuse<FastPath>(json).name, s);
      }
    }
  }
}

// read<T> reuses a per-thread document; nested reads and escaping Values must not
// disturb each other.
struct Nested {
  int64_t inner = 0;
  qbuem::Value kept;
};
inline void from_qbuem_json(const qbuem::Value &v, Nested &out) {
  const std::string text = R"({"id":7,"name":"n","price":1.25,"tags":["a","b"],"opt":3})";
  expect_fast_path(qbuem::read<FastPath>(text), text); // nested read
  out.inner = v["n"].as<int64_t>();
  out.kept = v["list"];
}
TEST(ReadDocument, NestedReadsAndEscapingValues) {
  const std::string json = R"({"n":42,"list":[1,2,3]})";
  const Nested a = qbuem::read<Nested>(json);
  const std::string other = R"({"n":43,"list":[9]})";
  const Nested b = qbuem::read<Nested>(other);
  EXPECT_EQ(a.inner, 42);
  EXPECT_EQ(b.inner, 43);
  EXPECT_EQ(a.kept.dump(), "[1,2,3]");
  EXPECT_EQ(b.kept.dump(), "[9]");
}

TEST(ReadDocument, UsableAfterAnException) {
  EXPECT_THROW((void)qbuem::read<FastPath>("{\"id\":"), std::exception);
  EXPECT_THROW((void)qbuem::read<FastPath>("{\"id\":\"str\"}"), std::exception);
  EXPECT_EQ(qbuem::read<FastPath>("{\"id\":5}").id, 5);
}

TEST(BorrowedValues, StoredElementsKeepTheDocumentAlive) {
  const std::string json = R"({"a":[10,20,30],"b":{"k":"v"}})";
  std::vector<qbuem::Value> kept;
  qbuem::Value assigned;
  std::map<std::string, qbuem::Value> members;
  {
    qbuem::Document doc;
    const qbuem::Value root = qbuem::parse(doc, json);
    for (auto x : root["a"].elements()) kept.push_back(x);            // copy
    for (auto x : root["a"].elements()) kept.push_back(std::move(x)); // move
    for (const auto &x : root["a"].elements()) assigned = x;          // assign
    for (auto [k, v] : root.items()) members.emplace(k, v);
  }
  ASSERT_EQ(kept.size(), 6u);
  EXPECT_EQ(kept[1].as<int>(), 20);
  EXPECT_EQ(kept[5].as<int>(), 30);
  EXPECT_EQ(assigned.as<int>(), 30);
  EXPECT_EQ(members["b"]["k"].as<std::string>(), "v");
}

// ── DirectReader: strict, tape-free read / fuse / fuse_strict ────────────────
struct DirectAll {
  int64_t id = -1;
  uint8_t small = 9;
  std::string name = "init";
  double d = 0;
  bool flag = false;
  std::optional<int> opt;
  std::vector<DirectAll> kids;
  std::map<std::string, int> map;
  std::set<int> set;
  std::array<int, 3> arr{};
  std::tuple<int, std::string> tup;
};
QBUEM_JSON_FIELDS(DirectAll, id, small, name, d, flag, opt, kids, map, set, arr, tup)

static const std::string kDirectDoc =
    R"({"id":-7,"small":255,"name":"a\n\u00e9\ud83d\ude00 한","d":-1.5e2,"flag":true,)"
    R"("opt":null,"kids":[{"id":1,"kids":[]},{"opt":4}],"map":{"x":1,"y\t":2},)"
    R"("set":[3,1,3],"arr":[1,2,3],"tup":[5,"t"],"zz":{"q":[true,false,null,1e5,"\\"]}})";

template <typename T> static bool strict_accepts(const std::string &json, T &out) {
  try {
    out = qbuem::fuse_strict<T>(json);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}
static bool is_valid_json(const std::string &json) {
  try {
    qbuem::rfc8259::validate(json);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

TEST(DirectReader, ReadsEveryKind) {
  static_assert(qbuem::json::detail::direct_ok_<DirectAll>());
  for (const std::string &json : {kDirectDoc, qbuem::write(qbuem::read<DirectAll>(kDirectDoc), 3)}) {
    for (const DirectAll &v : {qbuem::read<DirectAll>(json), qbuem::fuse<DirectAll>(json),
                               qbuem::fuse_strict<DirectAll>(json)}) {
      EXPECT_EQ(v.id, -7);
      EXPECT_EQ(v.small, 255);
      EXPECT_EQ(v.name, "a\n\xC3\xA9\xF0\x9F\x98\x80 \xED\x95\x9C");
      EXPECT_EQ(v.d, -150.0);
      EXPECT_TRUE(v.flag);
      EXPECT_FALSE(v.opt);
      ASSERT_EQ(v.kids.size(), 2u);
      EXPECT_EQ(v.kids[0].id, 1);
      EXPECT_EQ(v.kids[1].opt, 4);
      EXPECT_EQ(v.map, (std::map<std::string, int>{{"x", 1}, {"y\t", 2}}));
      EXPECT_EQ(v.set, (std::set<int>{1, 3}));
      EXPECT_EQ(v.arr, (std::array<int, 3>{1, 2, 3}));
      EXPECT_EQ(v.tup, (std::tuple<int, std::string>{5, "t"}));
    }
  }
}

TEST(DirectReader, StrictNeverAcceptsDamagedInput) {
  DirectAll out;
  for (size_t n = 0; n < kDirectDoc.size(); ++n)
    EXPECT_FALSE(strict_accepts(kDirectDoc.substr(0, n), out)) << n;
  // Every single-byte change: accepted only if it is still valid JSON, and then
  // read() agrees with the DOM.
  for (size_t i = 0; i < kDirectDoc.size(); ++i)
    for (const char c : {'"', '\\', '{', '}', '[', ']', ',', ':', '0', '1', '-', '.', 'e',
                         ' ', 'n', 'u', '\x01', '\xff', '\xc3'}) {
      std::string json = kDirectDoc;
      json[i] = c;
      if (strict_accepts(json, out)) {
        ASSERT_TRUE(is_valid_json(json)) << json;
      }
      if (!is_valid_json(json)) continue;
      DirectAll direct;
      if (!qbuem::json::detail::DirectReader<qbuem::json::detail::DirectMode::Read>().run(
              json, direct))
        continue;
      qbuem::Document doc;
      const qbuem::Value root = qbuem::parse_strict(doc, json);
      bool escaped = false; // the DOM does not decode keys
      for (auto [k, v] : root.items()) escaped |= k.find('\\') != std::string_view::npos;
      if (escaped) continue;
      DirectAll dom;
      qbuem::json::detail::from_json(root, dom);
      ASSERT_EQ(qbuem::write(dom), qbuem::write(direct)) << json;
    }
}

TEST(DirectReader, StrictRejectsValuesThatDoNotFit) {
  DirectAll out;
  for (const char *bad :
       {R"({"small":256})", R"({"small":-1})", R"({"small":1.5})", R"({"small":1e1})",
        R"({"id":9223372036854775808})", R"({"id":-9223372036854775809})", R"({"id":null})",
        R"({"id":"1"})", R"({"id":true})", R"({"flag":1})", R"({"flag":null})", R"({"name":5})",
        R"({"d":"1"})", R"({"arr":{}})", R"({"set":{}})", R"({"map":[]})", R"({"kids":[1]})",
        R"({"id":01})", R"({"d":1.})", R"({"d":.5})", R"({"d":1.e5})", R"({"d":1e})",
        R"({"d":-})", R"({"d":+1})", R"({"id":1,})", R"({"id":1 "d":2})", R"({"id" 1})",
        R"({"zz":[1,]})", R"({"zz":[1})", R"({"name":"\q"})", R"({"name":"\u12G4"})"})
    EXPECT_FALSE(strict_accepts(std::string(bad), out)) << bad;
  ASSERT_TRUE(strict_accepts(std::string(R"({"id":-9223372036854775808,"small":255})"), out));
  EXPECT_EQ(out.id, std::numeric_limits<int64_t>::min());
  ASSERT_TRUE(strict_accepts(std::string(R"({"id":9223372036854775807,"d":0.5})"), out));
  EXPECT_EQ(out.id, std::numeric_limits<int64_t>::max());
}

TEST(DirectReader, KeysWrittenWithEscapes) { // RFC 8259 section 8.3
  const std::string json = R"({"\u0069d":4,"n\u0061me":"x"})";
  for (const DirectAll &v : {qbuem::read<DirectAll>(json), qbuem::fuse<DirectAll>(json),
                             qbuem::fuse_strict<DirectAll>(json)}) {
    EXPECT_EQ(v.id, 4);
    EXPECT_EQ(v.name, "x");
  }
}

TEST(DirectReader, RelaxedCallsStayRelaxed) {
  // Input the engine rejects behaves as before: fuse skips mismatches, null
  // keeps the default, the DOM keeps the first duplicate and fuse the last.
  EXPECT_EQ(qbuem::fuse<DirectAll>(R"({"id":"no","small":3})").small, 3);
  EXPECT_EQ(qbuem::fuse<DirectAll>(R"({"id":null})").id, -1);
  EXPECT_EQ(qbuem::read<DirectAll>(R"({"id":null})").id, -1);
  EXPECT_EQ(qbuem::read<DirectAll>(R"({"id":1,"name":"","id":2})").id, 1);
  EXPECT_EQ(qbuem::fuse<DirectAll>(R"({"id":1,"name":"","id":2})").id, 2);
  // Sets and arrays were silently skipped by the relaxed scanner.
  const DirectAll v = qbuem::fuse<DirectAll>(R"({"id":"no","set":[2,1],"arr":[4,5]})");
  EXPECT_EQ(v.set, (std::set<int>{1, 2}));
  EXPECT_EQ(v.arr, (std::array<int, 3>{4, 5, 0}));
}

struct DirectOuter {
  DirectAll inner;
};
QBUEM_JSON_FIELDS(DirectOuter, inner)
TEST(DirectReader, NullForNestedStruct) {
  const std::string json = R"({"inner":null})";
  EXPECT_EQ(qbuem::read<DirectOuter>(json).inner.id, -1);
  EXPECT_THROW((void)qbuem::fuse<DirectOuter>(json), std::runtime_error);
  EXPECT_THROW((void)qbuem::fuse_strict<DirectOuter>(json), std::runtime_error);
}

TEST(DirectReader, NestingIsBounded) {
  for (const size_t depth : {size_t(500), size_t(5000), size_t(200000)}) {
    std::string typed, other;
    for (size_t i = 0; i < depth; ++i) typed += R"({"kids":[)";
    typed += "{}";
    for (size_t i = 0; i < depth; ++i) typed += "]}";
    other = R"({"zz":)" + std::string(depth, '[') + std::string(depth, ']') + "}";
    DirectAll out;
    EXPECT_EQ(strict_accepts(typed, out), depth == 500);
    EXPECT_EQ(strict_accepts(other, out), depth == 500);
  }
}

// Every length across the block and decode-buffer boundaries.
TEST(DirectReader, StringsOfEveryLength) {
  for (size_t n = 0; n < 1100; n += n < 70 ? 1 : 37)
    for (const std::string esc : {"", "\n", "\"", "\xEA\xB0\x80", "\xF0\x9F\x98\x80", "\x01"})
      for (const size_t at : {size_t(0), n / 2, n}) {
        DirectAll in;
        in.name = std::string(n, 'a').insert(at, esc);
        const std::string json = qbuem::write(in);
        DirectAll out;
        ASSERT_TRUE(strict_accepts(json, out)) << json;
        ASSERT_EQ(out.name, in.name);
      }
}

TEST(OverlayFlag, EditsStayVisibleAndClearOnReparse) {
  qbuem::Document doc;
  const std::string json = R"({"a":1,"b":[1,2,3],"c":"x"})";
  qbuem::Value root = qbuem::parse(doc, json);
  root["b"][1] = 9;
  EXPECT_EQ(root["b"][1].as<int>(), 9);
  int sum = 0;
  for (auto x : root["b"].elements()) sum += x.as<int>();
  EXPECT_EQ(sum, 13);
  root.erase("a");
  size_t members = 0;
  for (auto [k, v] : root.items()) members += !k.empty();
  EXPECT_EQ(members, 2u);
  root = qbuem::parse(doc, json);
  EXPECT_EQ(root["a"].as<int>(), 1);
  EXPECT_EQ(root["b"][1].as<int>(), 2);
}
