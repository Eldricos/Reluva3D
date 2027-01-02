# Native code for the blocks (JIT)

## What it is

On x86-64 Windows, Linux and macOS (an Intel Mac, or an Intel build
under Rosetta 2 on Apple's processors), and on AArch64 Linux and macOS
([below](#on-aarch64)), a block runs as native code made
the first time it runs (`Cpu::compileBlock`, `Jit::compile`), in place of the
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
- MMX, SSE and SSE2 that the [cache](cpu.md#the-decoded-instruction-cache)
  gives handlers of their own are made (`Jit::Kind::kSimd`): the moves of
  16 bytes between XMM registers and memory (MOVAPS, MOVUPS, MOVDQA,
  MOVDQU and the like), MOVSS, the logic (ANDPS to XORPS, PAND, PXOR),
  and MMX's MOVD, MOVQ, PAND, PANDN, POR, PXOR and the wrapping adds and
  subtracts. So is SSE's and SSE2's arithmetic but for its compares and
  conversions: ADD, SUB, MUL, DIV, MIN, MAX and SQRT, packed and scalar,
  in floats and doubles, by the host's own instructions. Each checks,
  where it runs, what its handler would, and calls the handler instead
  when one doesn't hold: that the processor runs SSE (or SSE2), as
  `Cpu::_simdLevel` has it for the run, since a host changes the profile
  between runs; that the operand is in memory and aligned where it must
  be; that an MMX register read holds an MMX value (`Fpu::mmValid` and
  its double unchanged); and, for the arithmetic, that MXCSR masks every
  exception. The handler then does what the instruction does there,
  undefined opcode, fault or exception included.
- The host's MXCSR stays the host's everywhere else: the x87 unit's
  arithmetic, the handlers and Reluva's own code run under it. Over a
  stretch of made arithmetic it holds the guest's rounding, flush to
  zero and denormals are zero, with every exception masked
  (`Cpu::_hostMxcsr` keeps the host's); at the stretch's end, before any
  other instruction or call, the flags the host's instructions raised are
  added to the guest's MXCSR and the host's own is loaded back. The host
  must take DAZ in MXCSR (MXCSR_MASK's bit 6 in FXSAVE's area, as SDM
  vol. 1, 11.6.6, says; `Jit::simdArithmetic`), or the arithmetic stays
  with the handlers. With `Cpu::exactSimd` set, or the environment
  variable `RELUVA_EXACT_SIMD`, it stays with them anyway: SseLanes,
  checked against the host's instructions ([cpu.md](cpu.md)), is the
  same to the bit, so this is for a host where it wouldn't be.
- Every other instruction is a direct call to its handler, after
  storing eip and the instruction's start, which the handler and a fault
  read. The made instructions store neither: the block's end stores
  them if its last didn't, and a fault's path stores them as the
  handler would have had them before it throws.
- Faults are C++ exceptions thrown through the native code, so the
  buffer says how to unwind its one frame (rbx, r12, r13 saved, 32 bytes
  below): `RtlAddFunctionTable` on Windows, an `.eh_frame` given to
  `__register_frame` on Linux and macOS. Linux's libgcc takes the whole
  `.eh_frame` there, from its CIE; macOS's libunwind takes one FDE, so
  it's given the FDE after the CIE (LLVM's own JIT registers its frames
  on macOS one FDE at a time, and on Linux the whole section at once:
  `RTDyldMemoryManager::registerEHFramesInProcess`) *(published)*. Every block's code ends in that frame's epilogue.
- On macOS the buffer is asked for with `MAP_JIT` first, which a program
  signed with the hardened runtime needs (with the allow-jit
  entitlement, Apple's "Allow execution of JIT-compiled code
  entitlement"), and without it if that fails. The entitlement is needed
  only with the hardened runtime ("Porting just-in-time compilers to
  Apple silicon") *(published)*; Reluva's builds aren't signed so. Under Rosetta 2 the x86-64
  code the JIT makes has to be translated again as it runs, as any code
  an Intel program writes *(inferred)*: the x86-64 build's tests on CI's
  Mac are what show it works.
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

The SIMD runs compare the three ways the same way, with MMX, SSE, SSE2,
SSE3 and 3DNow! at random and some x87 arithmetic among them, operands in
registers and memory, MXCSR's modes and masks at random and an unmasked
exception in a sixth: 2,000 runs on four processors agree, MXCSR's flags
included, and the host's MXCSR is as it was after. With ADDPS made as
SUBPS, or PADD as PSUB, they don't. A block made with SSE in it runs as
undefined once the system stops keeping the registers, or on a Pentium
II. A loop of PADDW, PMULLW, MOVQ, PXOR, ADDPS, MULPS, MOVAPS and MOVD
took 0.20 s in made code here, from 0.29 s with the SIMD calls to its
handlers and 0.32 s in the loop.

`reluva-tool x86-bench` times four loops (integer instructions, calls
and returns, x87 and SIMD), the fastest of seven runs, in the loop and
in made code, for comparing machines and builds
([benchmark.md](../benchmark.md)). On the x86-64 Linux
machine here, the made code ran the integer loop 6.2 times as fast as
the loop, the calls 4.0, x87 1.7 and SIMD 1.1 *(seen, not traced)*.

### On macOS

CI's macOS job (by hand, with `macos` set) builds for ARM64, which runs
the AArch64 back end, and for x86-64 (`CMAKE_OSX_ARCHITECTURES=x86_64`),
whose tests and made code run under Rosetta 2, and runs `x86-bench` in
both. On its Apple M1 (a virtual machine) the made code ran these times
as fast as the loop *(seen, not traced)*:

| Loop | ARM64 | x86-64 under Rosetta 2 |
|---|---|---|
| integer | 3.43 | 4.08 |
| calls | 3.03 | 3.64 |
| x87 | 0.98 | 2.07 |
| SIMD | 1.12 | 0.06 |

Under Rosetta the SIMD loop's made code, its MXCSR put to the guest's
modes and back around each run of arithmetic, took 18 times the loop's
time; that writing MXCSR is what's slow there is *(inferred)*. So
`Jit::simdArithmetic` is false in a translated process
(`Jit::translated`: the `sysctl.proc_translated` that Apple's "About
the Rosetta translation environment" names) *(published)*, and SSE's
arithmetic calls its handlers there, as on AArch64; `x86-bench` says
which it does.

### On AArch64

`jit_arm64.cpp` makes the same code in A64 instructions (Arm's
Architecture Reference Manual for A-profile, the A64 instruction set's
encodings) *(published)*: the entry, the dispatch and its index, the
natives' calls, the links and inline caches, the guessed returns, the
marks of writes to code pages and the faults' paths are those above, in
x19 (the Cpu), x20 (the memory) and x21 (the pages' marks), x15 the
link to fill. Made there: the moves, MOVZX and MOVSX, LEA, PUSH, POP,
LEAVE, CDQ, the jumps, calls and returns, `Kind::kAlu`, IMUL, SETcc, the
x87 unit's kinds and SIMD's moves, logic and MMX. Every other kind calls
its handler, which `Cpu::compileBlock` gives every op for that.

- The x87 unit's arithmetic is the handlers' own on the host: Arm's
  scalar doubles (FADD, FSUB, FMUL, FDIV) on `Cpu::fpu`'s, the operands
  in the handlers' order, with an invalid operation's NaN made the
  x87's negative one where neither operand was a NaN, as `x87Result`
  makes it: an Arm processor's own is positive. FCOM's C0, C2 and C3
  come from FCMP's flags: less or unordered (LT), unordered (VS), and
  equal or unordered *(from the code)*.
- SIMD's moves and logic on XMM registers and MOVSS are NEON's on the
  emulated registers' 16 bytes (AND, BIC with its operands the other way
  round for ANDNPS and PANDN, ORR, EOR), and MMX's on their 8, its adds
  and subtracts ADD and SUB of bytes, halfwords and words, which wrap as
  MMX's do. Each checks what the x86-64 back end's do, and calls the
  handler where one doesn't hold.
- `Jit::simdArithmetic` is false there: SSE's arithmetic stays with its
  handlers, as an Arm processor's NaNs (its default one positive, and
  a signalling NaN kept before a quiet one, where SSE keeps the first
  operand's) and its flush to zero (FPCR's FZ, inputs and results
  together, where MXCSR has DAZ and FTZ apart) aren't SSE's
  *(published)*.

- AArch64's flags aren't x86's (no PF or AF, and its carry is the
  inverse of a borrow), so kAlu works them out from the operands
  *(from the code)*: the operation of 64 bits on the zero-extended
  operands, CF the bit above the result's width; OF from the operands'
  and the result's top bits; AF bit 4 of their exclusive or; PF the low
  byte folded to one bit; then merged into `eflags` as the x86-64 back
  end merges LAHF's. The shifts' flags are `Cpu::shift`'s, as above.
- The frame (x29, x30, x19 to x22, 48 bytes) is described by an
  `.eh_frame` FDE for the buffer, as on x86-64, so the faults' C++
  exceptions pass through it.
- macOS on Apple's processors runs code a program writes from a
  `MAP_JIT` mapping, and its instruction caches don't see what's written
  until `sys_icache_invalidate` (Apple's "Porting just-in-time compilers
  to Apple silicon") *(published)*. The mapping is writable or runnable
  on a thread at a time: Reluva switches it with
  `pthread_jit_write_protect_np` around each block made. That page
  recommends `pthread_jit_write_with_callback_np` instead, and says the
  older call goes only with the `jit-write-allowlist` entitlement, which
  Reluva doesn't take *(published)*. Linux has `__builtin___clear_cache`.
- Calls to the handlers are BL where the buffer is within its 128 MB,
  else through x16.

The tests ran on AArch64 Linux under qemu-user (`aarch64-linux-gnu-g++`,
`qemu-aarch64`): the JIT's eleven cases pass, the 3,000 random runs
comparing the interpreter, the loop and the made code to the bit among
them, and the code thrown through by faults. With SHL's OF taken from
the flags worked out so far, not CF alone, they don't. CI's ARM64 Linux
job (`ubuntu-24.04-arm`) builds and tests it natively on every push and
runs `x86-bench`; there the made code ran the integer loop 4.02 times as
fast as the loop, the calls 2.94, the x87 2.10 and SIMD 1.50 (1.54 and
1.11 when both called their handlers; the benchmark's SIMD is mostly
arithmetic, which still does) *(seen, not traced)*.

- **Confidence:** Reluva's own design.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
