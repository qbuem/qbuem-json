#!/usr/bin/env bash
# The Go module has copies of three files: `go get` only takes what is in its own directory.
#   bindings/sync-go.sh           copies them
#   bindings/sync-go.sh --check   fails if they are out of date (CI)
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
to=go
[ "${1:-}" = --check ] && to="$(mktemp -d)"
cp ../include/qbuem_json/qbuem_json.hpp c/qbuem_json_c.h "$to/"
sed 's|<qbuem_json/qbuem_json.hpp>|"qbuem_json.hpp"|' c/qbuem_json_c.cpp > "$to/qbuem_json_c.cpp"
if [ "$to" != go ]; then
  for f in qbuem_json.hpp qbuem_json_c.h qbuem_json_c.cpp; do cmp "$to/$f" "go/$f"; done
  rm -r "$to"
fi
