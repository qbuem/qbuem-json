package qbuem_test

import (
	"fmt"

	qbuem "github.com/qbuem/qbuem-json/bindings/go/v2"
)

func ExampleUnmarshal() {
	var order struct {
		Symbol string  `json:"symbol"`
		Price  float64 `json:"price"`
	}
	err := qbuem.Unmarshal([]byte(`{"symbol": "AAPL", "price": 189.5}`), &order)
	fmt.Println(order.Symbol, order.Price, err)
	// Output: AAPL 189.5 <nil>
}

func ExampleParse() {
	doc, err := qbuem.Parse([]byte(`{"items": [{"price": 189.5}], "side": "buy"}`))
	if err != nil {
		fmt.Println(err)
		return
	}
	price, ok := doc.Root().Pointer("/items/0/price").Float64()
	fmt.Println(price, ok)
	for key, value := range doc.Root().Members() {
		fmt.Println(key, value)
	}
	fmt.Println(doc.Root().Get("nothing").Index(3).Exists())
	// Output:
	// 189.5 true
	// items [{"price": 189.5}]
	// side "buy"
	// false
}
