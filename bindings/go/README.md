# qbuem-json for Go

Strict and fast JSON reading, on top of the C++ library [qbuem-json](https://qbuem.com/qbuem-json/).

```go
import qbuem "github.com/qbuem/qbuem-json/bindings/go/v2"

var order Order
err := qbuem.Unmarshal(data, &order) // the rules of encoding/json

doc, err := qbuem.Parse(data) // or only the parts you need
price, ok := doc.Root().Pointer("/items/0/price").Float64()
for key, value := range doc.Root().Members() {
	fmt.Println(key, value)
}
```

`Unmarshal` can take the place of `json.Unmarshal`: same tags, same results, compared by a fuzz test. The
differences: text that is not UTF-8 is an error, a slice always gets new memory, nesting ends at 1088
levels, and a text that is not JSON gives a `*qbuem.Error` with line and column.

There are also `Validate`, `Canonicalize` (RFC 8785), `Query` (JSONPath, RFC 9535), `Diff`, `ApplyPatch`
(RFC 6902) and `Format`. To write JSON, use `encoding/json`.

It needs cgo and a compiler for C++20: the C++ code is in the module and is compiled with it. Linux and
macOS, Go 1.24 or newer. `qbuem_json*` are copies; `bindings/sync-go.sh` makes them.

Measurements: <https://qbuem.com/qbuem-json/guide/bindings>
