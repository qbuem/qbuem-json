# Writing Numbers

Turning a number into text looks trivial and is one of the slowest parts of writing JSON. The naive way
divides by ten once per digit, and for a `double` it is not even obvious which digits to print.

qbuem-json writes integers with **yy-itoa** from [yyjson](https://github.com/ibireme/yyjson), and doubles with
**one exact multiplication**, with **Schubfach** for the unusual magnitudes. The result is always the shortest
text that reads back as the same value.

---

## Part 1 — yy-itoa: Integer Serialization Without Division

Converting an integer to decimal typically looks like this:

<!-- example: unsigned n = 0; char *p = nullptr; -->
```cpp
// Naive — one division per digit
while (n > 0) {
    *--p = '0' + (n % 10);
    n /= 10;
}
```

Compilers replace the division by a multiplication, but the loop still needs one step per digit, each
waiting for the one before, and a branch whose end depends on the number.

### The 2-Digit Lookup Table

yy-itoa eliminates all divisions using a **200-byte lookup table** that stores the
ASCII representation of every 2-digit pair from `00` to `99`:

<div class="bd-diagram">
  <div class="bd-col">
    <div class="bd-group" style="width:100%;max-width:540px;">
      <div class="bd-group__title">char_table[200] — 100 pairs, 2 bytes each</div>
      <div class="bd-group__body">
        <div class="bd-tape-strip" style="flex-wrap:wrap;gap:4px;justify-content:flex-start;">
          <div class="bd-tape-cell bd-tape-cell--int" style="min-width:60px;"><span class="bd-tape-cell__idx">[0]</span><span class="bd-tape-cell__val">'0','0'</span></div>
          <div class="bd-tape-cell bd-tape-cell--int" style="min-width:60px;"><span class="bd-tape-cell__idx">[2]</span><span class="bd-tape-cell__val">'0','1'</span></div>
          <div class="bd-tape-cell bd-tape-cell--int" style="min-width:60px;"><span class="bd-tape-cell__idx">[4]</span><span class="bd-tape-cell__val">'0','2'</span></div>
          <div class="bd-tape-cell" style="min-width:60px;"><span class="bd-tape-cell__idx">…</span><span class="bd-tape-cell__val">…</span></div>
          <div class="bd-tape-cell bd-tape-cell--key" style="min-width:60px;"><span class="bd-tape-cell__idx">[98]</span><span class="bd-tape-cell__val">'4','9'</span></div>
          <div class="bd-tape-cell" style="min-width:60px;"><span class="bd-tape-cell__idx">…</span><span class="bd-tape-cell__val">…</span></div>
          <div class="bd-tape-cell bd-tape-cell--bool" style="min-width:60px;"><span class="bd-tape-cell__idx">[198]</span><span class="bd-tape-cell__val">'9','9'</span></div>
        </div>
      </div>
    </div>
  </div>
</div>

Instead of dividing by 10, the algorithm splits the number into two 2-digit groups using
a **multiply-shift** operation — equivalent to dividing by 100, but using only a
multiplication and a right shift (both single-cycle instructions):

<div class="bd-diagram">
  <div class="bd-col">
    <div class="bd-group" style="width:100%;max-width:560px;">
      <div class="bd-group__title">Processing the number 9731 in two steps</div>
      <div class="bd-group__body">
        <div class="bd-steps">
          <div class="bd-step">
            <div class="bd-step__num">1</div>
            <div class="bd-step__body">
              <div class="bd-step__title">Split via multiply-shift</div>
              <div class="bd-step__desc">
                <code>hi = (9731 × 5243) >> 19 = 97</code> (= 9731 / 100)<br>
                <code>lo = 9731 − 97 × 100 = 31</code>
              </div>
            </div>
          </div>
          <div class="bd-step">
            <div class="bd-step__num">2</div>
            <div class="bd-step__body">
              <div class="bd-step__title">Table lookup — zero branches</div>
              <div class="bd-step__desc">
                <code>memcpy(out, &amp;char_table[97 × 2], 2)</code> → writes <code>'9','7'</code><br>
                <code>memcpy(out+2, &amp;char_table[31 × 2], 2)</code> → writes <code>'3','1'</code>
              </div>
            </div>
          </div>
          <div class="bd-step">
            <div class="bd-step__num">3</div>
            <div class="bd-step__body">
              <div class="bd-step__title">Result</div>
              <div class="bd-step__desc">Buffer contains <code>"9731"</code> — <strong>zero division instructions used</strong></div>
            </div>
          </div>
        </div>
      </div>
    </div>
  </div>
</div>

### Why `(n × 5243) >> 19` equals `n / 100`

This is a compiler-known technique called **integer division by multiplication**:

$$\left\lfloor \frac{n}{100} \right\rfloor = \left\lfloor \frac{n \times \lceil 2^{19}/100 \rceil}{2^{19}} \right\rfloor = \left\lfloor \frac{n \times 5243}{524288} \right\rfloor$$

The magic constant `5243 = ⌈2¹⁹ / 100⌉`. The right-shift by 19 divides by 2¹⁹ = 524288.
This identity holds exactly for all $n < 10000$. For larger numbers, the algorithm
recurses — splitting 64-bit values into 32-bit halves, then 4-digit groups.

### Width Specialization

qbuem-json dispatches to separate routines by type:

<div class="bd-diagram">
  <div class="bd-col">
    <div class="bd-group" style="width:100%;max-width:560px;">
      <div class="bd-group__title"><code>qj_nc::to_chars</code> dispatch tree</div>
      <div class="bd-group__body">

<div style="font-family:var(--vp-font-family-mono);font-size:0.82rem;line-height:1.7;padding:0.5rem 0;">

```
to_chars(buf, v)
├── uint32_t  → 1-4 digit  fast-path  (≤4 branches, no 64-bit mul)
│   ├── < 10        → 1 digit direct write
│   ├── < 100       → 1 table lookup (2 bytes)
│   ├── < 10 000    → 1 mul-shift + 2 lookups
│   └── ≥ 10 000    → split into hi/lo, each ≤ 10 000
├── int32_t   → sign prefix + uint32_t path
├── uint64_t  → split into 2 × uint32_t halves
│   └── each half → uint32_t path above
└── int64_t   → sign prefix + uint64_t path
```

</div>
      </div>
    </div>
  </div>
</div>

The `uint32_t` path is also used for values whose absolute value fits in 32 bits
(the common case for port numbers, counts, small IDs), keeping the instruction count
as low as 3–5 for values under 10,000.

---

## Part 2: Doubles

The double nearest to 3.14 is really

```text
3.140000000000000124344978758017532527446746826171875
```

Printing all of it is correct and useless. Printing 17 digits gives `3.1400000000000001`. What you want is
the **shortest** text that still reads back as this exact double: `3.14`.

Every double owns a small interval: all decimals nearer to it than to its neighbours. The task is to find the
shortest decimal inside. The work is split by how common the numbers are.

### Integers and up to four decimals

Prices, percentages and measurements usually have few decimals. The value is multiplied by 10,000, rounded, and
divided again. If that gives back the same double, those digits are the answer: two different decimals
with at most 15 digits never share a double, so there can be no shorter one.

### One exact multiplication

A double is $m \times 2^{-n}$. For values between about 0.00006 and 4.5 × 10¹⁵, $n$ is between 1 and 66, and
the power of ten that brings 15 or 16 digits in front of the decimal point is at most 10¹⁹. That fits into 64 bits, so

$$m \times 10^e \times 2^{-n}$$

is **one** 64 × 64-bit multiplication with an exact 128-bit result. No approximation, no error analysis. The
product splits into a whole part and a fraction, and the interval around it is just as exact:

1. If an integer lies inside the interval, it is the shortest text. Trailing zeros are dropped.
2. If not, one more digit is needed: the fraction times ten, rounded.

Which case it is cannot be predicted, so both are computed and one is selected without a branch. The sixteen
digits are written with SIMD at once. The idea to split off the last digit like this comes from
[zmij](https://github.com/vitaut/zmij).

### Schubfach for the rest

Very large and very small numbers need powers of ten that do not fit into 64 bits. They go through
**Schubfach** (Raffaello Giulietti, 2020), ported from yyjson, with 128-bit powers from a table. It needs no fallback
either.

### Checked against the standard library

The writer was compared with `std::to_chars` on 40 million doubles, on Arm64 and x86-64, with GCC and Clang:
the same digits every time.

### Special Value Handling

qbuem-json's `qj_nc::to_chars(double)` maps non-finite values to JSON-safe strings:

```cpp
qbuem::write(std::numeric_limits<double>::infinity());   // null, and so is NaN
qbuem::write(-0.0);                                      // -0: the sign is kept
```

This is intentional — JSON has no syntax for infinity or NaN, and `null` is the
RFC 8259-compliant fallback.

---

## Part 3 — FastWriter: Struct Serialization Architecture

Serializing a struct with N fields traditionally causes up to **3N string operations**:

```
write key "id"    → string append (potential realloc)
write ":"         → string append
write value       → string append (potential realloc)
... repeat for each field
```

**FastWriter** pre-grows the destination `std::string` by an estimated capacity and
writes directly into the spare bytes via raw pointer:

<div class="bd-diagram">
  <div class="bd-col">
    <div class="bd-group" style="width:100%;max-width:560px;">
      <div class="bd-group__title">FastWriter — pre-grown buffer with raw pointer writes</div>
      <div class="bd-group__body">
        <div class="bd-steps">
          <div class="bd-step">
            <div class="bd-step__num">1</div>
            <div class="bd-step__body">
              <div class="bd-step__title">Constructor: reserve capacity</div>
              <div class="bd-step__desc">
                <code>buf.reserve(buf.size() + estimated)</code> — one allocation,<br>
                <code>write_ptr = buf.data() + buf.size()</code> — raw pointer into spare bytes
              </div>
            </div>
          </div>
          <div class="bd-step">
            <div class="bd-step__num">2</div>
            <div class="bd-step__body">
              <div class="bd-step__title">Field writes: raw memcpy</div>
              <div class="bd-step__desc">
                Key bytes, separator <code>:</code>, value bytes all written via <code>memcpy</code> to <code>write_ptr</code>.<br>
                The room was reserved before, so these writes need no check.
              </div>
            </div>
          </div>
          <div class="bd-step">
            <div class="bd-step__num">3</div>
            <div class="bd-step__body">
              <div class="bd-step__title">Destructor: commit written bytes</div>
              <div class="bd-step__desc">
                <code>buf.resize(actual_size)</code> — the string's length is updated<br>
                to reflect exactly what was written. Surplus capacity is kept for reuse.
              </div>
            </div>
          </div>
        </div>
      </div>
    </div>
  </div>
</div>

The `HasQbuemJsonFW<T, W>` concept lets nested structs route through the **same**
FastWriter instance — so a struct containing other structs still costs only one
pre-grow and one commit, regardless of nesting depth.

---

## Combined Serialize Pipeline

Putting it all together, here is what happens when you call `qbuem::write(my_struct)`:

<div class="bd-diagram">
  <div class="bd-col">
    <div class="bd-box bd-box--brand">qbuem::write(my_struct)</div>
    <div class="bd-arrow"><div class="bd-arrow__icon">↓</div></div>
    <div class="bd-group" style="width:100%;max-width:580px;">
      <div class="bd-group__title">FastWriter — pre-reserve, raw-pointer writes</div>
      <div class="bd-group__body">
        <div class="bd-row" style="gap:0.75rem;">
          <div class="bd-group" style="flex:1;margin:0;">
            <div class="bd-group__title" style="font-size:0.7rem;">Opening brace + keys</div>
            <div class="bd-group__body">
              <div class="bd-box bd-box--teal" style="font-size:0.78rem;">
                Literal bytes<br><code>memcpy</code> to ptr
              </div>
            </div>
          </div>
          <div class="bd-group" style="flex:1;margin:0;">
            <div class="bd-group__title" style="font-size:0.7rem;">Integer values</div>
            <div class="bd-group__body">
              <div class="bd-box bd-box--green" style="font-size:0.78rem;">
                <strong>yy-itoa</strong><br>multiply-shift<br>table lookup
              </div>
            </div>
          </div>
          <div class="bd-group" style="flex:1;margin:0;">
            <div class="bd-group__title" style="font-size:0.7rem;">Float values</div>
            <div class="bd-group__body">
              <div class="bd-box bd-box--purple" style="font-size:0.78rem;">
                <strong>one exact</strong><br>multiplication,<br>else Schubfach
              </div>
            </div>
          </div>
          <div class="bd-group" style="flex:1;margin:0;">
            <div class="bd-group__title" style="font-size:0.7rem;">String values</div>
            <div class="bd-group__body">
              <div class="bd-box bd-box--orange" style="font-size:0.78rem;">
                SSE2/NEON<br>escape scan<br>bulk copy
              </div>
            </div>
          </div>
        </div>
      </div>
    </div>
    <div class="bd-arrow"><div class="bd-arrow__icon">↓</div></div>
    <div class="bd-box bd-box--brand">std::string output — <strong>zero reallocation in hot path</strong></div>
  </div>
</div>

---

## Attribution

The `qj_nc` namespace in `qbuem_json.hpp` is a port and adaptation of
algorithms from two sources:

### yyjson (MIT License)

```
Copyright (c) 2020 YaoYuan <ibireme@gmail.com>
Source: https://github.com/ibireme/yyjson

Algorithms used:
  - yy-itoa (integer to ASCII)
  - Schubfach dtoa port (double to ASCII)
```

Both algorithms appear in `yyjson.c` under the MIT license. qbuem-json's port
preserves the MIT-compatible license terms by maintaining this attribution in both
source and documentation.

### Raffaello Giulietti — Schubfach

The floating-point core implements the algorithm described in:

> **Raffaello Giulietti**, *"The Schubfach way to render doubles,"* 2020.
> [PDF (Google Docs)](https://drive.google.com/file/d/1IEeATSVnEE6TkrHlCYNY2GjaraBjOT4f)

The algorithm is named after the German word *Schubfach* (drawer) — each decimal
digit is placed into its "drawer" by the 128-bit computation.

---

## See Also

- [Acknowledgments & References](/guide/acknowledgments) — full attribution list
- [Reading Numbers](/theory/reading-numbers) — the way back
- [Nexus Fusion](/theory/nexus-fusion) — zero-tape struct mapping
