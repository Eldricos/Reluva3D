# The x86 processor

## What it is

`src/emulation/x86/cpu.{h,cpp}`, `fpu.cpp` and `cpu_cache.cpp`: the
emulated processor, its x87 unit, the native functions programs call into,
and the cache of decoded instructions that runs them quickly. Native code
for the cache's blocks is [jit.md](jit.md). 16-bit code runs on
[another processor](cpu16.md).

## What Reluva supports

- **`cpu.h`, `cpu.cpp`: the processor.** The 32-bit integer instructions
  (with 16-bit operands), string instructions with `rep`, the bit
  instructions, `CPUID` (it reports a Pentium; see below) and the FS segment
  (Windows' thread information block). The segment registers hold their
  selectors and are pushed, popped and moved, but the model is flat. Its memory is one flat arena from
  address 0 whose first page faults, so null pointers are caught. Faults
  (bad memory, division by zero, an instruction not implemented) end the
  call with an error naming the address.
- **`fpu.cpp`: the x87 floating point unit.** Its registers are doubles:
  Windows runs the x87 at 53-bit precision, at which its results are a
  double's. The 80-bit format is converted where it's loaded or stored.
  24-bit precision is followed if a program sets it (or Direct3D 7 or 8
  does for it): add, subtract, multiply, divide and square root are
  rounded to 24 bits of mantissa, the transcendental instructions aren't,
  as on the processor (Intel SDM vol. 1, 8.1.5.2).
  - A compare is unordered (C3, C2 and C0 set) where neither less nor
    equal nor greater holds, not by `std::isnan`: Visual Studio's
    headers before 2022's 17.12 give Clang as well as its own compiler
    a call into the C runtime for that (its `_dtest`), where GCC's and
    newer ones give the compare itself *(inferred)*.
    `common.unit.windows` ("x87 invalid operations") checks FCOM's codes.
  - A 64-bit integer loaded with FILD is kept exactly beside its double,
    and FISTP stores it back unchanged. Programs of the time copy memory
    8 bytes at a time that way (Need for Speed III's `memcpy` does), and
    a double can't hold every 64-bit integer. FSAVE and FRSTOR keep such
    integers exact too; FLD, FST and FXCH of a register move it with the
    register. In the cache's native code (jit.md) those three are the
    host's own instructions, which don't: a program that needs it sets
    `Cpu::exactX87`, and they're left to their handlers.
- **`mmx.cpp`: the MMX instructions**, those of the Pentium MMX, from
  Intel's reference:
  - MOVD and MOVQ in all their forms;
  - PADD and PSUB (bytes, words, dwords; signed and unsigned
    saturating for bytes and words);
  - PMULLW, PMULHW, PMADDWD;
  - PCMPEQ and PCMPGT; PAND, PANDN, POR, PXOR;
  - PSLL, PSRL, PSRA by a register, memory or an immediate; a count past
    the lane's width gives 0, or the sign for PSRA;
  - PACKSSWB, PACKSSDW, PACKUSWB; PUNPCKL and PUNPCKH (BW, WD, DQ);
    the low unpacks read 4 bytes of memory, the others 8;
  - EMMS.

  The SSE forms (a 66, F3 or F2 prefix) fault, as do the opcodes in
  those ranges the Pentium MMX lacks. As on the hardware, MMi is the
  64-bit mantissa of x87 register i (physical, not stack-relative).
  Every MMX instruction but EMMS sets the stack top to 0 and tags all
  eight registers valid; EMMS tags them all empty. A register an MMX
  instruction writes holds a NaN for the x87 (its exponent and sign all
  ones, which FSTP m80 and FSAVE store), and its 64 bits are kept beside
  the double (`Fpu::mm`). They hold while the double is unchanged; once
  the x87 writes the register, MMX reads the mantissa of its value (an
  exact FILD integer's whole). FLD m80 and FRSTOR keep the whole
  mantissa too; FXCH moves it with its register. The MMX registers are
  part of the thread's context. They're decoded in `twoByte` (0F 60-7F
  and D0-FF go to `mmx()`); the cache runs them from their bytes.
  Checked on a program too: `reluva-tool nfs mmx-check` runs Need for
  Speed III's MMX sound mixer beside its float one on the same voices.
  Every difference was one its code predicts: the 127/128 gain, rounding
  down, even samples, the bus saturating. One of them rests on PUNPCKLBW
  keeping the destination's low bytes: the game's 8-bit mixer takes its
  words' low bytes from there.
- **CPUID** reports a Pentium (family 5, model 4) with an FPU, a time
  stamp counter and CMPXCHG8B. It reports MMX (EDX bit 23) only when
  `Cpu::reportMmx` is set (off by default), so programs keep their
  non-MMX paths unless asked.
- **The first page** faults, but a program that reads low memory to tell
  Windows 95 from NT can be let do so (`Cpu::readableFirstPage`), as
  Windows 95 and 98 allow: its reads give 0, its writes still fault. A
  read there in the cache's native code is run again by the interpreter.
- **Threads switched at any instruction** (`Cpu::setSlice`,
  `saveContext`, `loadContext`): for host threads (windows.md), every
  `slice` instructions the run calls back between two instructions,
  where another thread may take the processor; the context saved holds
  the registers, the x87 and MMX state, the segment selectors and where
  the runs are (their depth, limit and the run loop's own state). After
  such a change the cache finds the block at eip again, as another
  thread may have changed the table.
- **For debugging**: stores into a range watched (`watchStart`,
  `watchEnd`, `onWatchedStore`; instructions then run one at a time), a
  callback before each native function (`nativeTrace`), and how often
  each native was called (`nativeCallCounts`). The optional
  `transferTrace` reports the next EIP after a decoded block or a
  stepped instruction, a native return, and entry into a host call.
  It keeps decoded-block caching and bypasses the JIT dispatcher so
  none of those boundaries are folded away.
- **Instructions counted by where they are** (`countAreas`, `setArea`,
  `areaCount`), for measuring which code takes the time: memory is in up
  to 64 areas by pages (0 where none was set), and each instruction run
  is counted in its area. `Win32Process::countByModule` makes each
  module's image an area ([windows.md](windows.md)), and `reluva-tool
  x86-run -count` prints them ([README.md](README.md)). How exact:
  - the areas' counts add up to exactly what `executed()` adds while
    they're on, one instruction at a time, through the cache's loop or as
    native code ([jit.md](jit.md)), faults and limits included;
  - a cached block counts in the area of its first instruction, so one
    that runs on across a page into another area counts in the first
    whole. Modules' images are whole pages, and code runs off the end of
    one into the next in no program, so for modules this doesn't arise;
  - natives (the stand-ins) are the host's code, not instructions, and
    count nowhere, but for a native standing in for the program's own
    code, which counts the instructions that code would have run
    (`countInstead`) in its area, so the instruction clock keeps time as
    it did; code the program made in its heap counts in area 0;
  - native code made before counting began is made again, with the
    counts, the next time no native code is running; until then, what a
    native's call back into the program runs of the old code counts in
    no area. Turned on before the program runs, nothing is left out.

  The native code adds one addition to each block. On a loop of
  four-instruction blocks that's within the measurements' noise (400
  million instructions in 0.24 s either way).
- **Native functions.** The engine's functions, and stand-ins for the
  system's, live at reserved addresses at the top of memory; a call there
  runs a C++ function, which reads its arguments off the stack and sets
  the result. They may call back into emulated code. One that stands in
  for a routine of the program's own, over a jump put at its start,
  counts the instructions the routine would have run (`countInstead`);
  an event those would have met, a thread's slice or the instruction
  limit, then comes as the next instruction starts, a little later than
  it would have. Where that matters, as on an instruction clock whose
  other threads see the time, the native asks first (`dueWithin`) and
  lets the routine run instead (RenderD3D.dll's block fits, in
  [research/texture-blocks.md](../../engines/nightfire/research/texture-blocks.md)).
- **The wall clock's time split by what it went on** (`Cpu::split`, an
  `x86::TimeSplit` of `time_split.h`), for finding where a hosted game's
  time goes: `call()` is the program's code and a native function a
  stand-in's, and the stand-ins mark their own parts inside that
  (Direct3D's vertices, draws, waits for the draw threads and frames
  shown, DirectSound's methods, every thread waiting:
  [directx.md](directx.md), [windows.md](windows.md)). A part entered
  inside another is the inner one's alone. The other stand-ins' time is
  also kept by which one it was (`TimeSplit::labelled`): each native
  function is labelled by its number (from 1, `Cpu::nativeNameAt`), and
  a part entered inside one without a label of its own keeps its label
  (a COM method inside its native). How exact:
  - the program's threads run one at a time, so one split serves them
    all; each host thread keeps its own nesting, and what passes while
    the turn changes hands goes to the part the last thread to move
    between parts was in, a few microseconds a change, and the thread
    given the turn is then in its own part (`TimeSplit::resumed`, from
    the scheduler). Without it, the program's code between a
    thread's turn and its next native call would go to the part of the
    thread before it: in Nightfire's loads, where a thread sleeps 200 ms
    at a time while the main one compresses textures, 3 to 9 seconds
    charged to `Sleep`;
  - a native function that waits for another thread's turn (a wait,
    `Sleep`) has that thread's time charged as that thread moves, not to
    itself;
  - with no split (the default) each native call and `call()` tests a
    pointer and nothing else; with one, each reads the steady clock
    twice. In Nightfire's frames that cost was lost in the runs' own
    spread: 300 frames of `m1_austria01` ran at 12.9 and 13.0 frames a
    second without it, 12.8 and 14.6 with it;
  - a native added untimed (`addNative`'s `timed` false), one standing
    in for the program's own code and called often, reads no clock: its
    time is the part it's called from, the program's code. Where the
    clock is slow to read (the steady clock is Windows'
    `QueryPerformanceCounter`, whose cost depends on the machine's
    timer) a million timed calls would cost seconds.

## How it works

### The decoded-instruction cache

`src/emulation/x86/cpu_cache.cpp`. Instructions run in blocks: from an
address, the instructions up to the first that may go elsewhere (a jump,
call or return, or one run from its bytes that might), at most 16 of
them. Blocks are kept in a direct-mapped table of 32768, by their first
instruction's address. Each instruction in a block has its operands
decoded once (a register, or memory as base, index, scale and
displacement; the immediate) and a handler of its own. Each handler is
specialised by operand size, ALU operation or condition, so flags are
worked out without the general `alu()` switch. Handlers exist for:

- the moves (88–8B, C6/C7, B0–BF, A0–A3), LEA, MOVZX/MOVSX;
- the ALU operations in all their forms (00–3D, 80/81/83), TEST (84/85,
  A8/A9, F6/F7 /0), INC/DEC, NEG and NOT, IMUL (0F AF, 69, 6B), and MUL,
  IMUL, DIV and IDIV of the accumulator;
- PUSH/POP (of memory too), LEAVE;
- Jcc, JMP, CALL and RET (and indirect through FF);
- the shifts and rotates, SHLD/SHRD, SETcc, CDQ, NOP;
- the string operations, alone or with a REP;
- the commonest x87 ones: FLD/FST/FSTP of floats and doubles, FILD and
  FIST(P) of 16, 32 and 64 bits, the arithmetic on memory (integers too)
  and registers, FCOM's forms, FXCH, FCHS, FABS, the constants (FLD1,
  FLDZ, FLDPI...), FLDCW, FNSTCW, FNSTSW AX.

They also cover the FS and operand-size (66) prefixes. Everything else
runs from its bytes as before (`Cpu::execute`). Those that can't go
elsewhere and whose length is plain (the other x87 instructions) do so
without ending their block. RDTSC ends its block, as it reads the
instruction count (below).

The processor's memory is one block from the system, `Cpu::Memory`: a
`std::vector` with `PageAllocator`, which takes it from `mmap` or
`VirtualAlloc`. Those give it zeroed a page at a time as it's first
touched, and the allocator leaves the zeros unwritten, so a program given
1 GB costs only what it uses.

A block keeps its instructions' bytes and is made again when they're not
what they were. That's checked when it runs, a few 64-bit compares, but
only if code may have changed since its last check (`Cpu::_codeEpoch`
moved on): an instruction wrote to a page holding a cached block (pages
are marked as blocks are made); a native ran that asked for the memory
itself, to write (`Cpu::memory`); or the host called in, having done so.
On Visual Studio's build, checking every run takes about a sixth of the
game's thread (a profile of LEGO Alpha Team), so natives ask for it only
to write what isn't known beforehand:

- `Cpu::write8/16/32` and `writeString` note what they write, as the
  program's instructions do, and so does the heap (`Arena` zeroing what
  it gives out).
- `Cpu::toWrite(address, size)` gives the bytes to write to and notes
  them: memcpy, a file's read, a structure's. `ReadFile` is one: as a
  native that asked for `memory()`, Nightfire's reads as m1 starts its
  music had 27,800 blocks checked in that frame, against 6,100 so, and
  its load took 3% less (23.55 s against 24.3, runs back to back in a
  container). `common.unit.drives` checks a read off code's pages moves
  the epoch no more than a call that writes nothing, and one onto them
  does.
- `Cpu::bytes` is the memory to read from only.
- `Cpu::pixels` is the memory to draw into, noted nowhere: a program's
  surfaces and pictures never hold code, and the drawing threads fill
  them while the program runs.

Whether `memory()` was asked for is seen for each native by itself, calls
back into the program within it, and exceptions out of it, included
(`Cpu::Taking`); `common.unit.jit` rewrites a function every one of those
ways and calls it at once.

The epoch is a 32-bit count, and blocks and the Jit's links are stamped
with it: come round again, a stamp from before would pass for current,
and code changed meanwhile would run as it was. It moves on about a
million times a second in Jedi Knight (measured over a skim of the
whole game: 2^28 at 4.5 minutes, faster in the credits and menus), so
it would come round in an hour or so of play. So at 0xf0000000
(`Cpu::codeEpochRenewal`) it's taken back to 1 (`Cpu::renewCodeEpoch`):
every block's stamp set to 0, which no epoch is, and the Jit's code and
links forgotten, at the top of `runCached`'s loop once no made code is
under it (`Cpu::_jitDepth`, as the Jit's reset waits for). The test
lowers the mark to 40 and rewrites a function, runs another until the
epoch is back at the stamp the first was checked at, and calls it both
from the host and from made code: without each part of the renewal, one
of them runs the old code. With the mark at 2^20 (a renewal about every
second), Jedi Knight played into Nar Shaddaa and on for half a minute,
its threads, natives and every-frame updates as ever, and was skimmed
through all 21 of the light side's levels to its ending and out, some
1,500 renewals.

Whether an address is in memory (`Cpu::valid`, asked by every load and
store) is one compare with the size less the first page kept by itself:
an address below 4096 wraps round to past it.
So code that changes is always run as it now is, however it was written:
by the program, or by a native such as a loader's `memcpy`.

A block's instructions are counted together before it runs (one by one
when the instruction limit is near). Nothing in a block reads the count
before its last instruction, and a fault part way through takes back the
count of those not run (`Cpu::uncountBlock`), so counts are exact and a
run on an instruction clock repeats exactly whatever the blocks. The
ALU's parity flag comes from a 256-entry table.

Natives, and runs with a `trace` callback, go one instruction at a time
as before (`Cpu::step`). `Cpu::cacheOn = false` runs everything from the
bytes. The tests run the instruction tests and the test DLL both ways.
They also run 6000 random sequences of 40 instructions, with operands in
registers and memory, from the bytes, from the cache and as native code,
and compare registers, flags, the x87 unit and memory afterwards.

A program that changes the instructions just after the one changing them
must jump between, as the Pentium's manual asks: a block's bytes are
checked when it starts, so a block that writes into itself runs on as it
was decoded (the test of it in `common.unit.x86_more` has the jump).

## Sources and checks

- **Where the facts come from:** Intel's published instruction set
  reference (the Software Developer's Manual).

- `tests/common/unit.cpp` (`common.unit.x86`) and `tests/common/jit.cpp`
  (`common.unit.jit`, the cache and the JIT on and off) run hand-encoded
  instructions.
- It also runs a DLL built from `tests/common/x86/testdll.c` by
  `tests/common/x86/build_testdll.sh`: clang for the Pentium, x87 only, linked
  by lld-link. Its 20 tests, each run on 12 inputs, must give what the
  same C gives built natively (integer and 64-bit arithmetic, division,
  shifts, sorting, CRC, recursion, function pointers, float arithmetic and
  conversions).
  - The script writes the DLL and the native results to
    `tests/common/data/x86_testdll.h`.
  - The DLL is also loaded a second time, so that it is relocated.
- **Confidence:** published unless marked.

- `tests/common/x86_more.cpp` (`common.unit.x86_more`) checks the exact
  64-bit copies, the segment registers, code written over, the readable
  first page (native code included) and pokes; `tests/common/mmx.cpp`
  (`common.unit.mmx`) each MMX instruction against values worked out
  from Intel's reference: the saturation edges, shifts past the width,
  packs and unpacks, the memory forms, the aliasing with the x87, the
  thread context, and CPUID's MMX bit.
- `common.unit.time_split` checks the split on a clock of its own: parts
  inside parts, another thread taking its turn inside one, and the
  processor's own, the program's code by its instructions and a native
  function's time.
- `common.unit.jit`'s count by module loads the test DLL twice, the
  second after counting began, runs both, a loop in the heap and a block
  that faults part way, and checks each module's count, that they add up
  to all that was run, and that one at a time, the cache's loop and the
  native code count the same; and that native code made before counting
  counts once it's on.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
- **`nfs`**: Need for Speed III's whole program, with MMX if asked, its
  `memcpy` through the x87 unit, and its threads switched at any
  instruction ([the game's threads](../../engines/nfs/games/nfs3/systems/threads.md)).
