#!/usr/bin/env python3
"""Measures how long a source file takes to compile that reads and writes one struct.

usage: compile_time.py DEPS [compiler]      DEPS: _deps of a build of benchmarks/compare
"""
import pathlib, statistics, subprocess, sys, tempfile, time

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEPS = pathlib.Path(sys.argv[1]).resolve()
CXX = sys.argv[2] if len(sys.argv) > 2 else 'c++'
STRUCTS = '''#include <cstdint>
#include <string>
#include <vector>
struct Item { std::string sku; int qty = 0; double price = 0; };
struct Order { int64_t id = 0; std::string customer; std::vector<Item> items; };
'''
FILES = {
    'the structs alone': ([], STRUCTS),
    'qbuem-json': ([ROOT / 'include'], '#include <qbuem_json/qbuem_json.hpp>\n' + STRUCTS + '''
Order in(const std::string &s) { return qbuem::read<Order>(s); }
std::string out(const Order &o) { return qbuem::write(o); }'''),
    'nlohmann/json': ([DEPS / 'nlohmann-src/include', DEPS / 'nlohmann-src/single_include'],
                      '#include <nlohmann/json.hpp>\n' + STRUCTS + '''
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Item, sku, qty, price)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Order, id, customer, items)
Order in(const std::string &s) { return nlohmann::json::parse(s).get<Order>(); }
std::string out(const Order &o) { return nlohmann::json(o).dump(); }'''),
    'Glaze': ([DEPS / 'glaze-src/include'], '#include <glaze/glaze.hpp>\n' + STRUCTS + '''
Order in(const std::string &s) { Order o; if (glz::read_json(o, s)) throw 1; return o; }
std::string out(const Order &o) { return glz::write_json(o).value(); }'''),
    'RapidJSON': ([DEPS / 'rapidjson-src/include'], '''#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
''' + STRUCTS + '''
Order in(const std::string &s) {
  rapidjson::Document d;
  if (d.Parse(s.data(), s.size()).HasParseError()) throw 1;
  Order o{d["id"].GetInt64(), d["customer"].GetString(), {}};
  for (auto &i : d["items"].GetArray()) o.items.push_back({i["sku"].GetString(), i["qty"].GetInt(), i["price"].GetDouble()});
  return o;
}
std::string out(const Order &o) {
  rapidjson::StringBuffer b;
  rapidjson::Writer<rapidjson::StringBuffer> w(b);
  w.StartObject(); w.Key("id"); w.Int64(o.id); w.Key("customer"); w.String(o.customer.c_str());
  w.Key("items"); w.StartArray();
  for (auto &i : o.items) {
    w.StartObject(); w.Key("sku"); w.String(i.sku.c_str()); w.Key("qty"); w.Int(i.qty);
    w.Key("price"); w.Double(i.price); w.EndObject();
  }
  w.EndArray(); w.EndObject();
  return b.GetString();
}'''),
}


def main():
    version = subprocess.run([CXX, '--version'], capture_output=True, text=True).stdout.splitlines()[0]
    print(f'{version}. Seconds for one file, median of 5.\n\n| | `-O0` | `-O2` |\n|:---|---:|---:|')
    with tempfile.TemporaryDirectory() as tmp:
        times = {(name, o): [] for name in FILES for o in ('-O0', '-O2')}
        for _ in range(5):  # taking turns, so that a busy moment does not hit one library
            for name, (dirs, code) in FILES.items():
                source = pathlib.Path(tmp, 'file.cpp')
                source.write_text(code + '\n')
                for o in ('-O0', '-O2'):
                    start = time.perf_counter()
                    subprocess.run([CXX, '-std=c++23', o, '-w', *(f'-I{d}' for d in dirs), '-c', source,
                                    '-o', '/dev/null'], check=True)
                    times[name, o].append(time.perf_counter() - start)
    for name in FILES:
        print(f'| {name} | {statistics.median(times[name, "-O0"]):.2f} | {statistics.median(times[name, "-O2"]):.2f} |')


main()
