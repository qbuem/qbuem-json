// Every allocation of every call fails once. std::bad_alloc has to reach the caller: a server
// must be able to drop one request instead of ending in std::terminate, and a failure must
// not look like a missing value.
#include <cstdlib>
#include <new>

static long g_left = -1; // allocations until one fails; negative: never
static bool g_hit = false;
void *operator new(std::size_t n) {
  if (g_left >= 0 && g_left-- == 0) {
    g_hit = true;
    throw std::bad_alloc();
  }
  void *p = std::malloc(n ? n : 1);
  if (!p) throw std::bad_alloc();
  return p;
}
void *operator new[](std::size_t n) { return operator new(n); }
void *operator new(std::size_t n, const std::nothrow_t &) noexcept {
  try { return operator new(n); } catch (...) { return nullptr; }
}
void *operator new[](std::size_t n, const std::nothrow_t &t) noexcept { return operator new(n, t); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }

#include <gtest/gtest.h>
#include <qbuem_json/qbuem_json.hpp>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct It { std::string name; std::vector<std::string> tags; double p = 0; };
struct Or { int64_t id = 0; std::string who; std::vector<It> items; std::map<std::string, int> m; std::optional<std::string> o; };
struct Reg { int64_t id = 0; std::string who; std::vector<It> items; };
QBUEM_JSON_FIELDS(Reg, id, who, items)

// A hook that throws while its text is still in the writer's buffer.
struct Refuses {};
void append_qbuem_json(std::string &, const Refuses &) { throw std::runtime_error("no"); }
void from_qbuem_json(const qbuem::Value &, Refuses &) {}
struct Holder { std::string text; Refuses r; };
QBUEM_JSON_FIELDS(Holder, text, r)

TEST(OutOfMemory, DuringAnotherException) {
  const Holder h{std::string(200, 'x'), {}};
  for (long n = 0; n < 8; ++n) {
    std::string out;
    int seen = 0;
    g_left = n;
    try {
      qbuem::write_to(out, h);
    } catch (const std::bad_alloc &) {
      seen = 1;
    } catch (const std::runtime_error &) {
      seen = 2;
    }
    g_left = -1;
    EXPECT_NE(seen, 0) << n;
  }
}

TEST(OutOfMemory, ReachesTheCallerFromEveryFunction) {
  Or v; v.who = std::string(300, 'w'); v.o = std::string(50, 'o'); for (int i = 0; i < 60; i++) { v.items.push_back({std::string(40, 'n') + "\"\n", {"alpha", std::string(30, 't')}, i * 1.5}); v.m["key number " + std::to_string(i) + " that is long"] = i; }
  Reg r{v.id, v.who, v.items}; const std::string j = qbuem::write(v), jr = qbuem::write(r), cb = qbuem::cbor::encode(v), bad = "\xff" + std::string(200, 'a'); const std::string j2 = "{\"id\":1,\"who\":\"" + std::string(100, 'b') + "\"}";
  std::vector<std::pair<const char *, std::function<void()>>> calls = {
    {"write", [&] { (void)qbuem::write(v); }}, {"write registered", [&] { (void)qbuem::write(r); }}, {"write malformed text", [&] { (void)qbuem::write(bad); }}, {"write_to", [&] { std::string s; qbuem::write_to(s, v); }}, {"write indent", [&] { (void)qbuem::write(v, 2); }},
    {"read", [&] { (void)qbuem::read<Or>(j); }}, {"read registered", [&] { (void)qbuem::read<Reg>(jr); }}, {"fuse", [&] { (void)qbuem::fuse<Or>(j); }}, {"fuse registered", [&] { (void)qbuem::fuse<Reg>(jr); }}, {"fuse_strict", [&] { (void)qbuem::fuse_strict<Reg>(jr); }}, {"read_strict", [&] { (void)qbuem::read_strict<Reg>(jr); }},
    {"parse+dump", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); (void)x.dump(); (void)x.dump(2); }}, {"parse_relaxed", [&] { qbuem::Document d; (void)qbuem::parse_relaxed(d, j).dump(); }},
    {"edit", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); x["id"] = 5; x["who"] = std::string(60, 'q'); x.insert("new", std::string(60, 'z')); x.insert_json("raw", "[1,2,3]"); x.erase("m"); (void)x.dump(); (void)x["new"].as<std::string>(); }},
    {"iterate", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); size_t n = 0; for (const auto &[k, e] : x["m"].items()) n += k.size() + size_t(e.as<int>()); for (const auto &e : x["items"].elements()) n += e["name"].as<std::string>().size(); }},
    {"lookups after edits", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); x.insert("added", std::string(80, 'k')); x.insert_json("nest", "{\"deep\":{\"text\":\"" + std::string(60, 'd') + "\"}}"); size_t n = 0; n += x["added"].as<std::string>().size(); n += x["nest"]["deep"]["text"].as<std::string>().size(); n += x.at("/nest/deep/text").as<std::string>().size(); n += x.value("who", std::string(70, 'x')).size() + x.value("nope", "a default that does not fit into the small buffer").size(); n += (x.get("who") | std::string(70, 'y')).size() + (x.get("nope") | "another default that needs an allocation").size(); if (auto f = x.find("added")) n += f->as<std::string>().size(); n += x.contains("nest"); for (const auto &[k, e] : x.items()) n += k.size() + e.dump().size(); for (const auto &k : x.keys()) n += k.size(); std::string b; n += x["items"][0]["name"].decoded(b).size(); x["items"].push_back(7); (void)x.dump(); }},
    {"share", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); x.insert("added", std::string(80, 'k')); x.insert_json("nest", "{\"deep\":[1,2]}"); d.share(); (void)x["nest"]["deep"][1].as<int>(); }},
    {"merge patch", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); x.merge_patch(j2); (void)x.dump(); }}, {"patch", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); (void)x.patch(R"([{"op":"add","path":"/zz","value":"some long text that allocates memory"},{"op":"remove","path":"/m"}])"); (void)x.dump(); }}, {"scalars", [&] { std::string s; for (int i = 0; i < 400; i++) { qbuem::write_to(s, i); qbuem::write_to(s, i * 0.1); } }},
    {"diff+patch", [&] { (void)qbuem::apply_patch(j, qbuem::diff(j, j2)); }}, {"query", [&] { qbuem::Document d; auto x = qbuem::parse(d, j); (void)qbuem::query(x, "$.items[?@.p > 3].name"); }}, {"canonicalize", [&] { (void)qbuem::canonicalize(std::string_view(j)); }},
    {"cbor encode", [&] { (void)qbuem::cbor::encode(v); }}, {"cbor decode", [&] { (void)qbuem::cbor::decode<Or>(cb); }}};
  for (auto &[name, call] : calls) {
    for (long n = 0;; ++n) {
      bool thrown = false;
      std::string other;
      g_hit = false;
      g_left = n;
      try {
        call();
      } catch (const std::bad_alloc &) {
        thrown = true;
      } catch (const std::exception &e) {
        g_left = -1;
        other = e.what();
      }
      g_left = -1;
      ASSERT_EQ(other, "") << name << ", allocation " << n;
      if (!g_hit) break;
      ASSERT_TRUE(thrown) << name << ", allocation " << n << " failed unnoticed";
    }
    ASSERT_NO_THROW(call()) << name;
  }
}

// SafeValue::size() and empty() are noexcept: an allocation in there could end the program. What set() puts in is opened by
// set() itself, and stays so.
TEST(OutOfMemory, SizeOfASafeValueNeedsNone) {
  const auto look = [](const qbuem::SafeValue &v, size_t expected, const char *when) {
    g_hit = false;
    g_left = 0;
    const size_t size = v.size();
    const bool empty = v.empty();
    g_left = -1;
    EXPECT_FALSE(g_hit) << when;
    EXPECT_EQ(size, expected) << when;
    EXPECT_EQ(empty, expected == 0) << when;
  };
  qbuem::Document d;
  auto x = qbuem::parse(d, R"({"a":"text","b":{"c":[1,2]},"n":1})");
  const auto all = [&](const char *when, size_t c) {
    look(x.get("a"), 3, when);
    look(x.get("n"), 1, when);
    look(x.get("n").get("deep"), 2, when);
    look(x.get("b").get("c"), c, when);
    look(x.get("nothing"), 0, when);
  };
  x["a"].set(std::vector<int>{1, 2, 3});
  x["n"].set_json(R"({"deep":[1,2]})");
  all("after set()", 2);
  x["b"]["c"].set(std::vector<int>{});
  all("after set() to nothing", 0);
  x["b"].set_json(R"({"c":[1,2,3,4]})");
  x["b"]["c"].set(std::vector<int>{1, 2, 3, 4, 5});
  all("set() within what was set()", 5);
  EXPECT_FALSE(x.patch(R"([{"op":"replace","path":"/a","value":[9]},{"op":"add","path":"/b/c/0","value":[1]},{"op":"test","path":"/n","value":7}])"));
  all("after a patch that was undone", 5);
  x.merge_patch(R"({"b":{"c":[7]}})");
  all("after a merge patch", 1);
  d.share();
  all("after share()", 1);
}
