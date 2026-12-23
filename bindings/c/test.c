/* Tests of the C interface, in C. Ends with 1 if one fails. */
#include "qbuem_json_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed;
#define CHECK(x) ((x) ? (void)0 : (void)(failed = 1, printf("test.c:%d: %s\n", __LINE__, #x)))
#define TEXT(s) (s), sizeof(s) - 1

static void same(int line, char *got, const char *expected) {
  if (!got || strcmp(got, expected)) {
    printf("test.c:%d: got %s, expected %s\n", line, got ? got : "(null)", expected);
    failed = 1;
  }
  qbuem_json_free(got);
}
#define SAME(call, expected) same(__LINE__, call, expected)

static void texts(void) {
  CHECK(qbuem_json_validate(TEXT("[1,2]")));
  CHECK(!qbuem_json_validate(TEXT("[1,2,]")));
  CHECK(!qbuem_json_validate(NULL, 0));
  CHECK(!qbuem_json_validate(TEXT("\"\xff\"")));
  SAME(qbuem_json_format(TEXT(" { \"a\" : [ 1 ] } "), 0, NULL), "{\"a\":[1]}");
  SAME(qbuem_json_format(TEXT("[1]"), 2, NULL), "[\n  1\n]");
  SAME(qbuem_json_canonicalize(TEXT("{\"b\":1.0,\"a\":2}"), NULL), "{\"a\":2,\"b\":1}");
  SAME(qbuem_json_query(TEXT("{\"a\":[{\"b\":1},{\"b\":2}]}"), TEXT("$..b"), NULL), "[1,2]");
  SAME(qbuem_json_diff(TEXT("{\"a\":1}"), TEXT("{\"a\":2}"), NULL),
       "[{\"op\":\"replace\",\"path\":\"/a\",\"value\":2}]");
  SAME(qbuem_json_patch(TEXT("[1]"), TEXT("[{\"op\":\"add\",\"path\":\"/-\",\"value\":2}]"), NULL),
       "[1,2]");
  CHECK(!qbuem_json_patch(TEXT("[1]"), TEXT("[{\"op\":\"remove\",\"path\":\"/7\"}]"), NULL));
  CHECK(strlen(qbuem_json_last_error()->message) > 0);
  CHECK(!qbuem_json_format(TEXT("[1,\n  x]"), 0, NULL));
  CHECK(qbuem_json_last_error()->line == 2 && qbuem_json_last_error()->column == 3);
  CHECK(!qbuem_json_query(TEXT("[]"), TEXT("$["), NULL));
}

static void document(void) {
  QbuemJSONDocument *doc = qbuem_json_doc_create();
  const char *json = "{\"name\":\"a\\n\\u00e9\",\"k\\\"ey\":-5,\"big\":18446744073709551615,"
                     "\"pi\":3.25,\"ok\":true,\"none\":null,\"list\":[1,2,3]}";
  QbuemJSONValue root = qbuem_json_parse(doc, json, strlen(json));
  size_t n;
  int64_t i;
  uint64_t u;
  double d;
  int b;
  CHECK(qbuem_json_type(root) == QBUEM_JSON_TYPE_OBJECT && qbuem_json_size(root) == 7);
  const char *name = qbuem_json_get_string(doc, qbuem_json_at_key(root, "name"), &n);
  CHECK(n == 4 && !strcmp(name, "a\n\xc3\xa9"));
  CHECK(qbuem_json_get_int64(qbuem_json_at_key(root, "k\"ey"), &i) && i == -5);
  CHECK(!qbuem_json_get_uint64(qbuem_json_at_key(root, "k\"ey"), &u));
  CHECK(qbuem_json_get_uint64(qbuem_json_at_key(root, "big"), &u) && u == UINT64_MAX);
  CHECK(!qbuem_json_get_int64(qbuem_json_at_key(root, "big"), &i));
  CHECK(qbuem_json_get_double(qbuem_json_at_key(root, "pi"), &d) && d == 3.25);
  CHECK(qbuem_json_get_double(qbuem_json_at_key(root, "k\"ey"), &d) && d == -5);
  CHECK(qbuem_json_get_bool(qbuem_json_at_key(root, "ok"), &b) && b == 1);
  CHECK(!qbuem_json_get_bool(root, &b));
  CHECK(qbuem_json_type(qbuem_json_at_key(root, "none")) == QBUEM_JSON_TYPE_NULL);

  /* What is not there stays not there. */
  QbuemJSONValue nothing = qbuem_json_at_index(qbuem_json_at_key(root, "x"), 3);
  CHECK(!qbuem_json_is_valid(nothing) && qbuem_json_type(nothing) == QBUEM_JSON_TYPE_INVALID);
  CHECK(!qbuem_json_get_string(doc, nothing, &n) && !qbuem_json_get_int64(nothing, &i));
  CHECK(!qbuem_json_set_null(nothing) && !qbuem_json_dump(doc, nothing, 0, &n));
  CHECK(!qbuem_json_iter_create(nothing));

  QbuemJSONIter *it = qbuem_json_iter_create(root);
  int members = 0;
  while (qbuem_json_iter_next(it)) {
    if (++members == 2) CHECK(!strcmp(qbuem_json_iter_key(it, &n), "k\"ey") && n == 4);
  }
  CHECK(members == 7);
  qbuem_json_iter_destroy(it);
  it = qbuem_json_iter_create(qbuem_json_at_key(root, "list"));
  int64_t sum = 0;
  while (qbuem_json_iter_next(it)) {
    CHECK(!qbuem_json_iter_key(it, NULL));
    if (qbuem_json_get_int64(qbuem_json_iter_value(it), &i)) sum += i;
  }
  CHECK(sum == 6);
  qbuem_json_iter_destroy(it);

  root = qbuem_json_parse(doc, TEXT("{\"a\":{\"b\":1},\"c\":[1,2]}"));
  CHECK(qbuem_json_set_string(qbuem_json_at_pointer(root, "/a/b"), TEXT("x\"y")));
  CHECK(qbuem_json_set_member(root, "new", TEXT("{\"z\":1}")));
  CHECK(qbuem_json_set_member(root, "new", TEXT("[]")));
  CHECK(!qbuem_json_set_member(root, "bad", TEXT("[1")));
  CHECK(!qbuem_json_set_member(qbuem_json_at_key(root, "c"), "a", TEXT("1")));
  CHECK(qbuem_json_append(qbuem_json_at_key(root, "c"), TEXT("3")));
  CHECK(!qbuem_json_append(root, TEXT("3")));
  CHECK(qbuem_json_erase_index(qbuem_json_at_key(root, "c"), 0));
  CHECK(!qbuem_json_erase_index(qbuem_json_at_key(root, "c"), 9));
  CHECK(!qbuem_json_erase_key(root, "x"));
  CHECK(!strcmp(qbuem_json_dump(doc, root, 0, &n),
                "{\"a\":{\"b\":\"x\\\"y\"},\"c\":[2,3],\"new\":[]}"));

  root = qbuem_json_parse(doc, TEXT("{\"a\":"));
  CHECK(!qbuem_json_is_valid(root) && !qbuem_json_is_valid(qbuem_json_root(doc)));
  CHECK(qbuem_json_last_error()->offset == 5);
  qbuem_json_doc_destroy(doc);
}

static void tape(void) {
  static const char json[] = "{\"a\":[1,2.5,\"x\\n\"],\"b\":null}";
  static const int types[] = {9, 5, 7, 3, 6, 5, 8, 5, 0, 10};
  const size_t len = sizeof json - 1, room = QBUEM_JSON_TAPE_ROOM(len);
  uint64_t *nodes = malloc(room * 8); /* exactly: a tool would see it if more were used */
  CHECK(qbuem_json_tape(json, len, nodes, room) == 10);
  for (int i = 0; i < 10; ++i) CHECK((int)(nodes[i] >> 28 & 15) == types[i]);
  CHECK((nodes[0] & 0x3ffffff) == 10 && (nodes[2] & 0x3ffffff) == 5);
  CHECK((nodes[5] & 0x3ffffff) == 3 && !memcmp(json + (nodes[5] >> 32), "x\\n", 3));
  CHECK(qbuem_json_tape(json, len, nodes, room - 1) == 0);
  CHECK(qbuem_json_tape("[1,]", 4, nodes, room) == 0 && qbuem_json_last_error()->line == 1);
  CHECK(qbuem_json_tape("", 0, nodes, room) == 0);
  CHECK(qbuem_json_tape("7", 1, nodes, room) == 1);
  free(nodes);

  char deep[64];
  memset(deep, '[', 32), memset(deep + 32, ']', 32);
  nodes = malloc(QBUEM_JSON_TAPE_ROOM(64) * 8);
  CHECK(qbuem_json_tape(deep, 64, nodes, QBUEM_JSON_TAPE_ROOM(64)) == 64);
  free(nodes);
}

int main(void) {
  texts();
  document();
  tape();
  CHECK(!strncmp(qbuem_json_version(), "2.", 2));
  puts(failed ? "FAILED" : "C interface: all passed");
  return failed;
}
