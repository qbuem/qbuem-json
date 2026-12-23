// Changing a parsed document.
#include "edit_model.hpp"

#include <gtest/gtest.h>

#include <array>
#include <map>
#include <random>
#include <set>
#include <sstream>

using namespace qbuem;

namespace {
struct Item {
  std::string sku;
  int qty = 0;
};
} // namespace

TEST(Editing, RandomEditsAgreeWithAPlainTree) {
  for (uint32_t seed = 0; seed < 3000 && !::testing::Test::HasFailure(); ++seed) {
    std::mt19937 rng(seed);
    auto next = [&](uint32_t n) { return static_cast<uint32_t>(rng() % n); };
    auto fail = [&](const char *what) { ADD_FAILURE() << "seed " << seed << ": " << what; };
    edit_model::Run(next, fail).run(12);
  }
}

// ── dump(buffer) ────────────────────────────────────────────────────────────

// It keeps the size of the last output, which must not survive another parse().
TEST(Editing, DumpToABufferAfterParsingSomethingLonger) {
  Document doc;
  const std::string small = R"({"a":1})";
  std::string big = "[";
  for (int i = 0; i < 2000; ++i) big += "\"abcdefgh\",";
  big += "1]";
  std::string out;
  parse(doc, small).dump(out);
  EXPECT_EQ(out, small);
  std::string fresh;
  parse(doc, big).dump(fresh);
  EXPECT_EQ(fresh, big);
  size_t used = 0;
  std::string partial;
  json::parse_partial(doc, small, &used).dump(partial);
  json::parse_partial(doc, big, &used).dump(partial);
  EXPECT_EQ(partial, big);
}

// The second dump() writes into a buffer of just the right size.
TEST(Editing, DumpAgainWhenTheSourceHasMoreSpaceThanTheOutput) {
  for (size_t spaces = 0; spaces < 40; ++spaces) {
    const std::string body(50, 'x');
    const std::string text = "[\"" + body + "\",\"b\"" + std::string(spaces, ' ') + "]";
    Document doc;
    const Value root = parse(doc, text);
    std::string one, two;
    root.dump(one);
    root.dump(two);
    EXPECT_EQ(two, "[\"" + body + "\",\"b\"]");
  }
}

// ── What used to give a wrong result ────────────────────────────────────────

TEST(Editing, ReplacingAnObjectByANumber) {
  Document doc;
  Value root = parse(doc, R"({"a":{"q":1},"b":2})");
  root["a"] = 7;
  EXPECT_EQ(root.dump(), R"({"a":7,"b":2})");
  root["a"].unset();
  EXPECT_EQ(root.dump(), R"({"a":{"q":1},"b":2})");
}

TEST(Editing, InsideWhatWasInserted) {
  Document doc;
  Value root = parse(doc, "{}");
  root.insert_json("a", R"({"x":1,"list":[]})");
  root["a"]["x"] = 5;
  root["a"]["list"].push_back("deep");
  EXPECT_EQ(root.dump(), R"({"a":{"x":5,"list":["deep"]}})");
  EXPECT_EQ(root.get("a")["x"].value_or(0), 5);
}

TEST(Editing, LoopSeesWhatWasPushed) {
  Document doc;
  Value root = parse(doc, "[1,2,3]");
  EXPECT_TRUE(root.erase(0));
  root.insert(1, "x");
  root.push_back(9);
  std::string seen;
  for (const Value &v : root.elements()) seen += v.dump() + " ";
  EXPECT_EQ(seen, "2 \"x\" 3 9 ");
  EXPECT_EQ(root[1].as<std::string>(), "x");
  EXPECT_TRUE(root.erase(3));
  EXPECT_EQ(root.dump(), R"([2,"x",3])");
}

TEST(Editing, EraseInALoop) {
  for (bool listed : {false, true}) {
    Document doc;
    Value root = parse(doc, R"({"a":1,"b":2,"c":3,"d":4})");
    if (listed) root.insert("e", 5);
    for (const auto &[k, v] : root.items())
      if (v.as<int>() % 2 == 0) root.erase(k);
    EXPECT_EQ(root.dump(), listed ? R"({"a":1,"c":3,"e":5})" : R"({"a":1,"c":3})");
  }
}

TEST(Editing, AValueOutlivesWhatItCameFrom) {
  Value kept;
  {
    Document doc;
    Value root = parse(doc, "{}");
    root.insert("text", "long enough to need memory of its own");
    kept = root["text"];
    root.erase("text");
  }
  EXPECT_EQ(kept.as<std::string>(), "long enough to need memory of its own");
}

// ── Any type goes in and comes out ──────────────────────────────────────────

TEST(Editing, StructsAndContainers) {
  Document doc;
  Value root = parse(doc, R"({"first":{"sku":"a","qty":2},"n":1})");
  Item item = root["first"].as<Item>();
  EXPECT_EQ(item.sku, "a");
  EXPECT_EQ(read<Item>(root["first"]).qty, 2);
  EXPECT_FALSE(root["n"].try_as<std::vector<int>>().has_value() &&
               !root["n"].try_as<std::vector<int>>()->empty());
  item.qty = 3;
  root["first"] = item;
  root["n"] = std::vector<int>{1, 2};
  root.set("n", std::map<std::string, int>{{"k", 1}});
  root.set("new", item);
  root["new"]["qty"] = 4;
  EXPECT_EQ(root.dump(), R"({"first":{"sku":"a","qty":3},"n":{"k":1},"new":{"sku":"a","qty":4}})");
}

TEST(Editing, SetLeavesOneMemberWithTheKey) {
  Document doc;
  Value root = parse(doc, R"({"a":1,"b":2,"a":3})");
  root.set("a", "x");
  root.set("c", nullptr);
  EXPECT_EQ(root.dump(), R"({"a":"x","b":2,"c":null})");
}

TEST(Editing, CompareAndPrint) {
  Document doc;
  const Value root = parse(doc, R"({"s":"a\nb","n":1,"d":1.5,"b":true,"z":null,"big":300})");
  EXPECT_TRUE(root["s"] == "a\nb" && std::string("a\nb") == root["s"]);
  EXPECT_TRUE(root["n"] == 1 && root["n"] == 1.0 && root["d"] == 1.5 && root["b"] == true);
  EXPECT_TRUE(root["z"] == nullptr && root["n"] != "1" && root["s"] != 1 && root["b"] != 1);
  EXPECT_FALSE(root["big"] == static_cast<unsigned char>(44)); // no wrap-around
  EXPECT_FALSE(root["none"] == nullptr);                       // missing is not null
  EXPECT_FALSE(root["none"] == 0);
  EXPECT_TRUE(root["none"] == root["none"] && root["none"] != root["z"]);
  const std::string other = R"({"n":1, "x":{"p":1,"q":[]}})", same = R"({"x":{"q":[],"p":1},"n":1})";
  EXPECT_TRUE(parse(other) == parse(same));
  std::ostringstream os;
  os << root["n"] << root["s"] << root["none"];
  EXPECT_EQ(os.str(), "1\"a\\nb\"null");
}

TEST(Editing, ParseWithoutADocument) {
  static constexpr const char *kText = R"({"a":[1,2]})";
  Value list;
  { list = parse(kText)["a"]; }
  EXPECT_EQ(list.size(), 2u);
}

// ── Errors ──────────────────────────────────────────────────────────────────

TEST(Editing, WrongTypeSaysWhere) {
  Document doc;
  const Value root = parse(doc, "{\"a\":1,\n \"b\":\"text\"}");
  try {
    (void)root["b"].as<int>();
    FAIL();
  } catch (const std::runtime_error &e) {
    EXPECT_STREQ(e.what(), "qbuem::Value::as<integral>: not an integer "
                           "(found string at line 2, column 6)");
  }
}

#ifndef QBUEM_JSON_RELAXED
TEST(Editing, AnEditThatWouldBeLostIsAnError) {
  Document doc;
  Value root = parse(doc, R"({"a":[1],"o":{}})");
  EXPECT_THROW(root["typo"] = 1, std::runtime_error);
  EXPECT_THROW(root["a"].insert("k", 1), std::runtime_error);
  EXPECT_THROW(root["o"].push_back(1), std::runtime_error);
  EXPECT_THROW(root["a"].insert(5, 1), std::runtime_error);
  Value gone = root["o"];
  root.erase("o");
  EXPECT_THROW(gone.set(1), std::runtime_error);
  EXPECT_THROW(gone.insert("k", 1), std::runtime_error);
  EXPECT_THROW(root.insert_json("k", "{\"x\":}"), parse_error);
  EXPECT_THROW(root["a"].push_back_json("1,2"), parse_error);
  EXPECT_THROW(root.set_json("a", ""), parse_error);
  EXPECT_EQ(root.dump(), R"({"a":[1]})");
}
#endif

// ── Patches ─────────────────────────────────────────────────────────────────

TEST(Editing, PatchAgreesWithApplyPatch) {
  const std::string text = R"({"a":{"b":[1,2,3]},"c":"x","d/e":{"~":1}})";
  const std::pair<const char *, bool> cases[] = {
      {R"([{"op":"add","path":"/n","value":{}},{"op":"add","path":"/n/m","value":1}])", true},
      {R"([{"op":"replace","path":"/a","value":{"b":2}},{"op":"replace","path":"/a/b","value":3}])", true},
      {R"([{"op":"remove","path":"/a/b/0"},{"op":"add","path":"/a/b/1","value":9}])", true},
      {R"([{"op":"add","path":"/a/b/3","value":9},{"op":"remove","path":"/a/b/3"}])", true},
      {R"([{"op":"add","path":"/a/b/4","value":9}])", false},
      {R"([{"op":"add","path":"/a/b/01","value":9}])", false},
      {R"([{"op":"add","path":"/a/b/1x","value":9}])", false},
      {R"([{"op":"move","from":"/a/b","path":"/a/z"},{"op":"copy","from":"/a/z/1","path":"/c"}])", true},
      {R"([{"op":"replace","path":"/d~1e/~0","value":[]},{"op":"add","path":"/d~1e/~0/-","value":1}])", true},
      {R"([{"op":"test","path":"/a","value":{"b":[1.0,2,3]}}])", true},
      {R"([{"op":"replace","path":"","value":[1]},{"op":"add","path":"/0","value":0}])", true},
      {R"([{"op":"remove","path":"/c"},{"op":"remove","path":"/c"}])", false},
      {R"([{"op":"add","value":1}])", false},
      {R"([{"op":"nonsense","path":"/a"}])", false},
  };
  for (const auto &[patch, ok] : cases) {
    Document doc;
    Value root = parse(doc, text);
    EXPECT_EQ(root.patch(patch), ok) << patch;
    if (!ok) {
      EXPECT_EQ(root.dump(), text) << patch;
    }
    try {
      const std::string expected = apply_patch(text, patch);
      Document other;
      EXPECT_TRUE(ok && root == parse(other, expected)) << patch << "\n" << root << "\n" << expected;
    } catch (const std::runtime_error &e) {
      EXPECT_FALSE(ok) << patch << " " << e.what();
    }
  }
}

TEST(Editing, FailedPatchUndoesEditsInsideInsertedValues) {
  Document doc;
  Value root = parse(doc, "{}");
  root.insert_json("a", R"({"n":1})");
  root.insert_json("b", R"({"n":1})");
  root["a"]["n"] = 2;
  EXPECT_FALSE(root.patch(R"([{"op":"replace","path":"/a/n","value":3},
                              {"op":"replace","path":"/b/n","value":3},
                              {"op":"test","path":"/a/n","value":0}])"));
  EXPECT_EQ(root.dump(), R"({"a":{"n":2},"b":{"n":1}})");
  EXPECT_EQ(root["b"]["n"].as<int>(), 1);
}

// The examples of RFC 7396, appendix A.
TEST(Editing, MergePatchExamplesOfTheRfc) {
  const char *const cases[][3] = {
      {R"({"a":"b"})", R"({"a":"c"})", R"({"a":"c"})"},
      {R"({"a":"b"})", R"({"b":"c"})", R"({"a":"b","b":"c"})"},
      {R"({"a":"b"})", R"({"a":null})", R"({})"},
      {R"({"a":"b","b":"c"})", R"({"a":null})", R"({"b":"c"})"},
      {R"({"a":["b"]})", R"({"a":"c"})", R"({"a":"c"})"},
      {R"({"a":"c"})", R"({"a":["b"]})", R"({"a":["b"]})"},
      {R"({"a":{"b":"c"}})", R"({"a":{"b":"d","c":null}})", R"({"a":{"b":"d"}})"},
      {R"({"a":[{"b":"c"}]})", R"({"a":[1]})", R"({"a":[1]})"},
      {R"(["a","b"])", R"(["c","d"])", R"(["c","d"])"},
      {R"({"a":"b"})", R"(["c"])", R"(["c"])"},
      {R"({"a":"foo"})", "null", "null"},
      {R"({"a":"foo"})", R"("bar")", R"("bar")"},
      {R"({"e":null})", R"({"a":1})", R"({"e":null,"a":1})"},
      {R"([1,2])", R"({"a":"b","c":null})", R"({"a":"b"})"},
      {R"({})", R"({"a":{"bb":{"ccc":null}}})", R"({"a":{"bb":{}}})"},
  };
  for (const auto &[target, patch, expected] : cases) {
    Document doc;
    Value root = parse(doc, target);
    root.merge_patch(patch);
    EXPECT_EQ(root.dump(), expected) << target << " + " << patch;
  }
}

// ── Typed reading ───────────────────────────────────────────────────────────

namespace {
struct Order {
  int id = 0;
  std::vector<Item> items;
  std::map<std::string, Item> named;
};
} // namespace

#ifndef QBUEM_JSON_RELAXED
// Used to give an empty Order.
TEST(TypedReading, JsonOfTheWrongShapeIsAnError) {
  for (const char *text : {"5", "[1]", "\"x\"", "null", R"({"items":5})", R"({"items":{}})",
                           R"({"named":[]})", R"({"items":[3]})", R"({"items":[null]})"})
    EXPECT_THROW((void)read<Order>(text), std::runtime_error) << text;
  EXPECT_THROW((void)read<std::vector<int>>("{}"), std::runtime_error);
  EXPECT_THROW((void)read<std::set<int>>("1"), std::runtime_error);
  EXPECT_THROW((void)(read<std::array<int, 2>>("{}")), std::runtime_error);
  EXPECT_THROW((void)(read<std::pair<int, int>>("{}")), std::runtime_error);
  EXPECT_EQ(read<Order>(R"({"items":null,"id":1})").id, 1); // null: the member keeps its default
}
#endif

TEST(TypedReading, StrictReachesIntoListsAndMaps) {
  const char *good = R"({"id":1,"items":[{"sku":"a","qty":1}],"named":{"x":{"sku":"b","qty":2}}})";
  EXPECT_EQ(read_strict<Order>(good).named.at("x").qty, 2);
  EXPECT_THROW((void)read_strict<Order>(R"({"id":1,"items":[{"sku":"a"}],"named":{}})"), parse_error);
  EXPECT_THROW((void)read_strict<Order>(R"({"id":1,"items":[],"named":{"x":{"qty":2}}})"), parse_error);
}

TEST(TypedReading, EqualityOfNumbersBeyondInt64) {
  EXPECT_TRUE(parse("[18446744073709551615]") == parse("[18446744073709551615]"));
  EXPECT_FALSE(parse("[18446744073709551615]") == parse("[18446744073709551614]"));
}
