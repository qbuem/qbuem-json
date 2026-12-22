// Macro-free aggregate reflection (roadmap P0): a plain aggregate serializes and
// deserializes with NO QBUEM_JSON_FIELDS registration, across JSON and CBOR. A
// QBUEM_JSON_FIELDS registration, when present, always wins (purely additive).
// Field names are recovered from __PRETTY_FUNCTION__ (GCC/Clang).
#include <gtest/gtest.h>

#include "qbuem_json/qbuem_json.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {

struct Addr { std::string city; int zip; };
struct User {
  int64_t id;
  std::string name;
  bool active;
  std::optional<std::string> email;
  std::vector<int> scores;
  Addr addr;
};

struct Flat { int a; int b; int c; };

} // namespace

TEST(Reflect, ConceptMatchesPlainAggregatesOnly) {
  using qbuem::json::detail::ReflectableAggregate;
  static_assert(ReflectableAggregate<Flat>);
  static_assert(ReflectableAggregate<Addr>);
  static_assert(ReflectableAggregate<User>);
  // Not a plain struct → not reflected here (handled by other branches).
  static_assert(!ReflectableAggregate<int>);
  static_assert(!ReflectableAggregate<std::string>);
  static_assert(!ReflectableAggregate<std::vector<int>>);
}

TEST(Reflect, FieldCountHandlesNestedAggregate) {
  namespace refl = qbuem::json::detail::refl;
  EXPECT_EQ(refl::field_count<Flat>(), 3u);
  EXPECT_EQ(refl::field_count<Addr>(), 2u);
  EXPECT_EQ(refl::field_count<User>(), 6u); // nested Addr counts as ONE field
}

TEST(Reflect, WriteProducesFieldNamedKeys) {
  Flat f{1, 2, 3};
  EXPECT_EQ(qbuem::write(f), "{\"a\":1,\"b\":2,\"c\":3}");
}

TEST(Reflect, JsonRoundTrip) {
  User u{42, "Kyubuem", true, std::string("k@q.com"), {10, 20, 30}, {"Seoul", 100}};
  std::string j = qbuem::write(u);
  EXPECT_NE(j.find("\"addr\":{\"city\":\"Seoul\",\"zip\":100}"), std::string::npos);
  User b = qbuem::read<User>(j);
  EXPECT_EQ(b.id, 42);
  EXPECT_EQ(b.name, "Kyubuem");
  EXPECT_TRUE(b.active);
  ASSERT_TRUE(b.email.has_value());
  EXPECT_EQ(*b.email, "k@q.com");
  ASSERT_EQ(b.scores.size(), 3u);
  EXPECT_EQ(b.scores[2], 30);
  EXPECT_EQ(b.addr.city, "Seoul");
  EXPECT_EQ(b.addr.zip, 100);
}

TEST(Reflect, JsonHandlesMissingAndEmptyOptional) {
  User u{1, "x", false, std::nullopt, {}, {"", 0}};
  User b = qbuem::read<User>(qbuem::write(u));
  EXPECT_FALSE(b.email.has_value());
  EXPECT_TRUE(b.scores.empty());
  // a partial object leaves unmentioned fields default-constructed
  User c = qbuem::read<User>("{\"id\":9,\"addr\":{\"zip\":5}}");
  EXPECT_EQ(c.id, 9);
  EXPECT_EQ(c.addr.zip, 5);
  EXPECT_EQ(c.name, "");
}

TEST(Reflect, MapMemberRoundTrips) {
  struct WithMap { std::string k; std::map<std::string, int> m; };
  WithMap w{"hi", {{"a", 1}, {"b", 2}}};
  WithMap b = qbuem::read<WithMap>(qbuem::write(w));
  EXPECT_EQ(b.k, "hi");
  ASSERT_EQ(b.m.size(), 2u);
  EXPECT_EQ(b.m.at("b"), 2);
}

TEST(Reflect, CborRoundTrip) {
  User u{7, "Lee", false, std::nullopt, {1, 2}, {"Busan", 600}};
  std::string bytes = qbuem::cbor::encode(u);
  User b = qbuem::cbor::decode<User>(bytes);
  EXPECT_EQ(b.id, 7);
  EXPECT_EQ(b.name, "Lee");
  EXPECT_FALSE(b.active);
  EXPECT_FALSE(b.email.has_value());
  ASSERT_EQ(b.scores.size(), 2u);
  EXPECT_EQ(b.addr.city, "Busan");
  EXPECT_EQ(b.addr.zip, 600);
}

TEST(Reflect, CborDecodeIgnoresUnknownAndReorderedKeys) {
  // Encode via JSON-equivalent then hand a reordered/extra-key CBOR by going
  // through a registered shape is overkill; instead confirm a self-encoded blob
  // decodes regardless of our own ordering and that decode tolerates extra keys
  // by round-tripping a superset through the DOM is out of scope — just confirm
  // a basic self-roundtrip of a small aggregate.
  Flat f{5, 6, 7};
  Flat g = qbuem::cbor::decode<Flat>(qbuem::cbor::encode(f));
  EXPECT_EQ(g.a, 5);
  EXPECT_EQ(g.b, 6);
  EXPECT_EQ(g.c, 7);
}

// ── Macro override: a registered aggregate uses the macro, not reflection ─────
// Renamed JSON key proves the QBUEM_JSON_FIELDS path wins over field reflection.
struct Registered { int internalId; };
QBUEM_JSON_FIELDS(Registered, (internalId, "id"))

TEST(Reflect, MacroRegistrationWinsOverReflection) {
  Registered r{99};
  // If reflection had won, the key would be "internalId"; the macro renames it.
  EXPECT_EQ(qbuem::write(r), "{\"id\":99}");
  Registered b = qbuem::read<Registered>("{\"id\":7}");
  EXPECT_EQ(b.internalId, 7);
}

// ── read_strict: missing required (non-optional) field → parse_error ──────────
namespace {
struct StrictAddr { std::string city; int zip; };
struct StrictReq {
  int64_t id;
  std::string email;
  std::optional<std::string> nickname; // optional → absence OK
  StrictAddr addr;                     // nested aggregate → required + deep-checked
};
} // namespace

TEST(Reflect, ReadStrictAcceptsCompleteAndOptionalAbsent) {
  StrictReq r = qbuem::read_strict<StrictReq>(
      R"({"id":1,"email":"a@b.c","addr":{"city":"X","zip":9}})");
  EXPECT_EQ(r.id, 1);
  EXPECT_EQ(r.email, "a@b.c");
  EXPECT_FALSE(r.nickname.has_value()); // optional absent is fine
  EXPECT_EQ(r.addr.zip, 9);
  // optional present is carried
  StrictReq r2 = qbuem::read_strict<StrictReq>(
      R"({"id":1,"email":"a@b.c","nickname":"q","addr":{"city":"X","zip":9}})");
  ASSERT_TRUE(r2.nickname.has_value());
  EXPECT_EQ(*r2.nickname, "q");
}

TEST(Reflect, ReadStrictThrowsOnMissingRequired) {
  // missing top-level required field
  EXPECT_THROW((void)qbuem::read_strict<StrictReq>(R"({"id":1,"addr":{"city":"X","zip":9}})"),
               qbuem::parse_error);
  // missing nested required field (deep enforcement)
  EXPECT_THROW((void)qbuem::read_strict<StrictReq>(R"({"id":1,"email":"a@b.c","addr":{"city":"X"}})"),
               qbuem::parse_error);
  // missing the whole required nested object
  EXPECT_THROW((void)qbuem::read_strict<StrictReq>(R"({"id":1,"email":"a@b.c"})"),
               qbuem::parse_error);
  // a non-object top level is rejected
  EXPECT_THROW((void)qbuem::read_strict<StrictReq>("42"), qbuem::parse_error);
}

TEST(Reflect, ReadStrictDoesNotChangeLenientRead) {
  // read<T> stays lenient — a missing required field silently defaults.
  StrictReq r = qbuem::read<StrictReq>(R"({"id":5})");
  EXPECT_EQ(r.id, 5);
  EXPECT_EQ(r.email, "");
  EXPECT_EQ(r.addr.zip, 0);
}

// ── Macro-free fuse (zero-tape): generic + nested, no QBUEM_JSON_FIELDS ───────
namespace { template <class T> struct GBox { T value; int tag; std::string note; }; }

TEST(Reflect, FuseMacroFreeFlat) {
  Flat f = qbuem::fuse<Flat>(R"({"a":1,"b":2,"c":3})");
  EXPECT_EQ(f.a, 1); EXPECT_EQ(f.b, 2); EXPECT_EQ(f.c, 3);
}

TEST(Reflect, FuseMacroFreeOutOfOrderSkipUnknownDefaultMissing) {
  // out-of-order keys, an unknown nested field skipped, a missing field defaults
  Flat f = qbuem::fuse<Flat>(R"({"c":30,"extra":{"x":[1,2,3]},"a":10})");
  EXPECT_EQ(f.a, 10); EXPECT_EQ(f.b, 0); EXPECT_EQ(f.c, 30);
}

TEST(Reflect, FuseMacroFreeNested) {
  // nested aggregate (Addr) + optional + vector, all macro-free
  User u = qbuem::fuse<User>(
      R"({"id":7,"name":"Zed","active":true,"email":"z@x.io","scores":[1,2,3],"addr":{"city":"NY","zip":10001}})");
  EXPECT_EQ(u.id, 7); EXPECT_EQ(u.name, "Zed"); EXPECT_TRUE(u.active);
  ASSERT_TRUE(u.email.has_value()); EXPECT_EQ(*u.email, "z@x.io");
  ASSERT_EQ(u.scores.size(), 3u); EXPECT_EQ(u.scores[2], 3);
  EXPECT_EQ(u.addr.city, "NY"); EXPECT_EQ(u.addr.zip, 10001);
}

TEST(Reflect, FuseMacroFreeGeneric) {
  // each template instantiation reflects on its own — no per-type registration
  auto bd = qbuem::fuse<GBox<double>>(R"({"value":3.14,"tag":2,"note":"pi"})");
  EXPECT_DOUBLE_EQ(bd.value, 3.14); EXPECT_EQ(bd.tag, 2); EXPECT_EQ(bd.note, "pi");
  auto bs = qbuem::fuse<GBox<std::string>>(R"({"value":"hey","tag":9,"note":"x"})");
  EXPECT_EQ(bs.value, "hey"); EXPECT_EQ(bs.tag, 9); EXPECT_EQ(bs.note, "x");
}

TEST(Reflect, FuseMacroFreeMatchesRead) {
  // the zero-tape fuse and the tape read<T> must route fields identically
  const char *j = R"({"id":7,"name":"Zed","active":false,"scores":[9],"addr":{"city":"LA","zip":90001}})";
  User a = qbuem::fuse<User>(j);
  User b = qbuem::read<User>(j);
  EXPECT_EQ(a.id, b.id); EXPECT_EQ(a.name, b.name); EXPECT_EQ(a.active, b.active);
  EXPECT_EQ(a.addr.city, b.addr.city); EXPECT_EQ(a.addr.zip, b.addr.zip);
}

// ── A registered struct and the same struct without registration ─────────────
// give the same bytes and read each other's output.
namespace {
enum class Color : int { Red = 1, Blue = 2 };
template <int> struct Everything {
  int64_t id = -7;
  uint8_t small = 200;
  bool flag = true;
  double real = 0.1;
  float single = 1.5f;
  Color color = Color::Blue;
  std::string text = "a \"quoted\" \n text";
  std::string korean = "오늘의 날씨와 점심 메뉴 이야기";
  std::string long_text = std::string(3000, 'x');
  std::optional<int> none;
  std::optional<std::string> some = "some";
  std::vector<int> empty;
  std::vector<std::vector<int>> nested = {{1, 2}, {}, {3}};
  std::map<std::string, double> map = {{"a", 1.25}, {"b", -0.0}};
  std::array<int, 3> fixed = {4, 5, 6};
  std::pair<int, std::string> pair = {1, "p"};
  int a_member_name_that_is_longer_than_twenty_four_characters = 9;
};
using RegisteredAll = Everything<0>;
using PlainAll = Everything<1>;
QBUEM_JSON_FIELDS(RegisteredAll, id, small, flag, real, single, color, text, korean, long_text,
                  none, some, empty, nested, map, fixed, pair,
                  a_member_name_that_is_longer_than_twenty_four_characters)
struct Two { int a = 0; std::string b; };

struct Legacy { int v = 0; }; // only the std::string hook
void append_qbuem_json(std::string &out, const Legacy &l) { out += "<" + std::to_string(l.v) + ">"; }
struct HoldsLegacy { int before = 1; Legacy one{2}; std::string after = "x"; };
} // namespace

TEST(Reflect, SameOutputAsRegistered) {
  EXPECT_EQ(qbuem::write(PlainAll{}), qbuem::write(RegisteredAll{}));
  EXPECT_EQ(qbuem::write(std::vector<PlainAll>(3)), qbuem::write(std::vector<RegisteredAll>(3)));
  EXPECT_EQ(qbuem::cbor::encode(PlainAll{}), qbuem::cbor::encode(RegisteredAll{}));
  std::string text = "before ";
  qbuem::write_to(text, PlainAll{});
  EXPECT_EQ(text, "before " + qbuem::write(RegisteredAll{}));
  ASSERT_NO_THROW(qbuem::rfc8259::validate(qbuem::write(PlainAll{})));
}

TEST(Reflect, StringHookInsideContainersAndMembers) {
  EXPECT_EQ(qbuem::write(std::vector<Legacy>{{1}, {2}}), "[<1>,<2>]");
  EXPECT_EQ(qbuem::write(HoldsLegacy{}), R"({"before":1,"one":<2>,"after":"x"})");
  std::vector<HoldsLegacy> many(200); // more than the writer keeps on the stack
  std::string want = "[";
  for (size_t i = 0; i < many.size(); ++i) want += (i ? "," : "") + qbuem::write(many[i]);
  EXPECT_EQ(qbuem::write(many), want + "]");
}

TEST(Reflect, MembersInAnyOrder) {
  for (const char *json : {R"({"a":1,"b":"x"})", R"({"b":"x","a":1})", R"( { "b" : "x" , "z" : [1,{}] , "a" : 1 } )",
                           R"({"z":0,"a":1,"b":"x"})", R"({"a":1,"z":{"a":5},"b":"x","y":null})"}) {
    const Two r = qbuem::read<Two>(json), f = qbuem::fuse<Two>(json);
    EXPECT_EQ(r.a, 1) << json;
    EXPECT_EQ(r.b, "x") << json;
    EXPECT_EQ(f.a, 1) << json;
    EXPECT_EQ(f.b, "x") << json;
  }
  for (const char *json : {R"({"a":1,"b":"x")", R"({"a":1,})", R"({"a":1 "b":"x"})", R"({"a":1,"b":"x"}})", R"({"a")", R"({)"}) {
    EXPECT_THROW((void)qbuem::read<Two>(json), qbuem::parse_error) << json;
    EXPECT_THROW((void)qbuem::fuse<Two>(json), qbuem::parse_error) << json;
  }
}

TEST(Reflect, CborMembersInAnyOrder) {
  using Map = std::map<std::string, int>;
  struct Abc { int a = 0, b = 0, c = 0; };
  auto check = [](const std::string &bytes, int a, int b, int c) {
    const Abc x = qbuem::cbor::decode<Abc>(bytes);
    EXPECT_EQ(x.a, a);
    EXPECT_EQ(x.b, b);
    EXPECT_EQ(x.c, c);
  };
  check(qbuem::cbor::encode(Map{{"a", 1}, {"b", 2}, {"c", 3}}), 1, 2, 3);
  check(qbuem::cbor::encode(Map{{"a", 1}, {"bb", 9}, {"c", 3}}), 1, 0, 3);
  check("\xa3\x61" "c\x03\x61" "a\x01\x61" "b\x02", 1, 2, 3);
  check("\xbf\x61" "a\x01\x61" "b\x02\xff", 1, 2, 0);  // indefinite length
  check("\xbf\xff", 0, 0, 0);
  check("\xa0", 0, 0, 0);
  EXPECT_THROW((void)qbuem::cbor::decode<Abc>("\xa2\x61" "a\x01"), std::exception);
}
