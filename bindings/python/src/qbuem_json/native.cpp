// native.cpp: the Python module, directly on the C API of CPython.
//
// loads() lets the parser fill its tape and builds the objects in one pass over it.
// Everything runs with the GIL held.

#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <qbuem_json/qbuem_json.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <vector>

#if PY_VERSION_HEX < 0x030A0000 // Python 3.9
static inline PyObject *Py_NewRef(PyObject *o) {
  Py_INCREF(o);
  return o;
}
static inline int PyModule_AddObjectRef(PyObject *m, const char *name, PyObject *o) {
  Py_INCREF(o);
  if (PyModule_AddObject(m, name, o) == 0) return 0;
  Py_DECREF(o);
  return -1;
}
#endif

namespace {

namespace core = qbuem::json;
using core::TapeNode;
using core::TapeNodeType;

struct Release {
  void operator()(PyObject *o) const noexcept { Py_DECREF(o); }
};
using Ref = std::unique_ptr<PyObject, Release>;

struct PythonError {}; // a Python exception is set

PyObject *checked(PyObject *o) {
  if (!o) throw PythonError{};
  return o;
}

[[noreturn]] void raise(PyObject *type, const char *message) {
  PyErr_SetString(type, message);
  throw PythonError{};
}

PyObject *decode_error; // json.JSONDecodeError

// -- Text of the caller --------------------------------------------------------------------

// str, bytes or anything with a buffer, as UTF-8.
struct Text {
  PyObject *object;
  Py_buffer buffer{};
  std::string_view utf8;

  explicit Text(PyObject *o) : object(o) {
    if (PyUnicode_Check(o)) {
      Py_ssize_t n;
      const char *p = PyUnicode_AsUTF8AndSize(o, &n);
      if (!p) throw PythonError{};
      utf8 = {p, static_cast<size_t>(n)};
    } else if (PyBytes_Check(o)) {
      utf8 = {PyBytes_AS_STRING(o), static_cast<size_t>(PyBytes_GET_SIZE(o))};
    } else if (PyObject_CheckBuffer(o)) {
      if (PyObject_GetBuffer(o, &buffer, PyBUF_SIMPLE)) throw PythonError{};
      utf8 = {buffer.len ? static_cast<const char *>(buffer.buf) : "",
              static_cast<size_t>(buffer.len)};
    } else {
      PyErr_Format(PyExc_TypeError, "the JSON must be str or bytes, not %.80s",
                   Py_TYPE(o)->tp_name);
      throw PythonError{};
    }
  }
  Text(const Text &) = delete;
  ~Text() {
    if (buffer.obj) PyBuffer_Release(&buffer);
  }
};

// As json.loads() reports it. Its position counts characters, ours counts bytes.
void set_decode_error(const qbuem::parse_error &e, const Text &text) {
  std::string message = e.what();
  // "RFC 8259 violation at line 1 column 3 (byte offset 2): trailing comma in array"
  if (const size_t reason = message.find("): "); reason != message.npos)
    message.erase(0, reason + 3);
  else if (const size_t at = message.rfind(" at line "); at != message.npos)
    message.resize(at);
  const auto decode = [](std::string_view s) {
    return PyUnicode_DecodeUTF8(s.data(), static_cast<Py_ssize_t>(s.size()), "replace");
  };
  Ref before(decode(text.utf8.substr(0, e.offset())));
  if (!before) return;
  Ref all(PyUnicode_Check(text.object) ? Py_NewRef(text.object) : decode(text.utf8));
  if (!all) return;
  Ref error(PyObject_CallFunction(decode_error, "sOn", message.c_str(), all.get(),
                                  PyUnicode_GET_LENGTH(before.get())));
  if (error) PyErr_SetObject(decode_error, error.get());
}

// Runs f() and turns what it throws into a Python exception.
template <typename F> PyObject *guarded(F f, const Text *text = nullptr) noexcept {
  try {
    return f();
  } catch (const PythonError &) {
  } catch (const std::bad_alloc &) {
    PyErr_NoMemory();
  } catch (const qbuem::parse_error &e) {
    if (text)
      set_decode_error(e, *text);
    else
      PyErr_SetString(PyExc_ValueError, e.what());
  } catch (const std::exception &e) {
    PyErr_SetString(PyExc_ValueError, e.what());
  }
  return nullptr;
}

// A function of one or more texts.
template <typename F> PyObject *with_text(PyObject *o, F f) noexcept {
  try {
    const Text text(o);
    return guarded([&] { return f(text); }, &text);
  } catch (const PythonError &) {
    return nullptr;
  }
}

// -- JSON to Python --------------------------------------------------------------------------

bool is_ascii(const char *p, size_t n) noexcept {
  uint64_t bits = 0;
  for (; n >= 8; p += 8, n -= 8) {
    uint64_t word;
    std::memcpy(&word, p, 8);
    bits |= word;
  }
  for (; n; ++p, --n) bits |= static_cast<unsigned char>(*p) & 0x80u;
  return !(bits & 0x8080808080808080u);
}

// Text with characters from U+0100 to U+FFFF, as most of the world writes: two bytes each.
// NULL if it is not of that kind.
PyObject *new_two_byte_str(std::string_view s) {
  unsigned char highest = 0;
  size_t inner = 0; // bytes that are not the first of their character
  for (const char c : s) {
    const auto b = static_cast<unsigned char>(c);
    highest = b > highest ? b : highest;
    inner += (b & 0xC0) == 0x80;
  }
  if (highest < 0xC4 || highest >= 0xF0) return nullptr;
  PyObject *o = checked(PyUnicode_New(static_cast<Py_ssize_t>(s.size() - inner), 0xFFFF));
  Py_UCS2 *out = PyUnicode_2BYTE_DATA(o);
  const auto *in = reinterpret_cast<const unsigned char *>(s.data()), *const end = in + s.size();
  while (in < end) { // the parser has checked that it is UTF-8
    if (*in >= 0xE0) {
      *out++ = static_cast<Py_UCS2>((in[0] & 0x0F) << 12 | (in[1] & 0x3F) << 6 | (in[2] & 0x3F));
      in += 3;
    } else if (*in < 0x80) {
      *out++ = *in++;
    } else {
      *out++ = static_cast<Py_UCS2>((in[0] & 0x1F) << 6 | (in[1] & 0x3F));
      in += 2;
    }
  }
  return o;
}

// `s` is valid UTF-8.
PyObject *new_str(std::string_view s) {
  const auto n = static_cast<Py_ssize_t>(s.size());
  if (is_ascii(s.data(), s.size())) {
    PyObject *o = checked(PyUnicode_New(n, 127));
    if (n) std::memcpy(PyUnicode_1BYTE_DATA(o), s.data(), s.size());
    return o;
  }
  if (PyObject *o = new_two_byte_str(s)) return o;
  return checked(PyUnicode_DecodeUTF8(s.data(), n, nullptr));
}

// Keys repeat: the same string object is used again, and its hash with it.
struct KeyCache {
  static constexpr size_t kLongest = 32, kSlots = 2048;
  struct Slot {
    PyObject *key = nullptr;
    uint32_t size = 0;
    char raw[kLongest];
  };
  Slot slots[kSlots];

  PyObject *get(std::string_view raw) {
    if (raw.size() > kLongest || raw.empty()) return nullptr;
    uint64_t h = raw.size() * 0x9E3779B97F4A7C15u;
    for (size_t i = 0; i < raw.size(); i += 8) {
      uint64_t word = 0;
      std::memcpy(&word, raw.data() + i, raw.size() - i < 8 ? raw.size() - i : 8);
      h = (h ^ word) * 0xFF51AFD7ED558CCDu;
      h ^= h >> 32;
    }
    Slot &slot = slots[h % kSlots];
    if (slot.size == raw.size() && !std::memcmp(slot.raw, raw.data(), raw.size()))
      return Py_NewRef(slot.key);
    PyObject *key = make(raw);
    if (PyObject_Hash(key) == -1) { // computed once, kept in the string
      Py_DECREF(key);
      throw PythonError{};
    }
    Py_XDECREF(slot.key);
    slot.key = Py_NewRef(key);
    slot.size = static_cast<uint32_t>(raw.size());
    std::memcpy(slot.raw, raw.data(), raw.size());
    return key;
  }

  static PyObject *make(std::string_view raw) {
    if (!raw.empty() && std::memchr(raw.data(), '\\', raw.size())) {
      thread_local std::string decoded;
      core::detail::assign_decoded(decoded, raw);
      return new_str(decoded);
    }
    return new_str(raw);
  }
};
KeyCache keys;

struct Builder {
  const char *text, *end;
  std::vector<PyObject *> pending; // elements of the lists that are being built

  Builder(std::string_view source) : text(source.data()), end(source.data() + source.size()) {}
  ~Builder() {
    for (PyObject *o : pending) Py_DECREF(o);
  }

  PyObject *integer(std::string_view digits) {
    if (digits.size() <= 18) {
      const bool negative = digits[0] == '-';
      int64_t v = 0;
      for (size_t i = negative; i < digits.size(); ++i) v = v * 10 + (digits[i] - '0');
      return checked(PyLong_FromLongLong(negative ? -v : v));
    }
    return checked(PyLong_FromString(std::string(digits).c_str(), nullptr, 10));
  }

  double real(std::string_view token) const {
    const char *p = token.data();
    double d;
    if (p - text >= 16 && end - p >= 16 && // it loads whole words around the number
        core::detail::qj_nc::parse_f64_known(p, p + token.size(), d))
      return d;
    return core::detail::qj_nc::parse_f64(p, end);
  }

  // The value of the node; `node` is behind the value afterwards.
  PyObject *value(const TapeNode *&node) {
    const TapeNode n = *node++;
    const std::string_view token(text + n.offset, n.length());
    switch (n.type()) {
    case TapeNodeType::BooleanTrue: return Py_NewRef(Py_True);
    case TapeNodeType::BooleanFalse: return Py_NewRef(Py_False);
    case TapeNodeType::Integer: return integer(token);
    case TapeNodeType::NumberRaw: return checked(PyFloat_FromDouble(real(token)));
    case TapeNodeType::StringRaw: return KeyCache::make(token);
    case TapeNodeType::ArrayStart: {
      const size_t first = pending.size();
      while (node->type() != TapeNodeType::ArrayEnd) {
        Ref element(value(node));
        pending.push_back(element.get());
        element.release();
      }
      ++node;
      const size_t count = pending.size() - first;
      PyObject *list = checked(PyList_New(static_cast<Py_ssize_t>(count)));
      for (size_t i = 0; i < count; ++i)
        PyList_SET_ITEM(list, static_cast<Py_ssize_t>(i), pending[first + i]);
      pending.resize(first);
      return list;
    }
    case TapeNodeType::ObjectStart: {
      Ref dict(checked(PyDict_New()));
      while (node->type() != TapeNodeType::ObjectEnd) {
        const std::string_view raw(text + node->offset, node->length());
        ++node;
        PyObject *cached = keys.get(raw);
        Ref key(cached ? cached : KeyCache::make(raw));
        Ref member(value(node));
        if (PyDict_SetItem(dict.get(), key.get(), member.get())) throw PythonError{};
      }
      ++node;
      return dict.release();
    }
    default: return Py_NewRef(Py_None);
    }
  }
};

// The document of loads(). Memory that one very large text needed is not kept.
struct Parsed {
  static inline std::unique_ptr<qbuem::Document> spare;
  std::unique_ptr<qbuem::Document> doc = std::move(spare);
  explicit Parsed(std::string_view text) {
    if (!doc) doc = std::make_unique<qbuem::Document>();
    qbuem::parse_strict(*doc, text);
  }
  ~Parsed() {
    if (doc->state()->source.size() <= (4u << 20)) spare = std::move(doc);
  }
  const TapeNode *tape() const { return doc->state()->tape.base; }
};

PyObject *loads(PyObject *, PyObject *arg) {
  return with_text(arg, [](const Text &text) {
    const Parsed parsed(text.utf8);
    const TapeNode *node = parsed.tape();
    return Builder(text.utf8).value(node);
  });
}

// -- Python to JSON --------------------------------------------------------------------------

std::string_view utf8(PyObject *str) {
  if (PyUnicode_IS_COMPACT_ASCII(str))
    return {reinterpret_cast<const char *>(PyUnicode_1BYTE_DATA(str)),
            static_cast<size_t>(PyUnicode_GET_LENGTH(str))};
  Py_ssize_t n;
  const char *p = PyUnicode_AsUTF8AndSize(str, &n);
  if (!p) throw PythonError{};
  return {p, static_cast<size_t>(n)};
}

struct Dumper {
  static constexpr int kDeepest = 1000; // the parser takes 1088
  core::detail::FastWriter out;
  PyObject *fallback; // default=, or NULL
  bool sort_keys;
  int depth = 0;

  Dumper(std::string &s, PyObject *fallback, bool sort_keys)
      : out(s), fallback(fallback), sort_keys(sort_keys) {}

  void string(std::string_view s) { core::detail::append_json(out, s); }

  void integer(PyObject *o) {
    int overflow;
    const long long v = PyLong_AsLongLongAndOverflow(o, &overflow);
    if (!overflow) {
      if (v == -1 && PyErr_Occurred()) throw PythonError{};
      return core::detail::append_json(out, static_cast<int64_t>(v));
    }
    Ref digits(checked(PyLong_Type.tp_repr(o)));
    const std::string_view s = utf8(digits.get());
    out.write(s.data(), s.size());
  }

  void real(double d) {
    if (!std::isfinite(d)) raise(PyExc_ValueError, "JSON has no NaN and no infinity");
    char *const begin = out.room(48);
    char *end = core::detail::put_number_(begin, d);
    // A float has to be a float again after reading it.
    if (std::string_view(begin, static_cast<size_t>(end - begin)).find_first_of(".eE") ==
        std::string_view::npos) {
      std::memcpy(end, ".0", 2);
      end += 2;
    }
    out.commit(end);
  }

  void key(PyObject *k) {
    if (PyUnicode_Check(k)) return string(utf8(k));
    out.put('"');
    if (k == Py_True)
      out.write("true", 4);
    else if (k == Py_False)
      out.write("false", 5);
    else if (k == Py_None)
      out.write("null", 4);
    else if (PyLong_Check(k))
      integer(k);
    else if (PyFloat_Check(k))
      real(PyFloat_AS_DOUBLE(k));
    else {
      PyErr_Format(PyExc_TypeError, "keys must be str, int, float, bool or None, not %.80s",
                   Py_TYPE(k)->tp_name);
      throw PythonError{};
    }
    out.put('"');
  }

  void enter() {
    if (++depth > kDeepest)
      raise(PyExc_ValueError, "nested more than 1000 levels deep, or an object contains itself");
  }

  void dict(PyObject *o) {
    enter();
    out.put('{');
    bool first = true;
    const auto member = [&](PyObject *k, PyObject *v) {
      if (!first) out.put(',');
      first = false;
      key(k);
      out.put(':');
      value(v);
    };
    if (sort_keys) {
      Ref items(checked(PyDict_Items(o)));
      if (PyList_Sort(items.get())) throw PythonError{};
      for (Py_ssize_t i = 0; i < PyList_GET_SIZE(items.get()); ++i) {
        PyObject *item = PyList_GET_ITEM(items.get(), i);
        member(PyTuple_GET_ITEM(item, 0), PyTuple_GET_ITEM(item, 1));
      }
    } else {
      PyObject *k, *v;
      Py_ssize_t at = 0;
      const Py_ssize_t size = PyDict_GET_SIZE(o);
      while (PyDict_Next(o, &at, &k, &v)) {
        const Ref hold_key(Py_NewRef(k)), hold_value(Py_NewRef(v)); // default= may change o
        member(k, v);
        if (PyDict_GET_SIZE(o) != size)
          raise(PyExc_RuntimeError, "dictionary changed size during iteration");
      }
    }
    out.put('}');
    --depth;
  }

  // PySequence_Fast_* take lists and tuples.
  void sequence(PyObject *o) {
    enter();
    out.put('[');
    for (Py_ssize_t i = 0; i < PySequence_Fast_GET_SIZE(o); ++i) {
      if (i) out.put(',');
      const Ref element(Py_NewRef(PySequence_Fast_GET_ITEM(o, i)));
      value(element.get());
    }
    out.put(']');
    --depth;
  }

  void value(PyObject *o) {
    PyTypeObject *const type = Py_TYPE(o);
    if (type == &PyUnicode_Type) return string(utf8(o));
    if (type == &PyLong_Type) return integer(o);
    if (type == &PyFloat_Type) return real(PyFloat_AS_DOUBLE(o));
    if (type == &PyDict_Type) return dict(o);
    if (type == &PyList_Type || type == &PyTuple_Type) return sequence(o);
    if (o == Py_None) return out.write("null", 4);
    if (o == Py_True) return out.write("true", 4);
    if (o == Py_False) return out.write("false", 5);
    // Classes derived from them, for example IntEnum or OrderedDict.
    if (PyUnicode_Check(o)) return string(utf8(o));
    if (PyLong_Check(o)) return integer(o);
    if (PyFloat_Check(o)) return real(PyFloat_AS_DOUBLE(o));
    if (PyDict_Check(o)) return dict(o);
    if (PyList_Check(o) || PyTuple_Check(o)) return sequence(o);
    if (!fallback) {
      PyErr_Format(PyExc_TypeError, "Object of type %.80s is not JSON serializable",
                   type->tp_name);
      throw PythonError{};
    }
    enter();
    Ref other(checked(PyObject_CallOneArg(fallback, o)));
    value(other.get());
    --depth;
  }
};

PyObject *dump(PyObject *args, PyObject *kwargs, const char *format, bool bytes) {
  static const char *names[] = {"obj", "default", "indent", "sort_keys", nullptr};
  PyObject *obj, *fallback = nullptr, *indent = Py_None;
  int sort_keys = 0;
  if (!PyArg_ParseTupleAndKeywords(args, kwargs, format, const_cast<char **>(names), &obj,
                                   &fallback, &indent, &sort_keys))
    return nullptr;
  return guarded([&] {
    long spaces = 0;
    if (indent != Py_None) {
      spaces = PyLong_AsLong(indent);
      if (spaces == -1 && PyErr_Occurred()) throw PythonError{};
      if (spaces < 0 || spaces > 16) raise(PyExc_ValueError, "indent must be from 0 to 16");
    }
    std::string s;
    Dumper(s, fallback == Py_None ? nullptr : fallback, sort_keys != 0).value(obj);
    if (spaces) {
      qbuem::Document doc;
      s = qbuem::parse_strict(doc, std::string_view(s)).dump(static_cast<int>(spaces));
    }
    return bytes ? checked(PyBytes_FromStringAndSize(s.data(), static_cast<Py_ssize_t>(s.size())))
                 : new_str(s);
  });
}

PyObject *dumps(PyObject *, PyObject *args, PyObject *kwargs) {
  return dump(args, kwargs, "O|$OOp:dumps", false);
}
PyObject *dumpb(PyObject *, PyObject *args, PyObject *kwargs) {
  return dump(args, kwargs, "O|$OOp:dumpb", true);
}

// -- Text to text ----------------------------------------------------------------------------

PyObject *validate(PyObject *, PyObject *arg) {
  try {
    const Text text(arg);
    try {
      qbuem::rfc8259::validate(text.utf8);
    } catch (const std::runtime_error &) {
      Py_RETURN_FALSE;
    }
    Py_RETURN_TRUE;
  } catch (const PythonError &) {
    // A str that has no UTF-8 is not JSON either.
    if (!PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) return nullptr;
    PyErr_Clear();
    Py_RETURN_FALSE;
  }
}

PyObject *canonicalize(PyObject *, PyObject *arg) {
  return with_text(arg, [](const Text &t) { return new_str(qbuem::canonicalize(t.utf8)); });
}

PyObject *diff(PyObject *, PyObject *args) {
  PyObject *from, *to;
  if (!PyArg_ParseTuple(args, "OO:diff", &from, &to)) return nullptr;
  return with_text(from, [&](const Text &a) {
    return with_text(to, [&](const Text &b) { return new_str(qbuem::diff(a.utf8, b.utf8)); });
  });
}

PyObject *apply_patch(PyObject *, PyObject *args) {
  PyObject *json, *patch;
  if (!PyArg_ParseTuple(args, "OO:apply_patch", &json, &patch)) return nullptr;
  return with_text(json, [&](const Text &a) {
    return with_text(patch,
                     [&](const Text &b) { return new_str(qbuem::apply_patch(a.utf8, b.utf8)); });
  });
}

// -- Value: a parsed text that is turned into objects only where you look ------------------------

struct Source {
  Ref owner; // of the text: a str or bytes object
  std::string_view text;
  qbuem::Document doc;
};

struct ValueObject {
  PyObject_HEAD
  std::shared_ptr<Source> source;
  uint32_t index;
  const TapeNode *node() const { return source->doc.state()->tape.base + index; }
  qbuem::Value value() const { return qbuem::Value(source->doc.state(), index); }
};

extern PyTypeObject ValueType;

PyObject *new_value(const std::shared_ptr<Source> &source, uint32_t index) {
  auto *self = reinterpret_cast<ValueObject *>(checked(ValueType.tp_alloc(&ValueType, 0)));
  new (&self->source) std::shared_ptr<Source>(source);
  self->index = index;
  return reinterpret_cast<PyObject *>(self);
}

ValueObject *as_value(PyObject *o) { return reinterpret_cast<ValueObject *>(o); }

void value_free(PyObject *self) {
  as_value(self)->source.~shared_ptr();
  Py_TYPE(self)->tp_free(self);
}

PyObject *to_python(const ValueObject *self) {
  const TapeNode *node = self->node();
  return Builder(self->source->text).value(node);
}

// Arrays and objects as a Value, everything else as what it is.
PyObject *give(const std::shared_ptr<Source> &source, uint32_t index) {
  const TapeNode *node = source->doc.state()->tape.base + index;
  if (node->type() == TapeNodeType::ArrayStart || node->type() == TapeNodeType::ObjectStart)
    return new_value(source, index);
  return Builder(source->text).value(node);
}

PyObject *parse(PyObject *, PyObject *arg) {
  return with_text(arg, [&](const Text &text) {
    auto source = std::make_shared<Source>();
    if (PyUnicode_Check(arg) || PyBytes_CheckExact(arg)) { // they cannot change
      source->owner.reset(Py_NewRef(arg));
      source->text = text.utf8;
    } else {
      source->owner.reset(checked(PyBytes_FromStringAndSize(
          text.utf8.data(), static_cast<Py_ssize_t>(text.utf8.size()))));
      source->text = {PyBytes_AS_STRING(source->owner.get()), text.utf8.size()};
    }
    qbuem::parse_strict(source->doc, source->text);
    return new_value(source, 0);
  });
}

Py_ssize_t value_len(PyObject *self) {
  const qbuem::Value v = as_value(self)->value();
  return v.is_array() || v.is_object() ? static_cast<Py_ssize_t>(v.size()) : 0;
}

// What is at the key or index, or an invalid value. Throws for a key of a wrong type.
qbuem::Value find(const ValueObject *self, PyObject *key) {
  const qbuem::Value v = self->value();
  if (v.is_object()) {
    if (!PyUnicode_Check(key)) raise(PyExc_TypeError, "keys of a JSON object are str");
    return v[utf8(key)];
  }
  if (!v.is_array()) raise(PyExc_TypeError, "neither an array nor an object");
  if (!PyIndex_Check(key)) raise(PyExc_TypeError, "indices of a JSON array are int");
  Py_ssize_t i = PyNumber_AsSsize_t(key, PyExc_IndexError);
  if (i == -1 && PyErr_Occurred()) throw PythonError{};
  if (i < 0) i += static_cast<Py_ssize_t>(v.size());
  return i < 0 ? qbuem::Value() : v[static_cast<size_t>(i)];
}

PyObject *value_getitem(PyObject *self, PyObject *key) {
  return guarded([&] {
    const qbuem::Value found = find(as_value(self), key);
    if (!found.is_valid()) {
      if (PyUnicode_Check(key))
        PyErr_SetObject(PyExc_KeyError, key);
      else
        PyErr_SetString(PyExc_IndexError, "array index out of range");
      throw PythonError{};
    }
    return give(as_value(self)->source, found.index());
  });
}

PyObject *value_get(PyObject *self, PyObject *args) {
  PyObject *key, *otherwise = Py_None;
  if (!PyArg_ParseTuple(args, "O|O:get", &key, &otherwise)) return nullptr;
  return guarded([&] {
    const qbuem::Value found = find(as_value(self), key);
    return found.is_valid() ? give(as_value(self)->source, found.index()) : Py_NewRef(otherwise);
  });
}

PyObject *value_at(PyObject *self, PyObject *pointer) {
  return guarded([&] {
    if (!PyUnicode_Check(pointer)) raise(PyExc_TypeError, "a JSON Pointer is a str");
    const std::string_view p = utf8(pointer);
    const qbuem::Value found = p.empty() ? as_value(self)->value() : as_value(self)->value().at(p);
    if (!found.is_valid()) {
      PyErr_SetObject(PyExc_KeyError, pointer);
      throw PythonError{};
    }
    return give(as_value(self)->source, found.index());
  });
}

PyObject *value_query(PyObject *self, PyObject *path) {
  return guarded([&] {
    if (!PyUnicode_Check(path)) raise(PyExc_TypeError, "a JSONPath is a str");
    Ref list(checked(PyList_New(0)));
    for (const qbuem::Value &match : qbuem::query(as_value(self)->value(), utf8(path))) {
      const Ref item(give(as_value(self)->source, match.index()));
      if (PyList_Append(list.get(), item.get())) throw PythonError{};
    }
    return list.release();
  });
}

int value_contains(PyObject *self, PyObject *key) {
  bool found = false;
  Ref ok(guarded([&] {
    const qbuem::Value v = as_value(self)->value();
    if (!v.is_object()) raise(PyExc_TypeError, "'in' looks for a key of a JSON object");
    found = find(as_value(self), key).is_valid();
    return Py_NewRef(Py_None);
  }));
  return ok ? found : -1;
}

enum class Walk { Keys, Values, Items };

struct WalkObject {
  PyObject_HEAD
  std::shared_ptr<Source> source;
  uint32_t at;
  bool object;
  Walk what;
};

extern PyTypeObject WalkType;

uint32_t behind(const std::shared_ptr<Source> &source, uint32_t index) {
  const TapeNode *base = source->doc.state()->tape.base, *n = base + index;
  if (n->type() != TapeNodeType::ArrayStart && n->type() != TapeNodeType::ObjectStart)
    return index + 1;
  if (n->length()) return index + n->length();
  for (++index; base[index].type() != TapeNodeType::ArrayEnd &&
                base[index].type() != TapeNodeType::ObjectEnd;)
    index = behind(source, index);
  return index + 1;
}

PyObject *walk(PyObject *self, Walk what) {
  return guarded([&] {
    const ValueObject *v = as_value(self);
    const TapeNodeType type = v->node()->type();
    if (type != TapeNodeType::ObjectStart &&
        (type != TapeNodeType::ArrayStart || what == Walk::Items))
      raise(PyExc_TypeError, "not a JSON object");
    auto *it = reinterpret_cast<WalkObject *>(checked(WalkType.tp_alloc(&WalkType, 0)));
    new (&it->source) std::shared_ptr<Source>(v->source);
    it->at = v->index + 1;
    it->object = type == TapeNodeType::ObjectStart;
    it->what = what;
    return reinterpret_cast<PyObject *>(it);
  });
}

PyObject *walk_next(PyObject *o) {
  return guarded([&]() -> PyObject * {
    auto *it = reinterpret_cast<WalkObject *>(o);
    const TapeNode *node = it->source->doc.state()->tape.base + it->at;
    if (node->type() == TapeNodeType::ArrayEnd || node->type() == TapeNodeType::ObjectEnd)
      return nullptr; // without an exception: the end
    Ref key;
    if (it->object) {
      if (it->what != Walk::Values)
        key.reset(KeyCache::make(it->source->text.substr(node->offset, node->length())));
      ++it->at;
    }
    const uint32_t at = it->at;
    it->at = behind(it->source, at);
    if (it->object && it->what == Walk::Keys) return key.release();
    Ref value(give(it->source, at));
    if (it->what != Walk::Items) return value.release();
    return checked(PyTuple_Pack(2, key.get(), value.get()));
  });
}

void walk_free(PyObject *self) {
  reinterpret_cast<WalkObject *>(self)->source.~shared_ptr();
  Py_TYPE(self)->tp_free(self);
}

PyObject *value_iter(PyObject *self) {
  const bool array = as_value(self)->node()->type() == TapeNodeType::ArrayStart;
  return walk(self, array ? Walk::Values : Walk::Keys);
}

PyObject *value_repr(PyObject *self) {
  return guarded([&] {
    std::string s = as_value(self)->value().dump();
    Ref text(new_str(s));
    return PyUnicode_GET_LENGTH(text.get()) > 200
               ? checked(PyUnicode_FromFormat("<qbuem_json.Value %.200U...>", text.get()))
               : checked(PyUnicode_FromFormat("<qbuem_json.Value %U>", text.get()));
  });
}

PyMethodDef value_methods[] = {
    {"get", value_get, METH_VARARGS,
     "get(key, default=None)\n--\n\nWhat is at the key or index, or the default."},
    {"at", value_at, METH_O, "at(pointer)\n--\n\nWhat a JSON Pointer (RFC 6901) leads to."},
    {"query", value_query, METH_O,
     "query(path)\n--\n\nA list of all values that a JSONPath (RFC 9535) selects."},
    {"keys", [](PyObject *s, PyObject *) {
       if (as_value(s)->node()->type() == TapeNodeType::ObjectStart) return walk(s, Walk::Keys);
       PyErr_SetString(PyExc_TypeError, "not a JSON object");
       return static_cast<PyObject *>(nullptr);
     }, METH_NOARGS, "keys()\n--\n\nThe keys of an object, one after the other."},
    {"values", [](PyObject *s, PyObject *) { return walk(s, Walk::Values); }, METH_NOARGS,
     "values()\n--\n\nThe members of an object or the elements of an array."},
    {"items", [](PyObject *s, PyObject *) { return walk(s, Walk::Items); }, METH_NOARGS,
     "items()\n--\n\nPairs of key and value of an object."},
    {"to_python", [](PyObject *s, PyObject *) {
       return guarded([&] { return to_python(as_value(s)); });
     }, METH_NOARGS, "to_python()\n--\n\nAll of it as dict, list and so on."},
    {"dumps", [](PyObject *s, PyObject *) {
       return guarded([&] { return new_str(as_value(s)->value().dump()); });
     }, METH_NOARGS, "dumps()\n--\n\nIts JSON without white space."},
    {}};

PySequenceMethods value_sequence = [] {
  PySequenceMethods m{};
  m.sq_contains = value_contains;
  return m;
}();
PyMappingMethods value_mapping = [] {
  PyMappingMethods m{};
  m.mp_length = value_len;
  m.mp_subscript = value_getitem;
  return m;
}();

PyTypeObject ValueType = [] {
  PyTypeObject t{PyVarObject_HEAD_INIT(nullptr, 0)};
  t.tp_name = "qbuem_json.Value";
  t.tp_doc = "An array or object of a text that parse() has read.";
  t.tp_basicsize = sizeof(ValueObject);
  t.tp_flags = Py_TPFLAGS_DEFAULT;
  t.tp_dealloc = value_free;
  t.tp_methods = value_methods;
  t.tp_as_sequence = &value_sequence;
  t.tp_as_mapping = &value_mapping;
  t.tp_iter = value_iter;
  t.tp_repr = value_repr;
  return t;
}();

PyTypeObject WalkType = [] {
  PyTypeObject t{PyVarObject_HEAD_INIT(nullptr, 0)};
  t.tp_name = "qbuem_json.Iterator";
  t.tp_basicsize = sizeof(WalkObject);
  t.tp_flags = Py_TPFLAGS_DEFAULT;
  t.tp_dealloc = walk_free;
  t.tp_iter = PyObject_SelfIter;
  t.tp_iternext = walk_next;
  return t;
}();

PyCFunction with_keywords(PyCFunctionWithKeywords f) {
  return reinterpret_cast<PyCFunction>(reinterpret_cast<void (*)()>(f));
}

PyMethodDef functions[] = {
    {"loads", loads, METH_O, "loads(json)\n--\n\nThe Python objects that a JSON text describes."},
    {"dumps", with_keywords(dumps), METH_VARARGS | METH_KEYWORDS,
     "dumps(obj, *, default=None, indent=None, sort_keys=False)\n--\n\nThe JSON of an object, "
     "as str."},
    {"dumpb", with_keywords(dumpb), METH_VARARGS | METH_KEYWORDS,
     "dumpb(obj, *, default=None, indent=None, sort_keys=False)\n--\n\nThe JSON of an object, "
     "as UTF-8 bytes."},
    {"parse", parse, METH_O,
     "parse(json)\n--\n\nChecks and reads a text, but makes objects only of what you look at."},
    {"validate", validate, METH_O, "validate(json)\n--\n\nWhether it is valid JSON (RFC 8259)."},
    {"canonicalize", canonicalize, METH_O,
     "canonicalize(json)\n--\n\nThe one form for signatures and hashes (RFC 8785)."},
    {"diff", diff, METH_VARARGS,
     "diff(old, new)\n--\n\nThe JSON Patch (RFC 6902) that turns one text into the other."},
    {"apply_patch", apply_patch, METH_VARARGS,
     "apply_patch(json, patch)\n--\n\nApplies a JSON Patch (RFC 6902): all of it or nothing."},
    {}};

PyModuleDef module = {PyModuleDef_HEAD_INIT, "qbuem_json._native", nullptr, -1, functions,
                      nullptr, nullptr, nullptr, nullptr};

} // namespace

PyMODINIT_FUNC PyInit__native() {
  if (PyType_Ready(&ValueType) || PyType_Ready(&WalkType)) return nullptr;
  Ref json(PyImport_ImportModule("json"));
  if (!json || !(decode_error = PyObject_GetAttrString(json.get(), "JSONDecodeError")))
    return nullptr;
  Ref m(PyModule_Create(&module));
  if (!m) return nullptr;
  if (PyModule_AddObjectRef(m.get(), "Value", reinterpret_cast<PyObject *>(&ValueType)) ||
      PyModule_AddObjectRef(m.get(), "JSONDecodeError", decode_error))
    return nullptr;
  return m.release();
}
