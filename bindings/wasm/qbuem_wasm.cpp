// qbuem_wasm.cpp: qbuem-json for JavaScript, with Emscripten's Embind.
//
// It has what the platform lacks: canonical JSON (RFC 8785), JSONPath (RFC 9535), JSON
// Patch (RFC 6902), and validation that says where the mistake is. Build it with build.sh.
#include <qbuem_json/qbuem_json.hpp>

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <string>

namespace {

using emscripten::val;

// The text that f() returns, or an error object, which index.mjs throws. Throwing it here
// would leave the C++ functions without cleaning up after them.
template <typename F> val guarded(F f) {
  try {
    return val(f());
  } catch (const qbuem::parse_error &e) {
    val error = val::global("SyntaxError").new_(std::string(e.what()));
    error.set("offset", static_cast<double>(e.offset()));
    error.set("line", static_cast<double>(e.line()));
    error.set("column", static_cast<double>(e.column()));
    return error;
  } catch (const std::exception &e) {
    return val::global("Error").new_(std::string(e.what()));
  }
}

bool validate(const std::string &json) {
  try {
    qbuem::rfc8259::validate(json);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

val check(const std::string &json) {
  return guarded([&] {
    qbuem::rfc8259::validate(json);
    return std::string();
  });
}

val minify(const std::string &json) {
  return guarded([&] {
    qbuem::Document doc;
    return qbuem::parse_strict(doc, std::string_view(json)).dump();
  });
}

val prettify(const std::string &json, int indent) {
  return guarded([&] {
    if (indent < 0 || indent > 16) throw std::runtime_error("indent must be from 0 to 16");
    qbuem::Document doc;
    return qbuem::parse_strict(doc, std::string_view(json)).dump(indent);
  });
}

val canonicalize(const std::string &json) {
  return guarded([&] { return qbuem::canonicalize(json); });
}

val query(const std::string &json, const std::string &path) {
  return guarded([&] {
    qbuem::Document doc;
    const qbuem::Value root = qbuem::parse_strict(doc, std::string_view(json));
    std::string out = "[";
    for (const qbuem::Value &match : qbuem::query(root, path)) {
      if (out.size() > 1) out += ',';
      out += match.dump();
    }
    return out += ']';
  });
}

val diff(const std::string &from, const std::string &to) {
  return guarded([&] { return qbuem::diff(from, to); });
}

val apply_patch(const std::string &json, const std::string &patch) {
  return guarded([&] { return qbuem::apply_patch(json, patch); });
}

} // namespace

EMSCRIPTEN_BINDINGS(qbuem_json) {
  emscripten::function("validate", &validate);
  emscripten::function("check", &check);
  emscripten::function("minify", &minify);
  emscripten::function("prettify", &prettify);
  emscripten::function("canonicalize", &canonicalize);
  emscripten::function("query", &query);
  emscripten::function("diff", &diff);
  emscripten::function("applyPatch", &apply_patch);
}
