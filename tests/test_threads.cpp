// What may be done from several threads at once: anything with documents of one's own, and
// reading one shared document. Meant for ThreadSanitizer; without it, it checks the results.
#include <gtest/gtest.h>
#include <qbuem_json/qbuem_json.hpp>
#include <atomic>
#include <map>
#include <optional>
#include <string>
#include <thread>
#include <vector>

struct TLine { std::string name; int qty = 0; double price = 0; };
struct TOrder { int64_t id = 0; std::vector<TLine> lines; std::map<std::string, int> tags; std::optional<std::string> note; };
struct TReg { int64_t id = 0; std::vector<TLine> lines; };
QBUEM_JSON_FIELDS(TReg, id, lines)

namespace {
constexpr int kThreads = 8;

// Runs f(thread) in all threads, which start together; f returns the number of errors.
template <class F> int together(F f) {
  std::atomic<int> ready{0}, errors{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t)
    threads.emplace_back([&, t] {
      ready.fetch_add(1);
      while (ready.load() < kThreads) std::this_thread::yield();
      errors.fetch_add(f(t));
    });
  for (auto &t : threads) t.join();
  return errors.load();
}

TOrder make(int id) {
  TOrder o{id, {}, {{"a", id}, {"b", 2}}, "caf\xC3\xA9 \"x\"\n"};
  for (int i = 0; i < 20; ++i) o.lines.push_back({"item " + std::to_string(i), i, i * 0.1});
  return o;
}

// Everything that reads a document, as one string.
std::string read_all(const qbuem::Value &root) {
  std::string reused, out = root.dump() + root.dump(2);
  for (int i = 0; i < 2; ++i) root.dump(reused); // remembers the size
  out += reused;
  for (const auto &[k, v] : root.items()) out.append(k).append(v.dump());
  for (const auto &e : root["lines"].elements()) out += e["name"].as<std::string>() + std::to_string(e["qty"].as<int>());
  out += std::to_string(root["id"].as<int>()) + root.value("note", "none") + (root.get("missing") | "default");
  out += std::to_string(root.contains("nothing")) + root.at("/lines/3/name").as<std::string>();
  if (root.contains("new")) out += root["new"]["deep"].as<std::string>() + root["text"].as<std::string>();
  out += std::to_string(qbuem::query(root, "$.lines[?@.qty > 3].name").size());
  const qbuem::Value copy = root;
  return out + std::to_string(copy.size());
}
} // namespace

TEST(Threads, DocumentsOfTheirOwn) {
  EXPECT_EQ(together([](int t) {
    int errors = 0;
    for (int i = 0; i < 40; ++i) {
      const TOrder o = make(t * 1000 + i);
      const std::string j = qbuem::write(o);
      errors += qbuem::write(qbuem::read<TOrder>(j)) != j;
      errors += qbuem::write(qbuem::fuse<TOrder>(j)) != j;
      errors += qbuem::write(qbuem::cbor::decode<TOrder>(qbuem::cbor::encode(o))) != j;
      errors += qbuem::fuse_strict<TReg>(qbuem::write(TReg{o.id, o.lines})).id != o.id;
      qbuem::Document doc;
      auto root = qbuem::parse(doc, j);
      errors += root.dump() != j;
      root["id"] = 7;
      root.insert("extra", t);
      errors += root["extra"].as<int>() != t;
      errors += qbuem::query(root, "$.lines[?@.qty > 3].name").size() != 16;
      try {
        (void)qbuem::read<TOrder>("{\"id\":[}");
        ++errors;
      } catch (const std::exception &) {
      }
    }
    return errors;
  }), 0);
}

TEST(Threads, ReadingOneDocument) {
  const std::string j = qbuem::write(make(5));
  for (int round = 0; round < 10; ++round) { // the first reads are the interesting ones
    qbuem::Document doc, other;
    const qbuem::Value root = qbuem::parse(doc, j);
    const std::string expected = read_all(qbuem::parse(other, j));
    EXPECT_EQ(together([&](int) {
      int errors = 0;
      for (int i = 0; i < 5; ++i) errors += read_all(root) != expected;
      return errors;
    }), 0);
  }
}

TEST(Threads, ReadingOneDocumentThatWasEditedBefore) {
  const std::string j = qbuem::write(make(5));
  auto edit = [](qbuem::Value root) {
    root["id"] = 6;
    root.insert_json("new", R"({"deep":"one\ntwo"})");
    root.insert("text", std::string("inserted"));
    root.erase("tags");
  };
  for (int round = 0; round < 10; ++round) {
    qbuem::Document doc, other;
    const qbuem::Value root = qbuem::parse(doc, j);
    qbuem::Value reference = qbuem::parse(other, j);
    edit(root);
    edit(reference);
    const std::string expected = read_all(reference);
    EXPECT_EQ(together([&](int) {
      int errors = 0;
      for (int i = 0; i < 5; ++i) errors += read_all(root) != expected;
      return errors;
    }), 0);
  }
}

TEST(Threads, ReadingAfterShare) {
  const std::string j = qbuem::write(make(5));
  for (int edited = 0; edited < 2; ++edited)
    for (int round = 0; round < 5; ++round) {
      qbuem::Document doc, other;
      qbuem::Value root = qbuem::parse(doc, j), reference = qbuem::parse(other, j);
      if (edited)
        for (qbuem::Value v : {root, reference}) {
          v.insert_json("new", R"({"deep":"one\ntwo"})");
          v.insert("text", std::string("inserted"));
        }
      const std::string expected = read_all(reference);
      doc.share();
      const int references = doc.state()->ref_count.load();
      EXPECT_EQ(together([&](int) {
        int errors = 0;
        for (int i = 0; i < 5; ++i) errors += read_all(root) != expected;
        const qbuem::Value kept = root["lines"][3];
        errors += doc.state()->ref_count.load() != references; // nobody counts
        return errors + (kept["qty"].as<int>() != 3);
      }), 0);
    }
}

TEST(Threads, EditingOrParsingEndsShare) {
  qbuem::Document doc;
  const std::string a = R"({"x":{"y":1}})", b = R"({"x":{"y":2}})";
  qbuem::Value root = qbuem::parse(doc, a);
  doc.share();
  EXPECT_TRUE(doc.state()->shared_);
  root.insert_json("late", "[1,2]");
  EXPECT_FALSE(doc.state()->shared_);
  EXPECT_EQ(root["late"][1].as<int>(), 2);
  doc.share();
  EXPECT_EQ(root["late"][1].as<int>(), 2);
  EXPECT_EQ(root.dump(), R"({"x":{"y":1},"late":[1,2]})");
  root = qbuem::parse(doc, b);
  EXPECT_FALSE(doc.state()->shared_);
  qbuem::Value kept;
  {
    qbuem::Document inner;
    kept = qbuem::parse(inner, b)["x"]; // counted again: outlives its Document
  }
  EXPECT_EQ(kept["y"].as<int>(), 2);
}
