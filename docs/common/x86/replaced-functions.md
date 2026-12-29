# Replaced functions

## What it is

`src/emulation/x86/replaced_functions.h`, `replaced_functions.cpp`, and
`Cpu::replaceFunction`: a function of the program's own, one the
[counts' samples](cpu.md#counting-where-the-instructions-go) show it
runs most, run by a host function in its place, for speed. A game's
record names each by its module, its place and the MD5 of its bytes.
The function is replaced only where its bytes are those, and only while
they stay so. A replaced function is called as the program's own is.
It's counted as one instruction, and it gives the program what its own
would give it. Only a record asks for it: with none named, nothing is
replaced.

## What Reluva supports

- **Naming a function** (`x86::FunctionReplacement`), in a record's
  `replacedFunctions`:
  - its module, as loaded, ignoring case (`UT2003.exe`);
  - its first byte from the module's base, and its length;
  - the MD5 of its bytes as in the module's file: the 32-bit values its
    relocations moved, wherever the module is loaded, are taken back to
    its preferred base first (`x86::functionMd5`);
  - the host function to run in its place, by its id.
- **When it's replaced.** As each module is loaded, the program's and
  those it loads later by `LoadLibrary`, after its imports are bound
  and before it runs (`Win32Process::moduleLoaded`, `x86::replaceFunctions`).
  A function whose MD5 isn't the one named, or whose host function
  isn't known, is left as it is, and the run's output says so:

  ```text
  not replaced, UT2003.exe+37f0: its bytes aren't memcpy-forward's (MD5 …)
  ```
- **Running it** (`Cpu::replaceFunction`). A call or jump to its first
  byte runs the host function, on every path: one at a time, the
  cache's loop, and the Jit's code (as a handler the Jit calls). The
  return address is on the stack, as for a native. The host function
  reads the arguments with `arg()` and sets what the callers read, and
  the function returns, its arguments popped as its own `RET` would.
  It's counted as one instruction, and in the counts' natives as its
  host function's name with "(replaced)".
- **Its own code instead:**
  - where the host function declines a call: a case it doesn't do as
    the program would. The function's first instruction runs from its
    bytes, and the rest of its own code after it;
  - once its bytes aren't those it was replaced with: a program that
    writes its code (they're compared once the code epoch has moved:
    after something that may have written code);
  - for code that runs on into its first byte from before it, without a
    call or a jump there.
- **Replaced after it has run:** its blocks are made again and the
  epoch moves on, so no block or code made from one runs its own after.
  The Jit's code is kept: a DLL may be loaded from it.
- **The host functions** (`x86::hostFunction`):

  | Id | Runs | Its own code where |
  |---|---|---|
  | `memcpy-forward` | `memcpy(destination, source, count)`, cdecl, copying forwards; DF cleared, as its `CLD` | The destination starts inside the source, past its start; or either isn't all in memory |

  A forward copy gives the same bytes in any order of loads and stores,
  unless the destination starts inside the source past its start. Then
  the bytes depend on how many each load takes, so those are its own.
  EAX, ECX, EDX, the other flags and the MMX and x87 registers aren't
  as its own would leave them. Its callers don't read them: the
  function returns nothing, and the x87 stack is empty across a call.

## The games that use it

| Game | Function | Host function | Seen |
|---|---|---|---|
| [Unreal Tournament 2003's demo](../../engines/windows/games/ut2003demo/README.md) | `UT2003.exe+37f0`, 512 bytes: its copy, by MMX 64 bytes at a time, its stores non-temporal from 64 KB; by `REP MOVSD` where a flag it reads is clear *(from the code)* | `memcpy-forward` | 6.7 million calls in 150 seconds to a match; 2.2% of the samples |

How much faster it makes a game is for its page to say, from runs of
the same length with and without (`reluva-tool windows run
-own-functions`): the demo drew between 4% and 16% more frames.

## How it works

`replaceFunction` keeps the function's bytes as they are when it's
replaced. A block is decoded at its first byte as a single entry whose
handler runs the host function, else the first instruction from its
bytes; one at a time, `step` asks the same before an instruction. The
bytes are compared again only when the code epoch has moved since they
were last.

The MD5 is of the bytes as in the file, so a record holds no code of
the game's, only a digest and a length, as for its files.

## Sources and checks

- **Where the facts come from:**
  - the processor's: Intel's manual (the stack at a call, `RET`'s pop);
  - the PE/COFF specification's base relocations (HIGHLOW), for the
    bytes as in the file;
  - each host function's behaviour: the program's own function, read
    with `reluva-tool pe-disasm` *(from the code)*.
- **Confidence:** from the code.
- `tests/common/replaced_functions.cpp`
  (`common.unit.replaced_functions`), on a byte copy of the test's own
  (`REP MOVSB`), on each path:
  - a program calling it five times: the same memory as its own code
    writes, EBX, ESP, EBP, ESI and EDI the same, DF clear, five calls
    counted and nine instructions fewer each;
  - a copy into the source past its start, its own; one down into it,
    the host function's, the same bytes as its own;
  - its `CLD` changed to a `NOP`: its own code, as changed; back, the
    host function again;
  - replaced after five runs, with its blocks and the Jit's code made:
    the host function after; bytes past memory's end, or none, refused;
  - a DLL made with a relocation, loaded twice, at its preferred base
    and elsewhere: the same MD5 for both, as of the file's bytes, from
    part way into the relocated value too; past the module's end, none.
    Then a list for the second: the function replaced, called through
    its export, and not in the first; one at the wrong place, not its
    bytes; one with no such host function. Each refusal noted.
- `tests/common/cpu_counts.cpp` (`common.unit.cpu_counts`) for the
  samples, the same on each path.

## Used by

- The [`windows` engine](../../engines/windows/README.md)'s records
  ([records.md](../../engines/windows/records.md)).
