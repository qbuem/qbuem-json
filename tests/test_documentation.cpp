// What the pages in docs/ say about the library, as far as a program can check it:
// layout, sizes, limits, allocations and error messages. If one of these tests has to
// change, so does a page.
#include <qbuem_json/qbuem_json.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using qbuem::json::TapeNode;
using qbuem::json::TapeNodeType;

namespace other { // a type of someone else, with hand-written functions
class Point {
public:
  Point() = default;
  Point(double x, double y) : x_(x), y_(y) {}
  double x() const { return x_; }
  double y() const { return y_; }

private:
  double x_ = 0, y_ = 0;
};
inline void from_qbuem_json(const qbuem::Value &v, Point &p) {
  const auto a = v.as<std::array<double, 2>>();
  p = Point(a[0], a[1]);
}
inline void append_qbuem_json(std::string &out, const Point &p) {
  qbuem::write_to(out, std::array{p.x(), p.y()});
}
} // namespace other
struct Shape { std::string name; other::Point at; std::vector<other::Point> path; int z = 0; };
struct RegisteredShape { std::string name; other::Point at; std::vector<other::Point> path; int z = 0; };
QBUEM_JSON_FIELDS(RegisteredShape, name, at, path, z)

namespace {
struct Tick { uint64_t seq = 0; double bid = 0, ask = 0; int side = 0; };
struct Address { std::string city, country; };
struct Person { std::string name; Address address; };
struct Settings { int timeout_ms = 0; bool retry = false; };
struct Notice { std::string name; std::optional<std::string> text; };
struct Trade { std::string symbol; double price = 0; int qty = 0; };
struct Book { std::vector<Trade> trades; };
enum class Color { Red, Green };
QBUEM_JSON_ENUM(Color, Red, Green)
struct Paint { Color color = Color::Red; };
struct Flags { uint8_t flags = 0; };

template <typename F> std::string message(F f) {
  try {
    f();
  } catch (const std::exception &e) {
    return e.what();
  }
  return "no error";
}
template <typename T> std::string strict(const char *json) {
  return message([&] { (void)qbuem::fuse_strict<T>(json); });
}
std::string parsing(const char *json) {
  return message([&] {
    qbuem::Document doc;
    (void)qbuem::parse(doc, std::string_view(json));
  });
}
std::string nested(int depth) { return std::string(depth, '[') + std::string(depth, ']'); }
} // namespace

// theory/architecture, guide/debugging
TEST(Documentation, TapeLayout) {
  EXPECT_EQ(sizeof(TapeNode), 8u);
  EXPECT_EQ(sizeof(qbuem::Value), 16u);
  qbuem::Document doc;
  const std::string json = R"({ "a": [1, 2, 3], "b": true })";
  (void)qbuem::parse(doc, json);
  const auto &tape = doc.state()->tape;
  ASSERT_EQ(tape.size(), 10u);
  EXPECT_EQ(tape.base[2].type(), TapeNodeType::ArrayStart);
  EXPECT_EQ(tape.base[2].length(), 5u); // itself, three numbers, its end: tape[2 + 5] is "b"
  EXPECT_EQ(json.substr(tape.base[7].offset, tape.base[7].length()), "b");
  EXPECT_EQ(tape.base[0].length(), 10u);
  EXPECT_EQ(tape.base[2].meta >> 28, 7u);
}

// theory/architecture: "a Value keeps its document alive"
TEST(Documentation, ValueOwnsTheDocument) {
  const std::string json = R"({"user":{"name":"Alice"}})";
  qbuem::Value user;
  {
    qbuem::Document doc;
    user = qbuem::parse(doc, json)["user"];
  }
  EXPECT_EQ(user["name"].as<std::string>(), "Alice");
  qbuem::Document doc, other;
  auto root = qbuem::parse(doc, json);
  other = std::move(doc);
  EXPECT_EQ(root["user"]["name"].as<std::string>(), "Alice");
}

TEST(Documentation, NestingLimit) {
  qbuem::Document doc;
  const std::string deep = nested(1024), deeper = nested(1025);
  EXPECT_TRUE(qbuem::parse(doc, deep).is_valid());
  EXPECT_THROW((void)qbuem::parse(doc, deeper), qbuem::parse_error);
  const std::string skip = R"({"seq":1,"other":)" + deeper + "}";
  EXPECT_THROW((void)qbuem::read<Tick>(skip), qbuem::parse_error);
  EXPECT_THROW((void)qbuem::fuse<Tick>(skip), qbuem::parse_error);
}

// guide/low-latency-patterns, theory/zero-allocation
TEST(Documentation, Reserve) {
  qbuem::Document doc;
  doc.reserve(1000);
  const TapeNode *memory = doc.state()->tape.base;
  ASSERT_NE(memory, nullptr);
  const std::string json = R"({"a":[1,2]})";
  auto root = qbuem::parse(doc, json);
  EXPECT_EQ(doc.state()->tape.base, memory);
  doc.reserve(10);
  EXPECT_EQ(doc.state()->tape.base, memory);
  doc.reserve(100000); // keeps what is parsed
  EXPECT_EQ(root.dump(), json);
  EXPECT_EQ(root["a"].size(), 2u);
  root["a"].push_back(3);
  EXPECT_EQ(root.dump(), R"({"a":[1,2,3]})");
}

TEST(Documentation, Literals) {
  EXPECT_EQ(qbuem::write("hello"), R"("hello")");
  EXPECT_EQ(qbuem::write(std::tuple{1, "x", true}), R"([1,"x",true])");
  EXPECT_EQ(qbuem::write(std::pair{"key", 99}), R"(["key",99])");
  const char full[3] = {'a', 'b', 'c'}; // no '\0'
  EXPECT_EQ(qbuem::write(full), R"("abc")");
  qbuem::Document doc;
  auto root = qbuem::parse(doc, R"({"city":"Seoul","n":1})");
  EXPECT_EQ(root.get("city").value_or("Unknown"), "Seoul");
  EXPECT_EQ(root.get("zip").value_or("Unknown"), "Unknown");
  EXPECT_EQ(root.get("n").value_or("Unknown"), "Unknown");
}

// guide/debugging, guide/errors, the error explorer
TEST(Documentation, ParseMessages) {
  EXPECT_EQ(parsing("{ \"a\": 1, \"b\": 2, }"),
            "RFC 8259 violation at line 1 column 18 (byte offset 17): trailing comma in object");
  EXPECT_EQ(parsing("[1, 2,]"),
            "RFC 8259 violation at line 1 column 6 (byte offset 5): trailing comma in array");
  EXPECT_EQ(parsing("[1, 2,"),
            "RFC 8259 violation at line 1 column 7 (byte offset 6): unexpected end of input");
}

// guide/nexus-diagnostics
TEST(Documentation, StrictMessages) {
  EXPECT_EQ(strict<Settings>("[1]"), "Nexus: expected object, got array at byte offset 0");
  EXPECT_EQ(strict<Settings>(""), "Nexus: expected object, got end-of-input at byte offset 0");
  EXPECT_EQ(strict<Settings>(R"({"timeout_ms": "500", "retry": true})"),
            "Nexus: expected number, got string at byte offset 15");
  EXPECT_EQ(strict<Settings>(R"({"timeout_ms": 5, "retry": 1})"),
            "Nexus: expected boolean, got number at byte offset 27");
  EXPECT_EQ(strict<Settings>(R"({"timeout_ms": 1.5})"),
            "Nexus: expected integer, got number at byte offset 15");
  EXPECT_EQ(strict<Person>(R"({"name": "Alice", "address": ["NYC", "US"]})"),
            "Nexus: expected object, got array at byte offset 29");
  EXPECT_EQ(strict<Notice>(R"({"name": "Launch", "text": 42})"),
            "Nexus: expected string, got number at byte offset 27");
  EXPECT_EQ(strict<Notice>(R"({"name": "Launch", "text": null})"), "no error");
  EXPECT_EQ(strict<Book>(R"({"trades": [{"symbol": "AAPL", "price": "bad", "qty": 10}]})"),
            "Nexus: expected number, got string at byte offset 40");
  EXPECT_EQ(strict<Flags>(R"({"flags": 9999})"),
            "Nexus: expected integer that fits the field, got number at byte offset 10");
  EXPECT_EQ(strict<Paint>(R"({"color": "Blue"})"),
            "Nexus: expected known enum name, got string at byte offset 10");
  // Without strict the field is left alone.
  EXPECT_EQ(qbuem::fuse<Flags>(R"({"flags": 9999})").flags, 0);
}

// guide/serialization: dump(buffer) replaces, write_to(buffer) appends
TEST(Documentation, Buffers) {
  qbuem::Document doc;
  std::string out = "x";
  qbuem::parse(doc, "[1, 2]").dump(out);
  EXPECT_EQ(out, "[1,2]");
  qbuem::write_to(out, 3);
  EXPECT_EQ(out, "[1,2]3");
}

// theory/nexus-fusion: the table of the three readers
TEST(Documentation, TypedReaders) {
  using S = Settings;
  const std::string text = R"({"timeout_ms":"5"})", large = R"({"timeout_ms":99999999999})",
                    twice = R"({"timeout_ms":1,"timeout_ms":2})";
  EXPECT_THROW((void)qbuem::read<S>(text), std::runtime_error);
  EXPECT_EQ(qbuem::fuse<S>(text).timeout_ms, 0);
  EXPECT_THROW((void)qbuem::fuse_strict<S>(text), std::runtime_error);
  EXPECT_THROW((void)qbuem::read<S>(large), std::runtime_error);
  EXPECT_EQ(qbuem::fuse<S>(large).timeout_ms, 0);
  EXPECT_THROW((void)qbuem::fuse_strict<S>(large), std::runtime_error);
  EXPECT_EQ(qbuem::read<S>(twice).timeout_ms, 1);
  EXPECT_EQ(qbuem::fuse<S>(twice).timeout_ms, 2);
  EXPECT_EQ(qbuem::fuse_strict<S>(twice).timeout_ms, 2);
  EXPECT_EQ(qbuem::read<S>(R"({"timeout_ms":1.5})").timeout_ms, 1); // cut off, as in C++
}

TEST(Documentation, Numbers) {
  EXPECT_EQ(qbuem::write(3.0), "3");
  EXPECT_EQ(qbuem::write(-0.0), "-0");
  EXPECT_EQ(qbuem::write(NAN), "null");
  EXPECT_EQ(qbuem::canonicalize(R"({"x":1.50,"y":1e2,"z":-0.0,"e":1e21})"),
            R"({"e":1e+21,"x":1.5,"y":100,"z":0})");
}

// guide/mapping: hand-written functions for the types of others
TEST(Documentation, CustomTypes) {
  const std::string json = R"({"name":"s","at":[1.5,2],"path":[[3,4],[5,6]],"z":7})";
  EXPECT_EQ(qbuem::write(qbuem::read<Shape>(json)), json);
  EXPECT_EQ(qbuem::write(qbuem::fuse<Shape>(json)), json);
  EXPECT_EQ(qbuem::write(qbuem::fuse_strict<Shape>(json)), json);
  EXPECT_EQ(qbuem::write(qbuem::read<RegisteredShape>(json)), json);
  EXPECT_EQ(qbuem::write(qbuem::fuse<RegisteredShape>(json)), json);
  EXPECT_THROW((void)qbuem::fuse<Shape>(R"({"at":"no"})"), std::runtime_error);
}
