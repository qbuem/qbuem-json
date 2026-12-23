// qbuem_json_c.cpp: implementation of the C interface

#include "qbuem_json_c.h"
#include <qbuem_json/qbuem_json.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <variant>

namespace {

namespace core = qbuem::json;

QbuemJSONError &last_error() {
  thread_local QbuemJSONError error{};
  return error;
}

void fail(const char *message, std::size_t offset = 0, std::size_t line = 0,
          std::size_t column = 0) noexcept {
  QbuemJSONError &e = last_error();
  e.offset = offset;
  e.line = line;
  e.column = column;
  std::snprintf(e.message, sizeof e.message, "%s", message);
}

// Runs f() and returns what it returns, or `otherwise` if it throws.
template <typename R, typename F> R guarded(R otherwise, F f) noexcept {
  try {
    return f();
  } catch (const qbuem::parse_error &e) {
    fail(e.what(), e.offset(), e.line(), e.column());
  } catch (const std::bad_alloc &) {
    fail("out of memory");
  } catch (const std::exception &e) {
    fail(e.what());
  } catch (...) {
    fail("unknown error");
  }
  return otherwise;
}

std::string_view view(const char *text, std::size_t len) {
  return len ? std::string_view(text, len) : std::string_view("", 0);
}

qbuem::Value value(QbuemJSONValue v) {
  return qbuem::Value(static_cast<core::DocumentState *>(v._state), v._index);
}

QbuemJSONValue handle(const qbuem::Value &v) {
  if (!v.is_valid()) return {nullptr, 0};
  return {v.state(), v.index()};
}

template <typename F> char *text(std::size_t *out_len, F make) noexcept {
  return guarded(static_cast<char *>(nullptr), [&] {
    const std::string s = make();
    char *copy = static_cast<char *>(std::malloc(s.size() + 1));
    if (!copy) throw std::bad_alloc();
    std::memcpy(copy, s.c_str(), s.size() + 1);
    if (out_len) *out_len = s.size();
    return copy;
  });
}

// Changes `v`; f() may return false if there was nothing to change.
template <typename F> int change(QbuemJSONValue v, F f) noexcept {
  return guarded(0, [&] {
    qbuem::Value target = value(v);
    if (!target.is_valid()) {
      fail("there is no such value");
      return 0;
    }
    if constexpr (std::is_same_v<decltype(f(target)), bool>) {
      if (f(target)) return 1;
      fail("there is no such member or element");
      return 0;
    } else {
      f(target);
      return 1;
    }
  });
}

template <typename T> int number(QbuemJSONValue v, T *out) noexcept {
  return guarded(0, [&] {
    if (auto n = value(v).try_as<T>()) {
      *out = *n;
      return 1;
    }
    fail("not a number that fits");
    return 0;
  });
}

} // namespace

struct QbuemJSONDocument_ {
  qbuem::Document doc;
  qbuem::Value root;
  std::string source;
  std::string dumped;
  std::deque<std::string> strings; // given out by qbuem_json_get_string()
};

const char *qbuem_json_version(void) {
  static const std::string version = std::to_string(QBUEM_JSON_VERSION / 10000) + '.' +
                                     std::to_string(QBUEM_JSON_VERSION / 100 % 100) + '.' +
                                     std::to_string(QBUEM_JSON_VERSION % 100);
  return version.c_str();
}
const QbuemJSONError *qbuem_json_last_error(void) { return &last_error(); }

// -- Text ---------------------------------------------------------------------------------

int qbuem_json_validate(const char *json, size_t len) {
  return guarded(0, [&] {
    qbuem::rfc8259::validate(view(json, len));
    return 1;
  });
}

char *qbuem_json_format(const char *json, size_t len, int indent, size_t *out_len) {
  return text(out_len, [&] {
    qbuem::Document doc;
    const qbuem::Value root = qbuem::parse_strict(doc, view(json, len));
    return indent > 0 ? root.dump(indent) : root.dump();
  });
}

char *qbuem_json_canonicalize(const char *json, size_t len, size_t *out_len) {
  return text(out_len, [&] { return qbuem::canonicalize(view(json, len)); });
}

char *qbuem_json_query(const char *json, size_t len, const char *path, size_t path_len,
                       size_t *out_len) {
  return text(out_len, [&] {
    qbuem::Document doc;
    const qbuem::Value root = qbuem::parse_strict(doc, view(json, len));
    std::string out = "[";
    for (const qbuem::Value &match : qbuem::query(root, view(path, path_len))) {
      if (out.size() > 1) out += ',';
      out += match.dump();
    }
    return out += ']';
  });
}

char *qbuem_json_diff(const char *from, size_t from_len, const char *to, size_t to_len,
                      size_t *out_len) {
  return text(out_len, [&] { return qbuem::diff(view(from, from_len), view(to, to_len)); });
}

char *qbuem_json_patch(const char *json, size_t len, const char *patch, size_t patch_len,
                       size_t *out_len) {
  return text(out_len, [&] { return qbuem::apply_patch(view(json, len), view(patch, patch_len)); });
}

void qbuem_json_free(char *text) { std::free(text); }

// -- Document -----------------------------------------------------------------------------

QbuemJSONDocument *qbuem_json_doc_create(void) {
  return guarded(static_cast<QbuemJSONDocument *>(nullptr), [] { return new QbuemJSONDocument_(); });
}

void qbuem_json_doc_destroy(QbuemJSONDocument *doc) { delete doc; }

QbuemJSONValue qbuem_json_parse(QbuemJSONDocument *doc, const char *json, size_t len) {
  return guarded(QbuemJSONValue{nullptr, 0}, [&] {
    doc->root = {};
    doc->strings.clear();
    doc->source.assign(view(json, len));
    doc->root = qbuem::parse_strict(doc->doc, std::string_view(doc->source));
    return handle(doc->root);
  });
}

QbuemJSONValue qbuem_json_root(const QbuemJSONDocument *doc) { return handle(doc->root); }

QbuemJSONType qbuem_json_type(QbuemJSONValue val) {
  return guarded(QBUEM_JSON_TYPE_INVALID, [&] {
    const qbuem::Value v = value(val);
    if (!v.is_valid()) return QBUEM_JSON_TYPE_INVALID;
    if (v.is_string()) return QBUEM_JSON_TYPE_STRING;
    if (v.is_object()) return QBUEM_JSON_TYPE_OBJECT;
    if (v.is_array()) return QBUEM_JSON_TYPE_ARRAY;
    if (v.is_int()) return QBUEM_JSON_TYPE_INT;
    if (v.is_double()) return QBUEM_JSON_TYPE_DOUBLE;
    if (v.is_bool()) return QBUEM_JSON_TYPE_BOOL;
    return QBUEM_JSON_TYPE_NULL;
  });
}

int qbuem_json_is_valid(QbuemJSONValue val) { return val._state != nullptr; }

int qbuem_json_get_bool(QbuemJSONValue val, int *out) {
  return guarded(0, [&] {
    if (auto b = value(val).try_as<bool>()) {
      *out = *b;
      return 1;
    }
    fail("not a boolean");
    return 0;
  });
}

int qbuem_json_get_int64(QbuemJSONValue val, int64_t *out) { return number(val, out); }
int qbuem_json_get_uint64(QbuemJSONValue val, uint64_t *out) { return number(val, out); }
int qbuem_json_get_double(QbuemJSONValue val, double *out) { return number(val, out); }

const char *qbuem_json_get_string(QbuemJSONDocument *doc, QbuemJSONValue val, size_t *out_len) {
  return guarded(static_cast<const char *>(nullptr), [&]() -> const char * {
    const qbuem::Value v = value(val);
    if (!v.is_string()) {
      fail("not a string");
      return nullptr;
    }
    const std::string &s = doc->strings.emplace_back(v.decoded());
    if (out_len) *out_len = s.size();
    return s.c_str();
  });
}

size_t qbuem_json_size(QbuemJSONValue val) {
  return guarded(size_t{0}, [&] {
    const qbuem::Value v = value(val);
    return v.is_array() || v.is_object() ? v.size() : size_t{0};
  });
}

QbuemJSONValue qbuem_json_at_index(QbuemJSONValue val, size_t index) {
  return guarded(QbuemJSONValue{nullptr, 0}, [&] {
    const qbuem::Value v = value(val);
    return v.is_array() ? handle(v[index]) : QbuemJSONValue{nullptr, 0};
  });
}

QbuemJSONValue qbuem_json_at_key(QbuemJSONValue val, const char *key) {
  return guarded(QbuemJSONValue{nullptr, 0}, [&] {
    const qbuem::Value v = value(val);
    return v.is_object() ? handle(v[std::string_view(key)]) : QbuemJSONValue{nullptr, 0};
  });
}

QbuemJSONValue qbuem_json_at_pointer(QbuemJSONValue val, const char *pointer) {
  return guarded(QbuemJSONValue{nullptr, 0},
                 [&] { return handle(value(val).at(std::string_view(pointer))); });
}

struct QbuemJSONIter_ {
  using Members = decltype(std::declval<const qbuem::Value &>().items());
  using Elements = decltype(std::declval<const qbuem::Value &>().elements());
  template <typename Range> struct Walk {
    Range range;
    decltype(std::declval<Range &>().begin()) at = range.begin();
    decltype(std::declval<Range &>().end()) end = range.end();
    explicit Walk(Range r) : range(std::move(r)) {}
    Walk(const Walk &) = delete;
  };
  std::variant<std::monostate, Walk<Members>, Walk<Elements>> walk;
  std::string key;
  qbuem::Value current;
};

QbuemJSONIter *qbuem_json_iter_create(QbuemJSONValue container) {
  return guarded(static_cast<QbuemJSONIter *>(nullptr), [&]() -> QbuemJSONIter * {
    const qbuem::Value v = value(container);
    if (!v.is_array() && !v.is_object()) {
      fail("neither an array nor an object");
      return nullptr;
    }
    auto it = std::make_unique<QbuemJSONIter_>();
    if (v.is_object())
      it->walk.emplace<1>(v.items());
    else
      it->walk.emplace<2>(v.elements());
    return it.release();
  });
}

int qbuem_json_iter_next(QbuemJSONIter *it) {
  return guarded(0, [&] {
    if (auto *members = std::get_if<1>(&it->walk)) {
      if (members->at == members->end) return 0;
      const auto &[key, val] = *members->at;
      qbuem::json::detail::assign_decoded(it->key, key);
      it->current = val;
      ++members->at;
    } else {
      auto &elements = std::get<2>(it->walk);
      if (elements.at == elements.end) return 0;
      it->current = *elements.at;
      ++elements.at;
    }
    return 1;
  });
}

const char *qbuem_json_iter_key(const QbuemJSONIter *it, size_t *out_len) {
  if (it->walk.index() != 1) return nullptr;
  if (out_len) *out_len = it->key.size();
  return it->key.c_str();
}

QbuemJSONValue qbuem_json_iter_value(const QbuemJSONIter *it) { return handle(it->current); }
void qbuem_json_iter_destroy(QbuemJSONIter *it) { delete it; }

const char *qbuem_json_dump(QbuemJSONDocument *doc, QbuemJSONValue val, int indent,
                            size_t *out_len) {
  return guarded(static_cast<const char *>(nullptr), [&]() -> const char * {
    const qbuem::Value v = value(val);
    if (!v.is_valid()) {
      fail("there is no such value");
      return nullptr;
    }
    doc->dumped = indent > 0 ? v.dump(indent) : v.dump();
    if (out_len) *out_len = doc->dumped.size();
    return doc->dumped.c_str();
  });
}

// -- Changing a document --------------------------------------------------------------------

int qbuem_json_set_null(QbuemJSONValue val) {
  return change(val, [](qbuem::Value &v) { v.set(nullptr); });
}
int qbuem_json_set_bool(QbuemJSONValue val, int b) {
  return change(val, [&](qbuem::Value &v) { v.set(b != 0); });
}
int qbuem_json_set_int64(QbuemJSONValue val, int64_t number) {
  return change(val, [&](qbuem::Value &v) { v.set(number); });
}
int qbuem_json_set_double(QbuemJSONValue val, double number) {
  return change(val, [&](qbuem::Value &v) { v.set(number); });
}
int qbuem_json_set_string(QbuemJSONValue val, const char *text, size_t len) {
  return change(val, [&](qbuem::Value &v) { v.set(view(text, len)); });
}
int qbuem_json_set_json(QbuemJSONValue val, const char *json, size_t len) {
  return change(val, [&](qbuem::Value &v) { v.set_json(view(json, len)); });
}
int qbuem_json_set_member(QbuemJSONValue object, const char *key, const char *json, size_t len) {
  return change(object, [&](qbuem::Value &v) {
    if (!v.is_object()) throw std::runtime_error("not an object");
    const std::string_view name(key);
    if (qbuem::Value member = v[name]; member.is_valid())
      member.set_json(view(json, len));
    else
      v.insert_json(name, view(json, len));
  });
}
int qbuem_json_append(QbuemJSONValue array, const char *json, size_t len) {
  return change(array, [&](qbuem::Value &v) { v.push_back_json(view(json, len)); });
}
int qbuem_json_erase_key(QbuemJSONValue object, const char *key) {
  return change(object, [&](qbuem::Value &v) { return bool(v.erase(std::string_view(key))); });
}
int qbuem_json_erase_index(QbuemJSONValue array, size_t index) {
  return change(array, [&](qbuem::Value &v) { return bool(v.erase(index)); });
}

// -- Tape -----------------------------------------------------------------------------------

size_t qbuem_json_tape(const char *json, size_t len, uint64_t *tape, size_t room) {
  using Node = core::TapeNode;
  static_assert(sizeof(Node) == sizeof(uint64_t) && alignof(Node) <= alignof(uint64_t));
  static_assert(int(core::TapeNodeType::Integer) == QBUEM_JSON_NODE_INT &&
                int(core::TapeNodeType::StringRaw) == QBUEM_JSON_NODE_STRING &&
                int(core::TapeNodeType::NumberRaw) == QBUEM_JSON_NODE_NUMBER &&
                int(core::TapeNodeType::ArrayStart) == QBUEM_JSON_NODE_ARRAY &&
                int(core::TapeNodeType::ObjectEnd) == QBUEM_JSON_NODE_OBJECT_END);
  if (room < QBUEM_JSON_TAPE_ROOM(len)) {
    fail("not enough room for the tape");
    return 0;
  }
  return guarded(size_t{0}, [&] {
    thread_local qbuem::Document doc; // for what the parser needs besides the tape
    core::TapeArena &arena = doc.state()->tape;
    // The arena has the memory of the caller for this call, and never frees it.
    struct Lend {
      core::TapeArena &arena;
      core::TapeArena own;
      Lend(core::TapeArena &a, Node *base, std::size_t n) : arena(a), own(std::move(a)) {
        arena.base = arena.head = base;
        arena.cap = base + n;
      }
      ~Lend() {
        arena.base = arena.head = arena.cap = nullptr;
        arena = std::move(own);
      }
    } lend(arena, reinterpret_cast<Node *>(tape), room - 2);
    qbuem::parse_strict(doc, view(json, len));
    return arena.size();
  });
}
