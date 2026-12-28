# The DPMI host

## What it is

A DPMI 0.9 host for a 32-bit DOS program, as a DOS extender (DOS/4GW,
PMODE/W, CWSDPMI and the like) is one, in `src/emulation/dos/dpmi.cpp`
(`dos::Dpmi`): interrupt 31h's services, the program's interrupts and
exceptions, and every interrupt the program hasn't hooked seen to in
C++ by [DOS](files.md) and [the BIOS](bios.md). It's the
[32-bit processor](../x86/cpu.md#dos-programs)'s interrupt hook,
segment bases and fault handler, on [the PC's board](../pc/devices.md).
It's the second half of item D5 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **Descriptors** in a local descriptor table of 8192, kept in C++:

  | Function | What it does |
  |---|---|
  | 0000h, 0001h | Allocate CX descriptors, from the 17th, data with base and limit 0; free one |
  | 0002h | A real-mode segment's selector, one for each segment, with a 64K limit |
  | 0003h | The selectors' increment, 8 |
  | 0006h-0009h | A descriptor's base, limit and access bytes, read and set |
  | 000Ah | A data alias of a segment |
  | 000Bh, 000Ch | A descriptor's 8 bytes, as the processor has them |
  | 000Dh | One of the first 16, by its number |

  A base set while the selector is in a segment register takes effect at
  once. The host's own are 0Fh (code), 17h (data) and 1Fh (its stack),
  flat: base 0, limit 4 GB.
- **Memory**: DOS memory below 640K (0100h-0102h: a block's segment and
  a selector for it, resized in place, the largest block given when
  there isn't room); linear memory above 1 MB, in pages (0501h-0503h,
  the handle the address, moved when it grows past the next block), to
  the end of memory or `Settings::extendedEnd`, below a VESA card's
  memory; the free memory's information (0500h); locking
  (0600h-0603h), which does nothing as nothing is paged; the page size
  (0604h); a physical address's linear one (0800h), the same, anywhere
  in the processor's memory, the card's among it.
- **Vectors**: real mode's (0200h, 0201h), kept in the vector table at
  0; protected mode's (0204h, 0205h), each set as the processor's gate;
  exceptions' 00h-1Fh (0202h, 0203h). DOS's 25h and 35h are 0205h and
  0204h.
- **Real-mode interrupts** (0300h): the registers from the 50-byte
  structure at ES:EDI, DOS's interrupt 21h and the BIOS's services
  called as from real mode, their results back in the structure, the
  program's registers as they were.
- **The version** (0400h): 0.90, a 32-bit host, the processor, the
  8259As' bases 08h and 70h. **Virtual interrupts** (0900h-0902h), as
  the processor's IF.
- **Interrupt 2Fh's 1686h**: AX 0, in protected mode.
- **Resident programs** (`resident`): an interrupt the program hasn't
  hooked, and one 0300h calls, is offered first to the machine's
  resident programs, [MSCDEX, the mouse driver and IPX](machine.md),
  which serve it as from real mode or protected mode.
- **Real-mode callbacks** (0303h, 0304h) *(published)*: 16, each a
  real-mode address in the BIOS's segment for a procedure of the
  program's at DS:ESI with its structure at ES:EDI, freed by its
  address; 8015h when none is left, 8024h for an address that isn't
  one. A real-mode call to one calls the procedure at once, as the
  host's switch from real mode would: with real mode's registers in its
  structure, DS:ESI real mode's stack, IF clear, on the host's stack;
  it returns with `IRETD`, real mode's CS:IP and SS:SP in the structure
  as it leaves them, usually the far return it popped. The calls:
  - 0301h's far call and 0302h's with an interrupt's frame to the
    callback's address, CX words of the program's stack copied to real
    mode's, on the structure's stack or the host's if SS:SP is 0; the
    structure gets real mode's registers back, but its CS:IP and SS:SP.
  - 0300h's interrupt, when real mode's vector is a callback (0201h).
  - An interrupt the program hasn't hooked in protected mode, a
    software one or the hardware's, when real mode's vector is a
    callback: reflected to it, as a host reflects an interrupt to real
    mode; a software interrupt gets its registers and flags back.
  - A resident driver's call (`callReal`): the mouse driver's event
    handler and an IPX ECB's ESR, set from real mode through 0300h
    ([the machine](machine.md)).
- **Real mode after a callback**: where the procedure leaves CS:IP,
  only the host's own addresses: its far return, ending the call;
  another callback, called in turn; or the handler at a vector's
  default (F000h's), whose interrupt DOS or the BIOS serves before its
  `IRET` is taken from real mode's stack, as a procedure chaining to a
  vector's old handler does. Anything else is real-mode code, told
  (`onRealCode`), and the call ends as if it had returned.
- **Resident procedures** (0301h, `realProcedure`): a far call to a
  resident driver's real-mode entry point, IPX's at F000:F000, is
  served by the machine as the driver would, with the structure's
  registers *(published)*.
- **`LAR` and `LSL`**: the processor's `Dos::describe`, from the
  table: the access byte, the limit's top nibble and the extended
  nibble (granularity and size) in LAR's form, and the limit in bytes.
- **The program's handlers**: a software interrupt to its gate on the
  program's stack; a hardware interrupt on the host's stack; an
  exception, with DPMI's frame, on the host's stack.
- **Chaining**: each vector's default is a handler of the host's in
  memory, which a program's handler jumps or calls to (`JMP FAR`, or
  `PUSHFD` and `CALL FAR`), and which DOS or the BIOS then serve.
- **Calling the program** (`call`): a far call from the machine into
  the program's code, as a resident driver calls a handler the program
  gave it (the mouse's, [the machine](machine.md)), the program's
  state put back when it returns.

Not supported:

- **Real-mode code**: none runs. 0301h and 0302h reach only callbacks
  and resident procedures, and 0300h only callbacks and DOS's and the
  BIOS's own services, not a handler a program put in DOS memory. Real
  mode's stack and the words copied to it are used only by callbacks.
- **A 16-bit client's callbacks**: the host is a 32-bit one, so a
  procedure is always called for `IRETD`.
- **DPMI 1.0's functions** (0E00h and the rest, 0504h-050Bh, 0801h,
  0A00h's vendor API, 0212h and 0213h): they give 8001h. So does
  anything else not listed.
- **Segments' limits and types**: kept and given back, but the
  processor doesn't check them.
- **Exceptions the processor doesn't raise**: only divide error (0),
  breakpoint (3) from a fault, BOUND's (5), invalid opcode (6), general
  protection (13) and page fault (14). A program can't learn the faulting address
  of a page fault (CR2), as DPMI 0.9 has no way to give it.
- **Virtual memory**: nothing is paged, so nothing needs locking.

## How it works

### Interrupts

The host is the processor's `Dos::interrupt`. For each interrupt it
looks at the vector's handler:

- **The host's own** (not hooked): DOS, DPMI or the BIOS sees to it in
  C++ at once, the program's flags and registers as their results, with
  no frame on any stack. An IRQ's is the BIOS's handler, which sends the
  8259As their end of interrupt.
- **The program's**: a software interrupt goes through the gate, on the
  program's stack, as the processor takes it. A hardware interrupt
  (`Cpu::takingExternal()`) the host takes itself: it keeps where the
  program was, moves to its own stack (selector 1Fh, 64K below F0000h)
  unless it's on it already, pushes EFLAGS and a return to its own code,
  and enters the handler with IF and TF clear. The handler's IRETD comes
  back to the host, which puts the program back on its stack, where it
  was. DPMI's specification says only that a hardware interrupt's
  handler is called "on a locked stack" *(published)*; taking it on the
  host's, as hosts do, means a program with a small stack of its own
  isn't overrun by one *(inferred)*.

A handler can move to a stack of its own and set IF again, as a sound
library's does, to let the timer in while it works. The next interrupt
then finds the program off the host's stack, while the first's frame,
and what its handler pushed before it moved, are still in use there.
So the host keeps where each frame ends, for each interrupt and for a
`call` not yet back. Coming to its stack from elsewhere, it starts the
new frame 4K below the lowest of them, leaving room for what a handler
pushes before it moves *(guessed)*, and at its top only when none is in
use. Fable does this, with its sound card's interrupts coming between
the timer's: its handler in `FABLE.EXE`, at 142389h, pushes DS on the
host's stack, moves to its own and sends the EOI. Its POP DS at 1423EEh
came back wrong when the next interrupt's frame went over it
*(from the code)*.

While the program has a handler for the user's tick (1Ch), the timer's
interrupt goes to the host's handler for 08h in memory as code, so that
handler can call it: the BIOS's tick, then `INT 1Ch`, on the host's
stack.

The host's handlers are 8 bytes a vector at F0000h, where the BIOS's
ROM would be: `INT FEh` (the host's call back to C++, by its address),
then `IRETD`; 08h's has `INT 1Ch` between. They're each vector's gate
until the program sets one, and what 0204h and 35h give, so a program's
handler chains to them. The host's call serves the vector, and for a
software interrupt puts the flags the service set (CF, ZF and the rest)
into the EFLAGS on the stack, which the IRETD takes back, as DOS's and
the BIOS's own handlers leave theirs. Three more are the returns from
an exception's handler and from a hardware interrupt's, and the host's
default for an exception.

### Calling the program

`call(cpu, selector, offset)` keeps every register, segment register,
EIP and EFLAGS, moves to the host's stack, pushes the host's code
selector and the address of a host's handler of its own, clears IF and
TF, and jumps to the program's code. The handler's `RETF` comes to that
handler, whose `INT FEh` puts everything back as it was, so the program
goes on from the instruction it was at, as if a hardware interrupt had
come between two of its instructions and its handler called the
program's. One call is under way at a time; `call` says no while one
is, while IF is clear (the program doesn't want to be interrupted),
the processor is halted, or the host's stack is in use (an interrupt's
handler running), and for a selector with no descriptor. Its caller
puts the handler's registers in after `call` and keeps what it couldn't
give for later.

### Exceptions

A fault the processor raises (`Cpu::onFault`) becomes an exception
number. If the program set a handler for it (0203h), the host moves to
its stack, unless it's on it, and builds DPMI 0.9's frame for a 32-bit
handler *(published)*: from the top, the host's return CS:EIP, the error
code, then the program's EIP, CS, EFLAGS, ESP and SS. The handler may
change any of them, and returns with `RETF` to the host, which takes
them back: the program goes on from that EIP, on that stack, with those
flags. With no handler, the run ends with the fault, as a host ends a
program for an exception it has no handler for: DPMI's default for 6 and
8-1Fh is to end the client, and for the others to reflect it to real
mode, where DOS ends it *(published)*.

0202h gives the host's default as a handler of its own in memory, so a
program's handler can chain to it; reached, the program ends
(`terminatedBy()`), or, for a child the machine ran, only the child
(`onTerminate`, [child programs](programs.md)).

Each program the machine runs is a client of the host's: `client()`
keeps what's the host's now (the vectors, the exception handlers, the
blocks and descriptors in use) as a child starts, and `endClient()` at
its end frees what it took since and puts the vectors and handlers
back. The exception's number rides in the error code's top
byte for that *(guessed)*: the error code's top bits are 0 on the
processor.

The error code is 0 for every exception but a page fault's: 4 (from
privilege 3) and 2 for a write. An access past the memory the host
has is a page fault, as a host's flat memory has no page there
*(inferred)*.

### Memory

DOS memory is blocks of paragraphs from 10000h to A0000h, first fit;
each block has one descriptor, as a 32-bit client's does *(published)*.
Linear memory is first fit in pages from 110000h, past the high memory
area, to the end of the processor's memory. Real mode's vector table
points at F000h's handlers, to be read; nothing runs them.

### Real-mode interrupts

0300h reads the structure, saves the program's registers and ES, DS, FS
and GS, loads the structure's, with each segment register's base 16
times its value, and calls DOS's or the BIOS's real-mode entry
(`realInterrupt`), which take offsets and counts as 16 bits. The
results go back in the structure: the eight registers, the flags, and
the segment registers. Interrupt 2Fh, and any vector neither has, is as
an IRET.

### Callbacks

A callback is an address in the BIOS's segment, F000:1000h and on, 16
bytes apart *(guessed)*; nothing in memory is there, as no real-mode code
runs to reach it. Each call made through one is kept until its
procedure's `IRETD` reaches the host: the program as it was, the
structure, and what to do with real mode's registers after. Real mode's
stack, when the call brings none, is the host's at F000:2000h-3000h,
below any call still under way; the far return pushed on it is
F000:0FF0h *(guessed)*. DS for the procedure is one selector of the
host's, made at the first call, its base moved to each call's stack.
The program's end frees its callbacks, as its other allocations.

## Sources and checks

- **Where the facts come from:** the DPMI Committee's *DOS Protected
  Mode Interface (DPMI) Specification*, version 0.9 and 1.0, through
  [DJ Delorie's transcription of 1.0](http://www.delorie.com/djgpp/doc/dpmi/)
  (its functions are marked by the version they came in): the functions'
  registers, the 0300h structure, the 0500h buffer, the exception frame
  and defaults, the descriptors' access bytes, the 16 descriptors 000Dh
  gives; the error codes from 1.0, which 0.9 hosts give too. The
  descriptors' format and far transfers from Intel's Software
  Developer's Manual.
- **Confidence:** published, but for taking hardware interrupts on the
  host's stack, a page fault for memory past the host's and pages for
  linear memory *(inferred)*, calling the program as a hardware
  interrupt's handler would, on the host's stack with IF clear
  *(inferred)*, and the exception's number in the error code, real
  mode's vectors at F000h and the room left below a handler's frame
  *(guessed)*.

`common.unit.dpmi` checks it with x86 code on the processor, on the
board, calling it as a program does:

- **Far transfers**: `CALL FAR` by pointer and through memory, `RETF 4`,
  `JMP FAR`, a selector refused, on all three of the processor's paths.
- **Descriptors**: allocating, the increment, base, limit (and one past
  1 MB not in pages refused), access bytes (a DPL of 2 refused), the 8
  bytes round trip, an alias, a real segment's selector reused, 000Dh,
  freeing; a program loading one into ES and reading through it, and
  its base moved by 0007h while it's loaded.
- **Memory**: DOS blocks, resizing in place and refused, the largest
  given, freeing twice; linear blocks page aligned, one moved with its
  contents when it grows, its old handle gone, too much and none
  refused; 0500h's fields; 0600h, 0604h, 0800h.
- **Vectors**: a handler of interrupt 21h counting and chaining to the
  host's, through which DOS's version, an error's CF and 35h come back;
  25h setting vector 60h, whose handler the program calls; 0200h and
  0201h; a bad selector refused. On all three paths.
- **The timer**: the BIOS's ticks from the start time, 18 in a second;
  a handler of 1Ch called 18 times, on the host's stack, the program's
  stack as it was after; a handler of IRQ 0 chaining to the BIOS's, the
  ticks counted and every interrupt acknowledged.
- **Nested interrupts**: IRQ 0's handler pushes a mark on the host's
  stack, moves to its own, sends the EOI and waits with IF set; the
  next tick's handler, which pushes too, runs 4K below the first's
  frame, and the mark is still there when the first moves back and
  pops it. On two of the paths.
- **Exceptions**: a divide error to a handler on the host's stack,
  which moves EIP past the `DIV` and returns with `RETF`; a page fault's
  error code for a write; no handler ending the run; a handler chaining
  to the host's default ending the program with the exception. On all
  three paths.
- **Real-mode interrupts**: DOS's version; opening, reading into DOS
  memory and closing a file, the upper halves of DX and CX not
  real mode's; an error's CF; the BIOS's clock and date; no key and no
  wait; the program's registers and segments as they were.
- **The host**: 0400h, the virtual interrupts, 2Fh's 1686h, unsupported
  functions reported, an interrupt nothing has.
- **Callbacks**: a program allocating one, calling it with 0301h and
  freeing it, then freeing it again refused (8024h); its procedure
  taking real mode's far return from DS:ESI, with IF clear, real mode's
  AX back in 0301h's structure and its CS:IP left as it was, the
  program's registers kept. On all three paths.
- **Callback interrupts**: real mode's vector 60h set to one, whose
  procedure chains to interrupt 21h's default handler with AH 30h: an
  `INT 60h` in protected mode reflected to it, and 0300h's, each with
  DOS's version back.
- **A driver's call**: refused with IF clear, for an address that isn't
  a callback, and while another is under way; the procedure called with
  the driver's registers, the program going on where it was.

Fable's own program runs on it through [the DOS machine](machine.md),
its timer, keyboard, mouse and sound card's interrupts among them.

## Used by

[The DOS machine](machine.md), which `common.unit.dos_machine` checks
calling the program's mouse handler with, and through it
[the `dos` engine](../../engines/dos/README.md).
