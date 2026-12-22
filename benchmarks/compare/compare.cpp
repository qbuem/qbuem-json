// qbuem-json next to yyjson, simdjson, RapidJSON, Glaze and nlohmann/json.
//
// Rules, so that the numbers mean something:
//   * Same input, same flags, one thread. Contenders take turns within a round, and the
//     best round counts, so a noisy moment does not hit one library only.
//   * Same result: every contender returns a checksum of what it read, and the program
//     stops if two disagree. Nobody wins by skipping work.
//   * Every parser keeps its memory between calls where its API allows that: Document,
//     simdjson's parser, yyjson's dynamic allocator. (Fresh memory per call would cost
//     page faults that have nothing to do with parsing.)
//   * Default settings, with what the defaults do NOT check stated in the label.
//   * Workloads we lose stay in.
#include <qbuem_json/qbuem_json.hpp>

#include "simdjson.h"
#include "yyjson.h"
#include <glaze/cbor.hpp>
#include <glaze/glaze.hpp>
#include <nlohmann/json.hpp>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <vector>
#ifdef __GLIBC__
#include <malloc.h>
#endif

using Clock = std::chrono::steady_clock;
using std::string;
using std::string_view;

// ── Harness ───────────────────────────────────────────────────────────────────

struct Contender {
  string name;
  std::function<uint64_t()> run; // returns a checksum of the result
  double best = 1e300;           // ns per call
};

static double ns_since(Clock::time_point t) {
  return std::chrono::duration<double, std::nano>(Clock::now() - t).count();
}

static void measure(const string &title, std::vector<Contender> list, size_t bytes = 0) {
  const uint64_t want = list[0].run();
  for (auto &c : list)
    if (const uint64_t got = c.run(); got != want) {
      std::fprintf(stderr, "%s: %s read something else than %s (%llu, %llu)\n", title.c_str(),
                   c.name.c_str(), list[0].name.c_str(), (unsigned long long)got,
                   (unsigned long long)want);
      std::exit(1);
    }
  std::vector<int> calls;
  volatile uint64_t sink = 0;
  for (auto &c : list) { // calls for about one millisecond
    int n = 0;
    for (auto t = Clock::now(); ns_since(t) < 1e6; ++n) sink = c.run();
    calls.push_back(n);
  }
  for (int round = 0; round < 60; ++round)
    for (size_t i = 0; i < list.size(); ++i) {
      const auto t = Clock::now();
      for (int k = 0; k < calls[i]; ++k) sink = list[i].run();
      list[i].best = std::min(list[i].best, ns_since(t) / calls[i]);
    }
  (void)sink;
  std::printf("\n#### %s\n\n| Library | %s | vs qbuem-json |\n|:--|--:|--:|\n", title.c_str(),
              bytes ? "MB/s" : "ns");
  for (auto &c : list) {
    const double ratio = c.best / list[0].best; // above 1: slower than us
    std::printf("| %s | %.*f | %s |\n", c.name.c_str(), bytes ? 0 : c.best < 100 ? 1 : 0,
                bytes ? bytes / c.best * 1e3 : c.best,
                &c == &list[0] ? "-"
                : ratio >= 1   ? (std::to_string(ratio).substr(0, 4) + "x slower").c_str()
                               : ("**" + std::to_string(1 / ratio).substr(0, 4) + "x faster**").c_str());
  }
  std::fflush(stdout);
}

// ── Whole documents: visit every value ────────────────────────────────────────

struct Sum {
  uint64_t n = 0;
  void text(string_view s) { n += s.size() * 3 + 1; }
  void number(double d) { n += static_cast<uint64_t>(std::fabs(d)) + 5; }
  void other(int kind) { n += 7 + kind; }
};

static void walk(const qbuem::Value &v, Sum &s) {
  if (v.is_object()) {
    for (const auto &[k, x] : v.items()) s.text(k), walk(x, s);
  } else if (v.is_array()) {
    for (const auto &x : v.elements()) walk(x, s);
  } else if (v.is_string()) {
    // The DOM keeps the raw text; the others decode escapes while they parse.
    static string buffer;
    s.text(v.decoded(buffer));
  } else if (v.is_number()) {
    s.number(v.as<double>());
  } else {
    s.other(v.is_null() ? 0 : v.as<bool>() ? 1 : 2);
  }
}
static void walk(yyjson_val *v, Sum &s) {
  size_t i, max;
  yyjson_val *k, *x;
  if (yyjson_is_obj(v)) {
    yyjson_obj_foreach(v, i, max, k, x) s.text({yyjson_get_str(k), yyjson_get_len(k)}), walk(x, s);
  } else if (yyjson_is_arr(v)) {
    yyjson_arr_foreach(v, i, max, x) walk(x, s);
  } else if (yyjson_is_str(v)) {
    s.text({yyjson_get_str(v), yyjson_get_len(v)});
  } else if (yyjson_is_num(v)) {
    s.number(yyjson_get_num(v));
  } else {
    s.other(yyjson_is_null(v) ? 0 : yyjson_get_bool(v) ? 1 : 2);
  }
}
static void walk(simdjson::dom::element v, Sum &s) {
  using T = simdjson::dom::element_type;
  switch (v.type()) {
  case T::OBJECT:
    for (auto f : simdjson::dom::object(v)) s.text(f.key), walk(f.value, s);
    break;
  case T::ARRAY:
    for (auto x : simdjson::dom::array(v)) walk(x, s);
    break;
  case T::STRING: s.text(string_view(v)); break;
  case T::BOOL: s.other(bool(v) ? 1 : 2); break;
  case T::NULL_VALUE: s.other(0); break;
  default: s.number(double(v));
  }
}
static void walk(const rapidjson::Value &v, Sum &s) {
  if (v.IsObject()) {
    for (auto &m : v.GetObject())
      s.text({m.name.GetString(), m.name.GetStringLength()}), walk(m.value, s);
  } else if (v.IsArray()) {
    for (auto &x : v.GetArray()) walk(x, s);
  } else if (v.IsString()) {
    s.text({v.GetString(), v.GetStringLength()});
  } else if (v.IsNumber()) {
    s.number(v.GetDouble());
  } else {
    s.other(v.IsNull() ? 0 : v.GetBool() ? 1 : 2);
  }
}
static void walk(const nlohmann::json &v, Sum &s) {
  if (v.is_object()) {
    for (auto &[k, x] : v.items()) s.text(k), walk(x, s);
  } else if (v.is_array()) {
    for (auto &x : v) walk(x, s);
  } else if (v.is_string()) {
    s.text(v.get_ref<const string &>());
  } else if (v.is_number()) {
    s.number(v.get<double>());
  } else {
    s.other(v.is_null() ? 0 : v.get<bool>() ? 1 : 2);
  }
}

static string load(const string &name) {
  std::ifstream f(string(COMPARE_DATA_DIR) + "/" + name + ".json", std::ios::binary);
  string s((std::istreambuf_iterator<char>(f)), {});
  if (s.empty()) std::fprintf(stderr, "%s.json is missing\n", name.c_str()), std::exit(1);
  return s;
}

static yyjson_doc *yy_read(const string &s) {
  static yyjson_alc *const memory = yyjson_alc_dyn_new();
  return yyjson_read_opts(const_cast<char *>(s.data()), s.size(), 0, memory, nullptr);
}

constexpr unsigned kRapidChecked =
    rapidjson::kParseFullPrecisionFlag | rapidjson::kParseValidateEncodingFlag;

static void documents() {
  std::printf("\n### Any JSON, no schema (DOM)\n");
  for (const string name : {"twitter", "citm_catalog", "canada"}) {
    const string s = load(name);
    const simdjson::padded_string padded(s);
    qbuem::Document doc; // reused, as is the simdjson parser
    simdjson::dom::parser parser;
    auto y = [&](auto use) {
      yyjson_doc *d = yy_read(s);
      const uint64_t r = use(yyjson_doc_get_root(d));
      yyjson_doc_free(d);
      return r;
    };
    measure(name + ".json, parse only",
            {{"qbuem-json", [&] { return uint64_t(qbuem::parse(doc, s).is_object()); }},
             {"yyjson", [&] { return y([](yyjson_val *v) { return uint64_t(yyjson_is_obj(v)); }); }},
             {"simdjson DOM", [&] { return uint64_t(parser.parse(padded).value().is_object()); }},
             {"RapidJSON (no UTF-8 check, doubles up to 3 ulp off)", [&] {
                rapidjson::Document d;
                d.Parse(s.data(), s.size());
                return uint64_t(d.IsObject());
              }},
             {"RapidJSON (checking, exact doubles)", [&] {
                rapidjson::Document d;
                d.Parse<kRapidChecked>(s.data(), s.size());
                return uint64_t(d.IsObject());
              }},
             {"nlohmann/json", [&] { return uint64_t(nlohmann::json::parse(s).is_object()); }}},
            s.size());
    auto sum = [](const auto &v) {
      Sum r;
      walk(v, r);
      return r.n;
    };
    const std::vector<Contender> all = {
        {"qbuem-json", [&] { return sum(qbuem::parse(doc, s)); }},
        {"yyjson", [&] { return y(sum); }},
        {"simdjson DOM", [&] { return sum(parser.parse(padded).value()); }},
        {"RapidJSON (checking, exact doubles)", [&] {
           rapidjson::Document d;
           d.Parse<kRapidChecked>(s.data(), s.size());
           return sum(static_cast<const rapidjson::Value &>(d));
         }},
        {"nlohmann/json", [&] { return sum(nlohmann::json::parse(s)); }}};
    measure(name + ".json, parse and visit every value", all, s.size());
  }

  // What services do with a DOM: parse, then look up a few fields per record.
  const string s = load("twitter");
  const simdjson::padded_string padded(s);
  qbuem::Document doc;
  simdjson::dom::parser parser;
  simdjson::ondemand::parser lazy;
  measure("twitter.json, parse and read 3 fields of every status",
          {{"qbuem-json", [&] {
              uint64_t n = 0;
              for (const auto &st : qbuem::parse(doc, s)["statuses"].elements())
                n += st["retweet_count"].as<uint64_t>() +
                     st["user"]["followers_count"].as<uint64_t>() +
                     st["user"]["screen_name"].as<string_view>().size();
              return n;
            }},
           {"yyjson", [&] {
              uint64_t n = 0;
              yyjson_doc *d = yy_read(s);
              yyjson_val *st;
              size_t i, max;
              yyjson_val *list = yyjson_obj_get(yyjson_doc_get_root(d), "statuses");
              yyjson_arr_foreach(list, i, max, st) {
                yyjson_val *user = yyjson_obj_get(st, "user");
                n += yyjson_get_uint(yyjson_obj_get(st, "retweet_count")) +
                     yyjson_get_uint(yyjson_obj_get(user, "followers_count")) +
                     yyjson_get_len(yyjson_obj_get(user, "screen_name"));
              }
              yyjson_doc_free(d);
              return n;
            }},
           {"simdjson DOM", [&] {
              uint64_t n = 0;
              for (auto st : parser.parse(padded)["statuses"].get_array().value())
                n += uint64_t(st["retweet_count"]) + uint64_t(st["user"]["followers_count"]) +
                     string_view(st["user"]["screen_name"]).size();
              return n;
            }},
           {"simdjson On-Demand (skipped parts not validated)", [&] {
              uint64_t n = 0;
              auto d = lazy.iterate(padded);
              for (auto st : d["statuses"]) {
                auto user = st["user"];
                n += uint64_t(user["followers_count"]);
                n += string_view(user["screen_name"]).size();
                n += uint64_t(st["retweet_count"]);
              }
              return n;
            }},
           {"RapidJSON (checking, exact doubles)", [&] {
              uint64_t n = 0;
              rapidjson::Document d;
              d.Parse<kRapidChecked>(s.data(), s.size());
              for (auto &st : d["statuses"].GetArray())
                n += st["retweet_count"].GetUint64() + st["user"]["followers_count"].GetUint64() +
                     st["user"]["screen_name"].GetStringLength();
              return n;
            }},
           {"nlohmann/json", [&] {
              uint64_t n = 0;
              const auto d = nlohmann::json::parse(s);
              for (auto &st : d["statuses"])
                n += st["retweet_count"].get<uint64_t>() +
                     st["user"]["followers_count"].get<uint64_t>() +
                     st["user"]["screen_name"].get_ref<const string &>().size();
              return n;
            }}},
          s.size());
}

// ── Structs ───────────────────────────────────────────────────────────────────

struct Item {
  int64_t id = 0;
  string name;
  double price = 0;
  bool active = false;
  std::vector<string> tags;
};
struct Order {
  int64_t order_id = 0;
  string customer, note;
  std::vector<Item> items;
  double total = 0;
};
// The same without QBUEM_JSON_FIELDS.
struct PlainItem {
  int64_t id = 0;
  string name;
  double price = 0;
  bool active = false;
  std::vector<string> tags;
};
struct PlainOrder {
  int64_t order_id = 0;
  string customer, note;
  std::vector<PlainItem> items;
  double total = 0;
};
struct Login {
  int64_t id = 0;
  string name;
  bool ok = false;
  double score = 0;
};
struct Post {
  int64_t id = 0;
  string author, title, body;
  int64_t likes = 0;
};
struct Strings { std::vector<string> v; };
struct Integers { std::vector<int64_t> v; };
struct Doubles { std::vector<double> v; };
QBUEM_JSON_FIELDS(Item, id, name, price, active, tags)
QBUEM_JSON_FIELDS(Order, order_id, customer, note, items, total)
QBUEM_JSON_FIELDS(Login, id, name, ok, score)
QBUEM_JSON_FIELDS(Post, id, author, title, body, likes)
QBUEM_JSON_FIELDS(Strings, v)
QBUEM_JSON_FIELDS(Integers, v)
QBUEM_JSON_FIELDS(Doubles, v)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Item, id, name, price, active, tags)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Order, order_id, customer, note, items, total)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PlainItem, id, name, price, active, tags)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PlainOrder, order_id, customer, note, items, total)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Login, id, name, ok, score)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Post, id, author, title, body, likes)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Strings, v)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Integers, v)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Doubles, v)

static uint64_t sum(const string &s) { return s.size() + (s.empty() ? 0 : (unsigned char)s.back()); }
static uint64_t sum(const std::vector<string> &v) {
  uint64_t n = 0;
  for (auto &s : v) n = n * 3 + sum(s);
  return n;
}
static uint64_t sum(const Login &x) { return x.id + sum(x.name) + x.ok + uint64_t(x.score); }
static uint64_t sum(const Post &x) {
  return x.id + sum(x.author) + sum(x.title) + sum(x.body) + x.likes;
}
template <class T> requires requires(T x) { x.items; } static uint64_t sum(const T &x) {
  uint64_t n = x.order_id + sum(x.customer) + sum(x.note) + uint64_t(x.total);
  for (auto &i : x.items) n = n * 3 + i.id + sum(i.name) + uint64_t(i.price) + i.active + sum(i.tags);
  return n;
}
static uint64_t sum(const Strings &x) { return sum(x.v); }
static uint64_t sum(const Integers &x) {
  uint64_t n = 0;
  for (auto i : x.v) n = n * 3 + uint64_t(i);
  return n;
}
static uint64_t sum(const Doubles &x) {
  uint64_t n = 0;
  for (auto d : x.v) n = n * 3 + std::bit_cast<uint64_t>(d);
  return n;
}

// RapidJSON has no mapping, so this is what its users write by hand: DOM, then copy.
static string text(const rapidjson::Value &v) { return {v.GetString(), v.GetStringLength()}; }
static void map(const rapidjson::Value &v, Login &o) {
  o.id = v["id"].GetInt64();
  o.name = text(v["name"]);
  o.ok = v["ok"].GetBool();
  o.score = v["score"].GetDouble();
}
static void map(const rapidjson::Value &v, Post &o) {
  o.id = v["id"].GetInt64();
  o.author = text(v["author"]);
  o.title = text(v["title"]);
  o.body = text(v["body"]);
  o.likes = v["likes"].GetInt64();
}
static void map(const rapidjson::Value &v, Order &o) {
  o.order_id = v["order_id"].GetInt64();
  o.customer = text(v["customer"]);
  o.note = text(v["note"]);
  o.total = v["total"].GetDouble();
  for (auto &x : v["items"].GetArray()) {
    Item &i = o.items.emplace_back();
    i.id = x["id"].GetInt64();
    i.name = text(x["name"]);
    i.price = x["price"].GetDouble();
    i.active = x["active"].GetBool();
    for (auto &t : x["tags"].GetArray()) i.tags.push_back(text(t));
  }
}
using RapidWriter = rapidjson::Writer<rapidjson::StringBuffer>;
static void put(RapidWriter &w, const string &s) { w.String(s.data(), rapidjson::SizeType(s.size())); }
static void put(RapidWriter &w, const Login &o) {
  w.StartObject();
  w.Key("id"), w.Int64(o.id);
  w.Key("name"), put(w, o.name);
  w.Key("ok"), w.Bool(o.ok);
  w.Key("score"), w.Double(o.score);
  w.EndObject();
}
static void put(RapidWriter &w, const Post &o) {
  w.StartObject();
  w.Key("id"), w.Int64(o.id);
  w.Key("author"), put(w, o.author);
  w.Key("title"), put(w, o.title);
  w.Key("body"), put(w, o.body);
  w.Key("likes"), w.Int64(o.likes);
  w.EndObject();
}
static void put(RapidWriter &w, const Order &o) {
  w.StartObject();
  w.Key("order_id"), w.Int64(o.order_id);
  w.Key("customer"), put(w, o.customer);
  w.Key("note"), put(w, o.note);
  w.Key("items"), w.StartArray();
  for (auto &i : o.items) {
    w.StartObject();
    w.Key("id"), w.Int64(i.id);
    w.Key("name"), put(w, i.name);
    w.Key("price"), w.Double(i.price);
    w.Key("active"), w.Bool(i.active);
    w.Key("tags"), w.StartArray();
    for (auto &t : i.tags) put(w, t);
    w.EndArray();
    w.EndObject();
  }
  w.EndArray();
  w.Key("total"), w.Double(o.total);
  w.EndObject();
}

template <class T> static void structs(const string &title, const T &value) {
  const string s = qbuem::write(value);
  auto glaze_read = [&] {
    T out{};
    if (glz::read_json(out, s)) std::exit(2);
    return sum(out);
  };
  std::vector<Contender> read = {{"qbuem-json", [&] { return sum(qbuem::read<T>(s)); }},
                                 {"Glaze", glaze_read}};
  string a, b; // reused output
  auto check = [](const string &j) { return sum(qbuem::read<T>(j)); };
  if (check(glz::write_json(value).value()) != sum(value)) std::exit(3);
  auto size_only = [](size_t n) { return uint64_t(n > 0); }; // texts of doubles may differ
  std::vector<Contender> write = {
      {"qbuem-json", [&] {
         a.clear();
         qbuem::write_to(a, value);
         return size_only(a.size());
       }},
      {"Glaze (malformed UTF-8 goes out unchanged)", [&] {
         if (glz::write_json(value, b)) std::exit(4);
         return size_only(b.size());
       }}};
  rapidjson::StringBuffer buffer;
  if constexpr (requires(RapidWriter &w) { put(w, value); }) {
    read.push_back({"RapidJSON DOM, copied by hand (checking)", [&] {
                      rapidjson::Document d;
                      d.Parse<kRapidChecked>(s.data(), s.size());
                      if (d.HasParseError()) std::exit(5);
                      T out{};
                      map(d, out);
                      return sum(out);
                    }});
    write.push_back({"RapidJSON Writer, by hand (no UTF-8 check)", [&] {
                       buffer.Clear();
                       RapidWriter w(buffer);
                       put(w, value);
                       return size_only(buffer.GetSize());
                     }});
  }
  read.push_back({"nlohmann/json", [&] { return sum(nlohmann::json::parse(s).get<T>()); }});
  write.push_back({"nlohmann/json", [&] { return size_only(nlohmann::json(value).dump().size()); }});
  measure("read: " + title + ", " + std::to_string(s.size()) + " bytes", read);
  measure("write: " + title + ", " + std::to_string(s.size()) + " bytes", write);
}

// The same value as CBOR (RFC 8949), and as JSON for comparison.
template <class T> static void binary(const string &title, const T &value) {
  const string json = qbuem::write(value), cbor = qbuem::cbor::encode(value);
  string a, b, c;
  if (glz::write_cbor(value, b)) std::exit(6);
  const string glaze = b;
  const string sizes = title + ", " + std::to_string(cbor.size()) + " bytes, as JSON " +
                       std::to_string(json.size());
  measure("CBOR read: " + sizes,
          {{"qbuem-json", [&] { return sum(qbuem::cbor::decode<T>(cbor)); }},
           {"Glaze", [&] {
              T out{};
              if (glz::read_cbor(out, glaze)) std::exit(7);
              return sum(out);
            }},
           {"nlohmann/json", [&] { return sum(nlohmann::json::from_cbor(cbor).get<T>()); }},
           {"qbuem-json, JSON", [&] { return sum(qbuem::read<T>(json)); }}});
  measure("CBOR write: " + sizes,
          {{"qbuem-json", [&] {
              a.clear();
              qbuem::cbor::encode_to(a, value);
              return uint64_t(a.size() > 0);
            }},
           {"Glaze", [&] {
              if (glz::write_cbor(value, b)) std::exit(8);
              return uint64_t(b.size() > 0);
            }},
           {"nlohmann/json", [&] {
              return uint64_t(nlohmann::json::to_cbor(nlohmann::json(value)).size() > 0);
            }},
           {"qbuem-json, JSON", [&] {
              c.clear();
              qbuem::write_to(c, value);
              return uint64_t(c.size() > 0);
            }}});
}

static void typed() {
  std::printf("\n### JSON to and from structs\n");
  uint64_t seed = 88172645463325252ULL;
  auto next = [&] { return seed ^= seed << 13, seed ^= seed >> 7, seed ^= seed << 17; };
  structs("login message", Login{12345, "kim qbuem", true, 98.5});
  Order order{987654321, "Hong Gildong", "leave at the front door please", {}, 1234.56};
  for (int i = 0; i < 16; ++i)
    order.items.push_back({1000 + i, "product name " + std::to_string(i), 19.99 + i, i % 2 == 0,
                           {"alpha", "beta", "gamma"}});
  structs("order with 16 items", order);
  PlainOrder plain{order.order_id, order.customer, order.note, {}, order.total};
  for (const Item &i : order.items) plain.items.push_back({i.id, i.name, i.price, i.active, i.tags});
  structs("order with 16 items, structs not registered", plain);
  Order quoted = order;
  quoted.note = "line 1\nline 2 \"quoted\" back\\slash";
  for (auto &i : quoted.items) i.name += "\t\"x\"";
  structs("the same order, with escapes in every name", quoted);
  structs("Korean post", Post{77, "홍길동", "오늘의 날씨와 점심 메뉴 이야기",
                              "오늘은 맑고 바람이 조금 붑니다. 점심은 김치찌개와 계란말이를 먹었고 "
                              "저녁에는 산책을 했습니다.", 1234});
  Strings korean, longer, ascii;
  string piece = "동해물과 백두산이 마르고 닳도록 하느님이 보우하사 우리나라 만세. ", body;
  while (body.size() < 1400) body += piece;
  for (int i = 0; i < 200; ++i) korean.v.push_back("서울특별시");
  for (int i = 0; i < 20; ++i) longer.v.push_back(body);
  for (int i = 0; i < 200; ++i) ascii.v.push_back(string(20 + next() % 30, char('a' + i % 26)));
  structs("200 short Korean strings", korean);
  structs("20 Korean texts of 1.4 KB", longer);
  structs("200 ASCII strings of 20 to 49 bytes", ascii);
  Integers ints;
  Doubles prices, full;
  for (int i = 0; i < 1000; ++i) {
    ints.v.push_back(int64_t(next() >> (1 + next() % 60)));
    prices.v.push_back(double(next() % 1000000) / 100);
    full.v.push_back(double(int64_t(next())) / 1e17);
  }
  structs("1000 integers of 1 to 19 digits", ints);
  structs("1000 doubles with 2 decimals", prices);
  structs("1000 doubles with 16 to 17 digits", full);
  std::printf("\n### CBOR to and from structs\n");
  binary("order with 16 items", order);
  binary("order with 16 items, structs not registered", plain);
}

int main() {
#ifdef __GLIBC__ // do not hand big blocks back to the kernel after every document
  mallopt(M_MMAP_THRESHOLD, 1 << 30);
  mallopt(M_TRIM_THRESHOLD, 1 << 30);
#endif
  std::printf("Libraries: %s. Compiler: %s. Flags: %s.\n\n", COMPARE_VERSIONS, __VERSION__,
              COMPARE_FLAGS);
  std::printf("Best of 60 rounds. MB/s: more is better. ns: less is better.\n");
  documents();
  typed();
}
