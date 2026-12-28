# XMS 3.0

## What it is

An extended memory driver, as HIMEM.SYS is to DOS, in
`src/emulation/dos/xms.cpp` (`dos::Xms`). A real-mode program reaches
the memory past 1 MB through it: blocks of extended memory by handle,
copied to and from conventional memory; the high memory area; and
address line 20. It's part of item D24 of the
[expansion plan](../../expansion-plan.md#d-dos-games), on
[the real-mode machine](real-machine.md), which has it only when asked
(`xmsKiB`, `dos-real-run -xms KiB`).

## What Reluva supports

All *(published)*, as the XMS 3.0 specification gives them:

- **Finding it**: 2Fh's 4300h gives AL 80h; 4310h gives the entry in
  ES:BX. The entry starts with a short jump and three NOPs, so a
  program that hooks the driver can patch it.
- **The version** (00h): 3.00, the driver's own 3.95, and a high memory
  area.
- **The high memory area** (01h, 02h): one program's at a time.
- **Address line 20** (03h-07h): on globally, or counted locally, and
  off only once neither holds it; 07h says what the keyboard controller
  has it at. The driver writes the 8042's output port for it, as HIMEM
  does on an AT.
- **Blocks** (08h-0Fh, with 3.0's 88h, 89h, 8Eh and 8Fh for more than
  64 MB): the free memory and the largest free block, allocating (first
  fit) and freeing, moving to, from and between blocks and conventional
  memory (a handle of 0 is a segment and offset), locking a block for
  its physical address, its information, and growing it in place or
  moving it, its contents with it. The errors are the specification's
  (A0h-ACh).
- **Upper memory** (10h-12h): none, B1h and B2h.
- **Handles**: 64 *(guessed)*; HIMEM's own default is 32, and a program
  that wants more would take them from its command line.
- **15h's 88h** gives 0 with the driver there, as with HIMEM, which
  takes all the extended memory; the CMOS still has the total.

The BIOS's own move, 15h's 87h, works with or without the driver: the
table at ES:SI, its third and fourth descriptors' bases the source and
destination, CX words, at most 64K.

## What it leaves out

- **Upper memory blocks**: no UMBs, so no `DOS=UMB` and no loading
  high.
- **The driver's command line**: the number of handles, the A20
  method, and the minimum for the high memory area (`/HMAMIN`) are
  fixed.
- **Functions past 12h**: reported (`onUnsupported`), and AX 0 with BL
  80h, as a 2.0 driver gives a 3.0 function.

## How it works

The blocks are in the processor's own memory, from 110000h (past the
high memory area) on, so a locked block's address is where the
program's protected-mode code finds it, and the machine's card memory
moves up past them. The driver keeps each block's place and size; a
move is a copy in that memory.

The entry is a far call to a native at 00C0:0030h, in DOS's own memory.

## Sources and checks

- **Where the facts come from:** the *eXtended Memory Specification
  (XMS), version 3.0* (Microsoft, Lotus, Intel and AST, 1991): the
  functions, their registers and errors, the entry's hook; IBM's *AT
  Technical Reference* for 15h's 87h and the 8042's output port; and
  [Ralf Brown's interrupt list](https://www.ctyme.com/intr/int-2f.htm)
  for 2Fh's 43h.
- **Confidence:** published for every function, guessed for the number
  of handles. No program here uses XMS yet: Companions of Xanth runs the
  same with it as without and never calls it.

`common.unit.xms` checks it with code the processor runs, calling the
entry 2Fh gives:

- **Found**: a program that looks for XMS and EMS as programs do, with
  each, both and neither.
- **The high memory area and A20**: 01h twice, 02h twice; FFFF:0010h
  wrapping to 0 till 03h, then not; 05h counted, 06h's 94h while it's
  still on, and 82h with nothing to undo.
- **Blocks**: 08h's and 88h's free memory, 09h, 0Eh, a move there and
  back, the move's errors, 0Ch's address holding what was moved, a
  locked block not freed nor grown, 0Dh's AAh, growing past a second
  block moving its bytes, 8Fh and 8Eh's 32-bit sizes, and out of memory.
- **Its limits**: no upper memory, 64 handles then A1h, an unknown
  function reported, 15h's 88h at 0, and 15h's 87h.

## Used by

[The real-mode machine](real-machine.md), and its [DPMI host](dpmi16.md)'s
memory past 1 MB.
