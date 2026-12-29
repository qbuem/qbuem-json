// Small patches and paths of strangers that want much memory, time or stack.
#include <qbuem_json/qbuem_json.hpp>

#include <chrono>
#include <gtest/gtest.h>
#include <pthread.h>
#include <random>
#include <string>
#include <vector>

namespace {

std::string rep(std::string_view s, size_t n) {
  std::string o;
  for (size_t i = 0; i < n; ++i) o += s;
  return o;
}
std::string list(size_t n, auto item) {
  std::string o;
  for (size_t i = 0; i < n; ++i) o += (i ? "," : "") + std::string(item(i));
  return o;
}
/// With the smallest stack that a thread usually has.
template <typename F> void on_a_small_stack(F f) {
  pthread_attr_t a;
  pthread_attr_init(&a);
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__) || !defined(NDEBUG)
  pthread_attr_setstacksize(&a, 8U << 20U); // frames are much larger there
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
  pthread_attr_setstacksize(&a, 8U << 20U);
#else
  pthread_attr_setstacksize(&a, 512U << 10U);
#endif
#else
  pthread_attr_setstacksize(&a, 512U << 10U);
#endif
  pthread_t t{};
  ASSERT_EQ(pthread_create(&t, &a, [](void *p) -> void * { (*static_cast<F *>(p))(); return nullptr; }, &f), 0);
  pthread_join(t, nullptr);
  pthread_attr_destroy(&a);
}

} // namespace

TEST(Hostile, CopiesInCopies) {
  const auto patch = [](size_t n) {
    return "[" + list(n, [](size_t) { return R"({"op":"copy","from":"/a","path":"/a/-"})"; }) + "]";
  };
  qbuem::Document d;
  auto v = qbuem::parse(d, R"({"a":[1]})");
  EXPECT_TRUE(v.patch(patch(10)));
  const std::string before = v.dump();
  EXPECT_FALSE(v.patch(patch(100)));
  EXPECT_EQ(v.dump(), before) << "nothing has changed";
  EXPECT_THROW((void)qbuem::apply_patch(R"({"a":[1]})", patch(100)), std::runtime_error);
}

TEST(Hostile, AsMuchAsIsNeededCanBeCopiedAndMoved) {
  const std::string text = "\"" + std::string(1U << 20U, 'x') + "\"";
  qbuem::Document d;
  const std::string json = "{\"a\":" + text + ",\"b\":[]}";
  auto v = qbuem::parse(d, json);
  EXPECT_TRUE(v.patch("[" + list(40, [](size_t) { return R"({"op":"copy","from":"/a","path":"/b/-"})"; }) + "]"));
  EXPECT_EQ(v["b"].size(), 40U);
  EXPECT_TRUE(v.patch("[" + list(100, [](size_t i) { return i % 2 ? R"({"op":"move","from":"/c","path":"/a"})" : R"({"op":"move","from":"/a","path":"/c"})"; }) + "]"));
  EXPECT_EQ(v["a"].as<std::string>().size(), 1U << 20U);
}

TEST(Hostile, PatchesNestNoDeeperThanAParser) {
  on_a_small_stack([] {
    const auto patch = [](size_t n) {
      std::string at;
      return "[" + list(n, [&at](size_t) { return R"({"op":"add","path":")" + (at += "/a") + R"(","value":{}})"; }) + "]";
    };
    qbuem::Document d;
    auto v = qbuem::parse(d, "{}");
    EXPECT_TRUE(v.patch(patch(500)));
    EXPECT_FALSE(v.patch(patch(3000)));
    const std::string deep = rep("[", 1000) + rep("]", 1000);
    EXPECT_TRUE(v.patch(R"([{"op":"add","path":"/b","value":)" + deep + "}]"));
    EXPECT_FALSE(v.patch(R"([{"op":"replace","path":")" + rep("/a", 100) + R"(","value":)" + deep + "}]"));
    EXPECT_TRUE(v.patch(R"([{"op":"replace","path":"/a/a","value":")" + rep("[{\\\"", 1000) + "\"}]")) << "only text";
    qbuem::Document again;
    const std::string result = v.dump();
    EXPECT_NO_THROW((void)qbuem::parse(again, result));
  });
}

TEST(Hostile, PathsNestNoDeeperThanTheStack) {
  on_a_small_stack([] {
    qbuem::Document d;
    const auto v = qbuem::parse(d, "[1,[2,[3]]]");
    for (const std::string_view open : {"(", "!(", "@[?", "length("})
      for (const size_t n : {300, 5000, 300'000}) EXPECT_THROW((void)qbuem::query(v, "$[?" + rep(open, n)), std::exception) << open;
    EXPECT_EQ(qbuem::query(v, "$[?" + rep("(", 50) + "@>0" + rep(")", 50) + "]").size(), 1U);
    EXPECT_THROW((void)qbuem::query(v, "$[?" + rep("(", 500) + "@>0" + rep(")", 500) + "]"), std::exception);
  });
}

TEST(Hostile, WhatIsParsedIsNotTooDeepForTheRest) {
  on_a_small_stack([] {
    const auto text = [](char c) { return rep("{\"a\":", 1000) + c + rep("}", 1000); };
    qbuem::Document d;
    const std::string json = text('1');
    auto v = qbuem::parse(d, json);
    EXPECT_EQ(qbuem::query(v, "$..*").size(), 1000U);
    EXPECT_EQ(v.dump(), text('1'));
    EXPECT_EQ(qbuem::apply_patch(text('1'), qbuem::diff(text('1'), text('2'))), text('2'));
    EXPECT_EQ(qbuem::canonicalize(text('1')), text('1'));
    v.merge_patch(text('2'));
    EXPECT_EQ(v.dump(), text('2'));
    const std::string array = rep("[", 1000) + "1" + rep("]", 1000), other = rep("[", 1000) + "2" + rep("]", 1000);
    EXPECT_EQ(qbuem::apply_patch(array, qbuem::diff(array, other)), other);
    EXPECT_EQ(qbuem::canonicalize(array), array);
    // With many members each level is done in another way.
    const std::string members = list(40, [](size_t i) { return "\"k" + std::to_string(i) + "\":1"; });
    const auto wide = [&](char c) { return rep("{\"a\":", 1000) + c + rep("," + members + "}", 1000); };
    v.merge_patch(wide('3'));
    EXPECT_EQ(v.dump(), wide('3'));
    EXPECT_EQ(qbuem::apply_patch(wide('3'), qbuem::diff(wide('3'), wide('4'))), wide('4'));
    auto fresh = qbuem::parse(d, "{}");
    fresh.merge_patch(wide('3'));
    EXPECT_EQ(fresh.dump(), wide('3'));
  });
}

TEST(Hostile, PathsThatSelectEverythingManyTimes) {
  qbuem::Document d;
  const std::string json = rep("[", 200) + rep("]", 200);
  const auto v = qbuem::parse(d, json);
  EXPECT_EQ(qbuem::query(v, "$..*..*").size(), 19701U);
  EXPECT_THROW((void)qbuem::query(v, "$..*..*..*..*"), std::runtime_error);
  EXPECT_THROW((void)qbuem::query(v, "$[?count($..*..*..*..*) > 0]"), std::runtime_error);
  EXPECT_THROW((void)qbuem::query(v, "$..[?count($..*) > 0 && count($..[?count($..*) > 0]) > 0]"), std::runtime_error);
  // A large document may be looked at as a whole.
  qbuem::Document large;
  const std::string many = "[" + list(200'000, [](size_t i) { return std::to_string(i); }) + "]";
  EXPECT_EQ(qbuem::query(qbuem::parse(large, many), "$[?@ >= 0]").size(), 200'000U);
}

// Many members take another way than few. Split into small ones a patch does the same.
TEST(Hostile, ManyMembersAreMergedLikeFew) {
  std::mt19937 random(7);
  const auto pick = [&random](size_t n) { return static_cast<size_t>(random() % n); };
  const std::vector<std::string> values = {"1", "\"x\"", "null", "{}", "{\"k\":null}", "{\"k\":2,\"l\":null}", "[1,2]", "{\"k\":{\"m\":3}}"};
  const auto key = [&] { // often the same one, also with other spellings
    static const std::vector<std::string> odd = {"a\\u0062", "ab", "\\u0061b", "a\\\\u0062", "a\\n", "a\\\\n", "", "\\\"", "\\/", "/"};
    return pick(3) == 0 ? odd[pick(odd.size())] : "k" + std::to_string(pick(40));
  };
  for (int round = 0; round < 3000; ++round) {
    const std::string text = "{" + list(pick(60), [&](size_t) { return "\"" + key() + "\":" + values[pick(values.size())]; }) + "}";
    std::vector<std::string> members(17 + pick(60));
    for (auto &m : members) m = "\"" + key() + "\":" + values[pick(values.size())];
    qbuem::Document a, b;
    auto one = qbuem::parse(a, text), many = qbuem::parse(b, text);
    if (pick(2) == 0) // edited before
      for (auto *v : {&one, &many}) {
        v->erase("ab");
        v->set("new", 1);
      }
    one.merge_patch("{" + list(members.size(), [&](size_t i) { return members[i]; }) + "}");
    for (size_t i = 0; i < members.size(); i += 5)
      many.merge_patch("{" + list(std::min<size_t>(5, members.size() - i), [&](size_t j) { return members[i + j]; }) + "}");
    ASSERT_EQ(one.dump(), many.dump()) << text;
  }
}

// The text of a key may look like an escape: "a\\\\u0062" is another member than "a\\u0062", which is "ab".
TEST(Hostile, AKeyThatLooksLikeAnEscape) {
  qbuem::Document d;
  auto v = qbuem::parse(d, R"({"a\u0062":1})");
  v.merge_patch(R"({"a\\u0062":2})");
  EXPECT_EQ(v.dump(), R"({"a\u0062":1,"a\\u0062":2})");
  v.merge_patch(R"({"a\\u0062":null})");
  EXPECT_EQ(v.dump(), R"({"a\u0062":1})");
  v.merge_patch(R"({"ab":3})");
  EXPECT_EQ(v.dump(), R"({"ab":3})");
}

TEST(Hostile, DiffOfManyMembers) {
  std::mt19937 random(8);
  for (int round = 0; round < 300; ++round) {
    const auto text = [&] {
      std::string o = "{";
      for (int i = 0; i < 80; ++i)
        if (random() % 3 != 0) o += "\"" + std::string(random() % 2 ? "k" : "\\u006b") + std::to_string(i) + "\":[" + std::to_string(random() % 3) + ",{\"x\":" + std::to_string(random() % 3) + "}],";
      return o + "\"end\":0}";
    };
    const std::string from = text(), to = text();
    qbuem::Document d;
    auto v = qbuem::parse(d, from);
    ASSERT_TRUE(v.patch(qbuem::diff(from, to)));
    ASSERT_TRUE(v.patch(R"([{"op":"test","path":"","value":)" + to + "}]")) << from << "\n" << to;
    ASSERT_EQ(qbuem::diff(v.dump(), to), "[]");
    ASSERT_EQ(qbuem::diff(from, from), "[]");
  }
}

// Four times as much may take four times as long, and not sixteen times.
TEST(Hostile, TimeGrowsWithTheSize) {
  const auto object = [](size_t n, int v) {
    return "{" + list(n, [&](size_t i) { return "\"k" + std::to_string(i * 7919 % n) + "\":" + std::to_string(v); }) + "}";
  };
  const auto took = [](auto f) {
    auto best = std::chrono::steady_clock::duration::max();
    for (int i = 0; i < 3; ++i) {
      const auto t = std::chrono::steady_clock::now();
      f();
      best = std::min(best, std::chrono::steady_clock::now() - t);
    }
    return std::chrono::duration<double, std::milli>(best).count();
  };
  const auto merge = [&](size_t n) {
    return took([a = object(n, 1), b = object(n, 2)] {
      qbuem::Document d;
      auto v = qbuem::parse(d, a);
      v.merge_patch(b);
    });
  };
  const auto diff = [&](size_t n) { return took([a = object(n, 1), b = object(n, 2)] { (void)qbuem::diff(a, b); }); };
  const auto array = [&](size_t n) {
    const std::string a = "[" + list(n, [](size_t i) { return std::to_string(i); }) + "]";
    return took([a, b = "[7," + a.substr(1)] { (void)qbuem::diff(a, b); });
  };
  EXPECT_LT(merge(16'000), 11 * merge(4000));
  EXPECT_LT(diff(16'000), 11 * diff(4000));
  EXPECT_LT(array(64'000), 11 * array(16'000));
}
