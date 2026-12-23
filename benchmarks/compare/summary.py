#!/usr/bin/env python3
"""Prints the summary table of the README from result files of the Comparison workflow.

    gh run download RUN_ID -D results && python3 summary.py results/*/result.md
"""
import re
import sys

STRUCTS = ["login message", "order with 16 items"]
DOCS = ["twitter.json", "citm_catalog.json", "canada.json"]
ROWS = [  # what, against, sections, library, machines
    ("JSON into structs", "Glaze", [f"read: {x}" for x in STRUCTS], "Glaze", ""),
    ("JSON into structs", "RapidJSON DOM, copied by hand", [f"read: {x}" for x in STRUCTS], "RapidJSON", ""),
    ("Structs into JSON", "Glaze", [f"write: {x}" for x in STRUCTS], "Glaze", ""),
    ("Structs into JSON", "RapidJSON Writer", [f"write: {x}" for x in STRUCTS], "RapidJSON", ""),
    ("Reading Korean text", "Glaze", ["read: Korean post", "read: 200 short K", "read: 20 Korean"], "Glaze", ""),
    ("Writing long Korean texts", "Glaze", ["write: 20 Korean"], "Glaze", ""),
    ("Writing integers of all lengths", "Glaze", ["write: 1000 int"], "Glaze", ""),
    ("Doubles with 17 digits, both ways", "Glaze", ["read: 1000 doubles with 16", "write: 1000 doubles with 16"], "Glaze", ""),
    ("Any JSON, parse", "RapidJSON with the same checks", [f"{d}, parse only" for d in DOCS], "RapidJSON (checking", ""),
    ("Any JSON, parse", "yyjson", [f"{d}, parse only" for d in DOCS], "yyjson", ""),
    ("Any JSON, parse", "simdjson DOM, x86-64", [f"{d}, parse only" for d in DOCS], "simdjson DOM", "x86"),
    ("Any JSON, parse", "simdjson DOM, Arm64", [f"{d}, parse only" for d in DOCS], "simdjson DOM", "Arm"),
    ("Any JSON, parse and visit every value", "yyjson", [f"{d}, parse and visit" for d in DOCS], "yyjson", ""),
    ("A few fields of a large document", "simdjson On-Demand, x86-64", ["twitter.json, parse and read 3"], "simdjson On", "x86"),
]


def load(path):
    name, cpu, section, out = "", "", "", {}
    for line in open(path, encoding="utf-8"):
        if line.startswith("## "):
            name = line[3:].strip()
        elif line.startswith("CPU: "):
            cpu = line[5:].strip()
        elif line.startswith("#### "):
            section = line[5:].strip()
        elif m := re.match(r"\| (.+?) \| ([\d.]+) \|", line):
            out[section, m[1]] = float(m[2])
    return name, cpu, out


runs = [load(p) for p in sys.argv[1:]]
print("Machines:", "; ".join(f"{n} on {c}" for n, c, _ in runs), "\n")
print("| Task | Compared with | Speed of qbuem-json |\n|:---|:---|:---|")
for what, against, sections, library, machine in ROWS:
    ratios = []
    for name, _, data in runs:
        if machine in name:
            for (section, lib), value in data.items():
                if lib.startswith(library) and any(section.startswith(s) for s in sections):
                    ours = data[section, "qbuem-json"]
                    ratios.append(ours / value if ", parse" in section else value / ours)
    if ratios:
        low, high = (f"{x:.1f}" if x >= 1 else f"{x:.2f}" for x in (min(ratios), max(ratios)))
        text = f"{low}x" if low == high else f"{low}x to {high}x"
        if max(ratios) < 1:
            text = f"**slower**: {text}"
        print(f"| {what} | {against} | {text} |")
