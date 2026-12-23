# qbuem-json for JavaScript

What browsers and Node do not have themselves, from the C++ library
[qbuem-json](https://qbuem.com/qbuem-json/) as WebAssembly (about 110 kB to download):

```js
import createQbuemJson from '@qbuem/json-wasm';
const Q = await createQbuemJson();

Q.canonicalize('{"b":1,"a":1.50}');            // '{"a":1.5,"b":1}', for signatures (RFC 8785)
Q.query('{"b":[{"t":"A"},{"t":"B"}]}', '$..t'); // '["A","B"]', JSONPath (RFC 9535)
Q.diff('{"a":1}', '{"a":2}');                  // a JSON Patch (RFC 6902)
Q.applyPatch('{"a":1}', patch);

try {
  Q.check(text);
} catch (e) {
  console.log(e.message, e.line, e.column);    // where the mistake is
}
```

Also `validate`, `minify` and `prettify`. All of them take and give text. Types are included.

To turn text into objects use `JSON.parse`: it is about three times as fast as our `validate`, because
the text does not have to be copied into WebAssembly first.

Build it with `./build.sh`, which needs the [Emscripten SDK](https://emscripten.org), and `npm test`.
