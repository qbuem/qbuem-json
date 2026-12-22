// Differential fuzzing of the single-pass StrictParser. For any bytes:
//   - it accepts exactly the object / array documents that the independent scalar
//     validator accepts (tokens here stay below the 16-bit length limit), and
//   - its tape is byte-identical to the relaxed parser's.
// The input is copied to an exact-size allocation so ASan sees any over-read.
#include <qbuem_json/qbuem_json.hpp>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  using namespace qbuem::json;
  if (size > 0xFFFF) return 0;
  const auto buf = std::make_unique<char[]>(size);
  if (size) std::memcpy(buf.get(), data, size);
  const std::string_view in(buf.get(), size);

  bool valid = true;
  try { rfc8259::validate(in); } catch (const parse_error &) { valid = false; }
  const size_t first = in.find_first_not_of(" \t\r\n");
  const bool container = first != in.npos && (in[first] == '{' || in[first] == '[');

  DocumentView strict, relaxed;
  reset_document(strict.state(), in);
  const bool ok = StrictParser(strict.state()).parse();
  if (ok != (valid && container)) std::abort();
  if (ok) {
    (void)parse_relaxed(relaxed, in);
    const TapeArena &a = strict.state()->tape, &b = relaxed.state()->tape;
    if (a.size() != b.size() ||
        std::memcmp(a.base, b.base, a.size() * sizeof(TapeNode)) != 0)
      std::abort();
  }
  return 0;
}
