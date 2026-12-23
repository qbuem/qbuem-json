//! cargo bench: serde_json and qbuem_json read the same texts into the same types.
use criterion::{criterion_group, criterion_main, Criterion, Throughput};
use serde::Deserialize;
use std::hint::black_box;

#[derive(Deserialize)]
#[allow(dead_code)]
struct User<'a> {
    id: u64,
    name: &'a str,
    score: f64,
    active: bool,
    #[serde(borrow)]
    tags: Vec<&'a str>,
}

fn users(n: usize) -> String {
    let user = |i: usize| {
        format!(
            r#"{{"id":{i},"name":"user{i}","score":{}.25,"active":{},"tags":["a","bc","def"]}}"#,
            i * 7,
            i % 3 == 0
        )
    };
    format!("[{}]", (0..n).map(user).collect::<Vec<_>>().join(","))
}

fn reading(c: &mut Criterion) {
    let korean = format!("[{}\"\"]", "\"오늘도 좋은 하루 되세요. 안녕하세요.\",".repeat(1000));
    for (name, text) in [("one user", users(1)), ("1000 users", users(1000))] {
        let mut group = c.benchmark_group(name);
        group.throughput(Throughput::Bytes(text.len() as u64));
        group.bench_function("serde_json", |b| {
            b.iter(|| serde_json::from_slice::<Vec<User>>(black_box(text.as_bytes())).unwrap())
        });
        group.bench_function("qbuem_json", |b| {
            b.iter(|| qbuem_json::from_slice::<Vec<User>>(black_box(text.as_bytes())).unwrap())
        });
        group.bench_function("serde_json, one field of Value", |b| {
            b.iter(|| {
                let v: serde_json::Value = serde_json::from_slice(black_box(text.as_bytes())).unwrap();
                v[0]["id"].as_u64()
            })
        });
        group.bench_function("qbuem_json, one field of Document", |b| {
            b.iter(|| {
                let doc = qbuem_json::Document::parse_slice(black_box(text.as_bytes())).unwrap();
                doc.root().pointer("/0/id").unwrap().as_u64()
            })
        });
    }
    let mut group = c.benchmark_group("Korean strings");
    group.throughput(Throughput::Bytes(korean.len() as u64));
    group.bench_function("serde_json", |b| {
        b.iter(|| serde_json::from_slice::<Vec<&str>>(black_box(korean.as_bytes())).unwrap())
    });
    group.bench_function("qbuem_json", |b| {
        b.iter(|| qbuem_json::from_slice::<Vec<&str>>(black_box(korean.as_bytes())).unwrap())
    });
}

criterion_group! {
    name = benches;
    config = Criterion::default()
        .warm_up_time(std::time::Duration::from_millis(300))
        .measurement_time(std::time::Duration::from_secs(1));
    targets = reading
}
criterion_main!(benches);
