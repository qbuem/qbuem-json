// Node smoke test for the qbuem-json WASM module. Run after build.sh:
//   node test/smoke.mjs
import createQbuemJson from '../index.mjs';

const Q = await createQbuemJson();
let fails = 0;
const eq = (a, b, msg) => {
  if (a !== b) { console.log(`FAIL ${msg}\n  got: ${a}\n  exp: ${b}`); fails++; }
};

eq(Q.validate('{"a":1}'), true, 'validate ok');
eq(Q.validate('{"a":}'), false, 'validate bad');
eq(Q.validate('[1,2,3]'), true, 'validate array');

eq(Q.minify('{ "a" : 1 , "b":[1, 2] }'), '{"a":1,"b":[1,2]}', 'minify');
eq(Q.prettify('{"a":1}', 2), '{\n  "a": 1\n}', 'prettify');
eq(Q.canonicalize('{"b":1,"a":1.50}'), '{"a":1.5,"b":1}', 'canonicalize');

const doc = '{"store":{"book":[{"t":"A"},{"t":"B"}]},"n":[10,20,30]}';
eq(Q.query(doc, '$.store.book[*].t'), '["A","B"]', 'query wildcard');
eq(Q.query(doc, '$.n[-1]'), '[30]', 'query negative index');
eq(Q.query(doc, '$..t'), '["A","B"]', 'query recursive descent');
eq(Q.query(doc, '$.nope'), '[]', 'query no match');

// Errors are errors, with a message and a position.
const thrown = (f) => { try { f(); } catch (e) { return e; } };
const e = thrown(() => Q.minify('[1,\n x]'));
eq(e instanceof SyntaxError, true, 'SyntaxError');
eq(`${e?.line}:${e?.column}`, '2:2', 'position');
eq(/line 2/.test(e?.message), true, `message: ${e?.message}`);
eq(thrown(() => Q.check('[1,]')) instanceof SyntaxError, true, 'check');
eq(thrown(() => Q.check('[1]')), undefined, 'check ok');
eq(thrown(() => Q.query('[]', '$[')) instanceof Error, true, 'wrong path');
eq(thrown(() => Q.prettify('[]', -1)) instanceof Error, true, 'wrong indent');
eq(thrown(() => Q.applyPatch('[]', '[{"op":"remove","path":"/0"}]')) instanceof Error, true, 'patch');

const patch = Q.diff('{"a":1}', '{"a":"한😀"}');
eq(Q.applyPatch('{"a":1}', patch), '{"a":"한😀"}', 'diff and applyPatch');

// Failing does not cost memory for good.
for (let i = 0; i < 20000; i++) thrown(() => Q.minify('[' + 'x'.repeat(5000)));
eq(Q.minify('[ 1 ]'), '[1]', 'still works');

console.log(fails ? `\n${fails} FAILED` : 'ALL WASM SMOKE TESTS PASSED');
process.exit(fails ? 1 : 0);
