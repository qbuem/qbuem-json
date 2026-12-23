// QBUEM_JSON_RELAXED restores the input leniency of 1.16 for the whole program.
#define QBUEM_JSON_RELAXED
#include <gtest/gtest.h>
#include <qbuem_json/qbuem_json.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace relaxed_option {
struct ReproIterRec { int64_t id; std::string name; std::vector<int64_t> tags; };
QBUEM_JSON_FIELDS(ReproIterRec, id, name, tags)
struct ReproIterMap { std::map<std::string, int> m; };
QBUEM_JSON_FIELDS(ReproIterMap, m)
struct FuseStr { std::string s; std::optional<std::string> o; };
QBUEM_JSON_FIELDS(FuseStr, s, o)
} // namespace relaxed_option
using namespace relaxed_option;

TEST(RelaxedOption, EntryPointsAcceptNearJson) {
  qbuem::Document doc;
  EXPECT_EQ(qbuem::parse(doc, R"([1,2,])").dump(), "[1,2]");
  EXPECT_EQ(qbuem::read<ReproIterRec>(R"({"id":7,"tags":[1,2,],})").tags.size(), 2u);
  EXPECT_EQ(qbuem::fuse<ReproIterRec>(R"({"id":7,)").id, 7);
  EXPECT_EQ(qbuem::read_lines<std::vector<int>>("[1,]\n[2,3,]\n").size(), 2u);
}

TEST(RelaxedOption, MalformedUtf8PassesThrough) {
  const std::string bytes = "a\xC0\xAF";
  EXPECT_EQ(qbuem::write(bytes), '"' + bytes + '"');
  EXPECT_EQ(qbuem::read<std::string>(qbuem::write(bytes)), bytes);
}

TEST(RelaxedOption, JsonPathExtensions) {
  qbuem::Document doc;
  auto root = qbuem::parse(doc, R"({"content-type":"x","l":[{"a":1},{}]})");
  EXPECT_EQ(qbuem::query(root, "$.content-type").size(), 1u);
  EXPECT_EQ(qbuem::query(root, "$.l[?!!@.a]").size(), 1u);
}

// A key without a value used to dereference a null document.
TEST(RelaxedOption, MalformedKeyNoValueDoesNotDerefNullDoc) {
  // Each must decode to an empty container, not crash.
  EXPECT_EQ(qbuem::read<ReproIterRec>("{\"tags\"}").tags.size(), 0u);
  EXPECT_EQ(qbuem::read<ReproIterRec>("{\"tags\":}").tags.size(), 0u);
  EXPECT_EQ(qbuem::read<ReproIterRec>("{\"tags\":,}").tags.size(), 0u);
  EXPECT_EQ(qbuem::read<ReproIterMap>("{\"m\"}").m.size(), 0u);
  EXPECT_EQ(qbuem::read<ReproIterMap>("{\"m\":}").m.size(), 0u);
}

// Escape at the very end of the input: no read past it (ASan in CI).
TEST(RelaxedOption, NexusTrailingBackslashNoOverread) {
  const std::string a = std::string("{\"s\":\"abc") + '\\';      // ...abc\<EOF>
  const std::string b = std::string("{\"o\":\"x") + "\\\\\\";    // ...x\\\<EOF>
  EXPECT_NO_THROW({ auto r = qbuem::fuse<FuseStr>(a); (void)r; });
  EXPECT_NO_THROW({ auto r = qbuem::fuse<FuseStr>(b); (void)r; });
  // fuse_strict may legitimately throw on malformed input; we only require that
  // it does not read out of bounds (ASan/UBSan in CI enforce that).
  try { auto r = qbuem::fuse_strict<FuseStr>(a); (void)r; } catch (...) {}
  try { auto r = qbuem::fuse_strict<FuseStr>(b); (void)r; } catch (...) {}
}
