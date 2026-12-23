# SIMD: Where It Helps, and Where It Does Not

A common picture of a fast JSON parser is: load 64 bytes, compute a bit mask of all brackets
and quotes, then visit the set bits. qbuem-json started that way. Its default parser does
not work like that any more, because on real documents something simpler was faster.

This page explains what replaced it. The rule behind all of it:

> **Short things: predict. Long things: compute.**

---

## Why not a structural index?

A structural index is a separate pass over the whole input. It costs a fixed amount per byte, it
fills an array that the second pass reads again, and the second pass depends on the first:

```text
load mask → find lowest bit → load that byte → decide → next bit …
```

Every arrow waits for the one before it. The processor cannot start on the next token until it
knows where this one ends, and most JSON tokens are only a few bytes long.

A **predicted branch** breaks that chain. If the processor guesses that a key ends after
five bytes, it starts on the `:` and the value at once, and checks the guess in the background.
Records in a JSON array repeat the same keys with similar values, so the guess is usually right.

The default parser is therefore a **single pass**: its position in the code is its grammar state.
After a key only `:` is accepted, after a value only `,` or the matching bracket. That is also why
the RFC 8259 check costs no extra pass.

simdjson makes the opposite choice, with a very well-tuned index. It wins on several x86-64
documents and loses on others; the [benchmarks](/guide/benchmarks) show both.

---

## Strings: one load, sixteen predictions

The first 16 bytes of a string are loaded once, and one comparison marks every byte that needs
attention: a quote, a backslash, a control character, or the start of a non-ASCII character.

<!-- example-skip: an excerpt of the library -->
```cpp
const uint64_t stop = V16::load(p).stops();     // one bit per interesting byte
if (stop & 1)  return p;                        // each test is its own branch,
if (stop & 2)  return p + 1;                    // so each length is predicted
…                                               // separately
```

It would be shorter to write `p + countr_zero(stop)`. That is the version that chains every token
to the load before it, and it was slower for short strings.

After 16 bytes the trade turns around. The length of a long string is hard to guess and a wrong
guess costs 15 to 20 cycles, so from there on the position **is** computed from the mask,
16 bytes at a time.

---

## UTF-8: check while copying

RFC 8259 requires UTF-8, so text with non-ASCII characters has to be checked. For Korean, Chinese,
Japanese or Cyrillic text that is almost every byte.

qbuem-json uses the method of **Keiser and Lemire** ("Validating UTF-8 In Less Than One Instruction Per
Byte", 2021): three table lookups on the two halves of each byte and of the byte before it. Every
kind of error sets a bit that all three lookups must agree on.

For text longer than 64 bytes, a struct field is checked **and** copied in the same loop, and escapes are
looked for as well, so the bytes are loaded only once. This loop exists in three widths:

| Registers | Used when | Bytes per step |
|:---|:---|:---|
| NEON, SSSE3 | always on Arm64; on x86-64 if the processor has it | 16 |
| AVX2 | the processor has it | 32 |
| AVX-512 | the processor has AVX-512 **VBMI** | 64 |

The choice happens at run time, so a program built without `-march` gets them too. VBMI is the
condition because the first processors with AVX-512 lowered their clock when using it; those that have
VBMI are later.

The last block is loaded so that it ends exactly at the end of the text and overlaps the one
before. An earlier version copied the rest into a small buffer first. The processor then had to wait
for those small writes before it could read them as one wide block, which made the "faster" version
slower on AMD.

---

## Digits: eight at a time without SIMD

For digits an ordinary 64-bit register is enough. Eight characters are loaded into it, and three
multiplications turn them into a number. See [Reading Numbers](/theory/reading-numbers).

---

## What did not work

These were built, measured on servers with Intel, AMD and Arm processors, and removed again:

| Idea | Result |
|:---|:---|
| Marking plain reals while parsing, to convert them faster later | canada.json parsed 24 % slower: each number then waited for the one before |
| A SIMD integer writer | faster only on Apple processors, and used only there |
| Intrinsics from `<immintrin.h>` for AVX2 | same speed as compiler vector types, but 35 % more compile time |

---

## The older path

`parse_relaxed()` is for JSON that breaks the standard. In a program compiled for AVX-512 it still builds
a structural index for documents up to 2 MB: 64 bytes per step, with a shift-XOR ladder that masks out
everything inside strings. On Arm64 it tries the single-pass parser first.

## See also

- [Benchmarks](/guide/benchmarks): what all this amounts to, on five machines
- [The Tape](/theory/architecture): what the parser writes
- [Reading Numbers](/theory/reading-numbers) and [Writing Numbers](/theory/numeric-serialization)
