#include <qbuem_json/qbuem_json.hpp>
#include <chrono>
#include <cstdio>
#include <random>
namespace q = qbuem::json::detail::qj_nc;
static constexpr uint64_t P[20]={0,10,100,1000,10000,100000,1000000,10000000,100000000,1000000000,10000000000,100000000000,1000000000000,10000000000000,100000000000000,1000000000000000,10000000000000000,100000000000000000,1000000000000000000,10000000000000000000ull};
// O: the scalar way, 32-bit entry points keep it reachable
inline char *O(char *b, uint64_t v) {
  if (v < 100000000) return q::to_chars_u64_len_1_8(b, uint32_t(v));
  if (v < 10000000000000000ull) { const uint64_t h = v / 100000000; b = q::to_chars_u64_len_1_8(b, uint32_t(h)); return q::to_chars_u64_len_8(b, uint32_t(v - h * 100000000)); }
  const uint64_t t = v / 100000000; const auto l = uint32_t(v - t * 100000000); const auto h = uint32_t(t / 10000), m = uint32_t(t - uint64_t(h) * 10000);
  b = q::to_chars_u64_len_5_8(b, h); b = q::to_chars_u64_len_4(b, m); return q::to_chars_u64_len_8(b, l);
}
inline char *V(char *b, uint64_t v) { return q::put_u64_(b, v); }
// H: scalar up to 8 digits
inline char *H(char *b, uint64_t v) { return v < 100000000 ? q::to_chars_u64_len_1_8(b, uint32_t(v)) : q::put_u64_(b, v); }
// S: like V in general registers
inline char *W(char *b, uint64_t v) {
  if (v < 10000) return q::put_short_(b, uint32_t(v));
  constexpr uint64_t k16 = 10000000000000000ULL; bool full = false;
  if (v >= k16) { const uint64_t t = v / k16; b = q::put_short_(b, uint32_t(t)); v -= t * k16; full = true; }
  const uint64_t h = v / 100000000; uint64_t x = q::eight_digits(uint32_t(h)), y = q::eight_digits(uint32_t(v - h * 100000000));
  if (full) { memcpy(b, &x, 8); memcpy(b + 8, &y, 8); return b + 16; }
  uint32_t d = ((64 - uint32_t(__builtin_clzll(v))) * 1233) >> 12; d += v >= q::kPow10U64[d];
  const uint32_t s = 8 * (16 - d); const uint64_t w = y >> (s & 63), z = (x >> (s & 63)) | ((y << 1) << (~s & 63));
  x = z ^ ((z ^ w) & (0 - uint64_t(s >> 6))); memcpy(b, &x, 8); memcpy(b + 8, &w, 8); return b + d;
}
int main() {
  std::mt19937_64 g(1);
  for (int i = 0; i < 3000000; ++i) { const uint64_t v = g() >> (g() & 63); char a[4][48]; char *e[4] = {O(a[0], v), V(a[1], v), H(a[2], v), W(a[3], v)};
    for (int k = 1; k < 4; ++k) if (e[k] - a[k] != e[0] - a[0] || memcmp(a[k], a[0], e[0] - a[0])) { printf("BAD %d %llu\n", k, (unsigned long long)v); return 1; } }
  struct C { const char *n; int lo, hi; };
  puts("```\ndigits   scalar vector hybrid swar (ns)");
  for (C c : {C{"1-19", 1, 19}, C{"1-4", 1, 4}, C{"3-6", 3, 6}, C{"5-8", 5, 8}, C{"8", 8, 8}, C{"10-13", 10, 13}, C{"13", 13, 13}, C{"16-19", 16, 19}}) {
    std::vector<uint64_t> in(4000); for (auto &v : in) { int n = c.lo + int(g() % unsigned(c.hi - c.lo + 1)); uint64_t a = n == 1 ? 0 : P[n - 1], b = P[n]; v = a + g() % (b - a); }
    static char out[1 << 17];
    auto t = [&](auto f) { double b = 1e18; for (int r = 0; r < 1500; ++r) { auto s = std::chrono::steady_clock::now(); char *p = out; for (auto v : in) { p = f(p, v); *p++ = ','; } asm volatile("" : : "r"(p) : "memory"); b = std::min(b, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - s).count()); } return b / double(in.size()); };
    printf("%-8s %6.2f %6.2f %6.2f %6.2f\n", c.n, t([](char *p, uint64_t v) { return O(p, v); }), t([](char *p, uint64_t v) { return V(p, v); }), t([](char *p, uint64_t v) { return H(p, v); }), t([](char *p, uint64_t v) { return W(p, v); }));
  }
  puts("```");
}
