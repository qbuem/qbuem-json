// Differential fuzzing against an independent implementation, nlohmann/json: both have to
// accept the same input and read the same values, numbers to the last bit.
#include <qbuem_json/qbuem_json.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <string_view>

using other = nlohmann::json;

static bool same(const qbuem::Value &q, const other &n) {
  if (q.is_null()) return n.is_null();
  if (q.is_bool()) return n.is_boolean() && q.as<bool>() == n.get<bool>();
  if (q.is_string()) return n.is_string() && q.as<std::string>() == n.get_ref<const std::string &>();
  if (q.is_number()) {
    if (n.is_number_unsigned()) return q.as<uint64_t>() == n.get<uint64_t>();
    if (n.is_number_integer()) return q.as<int64_t>() == n.get<int64_t>();
    if (!n.is_number_float()) return false;
    const double a = q.as<double>(), b = n.get<double>();
    return std::memcmp(&a, &b, sizeof a) == 0;
  }
  if (q.is_array()) {
    if (!n.is_array() || q.size() != n.size()) return false;
    size_t i = 0;
    for (const auto &e : q.elements())
      if (!same(e, n[i++])) return false;
    return true;
  }
  if (!q.is_object() || !n.is_object()) return false;
  std::set<std::string> keys;
  bool twice = false;
  for (const auto &[k, v] : q.items())
    twice |= !keys.insert(qbuem::read<std::string>("\"" + std::string(k) + "\"")).second;
  if (twice) return true; // the first counts here, the last there
  if (keys.size() != n.size()) return false;
  for (const auto &k : keys)
    if (!n.contains(k) || !same(q[k], n[k])) return false;
  return true;
}

// What the other library treats differently on purpose.
static bool comparable(std::string_view in) {
  if (in.find('\0') != in.npos) return false;             // ends the input there
  if (in.substr(0, 3) == "\xEF\xBB\xBF") return false;     // skipped there
  size_t open = 0;                                         // no limit there, 1024 levels here
  for (const char c : in) open += c == '[' || c == '{';
  if (open > 1000) return false;
  for (size_t i = 0; (i = in.find("\\u", i)) != in.npos; i += 2) // lone surrogates: U+FFFD here
    if (i + 3 < in.size() && (in[i + 2] | 0x20) == 'd' && in[i + 3] >= '8') return false;
  return true;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string in(reinterpret_cast<const char *>(data), size);
  if (!comparable(in)) return 0;
  other n;
  bool there = true;
  try {
    n = other::parse(in);
  } catch (const other::out_of_range &) { // 1e400 is an error there
    return 0;
  } catch (const other::parse_error &) {
    there = false;
  }
  static qbuem::Document doc;
  qbuem::Value q;
  bool here = true;
  try {
    q = qbuem::parse(doc, in);
  } catch (const qbuem::parse_error &) {
    here = false;
  }
  if (here != there || (here && !same(q, n))) __builtin_trap();
  return 0;
}
