// Random edits, applied to a document and to a plain tree at the same time. After every
// step both must agree, whichever way the document is read.
// Used by test_editing.cpp (random numbers) and fuzz/fuzz_edit.cpp (libFuzzer input).
#pragma once

#include <qbuem_json/qbuem_json.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace edit_model {

struct Tree {
  enum Kind { Scalar, Array, Object } kind = Scalar;
  std::string text = "null"; // of a scalar
  std::string key;           // of a member of an object
  std::vector<Tree> inside;

  std::string dump() const {
    if (kind == Scalar) return text;
    std::string out(1, kind == Object ? '{' : '[');
    for (const Tree &child : inside) {
      if (out.size() > 1) out += ',';
      if (kind == Object) out += '"' + child.key + "\":";
      out += child.dump();
    }
    return out + (kind == Object ? '}' : ']');
  }
  Tree named(std::string_view name) && {
    key = name;
    return std::move(*this);
  }
  static Tree from(const qbuem::Value &v) {
    Tree t;
    if (v.is_object()) {
      t.kind = Object;
      for (const auto &[k, c] : v.items()) t.inside.push_back(from(c).named(k));
    } else if (v.is_array()) {
      t.kind = Array;
      for (const auto &c : v.elements()) t.inside.push_back(from(c));
    } else {
      t.text = v.dump();
    }
    return t;
  }
  Tree *member(std::string_view name) {
    for (Tree &c : inside)
      if (c.key == name) return &c;
    return nullptr;
  }
};

// |next(n)| yields a number below n; |fail(what)| reports a difference.
template <typename Next, typename Fail> class Run {
  Next &next_;
  Fail &fail_;
  Tree root_;

  std::string key() { return std::string(1, static_cast<char>('a' + next_(5))); }
  std::string value(int depth = 0) {
    switch (next_(depth > 2 ? 5 : 8)) {
    case 0: return "null";
    case 1: return "true";
    case 2: return std::to_string(next_(100000));
    case 3: return "\"text " + std::to_string(next_(1000)) + "\"";
    case 4: return "1.5";
    case 5: return next_(2) ? "[]" : "{}";
    case 6: {
      std::string out = "[";
      for (uint32_t n = next_(5); n; --n) out += value(depth + 1) + (n > 1 ? "," : "");
      return out + "]";
    }
    default: {
      std::string out = "{";
      const uint32_t n = next_(5);
      for (uint32_t i = 0; i < n; ++i)
        out += (i ? ",\"" : "\"") + std::string(1, static_cast<char>('a' + i)) +
               "\":" + value(depth + 1);
      return out + "}";
    }
    }
  }
  static Tree tree(const std::string &json) {
    qbuem::Document doc;
    return Tree::from(qbuem::parse(doc, json));
  }

  void compare(const qbuem::Value &v, const Tree &t) {
    if (v.is_object() != (t.kind == Tree::Object) || v.is_array() != (t.kind == Tree::Array))
      return fail_("type");
    if (t.kind == Tree::Scalar) {
      if (v.dump() != t.text) fail_("scalar");
      return;
    }
    if (v.size() != t.inside.size()) return fail_("size()");
    size_t i = 0;
    if (t.kind == Tree::Object) {
      for (const auto &[k, c] : v.items()) {
        if (i >= t.inside.size() || k != t.inside[i].key) return fail_("items()");
        const qbuem::Value found = v[k];
        if (!found || found.dump() != c.dump() || !v.contains(k)) return fail_("operator[key]");
        compare(c, t.inside[i++]);
      }
    } else {
      for (const auto &c : v.elements()) {
        if (i >= t.inside.size()) return fail_("elements()");
        const qbuem::Value found = v[i];
        if (!found || found.dump() != c.dump()) return fail_("operator[index]");
        compare(c, t.inside[i++]);
      }
    }
    if (i != t.inside.size()) return fail_("too few");
    if (v.dump() != t.dump()) fail_("dump() of a part");
  }

  // One edit somewhere in the tree.
  void step(qbuem::Value v, Tree *t) {
    std::string path;
    while (t->kind != Tree::Scalar && !t->inside.empty() && next_(3)) {
      const uint32_t i = next_(static_cast<uint32_t>(t->inside.size()));
      v = t->kind == Tree::Object ? v[t->inside[i].key] : v[i];
      t = &t->inside[i];
      if (!v) return fail_("path");
    }
    const uint32_t what = next_(8);
    if (what == 0) {
      const std::string json = value();
      v.set_json(json);
      *t = tree(json).named(std::string(t->key));
    } else if (what == 1) {
      const uint32_t n = next_(1000);
      v = n;
      *t = tree(std::to_string(n)).named(std::string(t->key));
    } else if (t->kind == Tree::Object) {
      const std::string k = key(), json = value();
      Tree *old = t->member(k);
      if (what < 4) {
        if (v.erase(k) != (old != nullptr)) fail_("erase(key)");
        if (old)
          for (size_t i = 0; i < t->inside.size(); ++i)
            if (t->inside[i].key == k) {
              t->inside.erase(t->inside.begin() + static_cast<std::ptrdiff_t>(i));
              break;
            }
      } else if (what < 6 || old) {
        v.set_json(k, json);
        if (old) *old = tree(json).named(k);
        else t->inside.push_back(tree(json).named(k));
      } else {
        v.insert_json(k, json);
        t->inside.push_back(tree(json).named(k));
      }
    } else if (t->kind == Tree::Array) {
      const uint32_t size = static_cast<uint32_t>(t->inside.size());
      const uint32_t i = next_(size + 1);
      const auto at = t->inside.begin() + static_cast<std::ptrdiff_t>(i);
      if (what < 4) {
        if (v.erase(i) != (i < size)) fail_("erase(index)");
        if (i < size) t->inside.erase(at);
      } else if (what < 6) {
        const std::string json = value();
        v.insert_json(size_t{i}, json);
        t->inside.insert(at, tree(json));
      } else {
        const std::string json = value();
        v.push_back_json(json);
        t->inside.push_back(tree(json));
      }
    }
  }

public:
  Run(Next &next, Fail &fail) : next_(next), fail_(fail) {}

  void run(int steps) {
    // Used again by every run, as programs do it: nothing may be left of the last one.
    static thread_local qbuem::Document doc;
    static thread_local std::string buffer;
    std::string text = "{\"a\":" + value() + ",\"b\": [1, {\"c\":[]} ],\"e\":" + value() + "}";
    qbuem::Value root = qbuem::parse(doc, text);
    root_ = Tree::from(root);
    for (int i = 0; i < steps; ++i) {
      if (next_(8) == 0) { // a patch that fails half-way changes nothing
        const std::string patch = R"([{"op":"add","path":"/a","value":{"n":[]}},)"
                                  R"({"op":"add","path":"/a/n/0","value":1},)"
                                  R"({"op":"remove","path":"/b"},{"op":"test","path":"","value":0}])";
        if (root.patch(patch)) fail_("patch() should have failed");
      } else {
        step(root, &root_);
      }
      compare(root, root_);
      root.dump(buffer);
      if (buffer != root_.dump()) fail_("dump(buffer)");
      qbuem::Document again;
      const std::string pretty = root.dump(2);
      if (qbuem::parse(again, pretty).dump() != buffer) fail_("dump(indent)");
      if (next_(4) == 0) doc.share();
    }
  }
};

} // namespace edit_model
