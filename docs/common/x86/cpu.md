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
  instructions, `XADD`, `CMPXCHG` and the Pentium's `CMPXCHG8B` (a `lock`
  prefix is taken and changes nothing: threads switch only between
  instructions), the Pentium Pro's `CMOVcc`, `CPUID` (it reports a
  Pentium, or a [profile's](cpu-profiles.md) processor; see below),
  `SMSW` (protected mode with a coprocessor, 33h; to a register all its
  bits, the upper ones 0 *(guessed)*, as a DOS extender's program, Links
  LS, looks for protected mode; the rest of 0Fh 01h's group is not
  implemented) and the FS segment
  (Windows' thread information block, which
  [the thread's block](windows.md#the-threads-block-and-static-tls) lays out). The segment registers hold their
  selectors and are pushed, popped and moved, but the model is flat. Its memory is one flat arena from
  address 0 whose first page faults, so null pointers are caught. DOS
  programs get segment bases, a live first page and the rest of
  [their hooks](#dos-programs). Faults
  (bad memory, division by zero, an instruction not implemented) end the
  call with an error naming the address.
- **`fpu.cpp`: the x87 floating point unit.** Its registers are doubles:
  Windows runs the x87 at 53-bit precision, at which its results are a
  double's. The 80-bit format is converted where it's loaded or stored.
  24-bit precision is followed if a program sets it (or Direct3D 7 or 8
  does for it): add, subtract, multiply, divide and square root are
  rounded to 24 bits of mantissa, the transcendental instructions aren't,
  as on the processor (Intel SDM vol. 1, 8.1.5.2). The Pentium Pro's
  `FCMOVcc`, `FCOMI(P)` and `FUCOMI(P)` are there too.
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

  Their forms with a 66, F3 or F2 prefix are SSE2's on the XMM registers
  (below); the opcodes in those ranges the Pentium MMX lacks fault, but
  for SSE's (which the Athlon has as AMD's MMX extensions, below) and
  SSE2's PADDQ, PSUBQ and PMULUDQ. As on the hardware, MMi is the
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
  and D0-FF go to `mmx()`); the cache decodes them once
  ([below](#the-decoded-instruction-cache)).
  Checked on a program too: `reluva-tool nfs mmx-check` runs Need for
  Speed III's MMX sound mixer beside its float one on the same voices.
  Every difference was one its code predicts: the 127/128 gain, rounding
  down, even samples, the bus saturating. One of them rests on PUNPCKLBW
  keeping the destination's low bytes: the game's 8-bit mixer takes its
  words' low bytes from there.
- **`sse.cpp`: SSE**, the Pentium III's, from Intel's reference and SDM
  volume 1 (chapters 10 and 11). It runs only where CPUID reports it (a
  [profile](cpu-profiles.md) with SSE, the Pentium III) and the system
  keeps its registers (`Cpu::osSavesSse`, CR4's OSFXSR): Windows 98, NT
  4.0 from Service Pack 5 and 2000 on do, Windows 95 and DOS don't.
  Elsewhere it faults as an instruction the processor hasn't, as on the
  hardware; so unless a game is given the Pentium III, nothing changes.
  - The eight XMM registers and MXCSR (`Cpu::Sse`), in the thread's
    context, so each thread has its own, as Windows keeps them; each
    thread starts with every exception masked and rounding to nearest;
  - the moves: MOVAPS, MOVUPS, MOVSS, MOVLPS, MOVHPS, MOVHLPS, MOVLHPS,
    MOVNTPS, MOVMSKPS; UNPCKLPS, UNPCKHPS, SHUFPS; ANDPS, ANDNPS, ORPS,
    XORPS;
  - ADD, SUB, MUL, DIV, SQRT, MIN, MAX, RCP and RSQRT, packed (PS) and
    scalar (SS); CMPPS and CMPSS's eight predicates; COMISS and UCOMISS;
  - the conversions CVTSI2SS, CVTSS2SI, CVTTSS2SI, CVTPI2PS, CVTPS2PI,
    CVTTPS2PI, the MMX ones switching the x87 to MMX as MMX does;
  - LDMXCSR, STMXCSR, the prefetches (hints, run as nothing) and SFENCE;
  - FXSAVE and FXRSTOR, where CPUID reports FXSR, in their 512-byte
    layout (the SDM's table 10-2): the x87's words, its abridged tags and
    its registers in FSAVE's 80 bits, MXCSR, its mask 0 (the default,
    0xFFBF, of a processor without DAZ), the XMM registers; the x87's
    instruction and operand pointers 0, as FSAVE's are. Without the
    system's OSFXSR they leave MXCSR and the XMM registers out, which the
    SDM leaves to the processor *(guessed)*;
  - SSE's MMX-register instructions: PSHUFW, PINSRW, PEXTRW, PMOVMSKB,
    PMINUB, PMAXUB, PMINSW, PMAXSW, PAVGB, PAVGW, PMULHUW, PSADBW,
    MOVNTQ and MASKMOVQ (to DS:EDI).

  The arithmetic is worked out in doubles, whose sums, products,
  quotients and square roots of two floats round to the float the
  float operation gives; whether the exact result is above or below that
  float is then found exactly (the double sum's lost part, the product
  being exact, the division's remainder and the root's square), which
  gives the three directed rounding modes, PE, and tininess after
  rounding for UE and flush to zero. Written out by the SDM's rules:
  - a NaN operand gives the first source's NaN, quieted, IE for a
    signaling one, before any other exception; ∞−∞, 0×∞, 0/0, ∞/∞ and
    the square root of a negative number the default NaN (0xFFC00000)
    and IE; a finite number over zero ∞ and ZE;
  - a denormal operand DE, or under DAZ zero; MIN and MAX give the source
    for a NaN (IE even for a quiet one) or two zeros; CMPPS's lt, le and
    their negations, and COMISS, raise IE for a quiet NaN;
  - a conversion to an integer out of range, or of a NaN, gives
    0x80000000 and IE;
  - RCP and RSQRT raise nothing, take a denormal as zero and give zero
    for a tiny result. Their values are the float nearest, where the
    Pentium III's are its own tables' approximations to 12 bits, which
    Intel doesn't give;
  - an exception MXCSR doesn't mask sets its flag and faults (#XM, which
    Windows raises as `STATUS_FLOAT_MULTIPLE_TRAPS`, 0xC00002B5), before
    the destination is written;
  - a 16-byte operand not 16-aligned (but MOVUPS's), FXSAVE's area not
    16-aligned, and LDMXCSR or FXRSTOR with MXCSR's reserved bits or DAZ
    set, are a #GP, which Windows raises as an access violation at
    0xFFFFFFFF *(inferred)*.

  Where the SDM leaves an order of exceptions open, the host's processor
  settled it (an Intel Xeon), compared as below: a negative denormal's
  square root raises IE alone, a denormal over zero ZE alone, ∞ plus a
  denormal DE, and MIN or MAX under DAZ give a denormal source beside a
  NaN as zero. They're decoded in `twoByte` (0F 10-18, 28-2F, 50-5F,
  AE, C2 and C4-C6 go to `sseInstruction()`, and 60-7F and D0-FF there
  too with a prefix); the cache decodes them once
  ([below](#the-decoded-instruction-cache)). The lanes' arithmetic is `SseLanes` (`sse_lanes.cpp`).
- **SSE2 and SSE3**, the Pentium 4's, from the same reference and SDM
  volume 1 (chapters 11 and 12), run where CPUID reports them (SSE2 in
  leaf 1's `EDX`, SSE3 in its `ECX`: the
  [Pentium 4 profiles](cpu-profiles.md)) and the system keeps the
  registers; elsewhere they fault, as SSE does:
  - the doubles: MOVAPD, MOVUPD, MOVSD, MOVLPD, MOVHPD, MOVNTPD,
    MOVMSKPD, UNPCKLPD, UNPCKHPD, SHUFPD and the logic; ADD, SUB, MUL,
    DIV, SQRT, MIN and MAX, packed (PD) and scalar (SD); CMPPD and
    CMPSD; COMISD and UCOMISD;
  - the conversions between doubles, floats and integers: CVTPD2PS,
    CVTPS2PD, CVTSD2SS, CVTSS2SD, CVTDQ2PS, CVTPS2DQ, CVTTPS2DQ,
    CVTDQ2PD, CVTPD2DQ, CVTTPD2DQ, CVTPI2PD, CVTPD2PI, CVTTPD2PI,
    CVTSI2SD, CVTSD2SI and CVTTSD2SI;
  - MMX's integer instructions on the XMM registers, with 66 before
    them, and the new ones: PADDQ, PSUBQ and PMULUDQ (on the MMX
    registers too), PSHUFD, PSHUFHW, PSHUFLW, PUNPCKLQDQ, PUNPCKHQDQ,
    PSRLDQ and PSLLDQ (by bytes), MOVD, MOVQ, MOVDQA, MOVDQU, MOVQ2DQ,
    MOVDQ2Q, MOVNTDQ, MASKMOVDQU, and PMOVMSKB, PINSRW and PEXTRW on
    eight words;
  - MOVNTI; CLFLUSH (where CPUID reports CLFSH, a byte read for its
    faults), and LFENCE and MFENCE, run as nothing, as one processor's
    memory needs no ordering;
  - SSE3's ADDSUBPS, ADDSUBPD, HADDPS, HADDPD, HSUBPS, HSUBPD, MOVSLDUP,
    MOVSHDUP, MOVDDUP and LDDQU. FISTTP is the x87's, and runs on every
    processor; MONITOR and MWAIT aren't run, and the profiles don't
    report them.

  The doubles' arithmetic is the host's in doubles, rounded to nearest,
  with its error found exactly: the sum's by Knuth's two-sum, and the
  product's, the quotient's remainder and the root's square by fused
  multiply-adds on operands scaled to [1, 2), where they can't overflow
  or lose bits. That gives the directed modes, PE, and tininess after
  rounding for UE and flush to zero, as for floats. The SDM's rules are
  those for floats, with the double default NaN 0xFFF8000000000000; a
  conversion to a narrower format keeps a NaN's sign and the top of
  its payload, quieted. MXCSR has DAZ (bit 6) with SSE2: FXSAVE writes
  MXCSR_MASK 0xFFFF there, and LDMXCSR takes the bit *(inferred: the
  SDM has MXCSR_MASK show DAZ where there is one, and DAZ is in the
  Pentium 4's later steppings, which both profiles are)*.
- **`3dnow.cpp`: 3DNow!**, AMD's, from its *3DNow! Technology Manual*
  (21928G) and *AMD Extensions to the 3DNow! and MMX Instruction Sets*
  (22466D). It runs where CPUID's 0x80000001 reports it (EDX bit 31: the
  [K6-2, K6-III, Athlon and Athlon XP](cpu-profiles.md)), on the MMX
  registers, so whatever the system keeps; elsewhere it faults.
  - The 21 of the K6-2: PFADD, PFSUB, PFSUBR, PFMUL, PFACC, PFMIN, PFMAX,
    PFCMPEQ, PFCMPGE, PFCMPGT, PF2ID, PI2FD, PFRCP, PFRSQRT, PFRCPIT1,
    PFRSQIT1, PFRCPIT2, PMULHRW and PAVGUSB (0F 0F with a suffix byte),
    FEMMS (as EMMS) and PREFETCH and PREFETCHW (hints, run as nothing;
    their reserved forms as PREFETCH, the register form a fault);
  - the Athlon's (bit 30): PF2IW, PI2FW, PFNACC, PFPNACC and PSWAPD;
  - AMD's MMX extensions (bit 22), SSE's MMX-register instructions with
    PREFETCHNTA to PREFETCHT2 and SFENCE, which the Athlon has without
    SSE.

  Every 3DNow! instruction enters the MMX state as MMX's do. Its floats
  have no infinities, NaNs or denormals and raise nothing; the manual's
  numeric-range tables are written out: arithmetic rounds to nearest, PF2ID
  and PF2IW truncate and saturate, PI2FD truncates; a zero exponent is
  zero, whatever the significand; a result below 2^-126 is a zero and one
  from 2^128 the largest float (±0x7F7FFFFF), signed as the tables say: a
  sum's as its larger operand, or the first for equal magnitudes (an
  exact cancellation too), two zeros' as both, a product's as both
  operands'; PFMIN and PFMAX give +0 for a zero; PFRCP and PFRSQRT of
  zero the largest float with its sign, and PFRSQRT takes a negative
  operand as positive with the result negative. A zero minus a number is
  its negation, where Table 19 says source 2 *(inferred)*. The exponent
  all ones, whose results AMD leaves undefined, is read as the largest
  float of its sign *(guessed)*. PFRCP and PFRSQRT give the float nearest,
  where AMD's are tables' estimates to 14 and 15 bits; PFRCPIT1 gives 2 −
  ab, PFRSQIT1 (3 − ab)/2, both positive, and PFRCPIT2 the product, the
  steps of the manual's Newton-Raphson recurrences *(inferred: AMD gives
  the recurrences and the signs, not the steps' values)*, which AMD's
  sequences then make within an ulp of the nearest reciprocal and
  reciprocal square root, as the manual says of its own.

  FXSAVE and FXRSTOR leave MXCSR and the XMM registers out on a processor
  without SSE (the Athlon), as without the system's OSFXSR.
- **CPUID** reports a Pentium (family 5, model 4) with an FPU, a time
  stamp counter and CMPXCHG8B. It doesn't report CMOV, which that
  Pentium hadn't, though the processor runs it. It reports MMX (EDX bit 23) only when
  `Cpu::reportMmx` is set (off by default), so programs keep their
  non-MMX paths unless asked. It gives every leaf but 0 as leaf 1, `ECX`
  not read. With `Cpu::cpuProfile` set it reports that processor
  instead, `reportMmx` not looked at
  ([the profiles](cpu-profiles.md)). In the cache's blocks, it's the
  interpreter's code that runs it.
- **The first page** faults, but a program that reads low memory to tell
  Windows 95 from NT can be let do so (`Cpu::readableFirstPage`), as
  Windows 95 and 98 allow: its reads give 0, its writes still fault. A
  read there in the cache's native code is run again by the interpreter.
- **Threads switched at any instruction** (`Cpu::setSlice`,
  `saveContext`, `loadContext`): for host threads (windows.md), every
  `slice` instructions the run calls back between two instructions,
  where another thread may take the processor; the context saved holds
  the registers, the x87, MMX and SSE state, the segment selectors and where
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
- **Native functions.** The engine's functions, and stand-ins for the
  system's, live at reserved addresses at the top of memory; a call there
  runs a C++ function, which reads its arguments off the stack and sets
  the result. They may call back into emulated code.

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
  A8/A9, F6/F7 /0), INC/DEC, IMUL (0F AF, 69, 6B);
- PUSH/POP, LEAVE;
- Jcc, JMP, CALL and RET (and indirect through FF);
- the shifts and rotates, SETcc, CDQ, NOP;
- the commonest x87 ones: FLD/FST/FSTP of floats and doubles, FILD of
  32 bits, the arithmetic on memory and registers, FXCH, FCHS, FABS,
  FLD1, FLDZ, FNSTSW AX.

MMX, SSE, SSE2, SSE3 and 3DNow! (`Cpu::simdOpcode`) are decoded once
too, with their 66, F2 or F3 prefix, and don't end their block. Most go
to the interpreter's own code (`Cpu::simd`) with the operands already
decoded: `decodeModrm` keeps the ModRM the cache gave it. An immediate
is fetched from the instruction's bytes as ever, the handler starting
the instruction at it. Handlers of their own cover the commonest:

- MMX's `MOVD`, `MOVQ`, `PAND`, `PANDN`, `POR`, `PXOR` and the wrapping
  `PADD` and `PSUB` of bytes, words and doublewords;
- SSE's `MOVUPS`, `MOVAPS`, `MOVSS`, `ANDPS`, `ANDNPS`, `ORPS` and
  `XORPS`, and SSE2's `MOVUPD`, `MOVAPD`, the logic on doubles,
  `MOVDQA`, `MOVDQU` and `PXOR`.

Those read and write in the interpreter's order. On a processor without
the instruction, or with a 16-byte operand that isn't aligned, they go
to the general one, which faults as the interpreter does. Two million
times round a loop of eleven (MMX's `PADDW`, `PMULLW`, `MOVQ` both ways,
`PXOR` and `MOVD`; SSE's `ADDPS`, `MULPS`, `MOVAPS`; `DEC` and `JNZ`)
took 0.31 s of the processor's time in the cache's loop, from 0.63 s
run from the bytes, and 0.29 s with the JIT, from 0.53 s (the best of
five, GCC's build). The made code takes the moves, the logic and the
arithmetic on floats natively, which brings the JIT's to about 0.20 s
([jit.md](jit.md#what-reluva-supports)).

They also cover the FS and operand-size (66) prefixes. Everything else
runs from its bytes as before (`Cpu::execute`), most of it without
ending its block: the other x87 instructions, NOT, NEG, MUL, DIV and
IDIV, REP string operations, and, their length the disassembler's
([disasm.md](disasm.md)), the 0F instructions with no handler of their
own (CMOVcc, BT and its kin, SHLD and SHRD, BSF and BSR, BSWAP, XADD,
CMPXCHG and CMPXCHG8B, CPUID) and those with other prefixes (CS, DS, ES,
SS and GS overrides, 67, LOCK, a REP on something else), which the
interpreter heeds each time. Their block ends with them where the
instruction may go elsewhere (jumps, calls, returns, `INT n`, `IRET`,
far ones), change a segment register (`MOV` and `POP` to one, `LDS`,
`LES`), read the instruction count (RDTSC: `Cpu::timeStamp`, unless a
host counts by the clock: [windows.md](windows.md#the-processor)), or
touch what decides when the DOS machine's interrupts come (`CLI`, `STI`,
`POPF`, `HLT`, `IN`, `OUT`, `INS`, `OUTS`), and for the rest of the 0F
map and anything the disassembler doesn't know *(from the code)*. A
prefix's segment needs no base of zero for this: the instruction is run
from its bytes, and a block whose segment bases aren't zero is
interpreted in any case ([DOS programs](#dos-programs)).

The processor's memory is one block from the system, `Cpu::Memory`: a
`std::vector` with `PageAllocator`, which takes it from `mmap` or
`VirtualAlloc`. Those give it zeroed a page at a time as it's first
touched, and the allocator leaves the zeros unwritten, so a program given
1 GB costs only the host's memory it uses. On Windows the block is
reserved and committed at once, so all of it counts against the host's
commit limit from the start; committing it as it's used is left out
([windows.md](windows.md#memory-under-a-profile) has why).
`zeroPages`, with which the Windows stand-ins' arena zeroes what it gives
out, clears a run as memset would; on Linux a run of 256 KB or more
gives its whole pages back with `madvise(MADV_DONTNEED)`, which leaves
a private anonymous mapping's pages to come back zeroed when next
touched (Linux's `madvise(2)`), so a large block given out and never
used costs nothing. macOS's and Windows' calls of the kind don't promise
zeros, so there it's a memset.

A block keeps its instructions' bytes and is made again when they're not
what they were. That's checked when it runs, a few 64-bit compares, but
only if code may have changed since its last check (`Cpu::_codeEpoch`
moved on): an instruction wrote to a page holding a cached block (pages
are marked as blocks are made); a native ran that may write memory
directly; or the interpreter was entered again, as the host may have
written memory between runs. Natives' writes through `Cpu::write8/16/32`
and `writeString` are noted as instructions' are, and so are the heap's
(`Arena` zeroing what it gives out); memcpy, memmove and memset note
what they write. The natives called most that write only that way, or
nothing at all, are marked so (`Cpu::setWritesTracked`): those three,
malloc, free, operator new and delete, `_EH_prolog`, and Direct3D's and
A3D's per-frame setters and draws (a draw fills its surface later on the
drawing threads, which never hold code). On Visual Studio's build,
checking every run takes about a sixth of the game's thread (a profile
of LEGO Alpha Team). Without the marks, one block run in four checks,
nearly all after operator new, free and Direct3D's calls; with them
hardly any do, and the game's thread takes a tenth less time, on GCC's
build too.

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
They also run 3000 random sequences of 40 instructions, with operands in
registers and memory, both ways, and compare registers, flags, the x87
unit and memory afterwards. `common.unit.jit`'s "SIMD agrees" does the
same for MMX, SSE, SSE2, SSE3 and 3DNow!: 500 runs of 24 on each of the
Pentium III, the Pentium 4 Prescott, the Athlon XP and the K6-2, of
instructions the interpreter takes on their own from the run's state,
any prefix and opcode among them. Operands are in registers and memory,
mostly aligned, and lanes are often zeros, denormals, infinities and
NaNs. MXCSR's modes are at random in a third of runs, with an exception
unmasked in a sixth. The three ways have the same registers, MXCSR, x87
and MMX state and memory, or the same fault. With a length wrong in the
cache's decoding, it fails on the fourth run.

A program that changes the instructions just after the one changing them
must jump between, as the Pentium's manual asks: a block's bytes are
checked when it starts, so a block that writes into itself runs on as it
was decoded (the test of it in `common.unit.x86_more` has the jump).

### Counting where the instructions go

For choosing what to make faster by what a game runs: set the
environment variable `RELUVA_COUNT=1` (anything but `0`) and the Cpu
counts from when it's made; or a host or tool calls
`Cpu::setCounting(true)`, which starts from zero, and reads
`Cpu::counts()`. It's off unless asked for. When a `Win32Process`
ends (`~Win32Process`, where every hosted game's process ends), a
counting Cpu's report (`Cpu::countsReport`) goes to the console and
the log, headed by the program's name:

```text
x86 counts for host.exe: 471057 instructions
  as native code (JIT) 470104 (99.8%), by the cache's loop 953 (0.2%), one at a time 0 (0.0%), stopped at 0
  in the cache from their bytes 1022 (0.2%), 72 of them ending their block
  blocks decoded 126: ended by a jump, call or return 87, by an instruction from its bytes 6, full 33; made native code 114
  from their bytes, the most run (runs, ending their block):
    f7 /3                   446            0
    9e                       48           48
  native functions called 3 times, the most:
    KERNEL32.dll!GetVersion                             1
  sampled every 9973 instructions, 47 times, the stretches of code most sampled (first and last address, share):
```

(the test DLL's, cut short). What's counted:

- **Each path's instructions,** which add up to `executed()`'s rise:
  one at a time (`step`: the cache off, a `trace` or a watch set), by
  the cache's loop over a block's handlers, as native code (what's
  left: the Jit's code counts blocks itself, and isn't changed for
  this), and those counted where a run stopped but not run
  (`requestStop`, the instruction limit). A fault part way through a
  block takes back from the loop's count what it takes back from
  `executed()`.
- **The instructions the cache runs from their bytes** (`Cpu::execute`,
  through either path), and of them those that end their block, by
  their prefixes and opcode: `66 0f a4`; `f7 /6`, ModRM's reg field
  for the opcodes it picks the instruction of; `d9 fa`, an x87
  instruction on registers with its whole ModRM. The most run first,
  ties by their bytes. Those ending their block are what
  [E4](../../expansion-plan.md#e-xp-era-games-the-processor-and-windows)
  would carry blocks on across.
- **The blocks decoded,** by what ended them (a jump, call or return;
  an instruction run from its bytes; none, full at 16 instructions or
  past 48 bytes), and those made native code. These count decoding, not
  runs.
- **Calls to each native function,** by the name `addNative` gave it,
  from when counting began (`Cpu` counts them always), the most called
  first; and to each [replaced function](replaced-functions.md), by its
  host function's name with "(replaced)".
- **Where `eip` is, every 9,973 instructions** (`Cpu::kSampleEvery`, a
  prime, so a loop whose length divides a round number isn't sampled
  at one place), taken before the instruction there: a profile of where
  the instructions run, as `events()` takes it at that count, on any
  path. Sampled addresses within 64 bytes of the one before
  (`kStretchGap`) make a stretch, and the report gives the stretches
  most sampled, each with its share and, from a `Win32Process`, the
  module and offset of its first address (`Engine.dll+120ff0`). A
  stretch isn't a function: it may start inside one and run on into
  the next, so read its start in `reluva-tool pe-disasm`. The samples
  count instructions, not time: a `REP MOVSD` is one, however long.

The counts are only written, never read by a run, so a run is the same
with them as without, to the byte and the instruction. Off, each path
checks a pointer: once a block in the loop, once an instruction in
`step`, once in the handler that runs an instruction from its bytes;
the Jit's code not at all. On GCC's build, a loop of 7 instructions
(two of them run from their bytes) ran as fast as before, within 1%,
in the loop and as native code (eight runs of each, by their medians);
one at a time, the build's layout moved it more than the check did,
from 6% slower to 9% faster from one build to the next. On, the loop
ran a quarter slower and the native code a third: each instruction
from its bytes is looked up by its opcode in a hash table.

With counting on, the native code goes back to the loop at each sample,
every 9,973 instructions; the instructions and what they do are the
same.

Left out: time in each native (calls only); how often each block
runs, or each instruction the Jit calls a handler for rather than
making it (the Jit's code would have to count them); time, where the
samples count instructions; and the 16-bit processor of Windows 3.1's
games (`Cpu16`).

### DOS programs

`Cpu::setDos` gives a DOS extender's 32-bit programs what they need of
the processor and Windows programs never get. It's off unless a host
sets it, and can't be undone; off, each instruction below does what it
always did: `INT n`, `INT3`, `HLT`, `IN`, `OUT`, `IRET` and the rest fault
with the same messages, `CLI` and `STI` do nothing, segment prefixes
but FS's are ignored, and the first page faults.

- **Interrupts.** `INT n`, `INT3` (vector 3), `INTO` (4, when OF is set)
  and `INT1` (`F1`, vector 1) go to the host's handler first
  (`Dos::interrupt`), with the vector and eip past the instruction; it
  sets the registers and flags as a DOS or DPMI service would. If it
  says no, or there's none, the interrupt goes through the vector's gate
  (`Cpu::setGate`: a selector and offset, an interrupt or a trap gate) as
  protected mode takes one at the same privilege (Intel SDM vol. 3,
  6.12.1): EFLAGS, CS and EIP pushed, a doubleword each, then TF, NT and
  RF cleared, and IF too through an interrupt gate. The selector is
  pushed with its upper half zero *(inferred: the SDM leaves those bits
  to the processor)*. A vector with neither faults (`kPrivileged`). After
  the host's handler the code epoch moves on, as after a native, since a
  DOS service writes memory as it likes (a file read into a buffer).
  `IRETD` pops EIP, CS and EFLAGS (the SDM's IRET, its return to the same
  privilege); `IRET` with an operand-size prefix a word each, keeping
  EFLAGS' upper half. EFLAGS changes as `POPFD` changes it (IF included,
  IOPL and NT not), as at a privilege no lower than IOPL *(guessed: how
  a DOS extender sets IOPL for its programs isn't checked)*. A fault's
  handler (`onFault`) can give the program its exception with
  `Cpu::enterInterrupt(vector)`, eip at the instruction.
- **Ports.** `IN` and `OUT` of a byte, word or doubleword, by an
  immediate port or DX, and `INS` and `OUTS` with `REP` (to ES:EDI; from
  DS:ESI, or a prefix's segment), go to the host's `Cpu::PortBus`. With
  none, reads give all ones *(inferred: nothing drives an ISA bus's
  lines, which are pulled high)*. The I/O permission bitmap and IOPL
  aren't looked at.
- **CLI, STI and the external interrupt.** `CLI` clears IF and `STI`
  sets it; `PUSHFD` and `POPFD` keep IF, as they did. `setInterruptLine`
  raises or lowers the line, as a PIC drives the processor's INTR: while
  it's up and IF is set the interrupt is taken between two instructions,
  its vector from `Dos::acknowledge` (the 8259A's answer to the
  acknowledge cycle), then as `INT n` is. After an `STI` that sets IF,
  and after a load of SS, the next instruction runs first (SDM vol. 3,
  6.8.3, and `STI`'s page); a `POPFD` or `IRETD` that sets IF has no such
  shadow. Every instruction that changes IF or reaches a device (`STI`,
  `POPFD`, `IRET`, `OUT`, `INT`) is run from its bytes and ends its
  block, and raising the line sets a bit in the stop flag, which the
  cache's loop and the Jit's dispatch read between blocks already; so an
  interrupt is taken at the next instruction. One raised by a
  `setSlice` callback part way through a block waits for its end, at
  most 15 instructions.
- **HLT** halts the processor until an interrupt is taken, and `run()`
  returns, saying so (`RunEnd::kHalted`, `Cpu::halted`). The next run
  takes the interrupt if the line has been raised meanwhile and goes on
  after the `HLT`, or returns at once without running anything. An
  interrupt that can be taken at the `HLT` (an `STI; HLT` with the line
  up) is, without stopping.
- **Segment bases.** A load of DS, ES, SS, FS or GS (`MOV`, `POP`), and
  of CS by a gate or `IRET`, takes its base from the host
  (`Dos::segmentBase`, by the selector; false faults, leaving the
  register as it was); with none, every base is 0. `Cpu::setSegment`
  sets one directly. Instructions use them as the processor does (SDM
  vol. 1, 3.7.4): DS by default, SS for the stack and for operands based
  on ESP or EBP, ES for a string instruction's destination, CS for
  fetching, a prefix's where there is one. The cache's blocks and the
  Jit's code keep a flat model: while ES, CS, SS or DS has a base other
  than 0, every instruction is interpreted (`Cpu::step`), and a load
  that makes one so sets the stop flag's bit, so the run leaves the
  blocks at the next instruction. FS and GS take effect only through
  their prefixes, so the blocks run on with them: FS's base as ever,
  GS's in the instructions with its prefix, which run from their bytes.
  Left out: segments' limits and types. Natives read their
  arguments from the stack as if SS's base were 0, and the bases aren't
  part of a thread's context (`saveContext`).
- **Far calls, jumps and returns** at the same privilege (SDM vol. 2,
  `CALL`, `JMP` and `RET`): `CALL` and `JMP` by a pointer in the
  instruction (`9A`, `EA`) or in memory (`FF /3`, `FF /5`, the offset
  first), and `RETF` with and without an immediate (`CB`, `CA`), a
  doubleword each, or a word with an operand-size prefix. CS is loaded
  first, so a selector the host refuses faults with the stack as it was;
  a call pushes the selector with its upper half zero, as an interrupt
  does. They run from their bytes and end their block. Off, they're
  undefined instructions, as they were. A DPMI host's chaining to an
  old handler and its exceptions' return are made of them
  ([the DPMI host](../dos/dpmi.md)).
- **An address-size prefix in 32-bit code** (`67`; SDM vol. 2): 16-bit
  addressing, as 16-bit code has it below, and `JCXZ` and `LOOP`
  (`67 E0` to `67 E3`) counting with CX, not ECX. Fable's drawing has
  such a loop; Transport Tycoon's demo reads its map through FS and GS
  by SI, DI and BX. They run from their bytes.
- **16-bit code segments** for a DOS program: CS loaded with a
  descriptor whose D bit is clear (the host's `describe`, LAR's bit 22;
  SDM vol. 3, 3.4.5) makes operands and addresses 16-bit, the prefixes
  (`66`, `67`) giving 32-bit ones. 16-bit addressing is BX, BP, SI and
  DI's sums in 64 KB, SS's through BP (SDM vol. 2, table 2-1);
  `MOV` with a 16-bit offset (`A0` to `A3`), near `CALL`, `JMP`, `Jcc`
  and `RET` with 16-bit displacements and IP, and `PUSH` and `POP` of a
  register a word. Such code runs one instruction at a time, never from
  the cache's blocks. DJGPP's exit is such code
  ([DJGPP programs](../dos/djgpp.md)). Left out: string instructions
  with 16-bit addresses (an undefined instruction), and a 16-bit stack
  (SP for ESP), as its top half is 0 where it's used.
- **A device's memory** (`Cpu::setDeviceMemory`): a range whose loads
  and stores, by any instruction, go to a device's functions a byte at
  a time, the lowest first, not to memory; instructions run one at a
  time while one is set, and the string instructions' runs go byte by
  byte through it. The DOS machine gives the VGA's window to its planes
  this way ([the VGA](../pc/vga.md)). Left out: the x87 unit's 80-bit
  loads and stores and the port string instructions, which reach
  memory itself.
- **The stack's instructions with an operand-size prefix**: a word, as
  SDM vol. 2 has them, for `PUSH` and `POP` of a register (`66 50` to
  `66 5F`) and of memory (`66 FF /6`, `66 8F /0`), `PUSH` of an
  immediate (`66 68`, `66 6A`), `PUSHF` and `POPF` (`66 9C`, `66 9D`;
  `POPF` keeps EFLAGS' upper half) and `PUSHA` and `POPA` (`66 60`,
  `66 61`). Transport Tycoon's demo has each; its timer handler chains
  with `PUSHF` and a far call.
- **Far pointers and selectors** (SDM vol. 2): `LDS`, `LES` (`C5`,
  `C4`), `LSS`, `LFS` and `LGS` (`0F B2`, `B4`, `B5`) load a selector and
  an offset from memory, the offset first, the segment register loaded
  as `MOV` loads it, so a selector refused faults with the register
  unchanged. `LAR` and `LSL` (`0F 02`, `0F 03`) ask the host what a
  selector names (`Dos::describe`): its access rights, masked with
  00F0FF00h, or its limit in bytes, with ZF set; the null selector, or
  one the host doesn't know, clears ZF and leaves the register. A
  32-bit DOS program asks them to learn its segments' sizes. They run
  from their bytes in the cache's blocks, as instructions the blocks
  don't decode do. Off, they're undefined instructions, as they were.
- **`takingExternal()`** says, to `Dos::interrupt`, whether the
  interrupt it's seeing to is the external one (from the line) rather
  than an `INT n` of the same vector: a DPMI host takes a hardware
  interrupt on a stack of its own.
- **The first page** is read and written as any other memory
  (`Dos::firstPage`, on by default), by instructions and by the host's
  `read8` to `write32`. `Cpu::valid` still leaves it out; an access
  there takes `load`'s and `at`'s path for addresses outside, which
  goes on rather than faulting. The Jit's memory check starts at 0 for
  it (`Jit::Layout::low`), so made code reads the BIOS data area
  without going back to the interpreter.
- **Slices: `Cpu::run(instructions, end)`** runs from the current state,
  as `resume()` does, for that many instructions at most, counted as
  `executed()` counts them, exactly on every path; then it returns, with
  why (`RunEnd::kSlice`, `kHalted`, or `kYield` for a native's
  `yield()`), and a host runs its devices and raises their interrupts
  before the next. It's the instruction limit's way out (`Cpu::events`,
  due at `eventsAt()`): the cache's loop runs a block whole only if it
  ends within it, and the Jit's dispatch reads the same bound
  (`Cpu::_run.end`). It needs no `setDos`. Windows programs' slices
  (`setSlice`) are a callback inside a run, which goes on after it or
  ends with a fault; they're as they were.
- **`Cpu::endRun()`** ends the run before its next instruction, as a
  slice's end does, by moving the end to `executed()` and setting the
  stop flag's bit: for a device the program reaches through a port,
  whose next event its write brought nearer than the slice was made to
  last ([the PC's devices](../pc/devices.md#the-board)). Native code
  reaches it at its block's end. Outside `run()` it does nothing.

Off, Windows programs run as they did: no native is added (none of this
uses `addNative`), the Jit's code is the same bytes (the memory check's
lowest address 4096, as it was), and every message and count is the
same, which `common.unit.x86_dos` pins with the hooks off. What's left
is a test of a pointer or a flag in the interpreter at the
instructions above, the CS base added to each fetch, SS's to the
interpreter's pushes and pops, and the run's end compared in `step`.
Counted by callgrind on GCC's build, a loop of 9 instructions (a store,
a push and pop, a call and return, two run from their bytes) for 10
million rounds took 0.6% more host instructions in the cache's loop,
2% fewer as native code (the build's layout), and 10% more one at a
time, a path only natives' entries, traces and a cache turned off take.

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
  first page (native code included), pokes, and SMSW to a register and
  to memory; `tests/common/mmx.cpp`
  (`common.unit.mmx`) each MMX instruction against values worked out
  from Intel's reference: the saturation edges, shifts past the width,
  packs and unpacks, the memory forms, the aliasing with the x87, the
  thread context, and CPUID's MMX bit; `tests/common/sse.cpp`
  (`common.unit.sse`) SSE on a Pentium III's profile: where it faults
  (no profile, the Pentium II, the K6, the system without OSFXSR), each
  rounding mode, overflow and underflow with flush to zero, DAZ, the NaN
  rules, ZE, the compares and COMISS's flags, the conversions with the
  MMX switch, the moves and their alignment, SSE's MMX-register
  instructions, LDMXCSR with DAZ, an unmasked exception leaving its
  destination, FXSAVE's bytes and FXRSTOR, and the thread's context;
  `tests/common/sse2.cpp` (`common.unit.sse2`) SSE2 and SSE3 on the
  Pentium 4s' profiles: where each faults (the Pentium III, Northwood
  for SSE3, the forms no set has, the system without OSFXSR), the
  doubles in each rounding mode, overflow, underflow and tininess
  after rounding, flush to zero, DAZ and the NaN rules, the compares,
  every kind of conversion, the moves and their alignment, the MMX
  switch of MOVQ2DQ and MOVDQ2Q, the integer instructions on 128 bits,
  SSE3's, FISTTP, and MXCSR's DAZ with FXSAVE's mask;
  `tests/common/3dnow.cpp` (`common.unit.3dnow`) 3DNow! on the AMD
  profiles: where it, the Athlon's additions and AMD's MMX run (not on
  Intel's or the K6, the K6-2 without the Athlon's, SSE on the Athlon XP
  alone and not under Windows 95), the numeric ranges' zeros, signs and
  saturation, rounding to nearest and its ties, the compares, PFMIN and
  PFMAX, the conversions' truncation and saturation, the estimates and
  AMD's sequences for a quotient and a reciprocal square root, the
  manual's PAVGUSB and PMULHRW examples, PSWAPD, the MMX state, a memory
  operand, and the Athlon's FXSAVE without SSE. No host here has 3DNow!
  to compare with.
  `tests/common/exceptions.cpp`'s "simd faults" raises
  `STATUS_FLOAT_MULTIPLE_TRAPS` and a misaligned operand's access
  violation in a program's handler, whose CONTEXT holds the
  extended registers, and an illegal instruction under Windows 95.
- SSE's arithmetic was also compared with the host's own SSE unit (an
  Intel Xeon) by a program kept out of the tree: the same instruction
  bytes, on both, for 2,000,000 random cases over five seeds (ADD, SUB,
  MUL, DIV, SQRT, MIN, MAX in both forms, the 16 compares, COMISS,
  UCOMISS, the scalar conversions, the logic and the moves), with
  random rounding modes, flush to zero and DAZ, and operands weighted
  to zeros, infinities, NaNs, denormals, the largest floats and close
  pairs. Every result, MXCSR and EFLAGS matched; RCP and RSQRT weren't
  compared, being approximations. SSE2 and SSE3 were compared the same
  way on the Prescott profile, for 2,000,000 cases over five seeds:
  every double operation in both forms, the 16 compares, COMISD and
  UCOMISD, every conversion, the horizontal and ADDSUB ones, the
  shuffles, unpacks and moves, and every integer instruction with 66,
  the shifts by register and by immediate (PSRLDQ and PSLLDQ too) with
  counts past the width; operands weighted to the doubles' zeros,
  infinities, NaNs, denormals and largest values, to those near the
  floats' limits for the conversions, and to close pairs. Every result,
  MXCSR and EFLAGS matched, a double rounding up to the smallest normal
  float with UE among them; SSE's comparison, run again on the
  arithmetic in `sse_lanes.cpp`, matched too.
- `tests/common/x86_dos.cpp` (`common.unit.x86_dos`) runs hand-encoded
  programs one at a time, in the cache's loop and as native code: with
  the hooks off, the faults and flags as they always were; `INT n` to
  the host's handler and through interrupt and trap gates back by
  `IRETD` and a 16-bit `IRET`, `INT3`, `INT1`, `INTO` and an exception
  given by `enterInterrupt`; `IN`, `OUT`, `INS` and `OUTS` in each size;
  the external interrupt held by `CLI`, taken after `STI`'s shadow, at
  once after `POPFD` and after a device raises it, through a gate; `HLT`
  ending runs until an interrupt, `STI; HLT`, and a halt with IF clear;
  each segment's base and its prefix, a block loading DS part way, a
  selector refused; the first page from made code, across its end and
  by the stack; and `run()`'s slices to the instruction, with and without
  DOS and with a thread's slice set, the same on every path.
- `tests/common/dpmi.cpp` (`common.unit.dpmi`) runs far calls by a
  pointer and through memory, a far jump and `RETF 4` on every path, a
  selector refused, and `RETF` undefined with the hooks off; and the
  DPMI host's hardware interrupts, which need `takingExternal()`.
- `tests/common/cpu_counts.cpp` (`common.unit.cpu_counts`) checks each
  path's exact count for straight-line code, a loop (its body made
  native code on its second run: 24 of its 33 instructions), a full
  block, a stop at the limit and a fault; the instructions run from
  their bytes by opcode, ending their block or not; the natives' calls
  from when counting began; and that runs on every path, counting or
  not, leave the same registers, flags, memory and count.
- `tests/common/cpu_profiles.cpp` (`common.unit.cpu_profiles`) pins
  CPUID's leaves without a profile, interpreted, in the cache and in its
  native code, and checks each profile's
  ([cpu-profiles.md](cpu-profiles.md#sources-and-checks)).

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
- **`dos`**: Fable's whole program, with the DOS hooks
  ([the DOS machine](../dos/machine.md)).
- **`nfs`**: Need for Speed III's whole program, with MMX if asked, its
  `memcpy` through the x87 unit, and its threads switched at any
  instruction ([the game's threads](../../engines/nfs/games/nfs3/systems/threads.md)).
