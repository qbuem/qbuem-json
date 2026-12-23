# Reading Numbers

`0.1` has no exact binary representation. A parser must return the `double` **nearest** to the
text, and if it is off by even one unit in the last place, data changes on its way through your program.
qbuem-json always returns the nearest one. This page shows how that can be fast.

---

## The task

A decimal number is a string of digits and a power of ten:

$$3.14159 = 314159 \times 10^{-5}$$

A `double` is a 53-bit integer times a power of two. So the work is: read the digits as an
integer, multiply by a power of ten, round to 53 bits.

---

## Step 1: digits to an integer

The end of the number is known when the value is read. The digits after the point are loaded so that they
**end** at a fixed place in the register, and a mask clears what stands before them:

```text
text:    -122.4194155          stop ─┐
                                     ▼
load:    …  2 2 . 4 1 9 4 1 5 5      last 16 bytes
mask:    …  0 0 0 4 1 9 4 1 5 5
```

Now the last digit is always in the same position, whether there are three digits or sixteen. Nothing
branches on the number of digits, which matters because in real data it varies unpredictably.
Pairs, then fours, then eights of digits are combined, for three groups of eight at once.

---

## Step 2: one multiplication (Eisel-Lemire)

The integer is multiplied by a 64-bit approximation of the power of ten from a table. The upper half of
the 128-bit product holds the result with a few bits to spare.

Those spare bits decide the rounding. The table entry is slightly too small, so the true value lies in a
known, tiny interval above the product. Unless the rounding boundary falls into that interval, the
answer is certain. If the bits are too close to call, a second multiplication with the next 64 bits of the
power makes the interval far smaller.

This is the method of **Michael Eisel and Daniel Lemire** ("Number Parsing at a Gigabyte per
Second", 2021).

---

## Step 3: an exact comparison, rarely

A few texts lie so close to the middle between two doubles that no approximation settles it.
Often this is deliberate, for example in test suites or attacks:

```text
9007199254740992   a double
9007199254740993   exactly in the middle
9007199254740994   the next double
```

Then `round_exact` compares the text with the middle in **exact integer arithmetic**, using
integers as large as needed. It is slow and correct, and almost never runs. Texts with more than 19
digits take the first 19, and need this step only if the rest could change the result.

`strtod` is never called, so the result does not depend on the locale or the C library.

::: details What was here before
Until 1.16 a different second stage was used, based on Russ Cox's unrounded scaling. Testing with
decimals next to the midpoint of two doubles showed that our version of it misrounded about 0.3 % of them
by one unit in the last place. The exact comparison replaced it.
:::

---

## Integers

Integers are read eight digits at a time and checked against the limits of the target
type. A value that does not fit is never wrapped: `read<T>` throws, `fuse<T>` leaves the field alone. If your field is a `double`, an integer
in the text is converted directly.

## When the work happens

- **Structs** (`read<T>`, `fuse<T>`): the number is converted while parsing, into the field.
- **DOM** (`parse`): the grammar is checked while parsing, but the conversion waits for `.as<double>()`. Numbers
  that you never read cost nothing more. Visiting *every* number is slower than in a library that converted
  them all beforehand; the [benchmarks](/guide/benchmarks) include that case.

## How it is tested

Millions of random doubles, short decimals and texts next to a midpoint are compared with `strtod`, and the
fuzzer `fuzz_diff` compares whole documents with nlohmann/json. See
[Correctness](/guide/correctness#ieee-754-floating-point-correctness).
