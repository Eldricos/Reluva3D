# The 16-bit processor

## What it is

`src/emulation/x86/cpu16.cpp` (`x86::Cpu16`): a 386 as Windows 3.1's
programs saw it, running 16-bit protected-mode code. It's apart from the
[32-bit processor](cpu.md), whose memory is flat, so that hosting 16-bit
programs changes nothing for 32-bit ones. Nothing runs whole programs on it
yet: [the plan](../../win31-media.md#hosting-16-bit-programs) says what's
to come.

## What Reluva supports

- **The instructions** of the 386 that programs may use, 32-bit operands
  and addresses included, and the 486's `BSWAP`, `XADD` and `CMPXCHG`.
- **Segments:** 8,192 selectors each in a global and a local table, with a
  base, a limit, and whether they're code or may be written. An access past
  a limit, by a null selector, or that isn't allowed faults, as does a
  selector that stands for nothing when it's loaded. One freed is the next
  given out: Windows does the same *(inferred)*, as SimAnt reads a sound's
  header through a pointer it has freed (2:81b2), which works only if the
  next header took its place.
- **Native functions,** C++ ones with far addresses of their own, called
  from the program with their arguments on its stack, that may call code
  back.
- **Interrupts and ports** go to whoever sets `Cpu16::interrupt`,
  `portIn` and `portOut`, or else fault.
- **The x87 unit** is the 32-bit processor's own
  (`src/emulation/x86/coprocessor.cpp`), with the 16-bit form of the state
  that `FNSTENV` and `FNSAVE` store, and `FBLD` and `FBSTP`.
- **Not supported:** real mode, 32-bit code segments, segments that expand
  down, `INS` and `OUTS`, instructions for the system alone, and anything
  after the 486. A program can't catch a fault: it ends the run.

## How it works

Each instruction is decoded as it's run: there's no cache and no native
code, as these programs were made for processors of tens of MHz.

`CLI` and `STI` change the interrupt flag, and `PUSHF` and `POPF` hold it.
A real processor wouldn't let a program do so, and Windows made it look as
if it did.

The x87 unit is a small `Cpu` of its own that runs one instruction at a
time, with the operand copied in and out. Its registers are doubles, so
integers of more than 53 bits are kept exactly only while they're moved, and
a rounding mode other than to nearest is followed only when storing
integers.

## Sources and checks

- **Where the facts come from:** Intel's published instruction set
  reference, and Microsoft's documentation of Windows 3.1 for the calling
  convention.
- **Compared with a real processor:** random instructions with random
  registers, flags and memory were run both here and, from a Linux program
  with 16-bit segments, on an x86-64 processor. In 2.1 million, of 253
  opcodes, every register, flag, byte of memory and fault agreed, but for
  flags Intel leaves undefined. Loads of FS and GS weren't part of it, nor
  interrupts and ports. 60,000 short x87 sequences agreed too, but for the
  limits above.
- That comparison settled what Intel's reference leaves open: an operand in
  two parts comes round at 64 KB between them, `BSWAP` of 16 bits gives 0,
  and `PUSH` of a segment register with a 32-bit operand writes 2 bytes. An
  older processor may differ in these *(inferred)*.
- `common.unit.x86_16` runs hand-encoded code: calls both ways between code
  and native functions, segments and each kind of fault, and the x87 unit's
  16-bit forms.
- **Confidence:** published, and confirmed on a processor, unless marked.

## Used by

- [The loader](ne-loader.md) of 16-bit programs. No engine yet.
