#include <qbuem_json/qbuem_json.hpp>
#include <gtest/gtest.h>
#include <string>

using namespace qbuem;

// Changing a value that is not there: an error, or ignored with QBUEM_JSON_RELAXED.
#ifdef QBUEM_JSON_RELAXED
#define EXPECT_REFUSED(edit) EXPECT_NO_THROW(edit)
#else
#define EXPECT_REFUSED(edit) EXPECT_THROW(edit, std::runtime_error)
#endif

// ── Issue #61: Segfault when assigning via operator[] on a missing key ─────────
//
// Root cause: set() / operator= dereferenced doc_ without checking for null.
// operator[] returns Value{} (doc_=nullptr) on a miss; the subsequent
// assignment then caused a null-pointer dereference (segfault).

// Assigning string to a missing key must not crash and changes nothing.
TEST(Mutations, AssignToMissingKeyNoSideEffect) {
  Document doc;
  auto root = parse(doc, R"({"a":1})");

  // "missing" key returns an invalid Value (doc_=nullptr)
  Value missing = root["missing"];
  EXPECT_FALSE(missing.is_valid());

  // Any of these must NOT crash (was segfaulting before the fix)
  EXPECT_REFUSED(missing = "some_value");
  EXPECT_REFUSED(missing = 42);
  EXPECT_REFUSED(missing = 3.14);
  EXPECT_REFUSED(missing = true);
  EXPECT_REFUSED(missing = nullptr);

  // The original object must be unchanged
  EXPECT_EQ(root["a"].as<int>(), 1);
  EXPECT_EQ(root.dump(), R"({"a":1})");
}

// Chained subscript on missing key must not crash on assignment.
TEST(Mutations, ChainedMissingKeyAssignNoSideEffect) {
  Document doc;
  auto root = parse(doc, R"({"a":{"b":2}})");

  // Both single and multi-level missing access + assignment must be safe.
  EXPECT_REFUSED(root["x"] = "hello");
  EXPECT_REFUSED(root["a"]["z"] = 99);

  // Original data untouched
  EXPECT_EQ(root["a"]["b"].as<int>(), 2);
  EXPECT_EQ(root.dump(), R"({"a":{"b":2}})");
}

// set() on an invalid Value (doc_=nullptr) changes nothing.
TEST(Mutations, SetOnInvalidValueIsNoOp) {
  Value invalid;  // default-constructed: doc_=nullptr
  EXPECT_FALSE(invalid.is_valid());

  // None of these should crash
  EXPECT_REFUSED(invalid.set(nullptr));
  EXPECT_REFUSED(invalid.set(true));
  EXPECT_REFUSED(invalid.set(false));
  EXPECT_REFUSED(invalid.set(42));
  EXPECT_REFUSED(invalid.set(3.14));
  EXPECT_REFUSED(invalid.set(std::string_view("hello")));
  EXPECT_REFUSED(invalid.set(std::string("world")));
  EXPECT_REFUSED(invalid.set("literal"));
  invalid.unset();  // also guarded
}

// operator= on an invalid Value (doc_=nullptr) changes nothing.
TEST(Mutations, AssignToDefaultConstructedValueIsNoOp) {
  Value v;
  EXPECT_FALSE(v.is_valid());

  EXPECT_REFUSED(v = nullptr);
  EXPECT_REFUSED(v = true);
  EXPECT_REFUSED(v = 0);
  EXPECT_REFUSED(v = 1.0);
  EXPECT_REFUSED(v = "text");
  EXPECT_REFUSED(v = std::string("str"));
  EXPECT_REFUSED(v = std::string_view("sv"));

  EXPECT_FALSE(v.is_valid());
}

// Valid mutations on an existing key must still work correctly.
TEST(Mutations, SetOnValidKeyMutatesCorrectly) {
  Document doc;
  auto root = parse(doc, R"({"x":0,"s":"old","flag":false})");

  root["x"].set(99);
  root["s"].set(std::string_view("new"));
  root["flag"].set(true);

  EXPECT_EQ(root["x"].as<int>(), 99);
  EXPECT_EQ(root["s"].as<std::string>(), "new");
  EXPECT_TRUE(root["flag"].as<bool>());
}

// operator[] on a missing array index must not crash on assignment.
TEST(Mutations, AssignToMissingArrayIndexNoSideEffect) {
  Document doc;
  auto root = parse(doc, R"([1,2,3])");

  Value out_of_range = root[99];
  EXPECT_FALSE(out_of_range.is_valid());

  EXPECT_REFUSED(out_of_range = "oob");
  EXPECT_REFUSED(out_of_range = 0);

  // Array unchanged
  EXPECT_EQ(root[0].as<int>(), 1);
  EXPECT_EQ(root[1].as<int>(), 2);
  EXPECT_EQ(root[2].as<int>(), 3);
  EXPECT_EQ(root.dump(), "[1,2,3]");
}

// unset() on an invalid Value changes nothing.
TEST(Mutations, UnsetOnInvalidValueIsNoOp) {
  Value v;
  EXPECT_FALSE(v.is_valid());
  v.unset();  // must not crash
}

// Verify that a valid mutation followed by unset() restores the original.
TEST(Mutations, UnsetRestoresOriginalValue) {
  Document doc;
  auto root = parse(doc, R"({"n":10})");

  root["n"].set(999);
  EXPECT_EQ(root["n"].as<int>(), 999);

  root["n"].unset();
  EXPECT_EQ(root["n"].as<int>(), 10);
}

// ── Keys and strings with escapes ─────────────────────────────────────────────

TEST(EscapedText, KeysAreFoundByTheirMeaning) { // RFC 8259 section 8.3
  qbuem::Document doc;
  auto root = qbuem::parse(doc, R"({"b":0,"\u0061":1,"x\ty":{"z":2},"a\/b":[7]})");
  EXPECT_EQ(root["a"].as<int>(), 1);
  EXPECT_TRUE(root.contains("a"));
  EXPECT_EQ(root.find("a")->as<int>(), 1);
  EXPECT_EQ(root["x\ty"]["z"].as<int>(), 2);
  EXPECT_EQ(root.at("/a~1b/0").as<int>(), 7);
  EXPECT_EQ(root.value("a", 5), 1);
  EXPECT_FALSE(root["nope"].is_valid());
  EXPECT_FALSE(root.contains("\\u0061x"));
  for (const auto &[k, v] : root.items()) EXPECT_TRUE(root.contains(k)); // as written
}

TEST(EscapedText, StringsAreDecoded) {
  qbuem::Document doc;
  auto root = qbuem::parse(doc, R"({"q":"say \"hi\"\n\u00e9"})");
  const std::string want = "say \"hi\"\n\xc3\xa9";
  EXPECT_EQ(root["q"].as<std::string>(), want);
  const std::string implicit = root["q"]; // std::string(root["q"]) takes the string_view
  EXPECT_EQ(implicit, want);
  EXPECT_EQ(root["q"] | "none", want);
  EXPECT_EQ(root.value("q", std::string("none")), want);
  EXPECT_EQ(root["q"].as<std::string_view>(), R"(say \"hi\"\n\u00e9)");
  root["q"] = std::string("back\\n"); // a backslash and an n, not a line break
  std::string buffer;
  EXPECT_EQ(root["q"].as<std::string>(), "back\\n");
  EXPECT_EQ(root["q"].decoded(), "back\\n");
  EXPECT_EQ(root["q"].decoded(buffer), "back\\n");
}

TEST(EscapedText, InsertedKeysAreEscaped) {
  qbuem::Document doc, again;
  auto root = qbuem::parse(doc, R"({"a":1})");
  const std::string key = "t\"k\\\n";
  root.insert(key, 5);
  EXPECT_EQ(root[key].as<int>(), 5);
  const std::string text = root.dump();
  auto back = qbuem::parse(again, text);
  EXPECT_EQ(back[key].as<int>(), 5);
  EXPECT_TRUE(root.erase(key));
  EXPECT_FALSE(root.erase(key));
  EXPECT_EQ(root.dump(), R"({"a":1})");
}

TEST(EscapedText, PatchPathsAndMergePatch) {
  qbuem::Document doc;
  auto root = qbuem::parse(doc, R"({"a/b":1,"c":2,"m~n":3})");
  EXPECT_TRUE(root.patch(R"([{"op":"replace","path":"/a~1b","value":9},
      {"op":"copy","from":"/a~1b","path":"/c"},{"op":"remove","path":"/m~0n"},
      {"op":"add","path":"/z","value":1},{"op":"remove","path":"/z"}])"));
  EXPECT_EQ(root.dump(), R"({"a/b":9,"c":9})");

  qbuem::Document other;
  auto target = qbuem::parse(other, R"({"\u0061":1,"o":{"x":1}})");
  target.merge_patch(R"({"a":null,"new":{"k":null,"v":{"w":null}},"o":{"y":2}})");
  target.merge_patch(R"({"new":{"t":3}})"); // an object that was inserted before
  EXPECT_EQ(target.dump(), R"({"o":{"x":1,"y":2},"new":{"v":{},"t":3}})");
}
