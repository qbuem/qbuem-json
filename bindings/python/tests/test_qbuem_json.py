import collections
import enum
import gc
import json
import math
import random
import sys

import pytest

import qbuem_json as q


def random_text(r):
    alphabet = ["a", "Z", "0", " ", '"', "\\", "/", "\n", "\t", "\x00", "\x1f", "\x7f", "é", "한",
                "\u2028", "\U0001f600"]
    return "".join(r.choice(alphabet) for _ in range(r.choice([0, 1, 3, 8, 17, 40, 200])))


def random_value(r, depth=0):
    kind = r.randrange(9 if depth < 5 else 7)
    if kind == 0:
        return None
    if kind == 1:
        return r.random() < 0.5
    if kind == 2:
        return r.randint(-10, 10)
    if kind == 3:
        return r.randint(-(2 ** 70), 2 ** 70) >> r.randrange(70)
    if kind == 4:
        return r.choice([0.0, -0.0, 1.0, 1e300, 5e-324, 0.1, r.uniform(-1e6, 1e6), r.gauss(0, 1)])
    if kind in (5, 6):
        return random_text(r)
    if kind == 7:
        return [random_value(r, depth + 1) for _ in range(r.randrange(6))]
    return {random_text(r): random_value(r, depth + 1) for _ in range(r.randrange(6))}


def same(a, b):
    """Equal, with the same types, and -0.0 is not 0.0."""
    return repr(a) == repr(b)


@pytest.mark.parametrize("seed", range(20))
def test_agrees_with_the_standard_library(seed):
    r = random.Random(seed)
    for _ in range(200):
        value = random_value(r)
        for text in (json.dumps(value), json.dumps(value, ensure_ascii=False, indent=1)):
            assert same(q.loads(text), value)
            assert same(q.loads(text.encode()), value)
            assert same(q.parse(text if isinstance(value, (list, dict)) else "[%s]" % text)
                        .to_python(), value if isinstance(value, (list, dict)) else [value])
        assert same(json.loads(q.dumps(value)), value)
        assert json.loads(q.dumpb(value, indent=2)) == value
        assert q.dumps(value, sort_keys=True) == q.dumps(json.loads(
            json.dumps(value, sort_keys=True)))


@pytest.mark.parametrize("text", [
    "", " ", "{", "[1,]", "[1 2]", '{"a":1,}', "{a:1}", "'a'", "01", "+1", ".5", "1.", "1e", "NaN",
    "Infinity", "-", "tru", '"\x01"', '"\\x"', '"\\u12"', "[1]x", "//c\n1", "\ufeff1", "[}",
])
def test_rejects_what_is_not_json(text):
    for f in (q.loads, q.parse, q.canonicalize):
        with pytest.raises(q.JSONDecodeError):
            f(text)
    assert q.validate(text) is False


def test_errors_say_where():
    with pytest.raises(json.JSONDecodeError) as e:
        q.loads('{"한글": 1,\n "b": x}')
    assert (e.value.lineno, e.value.colno) == (2, 7)
    with pytest.raises(json.JSONDecodeError, match="^trailing comma in array: line 1 column 3"):
        q.loads("[1,]")
    with pytest.raises(q.JSONDecodeError):
        q.loads(b'"\xff"')
    for wrong in (None, 5, ["[]"]):
        with pytest.raises(TypeError):
            q.loads(wrong)
    with pytest.raises(UnicodeEncodeError):
        q.loads('"\ud800"')
    assert q.validate('"\ud800"') is False


def test_inputs():
    for text in ("[1]", b"[1]", bytearray(b"[1]"), memoryview(b"[1]")):
        assert q.loads(text) == [1]
        assert q.parse(text)[0] == 1
        assert q.validate(text) is True
    buffer = bytearray(b'["text"]')
    value = q.parse(buffer)
    buffer[:] = b"XXXXXXXX"
    assert value[0] == "text"


def test_big_numbers_and_doubled_keys():
    assert q.loads("18446744073709551616") == 2 ** 64
    assert q.loads("-9223372036854775809") == -(2 ** 63) - 1
    assert q.loads("999999999999999999") == 999999999999999999
    assert q.loads("1e400") == math.inf
    assert q.loads('{"a":1,"a":2}') == {"a": 2}


def test_dumps():
    class Color(enum.IntEnum):
        RED = 1

    class Name(str):
        pass

    assert q.dumps((1, 2)) == "[1,2]"
    assert q.dumps({"a": Color.RED, "b": Name("x")}) == '{"a":1,"b":"x"}'
    assert q.dumps(collections.OrderedDict(b=1, a=2)) == '{"b":1,"a":2}'
    assert q.dumps({1: 1, 2.5: 2, True: 3, None: 4}) == json.dumps(
        {1: 1, 2.5: 2, True: 3, None: 4}, separators=(",", ":"))
    assert q.dumps({"b": 1, "a": [1.0, "é"]}, sort_keys=True) == '{"a":[1.0,"é"],"b":1}'
    assert q.dumps([1], indent=2) == "[\n  1\n]"
    assert q.dumpb("é") == '"é"'.encode()
    assert q.dumps({"when": 5j}, default=str) == '{"when":"5j"}'


def test_dumps_refuses():
    for value in (math.nan, math.inf, [-math.inf], {(1, 2): 3}, {1, 2}, object()):
        with pytest.raises((TypeError, ValueError)):
            q.dumps(value)
    with pytest.raises(UnicodeEncodeError):
        q.dumps("\ud800")
    loop = []
    loop.append(loop)
    with pytest.raises(ValueError):
        q.dumps(loop)
    with pytest.raises(ValueError):
        q.dumps(object(), default=lambda o: o)
    with pytest.raises(ZeroDivisionError):
        q.dumps([object()], default=lambda o: 1 // 0)


def test_dumps_survives_changes_by_default():
    values = [object(), "x" * 100, "y" * 100]

    def shrink(_):
        values.clear()
        return 0

    assert q.dumps(values, default=shrink) == "[0]"
    members = {"a": object(), "b": "x"}

    def grow(_):
        members.update({str(i): i for i in range(100)})
        return 0

    with pytest.raises(RuntimeError):
        q.dumps(members, default=grow)


def test_value():
    v = q.parse('{"a":[1,{"b":"c\\n"},[]],"n":0,"e\\"":null}')
    assert v["a"][1]["b"] == "c\n" and v["a"][-3] == 1 and v["n"] == 0 and v['e"'] is None
    assert len(v) == 3 and len(v["a"]) == 3 and "n" in v and "x" not in v
    assert list(v) == ["a", "n", 'e"'] == list(v.keys())
    assert [k for k, _ in v.items()] == list(v) and list(v.values())[1] == 0
    assert [type(x) for x in v["a"]] == [int, q.Value, q.Value]
    assert v.get("x") is None and v.get("x", 7) == 7 and v["a"].get(9, "no") == "no"
    assert v.at("/a/1/b") == "c\n" and v.at("").to_python() == v.to_python()
    assert v.query("$..b") == ["c\n"] and v["a"].dumps() == '[1,{"b":"c\\n"},[]]'
    assert "Value" in repr(v)
    for wrong, error in ((lambda: v["x"], KeyError), (lambda: v["a"][3], IndexError),
                         (lambda: v["a"][-4], IndexError), (lambda: v[0], TypeError),
                         (lambda: v["a"]["x"], TypeError), (lambda: v.at("/a/9"), KeyError),
                         (lambda: v["a"].keys(), TypeError), (lambda: v["a"].items(), TypeError),
                         (lambda: v.query("$["), ValueError)):
        with pytest.raises(error):
            wrong()
    with pytest.raises(TypeError):
        q.Value()


def test_parts_keep_the_text_alive():
    parts = [q.parse('{"k":["%s"]}' % ("x" * 1000 + str(i)))["k"] for i in range(50)]
    walks = [iter(q.parse('["%s"]' % ("y" * 1000 + str(i)))) for i in range(50)]
    gc.collect()
    [str(i) * 1000 for i in range(100)]
    assert [p[0] for p in parts] == ["x" * 1000 + str(i) for i in range(50)]
    assert [next(w) for w in walks] == ["y" * 1000 + str(i) for i in range(50)]


def test_text_functions():
    assert q.canonicalize('{"b":1.0,"a":2}') == '{"a":2,"b":1}'
    patch = q.diff('{"a":1}', b'{"a":2}')
    assert q.apply_patch('{"a":1}', patch) == '{"a":2}'
    with pytest.raises(ValueError):
        q.apply_patch("[1]", '[{"op":"remove","path":"/7"}]')


def test_depth():
    deep = "[" * 1000 + "]" * 1000
    assert q.dumps(q.loads(deep)) == deep
    with pytest.raises(q.JSONDecodeError):
        q.loads("[" * 100000)


def test_does_not_leak():
    text = json.dumps({"a": [1.5, "x" * 50, {"k%d" % i: [i] for i in range(20)}], "é": 2 ** 80})

    def work():
        for _ in range(300):
            v = q.loads(text)
            q.dumps(v, indent=2, sort_keys=True)
            p = q.parse(text)
            list(p["a"][2].items()), p.query("$..*"), p.get("nothing"), repr(p)
            for bad in (text[:-1], text[:-2] + "x}"):
                try:
                    q.loads(bad)
                except ValueError:
                    pass
            try:
                q.dumps([v, object()])
            except TypeError:
                pass

    work()
    gc.collect()
    before = sys.getallocatedblocks()
    work()
    gc.collect()
    assert sys.getallocatedblocks() - before < 100
