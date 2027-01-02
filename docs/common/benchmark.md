# The emulator's speed

## What it is

`reluva-tool x86-bench`, in `src/devtools/x86_bench.cpp`, times what the
emulator spends most of its time on, the same way on every platform, so
that machines and builds can be compared: the 32-bit x86 processor's
loops, the 16-bit processor's, and an OPL3's sound. CI runs it on every
platform it builds for, and `tools/ci/bench-summary.py` puts the results
in the run's summary as a table.

## What Reluva supports

- **The x86 processor**, as Windows programs run on it: four loops of
  integer instructions, calls, x87 and SIMD (MMX and SSE), each in the
  code cache's loop and as the JIT's native code where it has one
  ([jit.md](x86/jit.md#sources-and-checks)).
- **The 16-bit processor** in real mode, as DOS programs run on it: an
  integer loop like the 32-bit one's.
- **The OPL3**, as the DOS machine's sound and the FM synthesizer make
  it: ten seconds of nine channels at 44.1 kHz, and how many times as
  fast as it plays that is.
- **`-json file`** writes the same results for a program to read, with
  the platform they came from: its system, its processor and the
  compiler. `-count` and `-runs` change the loops' length and how many
  runs each takes the fastest of.
- **CI** runs it after the tests: on Linux x86-64, Linux ARM64 and
  Windows x86-64 at every push, and on macOS, natively and as x86-64
  code under Rosetta 2, when asked for. Each job's summary has its
  table.

Not done:

- **A whole game's speed:** these are small loops, each a single kind of
  work; a game mixes them with its drawing, its sound and its files.
- **The graphics:** the rasterizers and the GPU's passes aren't timed.
- **A record across runs:** each run's numbers are in its own summary;
  nothing keeps them, or warns when they fall. CI's machines differ from
  run to run, so a fall there needs a second run to believe.

## How it works

Each loop counts a register down from two million, the 16-bit one in
calls of at most 65535. Each is run several times (seven unless told),
and the fastest run is kept, as the others were slowed by something
else the machine did. The instructions a loop ran are counted by the
processor, so the rate is instructions a second. The OPL3 is set to
play every channel of its first bank with an operator pair each, then
made to render its sound in pieces of 1024 frames.

## Sources and checks

- **Confidence:** Reluva's own measure.
- Measured by CI's run of one push, each on GitHub's runner for that
  platform, in millions of instructions a second (the OPL3's in times as
  fast as it plays). The runners' processors differ, so a column shows
  that platform's build on its machine, not the platforms against each
  other:

  | Measure | Linux x86-64, GCC 13 | Linux ARM64, GCC 13 | Windows x86-64, MSVC |
  |---|---|---|---|
  | Integer, loop | 232 | 214 | 384 |
  | Integer, JIT | 1413 | 874 | 2191 |
  | Calls, loop | 139 | 133 | 200 |
  | Calls, JIT | 580 | 384 | 854 |
  | x87, loop | 253 | 222 | 377 |
  | x87, JIT | 437 | 469 | 511 |
  | SIMD, loop | 55 | 53 | 76 |
  | SIMD, JIT | 289 | 81 | 229 |
  | Real mode (16-bit) | 46 | 42 | 49 |
  | OPL3 | 47 | 47 | 55 |

- On another Linux x86-64 machine with the same build, the SIMD loop's
  JIT ran 78 million a second against the runner's 289, where the other
  loops were within a third of the runner's: the made SIMD code is the
  measure that varies most from machine to machine *(seen, not traced)*.

## Used by

- `.github/workflows/ci.yml`: every platform's job.
- `tools/ci/bench-summary.py`: the summaries' tables.
