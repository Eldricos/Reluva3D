# Native code for the blocks (JIT)

## What it is

On x86-64 Windows and Linux a block runs as native code made the first
time it runs (`Cpu::compileBlock`, `Jit::compile`), in place of the
loop over its instructions. The rest of the cache is as it was: finding
the block, checking its bytes, counting it, and the loop for blocks run
near the instruction limit.

## What Reluva supports

- Moves of 8, 16 and 32 bits (register, memory, immediate), MOVZX and
  MOVSX, LEA, PUSH, POP, LEAVE and CDQ become host instructions on the emulated registers (`Cpu::reg`,
  addressed from rbx) and memory (from r12). Each does what its handler
  does in the same order: the address, `Cpu::valid`'s one compare and a
  jump to the fault, the mark of a write to a page holding cached code
  (`_codeEpoch` on), and for PUSH, POP and LEAVE ESP's change where the
  handler makes it.
- ADD, OR, ADC, SBB, AND, SUB, XOR, CMP, TEST, INC and DEC (8, 16 and
  32 bits, every form), and SHL, SHR and SAR of 32 bits by 1 to 31 or
  by CL (OF as `Cpu::shift` has it: SF ^ CF, the value's top bit,
  clear; AF clear), are the host's own instruction on the operands
  loaded as the handler loads them, ADC and SBB taking CF in with BT.
  A count in CL is masked to 5 bits, as the host and `Cpu::shift` both
  do; with none left the value is stored back and the flags kept, so
  the flags before it count as read. Shifts of 8 and 16 bits by CL stay
  calls: their counts can be the width or more, and the host's CF and
  OF there aren't documented to be `Cpu::shift`'s. IMUL of 32 bits (two
  operands, or three with an immediate) is the host's too, setting CF
  and OF from SETO as the handler does where the product doesn't fit,
  and keeping the other flags; SETcc tests the condition as Jcc does.
  The flags come from the host's (LAHF and SETO) into EFLAGS: as the
  handlers work them out, which is the processor's definition, but for
  AF, which the logic operations leave undefined and the handlers clear,
  so the made code clears it too. They're worked out only if read: by a
  later instruction of the block before one that sets them all (INC
  and DEC keep CF, so read it, as ADC and SBB do; a handler may read
  any), or after the block. Without LAHF in 64-bit mode (a few of the
  first x86-64 processors) these stay calls.
- Jcc, JMP and CALL (relative, and to a register or memory) and RET are
  made too: the condition tested on EFLAGS as `CachedOps::condition`
  does, eip set one way or the other. How a block goes on to the next is
  below.
- The x87 unit's loads and stores (float, double, int32, st(i)), FXCH,
  and its arithmetic (ADD, MUL, SUB, SUBR, DIV, DIVR on memory and
  st(i), popping or not) work on `Cpu::fpu`'s doubles with SSE2's
  double arithmetic, which is what the handlers compile to; with
  precision control's 24 bits through float, as `Cpu::fpuRound` does.
  Neither changes the host's rounding (MXCSR), so the results are the
  same to the bit. FCOM and FCOMP (memory and st(i)) set C0, C2 and C3
  from UCOMISD's CF, PF and ZF, as `Cpu::fpuCompare` does (all three
  unordered), and FNSTSW AX is made too; FCOMI and the like stay calls.
  FCHS and FABS flip or clear st(0)'s sign bit, which is what negating
  and `std::fabs` do to a double, NaNs included.
- Every other instruction is a direct call to its handler, after
  storing eip and the instruction's start, which the handler and a fault
  read. The made instructions store neither: the block's end stores
  them if its last didn't, and a fault's path stores them as the
  handler would have had them before it throws.
- Faults are C++ exceptions thrown through the native code, so the
  buffer says how to unwind its one frame (rbx, r12, r13 saved, 32 bytes
  below): `RtlAddFunctionTable` on Windows, an `.eh_frame` given to
  `__register_frame` on Linux. Every block's code ends in that frame's
  epilogue.
- The buffer (32 MB, near the program's code so calls take 32-bit
  offsets) is filled in order. When full, all its code is forgotten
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
(no write to a page of cached code since, nor a native that may have
written), the exit checks the stop flag and the instruction limit,
counts the block and jumps straight to its code; else it goes to the
dispatch, which fills the link when it finds the code. For that a
block's code depends on nothing in the table, which another block may
take the place of: it has its own copy of its decoded instructions,
which the handlers it calls are given and the count's record
(`Cpu::_counting`, for `uncountBlock`) points at, in a header before
the code. Without the links, the index's lookup is a fourteenth of the
game's thread in a profile on Visual Studio's build; the links take 9%
off the attract sequence's thread.

An exit whose address is known only as it runs (JMP and CALL to a
register or memory, RET) has a link too, an inline cache: the code and
the address the dispatch last found there, taken when the exit goes to
that address again in the same code epoch. The dispatch fills in the
address with the code. A RET first tries a guess at where it returns
(`Jit::Returns`, 32 return addresses): each CALL made code runs pushes
its return address with the link for the code after it (its block's
second), and RET pops the top; if that's the address it took, it goes by
that link, else by its own. The guess is only checked against the address
taken, never trusted, so what leaves it out of step (calls the loop ran,
a longjmp, a thread switch, a function moving its return address on)
costs a RET its guess and no more. A native returns without a RET, so
the dispatch takes the call to it (or to a stub that jumps to it) off the
top when that's where the native went back to. The guesses' links are in
the buffer's data: `Jit::reset` forgets the guesses with them. On LEGO
Alpha Team's Mission One route (to frame 3300, 8.8 billion instructions)
the dispatch's lookups went from 456 million to 138 million; of the 379
million exits by an address known only as it runs, 210 million were RETs
and 152 million calls through memory or a register, C++'s virtual calls.
A loop of calls, virtual calls and returns ran 7% faster (22.5 ms from
24.3, the fastest of 15). On the route as a whole the change was smaller
than the machine's own variation in the time it took (35 to 42 seconds
from run to run, the same build). A block's code is made on its second run: many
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

The tests also run a loop through every exit an address known only as it
runs can take (calls through memory to three targets in turn, a function
moving its return address on, PUSH and RET as a jump, recursion deeper
than the guesses kept, a longjmp-like return past two calls, a native
called directly and by a stub and calling back in, a return to code the
callee rewrote) with the JIT on and off: the result and the count agree.
With the inline cache's address check taken out, they don't. The
random instruction runs compare the interpreter, the loop and the made
code (each run twice, so its blocks are made), registers, flags, memory
and the x87 unit to the bit; 30,000 runs agree. On the M1010 route the
made code calls 63 million handlers, from 288 million before the 16-bit
operations, MOVZX and MOVSX, IMUL, the shifts by CL, SETcc, LEAVE, CDQ,
FCHS and FABS were made; the thread's time (32 to 40 s for either
build here) is too noisy to show the difference.

- **Confidence:** Reluva's own design.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
