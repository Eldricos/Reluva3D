# EMS 4.0

## What it is

An expanded memory manager, as EMM386 or a memory board's driver is to
DOS, in `src/emulation/dos/ems.cpp` (`dos::Ems`). A real-mode program
asks it for 16K pages and maps them into a 64K frame below 1 MB, four
at a time, on interrupt 67h. It's part of item D24 of the
[expansion plan](../../expansion-plan.md#d-dos-games), on
[the real-mode machine](real-machine.md), which has it only when asked
(`emsKiB`, `dos-real-run -ems KiB`).

## What Reluva supports

All *(published)*, as LIM EMS 4.0 gives them, AH the status after each:

- **Finding it**: interrupt 67h's vector's segment holds a device
  header whose name, at offset 0Ah, is `EMMXXXX0`, as programs look
  for it.
- **The basics** (40h-4Ch): the status, the frame's segment (E000h),
  the free and total pages, allocating and mapping (FFFFh unmapping a
  page), freeing, the version 4.0, saving and restoring a handle's map,
  and the handles and their pages.
- **Maps** (4Dh-50h): every handle's pages; the whole map to and from a
  buffer, with its size; part of it by the pages' segments; and several
  pages mapped at once, by number or segment.
- **Handles** (51h-54h): grown or shrunk, their attribute (volatile,
  the only kind), their names, read, set and searched, and how many
  there may be (255, with the system's handle 0).
- **Moving and exchanging** (57h): between conventional and expanded
  memory either way, across pages, overlapping moves done and reported
  (92h), and the specification's errors (93h-98h, A2h).
- **The frame and the hardware** (58h, 59h): its four pages and their
  segments, 16K raw pages with no alternate register sets, and 5Ah's
  pages, standard or raw, which are the same here.
- **5Ch** (ready for a warm boot) answers at once; **5Dh**, the
  operating system's own, is denied (A4h).

## What it leaves out

- **Jumping and calling with a new map** (55h, 56h) and **alternate
  map register sets** (5Bh): reported (`onUnsupported`), with 84h.
- **Opening `EMMXXXX0` as a file**: DOS's open of the device fails, so a
  program that looks for the manager that way doesn't find it.
- **Non-volatile handles**: 52h's 01h refuses them, 91h.
- **A frame elsewhere** or more than four pages: the frame is always
  E000h-EFFFh.

## How it works

The pages are the manager's own memory, apart from the processor's. The
frame is real memory: mapping a page copies the one there back to its
page and the new one in, so the program reads and writes the frame as
memory. Anything that reads pages (a move, a saved map) first copies
the frame back, and after a move the frame is copied in again, so it
shows what was moved.

The vector's code is a `PUSHF` and far call to a native, then `IRET`,
at 00C0:0020h, after the device header at 00C0:0000h.

## Sources and checks

- **Where the facts come from:** the *Lotus/Intel/Microsoft Expanded
  Memory Specification, version 4.0* (1987): the functions, their
  registers and statuses, the structures of 4Fh, 50h and 57h, finding
  the manager by its device's name; and
  [Ralf Brown's interrupt list](https://www.ctyme.com/intr/int-67.htm).
- **Confidence:** published for every function. No program here uses
  EMS yet: Companions of Xanth runs the same with it as without and
  never calls it.

`common.unit.ems` checks it with interrupt 67h as a program calls it:

- **Pages**: 40h-42h and 46h, allocating and its errors, mapping with
  what the program wrote kept and the same page twice in the frame, the
  map's errors, 47h and 48h, 4Eh to a buffer and back, 50h by segment,
  4Bh-4Dh, growing with 51h, and freeing.
- **Moves and names**: a move across a page's end, an exchange with the
  frame showing it, an overlapping move and exchange, and the errors;
  a handle's name set, found, taken already, and read; 54h's 02h,
  58h's segments, 59h's 01h, 5Dh's denial and 5Bh reported.

`common.unit.xms`'s "found" case finds it as programs do.

## Used by

[The real-mode machine](real-machine.md).
