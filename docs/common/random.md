# Random numbers

## What it is

`src/common/random.h` (`reluva::random`) makes what a game needs of a random
number generator: a whole number below another or between two, a fraction, one
of several things, a shuffle. From one seed it gives the same on every system.

## Why

C++ fixes the numbers `std::mt19937` and `std::minstd_rand` give, but leaves
what `std::uniform_int_distribution`, `std::uniform_real_distribution`,
`std::shuffle` and the like make of them to each system's library, and
`std::rand` altogether. With those, a test's record made on Linux wouldn't
match on Windows or macOS.

## What Reluva supports

- `below(g, n)`: 0 to n - 1. `between(g, low, high)`: whole numbers with both
  ends, or floats. `unit(g)`: 0 up to 1. `pick(g, items)`: one of them.
- `shuffle(g, items)`: puts them in a random order.
- `msvcRand(seed)`: Visual C++'s `rand()`, for games that draw from it.
  `borlandRand(seed)`: Borland's and Turbo C's.
- `tools/check-maths.py` fails on the standard library's. The generators, and
  `std::random_device` where the numbers mustn't repeat, are fine.

**One draw to a statement.** C++ lets the compiler choose the order in which a
call's arguments, or the two sides of a `+`, are worked out: in
`Vec3(draw(), draw(), draw())` GCC gives `z` the first number, Clang `x`. No
tool finds these. Within braces, `{draw(), draw()}`, the order is left to
right.

## Sources and checks

- **Where it comes from:** the method for whole numbers is Daniel Lemire's
  (*Fast Random Integer Generation in an Interval*, 2019). The numbers are
  those GCC's library gave with its distributions, so records made on Linux
  before December 2026 still hold. `borlandRand` was read in Avoid the
  Noid's program, and gives the numbers published for Turbo C.
- **Confidence:** confirmed on Linux, on x86-64 and on ARM64 (emulated).
- **How it was checked:** against GCC 13's distributions, equal in tens of
  millions of draws. `common.unit.random` compares checksums; CI runs it on
  Linux (GCC, Clang), Windows (Visual Studio) and macOS (ARM), with the maths
  functions'.

## Used by

The AGE, Avoid the Noid, AWE, id Tech 3, Unreal, Birth of the Federation,
Star Trek: Harbinger and Scooby-Doo engines, and DirectMusic. Clue, Star
Trek: Generations and others have generators of their own, the same
everywhere too.
