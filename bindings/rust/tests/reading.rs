use qbuem_json::{Document, Kind, Value};
use serde::Deserialize;
use std::borrow::Cow;
use std::collections::{BTreeMap, HashMap};

struct Random(u64);
impl Random {
    fn below(&mut self, n: u64) -> u64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        self.0 % n
    }
    fn text(&mut self) -> String {
        const PARTS: [&str; 12] =
            ["a", "Z", " ", "\"", "\\", "\n", "\u{0}", "\u{1f}", "é", "한", "\u{2028}", "😀"];
        (0..[0, 1, 3, 20, 70][self.below(5) as usize])
            .map(|_| PARTS[self.below(12) as usize])
            .collect()
    }
    fn value(&mut self, depth: u32) -> serde_json::Value {
        match self.below(if depth < 5 { 9 } else { 7 }) {
            0 => serde_json::Value::Null,
            1 => (self.below(2) == 0).into(),
            2 => (self.below(20) as i64 - 10).into(),
            3 => ((self.0 as i64) >> self.below(63)).into(),
            4 => (self.0 >> self.below(63)).into(),
            5 => ((self.0 as i64 as f64) / [1.0, 3.0, 1e19, 1e300][self.below(4) as usize]).into(),
            6 => self.text().into(),
            7 => (0..self.below(6)).map(|_| self.value(depth + 1)).collect::<Vec<_>>().into(),
            _ => serde_json::Value::Object(
                (0..self.below(6)).map(|_| (self.text(), self.value(depth + 1))).collect(),
            ),
        }
    }
}

/// Everything the document says is what serde_json says.
fn same(ours: Value, theirs: &serde_json::Value) {
    assert_eq!(serde_json::from_str::<serde_json::Value>(ours.raw()).unwrap(), *theirs);
    match theirs {
        serde_json::Value::Null => assert!(ours.is_null()),
        serde_json::Value::Bool(b) => assert_eq!(ours.as_bool(), Some(*b)),
        serde_json::Value::Number(n) => {
            assert_eq!(ours.as_f64().map(f64::to_bits), n.as_f64().map(f64::to_bits));
            assert_eq!((ours.as_i64(), ours.as_u64()), (n.as_i64(), n.as_u64()));
        }
        serde_json::Value::String(s) => assert_eq!(ours.as_str().unwrap(), *s),
        serde_json::Value::Array(a) => {
            assert_eq!(ours.len(), a.len());
            ours.elements().zip(a).for_each(|(x, y)| same(x, y));
        }
        serde_json::Value::Object(o) => {
            assert_eq!(ours.len(), o.len());
            for (key, value) in ours.members() {
                same(value, &o[&*key]);
                same(ours.get(&key).unwrap(), &o[&*key]);
            }
        }
    }
}

#[test]
fn agrees_with_serde_json() {
    let mut random = Random(0x9E3779B97F4A7C15);
    let mut memory = Vec::new();
    for i in 0..3000 {
        let value = random.value(0);
        let text = if i % 2 == 0 { value.to_string() } else { format!("{value:#}") };
        let doc = Document::parse_into(&text, memory).unwrap();
        same(doc.root(), &value);
        assert_eq!(doc.root().to::<serde_json::Value>().unwrap(), value);
        memory = doc.into_memory();
        assert_eq!(qbuem_json::from_str::<serde_json::Value>(&text).unwrap(), value);
        // Cut or changed anywhere: both accept it with the same result, or both refuse it.
        let mut bytes = text.into_bytes();
        let at = random.below(bytes.len() as u64) as usize;
        match random.below(3) {
            0 => bytes.truncate(at),
            1 => bytes[at] = b"{}[],:\"\\0-e. x\xff"[random.below(15) as usize],
            _ => drop(bytes.remove(at)),
        }
        let theirs = serde_json::from_slice::<serde_json::Value>(&bytes);
        let ours = qbuem_json::from_slice::<serde_json::Value>(&bytes);
        match (&theirs, &ours) {
            (Ok(a), Ok(b)) => assert_eq!(a, b),
            (Err(_), Err(_)) => assert!(qbuem_json::validate(&bytes).is_err()),
            // Two things it refuses that are valid JSON: numbers beyond f64 and half pairs.
            (Err(_), Ok(_)) => assert!(qbuem_json::validate(&bytes).is_ok()),
            _ => panic!("{:?} {theirs:?} {ours:?}", String::from_utf8_lossy(&bytes)),
        }
    }
}

#[derive(Debug, PartialEq, Deserialize)]
enum Shape {
    Empty,
    Circle(f64),
    Line(i32, i32),
    Box { w: u8, h: u8 },
}

#[derive(Debug, PartialEq, Deserialize)]
#[serde(tag = "type", rename_all = "lowercase")]
enum Event {
    Login { user: String },
    Logout,
}

#[derive(Debug, PartialEq, Deserialize)]
struct Order<'a> {
    id: u64,
    #[serde(borrow)]
    symbol: &'a str,
    #[serde(borrow)]
    note: Cow<'a, str>,
    price: f32,
    side: char,
    client: Option<String>,
    parent: Option<Box<Order<'a>>>,
    #[serde(default)]
    tags: Vec<String>,
    levels: (i8, [u16; 2]),
    by_id: BTreeMap<u32, bool>,
    shapes: Vec<Shape>,
    #[serde(flatten)]
    rest: HashMap<String, serde_json::Value>,
}

const ORDER: &str = r#"{"id":18446744073709551615,"symbol":"한국","note":"a\nb","price":1.5,
  "side":"B","client":null,"parent":null,"levels":[-5,[1,2]],"by_id":{"7":true},
  "shapes":["Empty",{"Circle":1},{"Line":[1,2]},{"Box":{"w":1,"h":2}},{"Empty":null}],
  "more":{"x":[1,{}]}}"#;

#[test]
fn types() {
    let order: Order = qbuem_json::from_str(ORDER).unwrap();
    assert_eq!(order, serde_json::from_str(ORDER).unwrap());
    assert_eq!((order.symbol, &*order.note), ("한국", "a\nb"));
    let events: Vec<Event> =
        qbuem_json::from_str(r#"[{"user":"x","type":"login"},{"type":"logout"}]"#).unwrap();
    assert_eq!(events, [Event::Login { user: "x".into() }, Event::Logout]);
    let doc = Document::parse(r#"{"a":{"skip":[[{}]],"b":[1,2]}}"#).unwrap();
    assert_eq!(doc.root().pointer("/a/b").unwrap().to::<Vec<u8>>().unwrap(), [1, 2]);
}

#[test]
fn type_errors_say_where() {
    #[derive(Debug, Deserialize)]
    #[allow(dead_code)]
    struct User {
        name: String,
        age: u8,
    }
    for (text, line, column) in [
        ("{\"name\":\"x\",\n \"age\":\"old\"}", 2, 8),
        ("{\"name\":\"x\",\n \"age\":300}", 2, 8),
        ("{\"name\":\"x\",\n \"age\":}", 2, 8),
    ] {
        let e = qbuem_json::from_str::<User>(text).unwrap_err();
        assert_eq!((e.line(), e.column()), (line, column), "{e}");
    }
    assert!(qbuem_json::from_str::<User>(r#"{"name":"x"}"#).unwrap_err().to_string().contains("age"));
    assert!(qbuem_json::from_str::<(u8, u8)>("[1,2,3]").is_err());
    assert!(qbuem_json::from_str::<(u8, u8)>("[1]").is_err());
    assert!(qbuem_json::from_str::<Shape>(r#"{"Circle":1,"Line":2}"#).is_err());
    for text in ["{}", "5", "\"Nothing\"", "null", r#"{"Empty":5}"#] {
        assert!(qbuem_json::from_str::<Shape>(text).is_err(), "{text}");
    }
    assert!(qbuem_json::from_str::<&str>(r#""a\n""#).is_err()); // cannot be borrowed
}

#[test]
fn values() {
    let doc = Document::parse(r#"{"a":[1,{"b/c":"x"},[]],"n":-1,"a":2,"":3}"#).unwrap();
    let root = doc.root();
    assert_eq!((root.kind(), root.len()), (Kind::Object, 4));
    assert_eq!(root.get("a").unwrap().kind(), Kind::Array); // the first one
    assert_eq!(root.pointer("/a/1/b~1c").unwrap().as_str().unwrap(), "x");
    assert_eq!(root.pointer("/").unwrap().as_i64(), Some(3));
    for nothing in ["/x", "/a/3", "/a/01", "/a/-", "/n/0", "a"] {
        assert!(root.pointer(nothing).is_none(), "{nothing}");
    }
    let n = root.get("n").unwrap();
    assert_eq!((n.as_u64(), n.as_f64(), n.as_str(), n.as_bool()), (None, Some(-1.0), None, None));
    assert!(n.get("x").is_none() && n.index(0).is_none() && n.is_empty());
    assert_eq!(format!("{:?}", root.get("a").unwrap()), r#"[1,{"b/c":"x"},[]]"#);
    // The strings belong to the text and outlive the document.
    let text = String::from(r#"["borrowed"]"#);
    let borrowed = qbuem_json::from_str::<Vec<&str>>(&text).unwrap();
    assert_eq!(borrowed, ["borrowed"]);
}

#[test]
fn texts() {
    assert_eq!(qbuem_json::minify(" [ 1 ] ").unwrap(), "[1]");
    assert_eq!(qbuem_json::prettify("[1]", 2).unwrap(), "[\n  1\n]");
    assert_eq!(qbuem_json::canonicalize(r#"{"b":1.0,"a":2}"#).unwrap(), r#"{"a":2,"b":1}"#);
    assert_eq!(qbuem_json::query(r#"[{"p":8},{"p":12}]"#, "$[?@.p<10].p").unwrap(), "[8]");
    let patch = qbuem_json::diff(r#"{"a":1}"#, r#"{"a":"한"}"#).unwrap();
    assert_eq!(qbuem_json::apply_patch(r#"{"a":1}"#, &patch).unwrap(), r#"{"a":"한"}"#);
    assert!(qbuem_json::apply_patch("[]", r#"[{"op":"remove","path":"/0"}]"#).is_err());
    assert!(qbuem_json::query("[]", "$[").is_err());
    assert_eq!(qbuem_json::validate(b"[1,\n2,]").unwrap_err().line(), 2);
    assert!(qbuem_json::validate(b"\"\xff\"").is_err());
    assert!(Document::parse("").is_err() && Document::parse_slice(b"[\"\xff\"]").is_err());
    let deep = "[".repeat(100_000);
    assert!(qbuem_json::from_str::<serde_json::Value>(&deep).is_err());
}

#[test]
fn threads() {
    let doc = Document::parse(ORDER).unwrap();
    std::thread::scope(|scope| {
        for _ in 0..4 {
            scope.spawn(|| {
                for _ in 0..200 {
                    assert_eq!(doc.root().get("symbol").unwrap().as_str().unwrap(), "한국");
                    qbuem_json::from_str::<Order>(ORDER).unwrap();
                    qbuem_json::from_str::<Order>("[1,").unwrap_err();
                }
            });
        }
    });
}
