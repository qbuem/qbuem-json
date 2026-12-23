/*
 * qbuem_json_c.h: qbuem-json for C, and for every language that can call C.
 *
 * Three groups of functions:
 *   text      whole texts in, whole texts out: validate, minify, canonicalize, query, ...
 *   document  parse a text, look at its values, change them, write it again
 *   tape      parse into memory of the caller and read it there without further calls.
 *             The Python, Go and Rust packages are built on this one.
 *
 * Input is strict JSON (RFC 8259) in UTF-8. Texts are given with their length and need no
 * terminating zero. No function throws or ends the program.
 *
 * A function that fails says so in its result. qbuem_json_last_error() has the reason, and
 * belongs to the calling thread.
 *
 * Threads: different documents may be used at the same time, one document may not.
 */
#ifndef QBUEM_JSON_C_H
#define QBUEM_JSON_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#define QBUEM_JSON_API
#else
#define QBUEM_JSON_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The version of the library that is loaded, for example "2.0.0". */
QBUEM_JSON_API const char *qbuem_json_version(void);

/* -- Errors --------------------------------------------------------------------------- */

typedef struct {
  size_t offset; /* of the byte in the text that is wrong; 0 if the text is not to blame */
  size_t line;   /* from 1; 0 if there is no position */
  size_t column; /* from 1, in bytes */
  char message[232];
} QbuemJSONError;

/* Why the last call in this thread that failed did so. Never NULL. */
QBUEM_JSON_API const QbuemJSONError *qbuem_json_last_error(void);

/* -- Text ----------------------------------------------------------------------------- */

/* 1 if the text is valid JSON, otherwise 0. */
QBUEM_JSON_API int qbuem_json_validate(const char *json, size_t len);

/*
 * These return a new text with a terminating zero, to be given to qbuem_json_free(), or
 * NULL if they fail. *out_len may be NULL.
 */
/* Without white space, or indented if indent > 0. */
QBUEM_JSON_API char *qbuem_json_format(const char *json, size_t len, int indent, size_t *out_len);
/* The one form for signatures and hashes (RFC 8785). */
QBUEM_JSON_API char *qbuem_json_canonicalize(const char *json, size_t len, size_t *out_len);
/* An array of all values that a JSONPath (RFC 9535) selects. */
QBUEM_JSON_API char *qbuem_json_query(const char *json, size_t len, const char *path,
                                      size_t path_len, size_t *out_len);
/* The JSON Patch (RFC 6902) that turns one text into the other. */
QBUEM_JSON_API char *qbuem_json_diff(const char *from, size_t from_len, const char *to,
                                     size_t to_len, size_t *out_len);
/* All of the patch is applied, or it fails. */
QBUEM_JSON_API char *qbuem_json_patch(const char *json, size_t len, const char *patch,
                                      size_t patch_len, size_t *out_len);
QBUEM_JSON_API void qbuem_json_free(char *text);

/* -- Document ------------------------------------------------------------------------- */

typedef struct QbuemJSONDocument_ QbuemJSONDocument;

/*
 * A value in a document. Copy it freely; there is nothing to free. It is valid until its
 * document is parsed into again or destroyed. Values that are not there (a missing key, an
 * index out of range) are of the type QBUEM_JSON_TYPE_INVALID, and so is everything that
 * is looked up in them: only the end of a chain has to be checked.
 */
typedef struct {
  void *_state;
  uint32_t _index;
} QbuemJSONValue;

typedef enum {
  QBUEM_JSON_TYPE_INVALID = 0,
  QBUEM_JSON_TYPE_NULL = 1,
  QBUEM_JSON_TYPE_BOOL = 2,
  QBUEM_JSON_TYPE_INT = 3,    /* written without a fraction or an exponent */
  QBUEM_JSON_TYPE_DOUBLE = 4,
  QBUEM_JSON_TYPE_STRING = 5,
  QBUEM_JSON_TYPE_ARRAY = 6,
  QBUEM_JSON_TYPE_OBJECT = 7
} QbuemJSONType;

/* NULL if there is no memory. */
QBUEM_JSON_API QbuemJSONDocument *qbuem_json_doc_create(void);
QBUEM_JSON_API void qbuem_json_doc_destroy(QbuemJSONDocument *doc);

/* Copies the text and parses it. Use a document again: its memory is kept. */
QBUEM_JSON_API QbuemJSONValue qbuem_json_parse(QbuemJSONDocument *doc, const char *json,
                                               size_t len);
QBUEM_JSON_API QbuemJSONValue qbuem_json_root(const QbuemJSONDocument *doc);

QBUEM_JSON_API QbuemJSONType qbuem_json_type(QbuemJSONValue val);
QBUEM_JSON_API int qbuem_json_is_valid(QbuemJSONValue val);

/* These set *out and return 1, or return 0 if the value is not of that type or too large. */
QBUEM_JSON_API int qbuem_json_get_bool(QbuemJSONValue val, int *out);
QBUEM_JSON_API int qbuem_json_get_int64(QbuemJSONValue val, int64_t *out);
QBUEM_JSON_API int qbuem_json_get_uint64(QbuemJSONValue val, uint64_t *out);
QBUEM_JSON_API int qbuem_json_get_double(QbuemJSONValue val, double *out); /* any number */

/*
 * The text of a string, escapes decoded, with a terminating zero. NULL if it is not a
 * string. It belongs to the document and lives as long as the value does.
 */
QBUEM_JSON_API const char *qbuem_json_get_string(QbuemJSONDocument *doc, QbuemJSONValue val,
                                                 size_t *out_len);

/* Elements of an array or members of an object, otherwise 0. */
QBUEM_JSON_API size_t qbuem_json_size(QbuemJSONValue val);
QBUEM_JSON_API QbuemJSONValue qbuem_json_at_index(QbuemJSONValue val, size_t index);
/* Of members with the same key the first one is found. */
QBUEM_JSON_API QbuemJSONValue qbuem_json_at_key(QbuemJSONValue val, const char *key);
/* A JSON Pointer (RFC 6901), for example "/users/0/name". */
QBUEM_JSON_API QbuemJSONValue qbuem_json_at_pointer(QbuemJSONValue val, const char *pointer);

/* Goes through an array or an object: while (qbuem_json_iter_next(it)) ... */
typedef struct QbuemJSONIter_ QbuemJSONIter;
/* NULL if it is neither. Do not change the array or object meanwhile. */
QBUEM_JSON_API QbuemJSONIter *qbuem_json_iter_create(QbuemJSONValue container);
QBUEM_JSON_API int qbuem_json_iter_next(QbuemJSONIter *it);
/* The decoded key, valid until the next step. NULL in an array. */
QBUEM_JSON_API const char *qbuem_json_iter_key(const QbuemJSONIter *it, size_t *out_len);
QBUEM_JSON_API QbuemJSONValue qbuem_json_iter_value(const QbuemJSONIter *it);
QBUEM_JSON_API void qbuem_json_iter_destroy(QbuemJSONIter *it);

/* JSON, indented if indent > 0. Valid until the next call of it for the document. */
QBUEM_JSON_API const char *qbuem_json_dump(QbuemJSONDocument *doc, QbuemJSONValue val,
                                           int indent, size_t *out_len);

/* -- Changing a document --------------------------------------------------------------- */

/* They return 1, or 0 if nothing was changed. */
QBUEM_JSON_API int qbuem_json_set_null(QbuemJSONValue val);
QBUEM_JSON_API int qbuem_json_set_bool(QbuemJSONValue val, int b);
QBUEM_JSON_API int qbuem_json_set_int64(QbuemJSONValue val, int64_t number);
QBUEM_JSON_API int qbuem_json_set_double(QbuemJSONValue val, double number);
QBUEM_JSON_API int qbuem_json_set_string(QbuemJSONValue val, const char *text, size_t len);
/* `json` is any JSON text, which is checked. */
QBUEM_JSON_API int qbuem_json_set_json(QbuemJSONValue val, const char *json, size_t len);
/* Changes the member `key` of an object, or adds it. */
QBUEM_JSON_API int qbuem_json_set_member(QbuemJSONValue object, const char *key,
                                         const char *json, size_t len);
QBUEM_JSON_API int qbuem_json_append(QbuemJSONValue array, const char *json, size_t len);
QBUEM_JSON_API int qbuem_json_erase_key(QbuemJSONValue object, const char *key);
QBUEM_JSON_API int qbuem_json_erase_index(QbuemJSONValue array, size_t index);

/* -- Tape ------------------------------------------------------------------------------ */

/*
 * Parses into memory of the caller. The result describes the text and needs no freeing and
 * no further calls, which is what makes it fast from languages where a call into C costs
 * something. The text is not copied: positions refer to it.
 *
 * Every node is 8 bytes, a uint64_t in the byte order of the machine:
 *
 *   bits  0-25  length of the token in bytes. In the first node of an array or object:
 *               number of nodes up to behind its end node, or 0 if there are 2^26 or more
 *   bits 26-27  not for you
 *   bits 28-31  QbuemJSONNode
 *   bits 32-63  position of the token in the text
 *
 * Nodes are in the order of the text; an object has a string node for each key, followed by
 * the value. The token of a string is what is between the quotes, escapes not decoded.
 *
 * `room` is the number of nodes there is memory for: QBUEM_JSON_TAPE_ROOM(len) is always
 * enough. Returns the number of nodes, or 0 if it fails.
 */
typedef enum {
  QBUEM_JSON_NODE_NULL = 0,
  QBUEM_JSON_NODE_TRUE = 1,
  QBUEM_JSON_NODE_FALSE = 2,
  QBUEM_JSON_NODE_INT = 3,
  QBUEM_JSON_NODE_STRING = 5,
  QBUEM_JSON_NODE_NUMBER = 6, /* with a fraction or an exponent */
  QBUEM_JSON_NODE_ARRAY = 7,
  QBUEM_JSON_NODE_ARRAY_END = 8,
  QBUEM_JSON_NODE_OBJECT = 9,
  QBUEM_JSON_NODE_OBJECT_END = 10
} QbuemJSONNode;

#define QBUEM_JSON_TAPE_ROOM(len) ((size_t)(len) + 66)

QBUEM_JSON_API size_t qbuem_json_tape(const char *json, size_t len, uint64_t *tape, size_t room);

#ifdef __cplusplus
}
#endif
#endif /* QBUEM_JSON_C_H */
