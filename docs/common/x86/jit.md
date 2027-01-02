# Native code for the blocks (JIT)

## What it is

On x86-64 Windows and Linux a block runs as native code made the first
time it runs (`Cpu::compileBlock`, `Jit::compile`), in place of the
loop over its instructions. The rest of the cache is as it was: finding
the block, checking its bytes, counting it, and the loop for blocks run
near the instruction limit.

## What Reluva supports

- Moves of 8, 16 and 32 bits (register, memory, immediate), MOVZX and
  MOVSX, LEA, PUSH and POP, LEAVE and CDQ become host instructions on
  the emulated registers and memory (from r12). Each does what its handler does in the same order: the
  address, `Cpu::valid`'s one compare and a jump to the fault, the mark
  of a write to a page holding cached code (`_codeEpoch` on), and for
  PUSH and POP ESP's change where the handler makes it.
- ADD, OR, ADC, SBB, AND, SUB, XOR, CMP, TEST, INC, DEC, NEG and NOT (8,
  16 and 32 bits, every form), and SHL, SHR and SAR of 32 bits by 1 to 31
  (OF as `Cpu::shift` has it: SF ^ CF, the value's top bit, clear; AF
  clear), are the host's own instruction on the operands loaded as the
  handler loads them, ADC and SBB taking CF in with BT. So are IMUL of two
  operands or three, MUL and IMUL of EAX by 32 bits, and SHLD and SHRD of
  32 bits by an immediate: fixed-point code is made of these.
  The flags come from the host's (LAHF and SETO) into EFLAGS: as the
  handlers work them out, which is the processor's definition, but for
  AF, which the logic operations leave undefined and the handlers clear,
  so the made code clears it too. They're worked out only if read: by a
  later instruction of the block before one that sets them all (INC
  and DEC keep CF, so read it, as ADC and SBB do; a handler may read
  any), or after the block. Without LAHF in 64-bit mode (a few of the
  first x86-64 processors) these stay calls.
- Jcc, JMP and CALL (relative, and to a register or memory) and RET are
  made too. A Jcc tests its condition on EFLAGS as `CachedOps::condition`
  does and jumps to one of two ends, one for each way it goes; SETcc's
  condition is worked out alike.
- **Registers.** A block keeps the emulated registers in eight of the
  host's (eax in r8, and so on), each loaded from `Cpu::reg` (addressed
  from rbx) when the block first reads it. Those changed are stored
  before a handler's call, at the block's end, and on the way to a fault,
  so what reads `Cpu::reg` finds what the loop would have left there.
- The x87 unit's loads and stores (float, double, st(i); loads and
  stores of 16- and 32-bit integers), FLD1 and FLDZ, FXCH, FCHS, FABS,
  FSQRT, FTST, FLDCW, FNSTCW, and its arithmetic (ADD, MUL, SUB, SUBR, DIV, DIVR on memory, integers
  too, and st(i), popping or not) work on `Cpu::fpu`'s doubles with
  SSE2's double arithmetic, which is what the handlers compile to; with
  precision control's 24 bits through float, as `Cpu::fpuRound` does.
  Neither changes the host's rounding (MXCSR), so the results are the
  same to the bit. Which of two NaNs an operation gives is the compiler's
  choice in C++, so `Cpu::x87Sum` says it: the first. FCOM, FCOMP and FCOMPP (memory and st(i)) set C0, C2
  and C3 from UCOMISD's CF, PF and ZF, as `Cpu::fpuCompare` does (all
  three unordered), and FNSTSW AX is made too; FCOMI and the like stay
  calls.
- **The x87 stack** is kept in xmm1 to xmm8 within a block, its eight
  registers by where the stack's top is as the block starts, and put back
  as the others are. A value known to be a float's is kept as a float until
  a double is wanted. A block with arithmetic is made twice, for 24 bits
  of precision and for 53, and chooses by the control word as it starts.
- Every other instruction is a direct call to its handler, after
  storing eip and the instruction's start, which the handler and a fault
  read. The made instructions store neither: the block's end stores
  them if its last didn't, and a fault's path stores them as the
  handler would have had them before it throws.
- Faults are C++ exceptions thrown through the native code, so the
  buffer says how to unwind its one frame (eight registers saved, 88
  bytes below them, with xmm6 to xmm8 in them on Windows, which has a
  function keep those): `RtlAddFunctionTable` on Windows, an `.eh_frame` given to
  `__register_frame` on Linux. Every block's code ends in that frame's
  epilogue.
- The buffer (64 MB, near the program's code so calls take 32-bit
  offsets) is filled in order, its first half with what usually runs, its
  second with what seldom does (faults, marks of written code, links not
  yet made), so the processor's caches hold less of that. When full, all its code is forgotten
  (`Jit::reset`, a new generation, which blocks compare with theirs) and
  made again as blocks run, but only while none is running: a native
  calling back in finds the old still under it (`Cpu::_jitDepth`), and
  runs its blocks through the loop until then.

## How it works

A block's code goes on to the next itself (`Jit` dispatch, in the
buffer): unless the run is over (eip at the run's return address) or
asked to stop, it finds the block for eip, and if that's there with its
bytes checked in this code epoch, made and within the instruction
limit, counts it and jumps to its code. It reads the table's slot from
an index of its own (`Jit::setEntry`: start, epoch, code, count; 16
bytes a slot, 512 KB), which `runCached` keeps as each slot is checked,
built or made, and `Jit::reset` empties: the 512-byte blocks themselves
are a 16 MB table the processor's caches don't hold, and reading it
first takes half the dispatch's time, a tenth of the game's thread, in
a profile on Visual Studio's build. A native at eip is called from the
dispatch too (`Cpu::jitCallNative`, as `step` calls it), which goes on
after it unless the native asked the thread to yield; the run that
native may call back into can make the buffer afresh, as the only made
code under it is the dispatch's, which `reset` keeps. Anything else
returns to `runCached`, which checks, builds, makes or counts it as
before.

Where a block goes is mostly known when it's made: straight on, a
jump's or call's target, either way of a Jcc. Each of those exits has a
link (in the Jit's data, apart from the code): the code the dispatch
last found there, and the code epoch then. While the epoch hasn't moved
(no write to a page of cached code since, nor a native that took the
memory to write), the exit checks the stop flag and the instruction
limit, counts the block and jumps straight to its code; else it stores
eip and goes to the dispatch, which fills the link when it finds the
code. Along links eip isn't stored, as nothing reads it. For that a
block's code depends on nothing in the table, which another block may
take the place of: it has its own copy of its decoded instructions,
which the handlers it calls are given. Their address and count and the
block's start are in a header before the code (`Jit::Header`), so the
count's record (`Cpu::_counting`, for `uncountBlock`) is one store, of the
code's address. Without the links, the index's lookup is a fourteenth of the
game's thread in a profile on Visual Studio's build; the links take 9%
off the attract sequence's thread. A block's code is made on its second run: many
blocks run once before another address takes their place in the table.
The table is two-way: a block is in either slot of a pair, found by
Fibonacci hashing (`Cpu::slotOf`), the one used less lately replaced.
Direct-mapped, a few pairs of hot blocks of LEGO Alpha Team's attract
sequence shared a slot and took each other's place four and a half
million times in 1500 frames, whatever the hash.
A block with code that another takes the place of is kept aside by its
address (`Cpu::_spare`, up to 32768, then all forgotten) and put back,
decoded and made, when its address comes round with the same bytes
(`Cpu::rebuild`): without it, making blocks again is a fifteenth of
the game's thread in a profile.

## Sources and checks

Elsewhere (and with `Cpu::jitOn = false`, or the environment variable
`RELUVA_NO_JIT` set) the loop runs them. Both run the same handlers or
their exact equivalents, so counts, registers and memory agree to the
instruction. The tests run with and without it, including faults from
made instructions and from handlers, thrown through the made code: they
pass on Linux (GCC, `__register_frame`) and on Windows (Visual Studio
2022, `RtlAddFunctionTable`). On LEGO Alpha Team's M1010 route
the program's thread took 12% less time with moves, LEA, PUSH and POP
made, 26% less than the loop with the ALU, the jumps and the
dispatch too, and 35% less (35 s from 54 s) with the blocks kept aside
and the x87 unit made, with the same instructions and frames at both
resolutions. Calling every instruction's handler from
native code, without making any, is 5% slower than the loop: the
code is several times the size of the loop's, and the calls' gain was
less than the instruction cache's misses.

`common.unit.jit_random` runs programs made at random (the arithmetic,
moves and jumps, and the x87 unit with NaNs, infinities, denormals and
both precisions, some of them faulting) by the loop and by the made code,
and compares every register, flag, x87 slot and byte of memory. It runs a
few thousand; 640,000 agreed when registers were first kept in the
host's.

Keeping registers in the host's made Mysterious Journey II's five
slowest worlds 12 to 25% faster (on a 2.1 GHz Xeon, the GPU's work left
out).

Small loops of the kinds games spend their time in, written for this,
compiled with Clang for a 32-bit Pentium and run on Linux (GCC 13's
Release build), in millions of the program's instructions a second,
before and after the multiplications, 16-bit operands, MOVZX and MOVSX,
the conditional branches and the natives' writes seen by themselves
([cpu.md](cpu.md)), which was before registers were kept in the host's; each gives the same checksum both ways:

| Loop | Before | After |
|---|---|---|
| a 4 x 4 matrix by vectors (x87) | 707 | 1141 |
| floats to integers (FLDCW, FISTP) | 354 | 1056 |
| fixed point (IMUL, SHRD) | 302 | 970 |
| calls of a small native, and branches | 238 | 720 |
| copying (REP MOVS) | 558 | 1060 |
| bytes through a table | 1136 | 2228 |
| a 16-bit blend | 1861 | 2785 |
| a binary tree | 837 | 1090 |

A game gains less than its loops do: much of its time goes to drawing.
None has been measured since.

- **Confidence:** Reluva's own design.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
