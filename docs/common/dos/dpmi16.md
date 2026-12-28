# The DPMI host for 16-bit programs

## What it is

A DPMI 0.9 host on [the real-mode machine](real-machine.md), in
`src/emulation/dos/dpmi16.cpp` (`dos::Dpmi16`), for a program that
switches itself into 16-bit protected mode as a 16-bit DOS extender
does: it finds the host through 2Fh's 1687h, calls its entry, and runs
on [the 16-bit processor](../x86/cpu16.md)'s protected mode with
interrupt 31h's services. It's item D27 of the
[expansion plan](../../expansion-plan.md#d-dos-games). The machine has
it only when asked (`Settings::dpmi`, `dos-real-run -dpmi`); its memory
past 1 MB is [XMS](xms.md)'s, so it wants `-xms` as well.

[The 32-bit machine's host](dpmi.md) is another: it serves a 32-bit
program that a DOS extender has already loaded, in C++ alone. This one
serves real mode and protected mode together, a program going from one
to the other.

## What Reluva supports

All *(published)*, as the DPMI 0.9 specification gives them, but where
marked:

- **Finding it**: 2Fh's 1687h gives AX 0, BX 0 (no 32-bit programs),
  CL 3 (a 386), DX 005Ah (0.90), SI the 200h paragraphs the host wants
  for itself, and ES:DI the entry. Other 2Fh functions go to the
  handler that was there. In protected mode, 1686h gives AX 0.
- **The entry**, called far with AX 0 and ES the paragraphs: back in
  protected mode at the caller's return, CS, DS and SS selectors for
  the caller's segments, ES the PSP's (limit FFh), and the PSP's
  environment a selector too. AX bit 0 (a 32-bit program), or a second
  client, gives CF.
- **Descriptors** (0000h-000Dh), in the processor's local table:
  allocating and freeing, a real segment's selector (one for each
  segment), the increment, base, limit (in pages past 1 MB), access
  bytes, an alias, the 8 bytes and 000Dh's first 16. A code segment's
  D bit is refused with 8021h, as the processor runs no 32-bit code.
- **DOS memory** (0100h-0102h): a kernel block, owned by the program,
  and a selector for each 64K of it; the largest block given when
  there isn't room. A block can't grow past the selectors it was
  given *(guessed)*.
- **Vectors** (0200h-0205h): real mode's in the table at 0; protected
  mode's and the exceptions' handlers, each at first the host's own,
  which a program's handler can chain to.
- **Interrupts in protected mode**: to the program's handler as an
  interrupt gate takes them, FLAGS, CS and IP pushed and IF and TF
  cleared; one it hasn't hooked runs real mode's handler, the
  registers back but SP (and only the flags a service gives back, for a
  software interrupt). A selector whose base is a paragraph below
  10FFF0h becomes that segment in real mode, others 0 *(guessed)*.
- **Interrupts in real mode**: a hardware interrupt, or 1Ch, 23h or
  24h, that the program hooks in protected mode goes to its handler,
  on the host's stack, and back to real mode where it was.
- **Exceptions** (0202h, 0203h): a fault in protected mode to the
  program's handler on the host's stack, with DPMI's 16-bit frame:
  the host's return, an error code of 0, IP, CS, FLAGS, SP and SS,
  which the handler may change before its `RETF`. With no handler the
  run ends with the fault.
- **Real-mode code** (0300h-0302h): an interrupt, a far call, or a
  call with an interrupt's frame, from the 32h-byte structure, CX words
  of protected mode's stack copied; on the host's stack if the
  structure's SS:SP is 0, and the registers written back.
- **Callbacks** (0303h, 0304h): 16 real-mode addresses that call a
  procedure in protected mode with real mode's registers in its
  structure, DS:SI real mode's stack and ES:DI the structure; its
  `IRET` goes on in real mode as the structure says.
- **Switching** (0305h, 0306h): a state save that does nothing, as each
  switch keeps the whole state; the raw switches, AX the new DS, CX
  ES, DX SS, BX SP, SI CS and DI IP, FS and GS 0.
- **The version** (0400h): 0.90, a 16-bit host (BX 0002h), a 386, the
  interrupt controllers' bases 08h and 70h.
- **Memory past 1 MB** (0500h-0503h): XMS's blocks, BX:CX the linear
  address and SI:DI the handle; growing makes a new block and copies.
  With no XMS, 8013h. 0500h's 30h bytes from XMS's free memory.
- **Locking and pages** (0600h-0604h, 0702h, 0703h), which do nothing,
  as nothing is paged; 0800h's physical address is the linear one.
- **Virtual interrupts** (0900h-0902h): the processor's IF.
- **The end**: when the program ends, its selectors, XMS blocks and
  callbacks are freed and the vectors are the host's again.

## What it leaves out

- **32-bit programs** and 32-bit code segments; DPMI 1.0's functions.
- **Hardware interrupts in protected mode** run on the program's stack,
  not the host's.
- **The host's own stacks** are 4K each, in the paragraphs the program
  gave it.
- **Functions it doesn't have** give CF and 8001h and are reported.
- **A game that uses it**: there's none here. Programs are checked by
  hand-written tests alone.

## How it works

The processor keeps its descriptors in C++, so a switch is a change of
mode and of segment registers (`Cpu16::switchMode`). The host's entry,
returns and handlers are native functions, at the same offset in both
modes' code segment; one that moves the program elsewhere calls
`Cpu16::transfer` so the processor doesn't return as from a call.

Each switch that will come back pushes a frame: the state to go back
to, what kind it is, and the stack it took. A switch to real mode leaves
a far return to the host on the real stack; one up to protected mode
leaves an `IRET` frame to the host on its protected-mode stack. The
host's stacks start below the frames in use, so a call nested in a
callback doesn't overwrite its caller's.

The processor's interrupt hook is the host's while there's a client:
in real mode for what goes up, in protected mode for 31h, gates and
reflection, and for a fault, when `setProtectedExceptions` sends it
there, the exception's handler.

## Sources and checks

- **Where the facts come from:** the DPMI Committee's *DOS Protected
  Mode Interface (DPMI) Specification*, version 0.9, through
  [DJ Delorie's transcription of 1.0](http://www.delorie.com/djgpp/doc/dpmi/):
  1687h and the entry, the functions' registers, the 0300h structure,
  callbacks, the raw switches, the 16-bit exception frame and the
  interrupts that go up from real mode; the error codes from 1.0.
  [Ralf Brown's interrupt list](https://www.ctyme.com/intr/int-2f.htm)
  for 2Fh's 1686h and 1687h.
- **Confidence:** published, but for real segments for a reflected
  interrupt's selectors and where the host's stacks are in its
  paragraphs *(guessed)*, and a DOS block not growing past its
  selectors *(guessed)*. No program here uses it.

`common.unit.real_dpmi` checks it with a hand-encoded COM program that
shrinks its memory, finds the host, gives it its paragraphs, and goes
into protected mode, each check a mark it prints at its end:

- **Entered**, and DOS's text printed by 21h's 09h reflected to real
  mode; 0400h's version; 1686h in protected mode.
- **A descriptor** over the program's own buffer, written through, and
  its 8 bytes' limit.
- **0300h**: DOS's version through real mode's 21h.
- **A software interrupt** to the program's handler, and **the timer**:
  three ticks to its handler, which chains to the host's.
- **A division by zero** to its exception handler, which steps past it.
- **A callback** called by 0301h, its procedure taking real mode's
  return and setting AX.
- **Memory past 1 MB** from 0501h written through a selector, and
  **DOS memory** from 0100h through its own.
- **The raw switches** down to real mode and back.
- **The end** frees the client; and with the setting off, there's no
  host.

## Used by

[The real-mode machine](real-machine.md), and `reluva-tool dos-real-run`.
