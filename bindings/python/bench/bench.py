"""Reading and writing whole documents: json, orjson (if it is there) and qbuem_json.

    python bench/bench.py [file.json ...]
"""

import json
import sys
import timeit

import qbuem_json

try:
    import orjson
except ImportError:
    orjson = None


def samples():
    users = [{"id": i, "name": "user%d" % i, "score": i * 1.25, "active": i % 3 == 0,
              "tags": ["a", "bc", "def"], "address": {"city": "Seoul", "zip": "%05d" % i}}
             for i in range(1000)]
    yield "users", json.dumps(users)
    yield "one small object", json.dumps(users[0])
    yield "Korean text", json.dumps([{"title": "안녕하세요 %d" % i, "body": "오늘도 좋은 하루 되세요. " * 8}
                                     for i in range(500)], ensure_ascii=False)
    yield "numbers", json.dumps([i * 1.1 for i in range(10000)])
    for name in sys.argv[1:]:
        with open(name, encoding="utf-8") as f:
            yield name.rsplit("/", 1)[-1], f.read()


def microseconds(f):
    f()
    n = max(1, int(0.05 / max(min(timeit.repeat(f, number=1, repeat=3)), 1e-7)))
    return min(timeit.repeat(f, number=n, repeat=7)) / n * 1e6


print("| Microseconds, lower is better | json | orjson | qbuem_json |\n|---|---|---|---|")
for name, text in samples():
    data = text.encode()
    value = json.loads(text)
    rows = {
        "read": (lambda: json.loads(data), orjson and (lambda: orjson.loads(data)),
                 lambda: qbuem_json.loads(data)),
        "write": (lambda: json.dumps(value).encode(), orjson and (lambda: orjson.dumps(value)),
                  lambda: qbuem_json.dumpb(value)),
        "read one field": (lambda: json.loads(data), orjson and (lambda: orjson.loads(data)),
                           lambda: next(iter(qbuem_json.parse(data)))),
    }
    for what, functions in rows.items():
        print("| %s: %s |" % (name, what),
              " | ".join("%.3g" % microseconds(f) if f else "" for f in functions), "|")
