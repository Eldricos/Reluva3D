# The 16-bit processor

## What it is

`src/emulation/x86/cpu16.cpp` (`x86::Cpu16`): a 386 as Windows 3.1's
programs saw it, running 16-bit protected-mode code, or as a DOS
program sees it in [real mode](#real-mode). It's apart from the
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
- **`INS` and `OUTS`**, repeated or not, through `portIn` and `portOut`.
- **Not supported:** 32-bit code segments, segments that expand down,
  instructions for the system alone, and anything after the 486. In
  protected mode a fault ends the run, unless `setProtectedExceptions`
  sends it to the `interrupt` hook (`takingException` true), as
  [the 16-bit DPMI host](../dos/dpmi16.md) has it.
- **Switching modes** (`switchMode`): for a host in C++, which keeps
  the descriptors. A native function that moves the program elsewhere
  calls `transfer`, so it doesn't return as from a call. The natives'
  code segment (`nativeCode`) is a paragraph in real mode and a
  selector in protected mode, at the same offsets.

## Real mode

`setRealMode` makes it the processor a DOS program starts on, for
[the real-mode machine](../dos/real-machine.md) (D22 and D23). It's item D21 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

- **Segments** *(published)*: a segment register's value is its base
  over 16, and every segment is 64 KB that may be run, read and
  written. An access past its end ends the run, where a 386 would take
  interrupt 0Dh or 0Ch *(from the code)*.
- **A20** (`setA20`): off, linear addresses come round at 1 MB, as an
  8086's do, so FFFF:0010 is 0:0; on, it's the first byte of the high
  memory. It's on at the start, for protected mode; the machine sets it
  as the keyboard controller or port 92h asks. The memory must reach
  10FFF0h.
- **Interrupts** *(published)*: INT, INT3 and INTO through the vector
  table at 0: FLAGS, CS and IP pushed, IF, TF and AC cleared, CS:IP
  from the vector; IRET back. The host's `interrupt` is asked first,
  as the 32-bit processor's `Dos::interrupt` is, and may serve it in
  C++; otherwise it's the vector's.
- **Handlers in C++** (`addInterruptNative`): a native function whose
  address goes in the vector table, so that a program's own handler
  can chain to it (`PUSHF` and `CALL FAR`, or `JMP FAR`). Its byte in
  memory is IRET, for a program that checks a vector. It returns as a
  BIOS's handler does with `RETF 2`: its flags kept for its results,
  but IF and TF put back from the frame *(from the code)*.
- **Exceptions** *(published)*: a division by zero or whose result is
  too large, an invalid opcode and `BOUND`'s failure are interrupts 0,
  6 and 5, their frames at the instruction itself, as a 386's are.
  `VERR`, `VERW`, `LAR` and `LSL` are invalid in real mode.
- **The external interrupt** (`setInterruptLine`, `acknowledge`): taken
  between two instructions while IF is set, its vector from
  `acknowledge` as an 8259A answers INTA, and `interrupt` asked first
  (`takingExternal`). It waits one instruction after an `STI` that set
  IF, and after a load of SS *(published)*, so `STI` then `HLT` doesn't
  miss one.
- **`HLT`**: the processor stops until the external interrupt can be
  taken. `run(instructions, end)` then ends early, `kHalted`, for the
  machine to move its devices on; `run()` without devices ends with an
  error. In protected mode it's still for the system alone.
- **A slice of instructions** (`run(instructions, end)`): as the
  32-bit processor's, with `yield()` for a native that waits for the
  world (`kYield`), and `endRun()` for a device written, whose event
  comes before the slice's end.
- **A far call from the host** (`call`): the registers and segments put
  back after, without the hold a load of SS makes, so a halted
  processor still takes its next interrupt; `wake()` takes it out of
  `HLT`, as an interrupt the host served would.
- **A device's memory** (`setDeviceMemory`): a range of linear
  addresses whose loads and stores, a byte at a time, are a device's,
  as the VGA's planes at A0000h or the Tandy's pages behind B8000h;
  native code's reads and writes, and the coprocessor's, still reach
  memory.
- **Telling a 386**: `POPF` may set IOPL's bits, which stay clear on a
  286 in real mode, and `SMSW` gives 0032h, protected mode's 0033h
  without PE *(guessed)*.

Not supported in real mode:

- **Switching to protected mode** (`LMSW`, `MOV CR0`), `LGDT` and
  `LIDT`: the vector table is always at 0. A program switches through
  [the DPMI host](../dos/dpmi16.md) instead.
- **Single steps** (TF's interrupt 1) and `INT1`.
- **An access with A20 off that crosses 1 MB in its middle**: only a
  word at FFFF:000F could, and it isn't brought round.
- **The 8086's and 286's own ways**: a word at offset FFFFh, `PUSH SP`'s
  value, shifts by more than 31: it's a 386 *(published)*.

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
- **Real mode**: from Intel's *Intel386 DX Microprocessor Programmer's
  Reference Manual* and *Software Developer's Manual*, vol. 3 (real-address
  mode, interrupts in it, and the interrupt shadow of `STI` and `MOV SS`).
  Not compared with a real processor, as the protected-mode instructions
  were. `common.unit.real_mode` runs hand-encoded real-mode programs:
  segments as paragraphs, FFFF:0010 with A20 off and on, a far procedure
  called from C++; the program's own handler (IF cleared in it and
  back), one the host answers first, and a handler that chains to a
  native one, keeping its carry; interrupts 0, 5 and 6 at their
  instructions, `LAR` invalid, and the same faults in protected mode
  still ending the run; the external interrupt held while IF is clear
  and for one instruction after `STI`, waking `HLT`, told as the
  external one, a slice's end and `run()`'s error; `REP INSB` and
  `REP OUTSB`; IOPL's bits and `SMSW`; and a native's yield.
- **Confidence:** published, and confirmed on a processor, unless marked.

## Used by

- [The loader](ne-loader.md) of 16-bit programs, for `simant`.
- [The real-mode machine](../dos/real-machine.md).
