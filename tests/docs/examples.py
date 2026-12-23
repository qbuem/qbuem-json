#!/usr/bin/env python3
"""Compiles every C++ example in README.md and docs/.

usage: examples.py [--cxx g++-14] [part of a file name ...]

An example is a ```cpp block. Includes, types, functions and macros of the block go to file
scope, the rest into a function, and context.hpp provides the names that the pages take for
granted (`body`, `root`, `send()`, ...). A comment directly before a block changes that:

    <!-- example: struct Tick { int n; }; -->        more context, only for this block
    <!-- example-skip: reason -->                    not compiled, for the given reason
    <!-- example-fails: part of the message -->      must NOT compile, with this error
"""
import concurrent.futures, os, pathlib, re, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
BLOCK = re.compile(r'(?:^[ ]*<!-- (example[a-z-]*): ?(.*?)-->[ ]*\n\s*)?^([ ]*)```cpp[^\n]*\n(.*?)^[ ]*```',
                   re.S | re.M)
FILE_SCOPE = re.compile(r'(?:struct|class|enum|union|namespace|template|QBUEM_JSON_\w+|using\s+namespace\s+\w+\s*;|'
                        r'static_assert|inline|extern|consteval)\b')
FUNCTION = re.compile(r'(?:[\w:<>,&*\s]|\[\[\w+\]\])+?[\w:]+\s*\([^;{}]*\)\s*(?:const|noexcept|->\s*[\w:<>]+|\s)*\{')
STATEMENT = re.compile(r'(?:if|for|while|do|switch|try|catch|else|return)\b')


def pieces(code):
    """Splits code into its outermost declarations and statements."""
    out, depth, start, i = [], 0, 0, 0
    while i < len(code):
        c = code[i]
        if code.startswith('//', i):
            i = code.find('\n', i)
            if i < 0: break
            continue
        if code.startswith('/*', i):
            i = code.index('*/', i) + 2
            continue
        raw = re.compile(r'R"(\w*)\(').match(code, i)
        if raw:
            i = code.index(')' + raw[1] + '"', i) + len(raw[1]) + 2
            continue
        if c in '"\'' and not (c == "'" and i and code[i - 1].isdigit()):
            i += 1
            while code[i] != c: i += 2 if code[i] == '\\' else 1
        elif c in '({[':
            depth += 1
        elif c in ')}]':
            depth -= 1
        i += 1
        if depth: continue
        text = bare(code[start:i])
        rest = code[i:].lstrip()
        end = c == ';' or (c == ')' and text.startswith('QBUEM_JSON_') and not rest.startswith(';'))
        if c == '}' and not rest.startswith((';', ',', ')', '.', '|', '(')):
            end = not re.match(r'(?:else|catch|while)\b', bare(rest))
        if end:
            out.append(code[start:i])
            start = i
    out.append(code[start:])
    return out


def bare(code):
    return re.sub(r'//[^\n]*|/\*.*?\*/', '', code, flags=re.S).strip()


def program(code, extra):
    includes = re.findall(r'^[ ]*#[^\n]*$', code + '\n' + extra, re.M)
    strip = lambda s: re.sub(r'^[ ]*#[^\n]*$', '', s, flags=re.M)
    top, body = [strip(extra)], []
    for piece in pieces(strip(code)):
        text = bare(piece)
        outside = FILE_SCOPE.match(text) or (FUNCTION.match(text) and not STATEMENT.match(text))
        if text: (top if outside else body).append(piece)
    includes = [i for i in includes if 'qbuem_json.hpp' not in i and 'pragma once' not in i]
    return ('\n'.join(includes) + '\nnamespace example_ {\n' + '\n'.join(top) +
            '\ninline auto run() {\n' + '\n'.join(body) + '\n}\n}\n')


def main():
    args, cxx = sys.argv[1:], os.environ.get('CXX', 'c++')
    if args[:1] == ['--cxx']: cxx, args = args[1], args[2:]
    base = [cxx, '-std=c++20', '-w', '-ferror-limit=5' if 'clang' in subprocess.run(
        [cxx, '--version'], capture_output=True, text=True).stdout else '-fmax-errors=5',
        '-I', str(ROOT / 'include'), '-I', str(ROOT / 'tests/docs')]
    pages = [ROOT / 'README.md', *sorted((ROOT / 'docs').rglob('*.md')), ROOT / 'docs/public/llms-full.txt']
    pages = [p for p in pages if 'node_modules' not in p.parts and
             (not args or any(a in str(p) for a in args))]
    with tempfile.TemporaryDirectory() as tmp:
        header = pathlib.Path(tmp, 'context.hpp')
        header.write_text('#include "%s"\n' % (ROOT / 'tests/docs/context.hpp'))
        pch = subprocess.run([*base, '-x', 'c++-header', header, '-o', str(header) + '.gch'])
        if pch.returncode: return 1

        def check(job):
            page, line, kind, extra, code = job
            where = f'{page.relative_to(ROOT)}:{line}'
            if kind == 'example-skip': return 'skipped', f'{where}: {extra.strip()}'
            source = pathlib.Path(tmp, re.sub(r'\W', '_', where) + '.cpp')
            source.write_text('#include "context.hpp"\n' + program(code, extra if kind == 'example' else ''))
            run = subprocess.run([base[0], '-I', tmp, *base[1:], '-fsyntax-only', source],
                                 capture_output=True, text=True)
            errors = [l.split('error: ')[1] for l in run.stderr.splitlines() if 'error: ' in l]
            if kind == 'example-fails':
                ok = any(extra.strip() in e for e in errors)
                return ('ok' if ok else 'FAILED'), f'{where}: should not compile: {errors[:1]}'
            return ('FAILED' if run.returncode else 'ok'), f'{where}: ' + ' ; '.join(errors)[:300]

        jobs = [(p, t.count('\n', 0, m.start(3)) + 1, m[1], m[2] or '', m[4])
                for p in pages for t in [p.read_text()] for m in BLOCK.finditer(t)]
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
            results = list(pool.map(check, jobs))
    for state, text in results:
        if state != 'ok': print(state, text)
    count = lambda s: sum(r[0] == s for r in results)
    print(f'{count("ok")} examples compile, {count("skipped")} skipped, {count("FAILED")} failed')
    return 1 if count('FAILED') or not results else 0


if __name__ == '__main__':
    sys.exit(main())
