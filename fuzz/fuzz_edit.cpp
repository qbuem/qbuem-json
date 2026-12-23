// fuzz_edit.cpp - random edits against a plain tree, see tests/edit_model.hpp
#include "../tests/edit_model.hpp"

#include <cstdio>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  size_t used = 0;
  auto next = [&](uint32_t n) {
    uint32_t v = used < size ? data[used] : 0;
    ++used;
    if (n > 256 && used < size) v = v << 8 | data[used++];
    return v % n;
  };
  auto fail = [](const char *what) {
    std::fprintf(stderr, "differs: %s\n", what);
    std::abort();
  };
  edit_model::Run run(next, fail);
  run.run(static_cast<int>(size < 400 ? size / 8 + 1 : 50));
  return 0;
}
