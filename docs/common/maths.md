# Maths functions

## What it is

`src/common/maths.h` (`reluva::maths`) has the maths functions whose results
C++ leaves to each system's library: `acos`, `asin`, `atan`, `atan2`, `cos`,
`cosh`, `exp`, `exp2`, `hypot`, `log`, `log10`, `log1p`, `log2`, `pow`,
`sin`, `sinh`, `tan` and `tanh`. They are musl's, built into Reluva
([third_party/musl](../../third_party/musl/README.md)).

## Why

Each system's own functions can differ in the last bit. In a game's
movement that grows until a run goes another way, so a test's record made
on one system wouldn't match on another, nor would two machines in a
network game agree. Of a million arguments, glibc's and musl's `sin` differ
for 3%, `exp` for 10% and `atan2` for 17% (doubles, December 2026).

They aren't the original's: the x87 worked with 64 bits, and a game's own C
library had functions of its own. They're only as close as any system's,
and the same everywhere.

## What Reluva supports

- Write `maths::sin(x)`, never `std::sin(x)`: `tools/check-maths.py` fails
  on the system's. Float and double work as in `<cmath>`.
- `std::sqrt`, `fabs`, `floor`, `fmod`, `remainder`, `nearbyint`, `ldexp` and
  such are exact by IEEE 754 or C, and stay `<cmath>`'s.
- A function not there (`asinh`, `cbrt`...) is added from musl 1.2.5: its
  files to `third_party/musl/math/`, its names to `libm.h` and
  `musl_maths.h`, and it to `maths.h` and the test.
- Shaders use the graphics card's functions, which this doesn't reach.

## What can still differ between systems

- **Random numbers drawn twice in one expression:** the order is the
  compiler's. The numbers themselves are the same everywhere
  ([random.md](random.md)).
- **The host's clock, time zone and files' dates.** Where a run has to
  repeat, the emulated Windows has a date of its own
  (`Win32Process::fixedDate`): in UTC, moved on by the program's clock, and
  every file's.

These would, but for how the code is written:

- **Sorting:** `std::sort` leaves equals in an order of its library's.
  With a comparison, use `std::stable_sort`; `tools/check-maths.py` fails on
  the other. In a `std::priority_queue`, compare what came first last.
- **Sets and maps ordered by address:** going through one takes another
  order each run. Order Unreal's objects by `MadeFirst`.
- **Paths:** `path.string()` has `\` on Windows. Print
  `path.generic_string()`, which has `/` everywhere.
- **Which NaN an invalid operation gives:** negative on x86, positive on
  ARM. The x87 emulator makes it the x87's (`x87Result`).
- **A float too large for an int, or a NaN, made one:** C++ leaves it to
  the processor. Check the range first.

## Sources and checks

- **Where they come from:** musl 1.2.5's maths folder, unchanged, under the
  MIT licence; from FreeBSD's msun and Arm's optimized routines before that.
- **Confidence:** confirmed on Linux, on x86-64 and on ARM64 (emulated).
- **How it was checked:** `common.unit.maths` compares checksums of 400,000
  results or more of each function, in float and double, with the same
  numbers on every system, and checks the functions against the system's
  own. CI runs it on Linux (GCC, Clang), Windows (Visual Studio) and macOS
  (ARM); `tests/common/maths/` builds it alone.

## Used by

All of Reluva: every engine, the x86 emulator's `fsin`, `fpatan` and such,
and its stand-in for the C library, sound and 3D.
