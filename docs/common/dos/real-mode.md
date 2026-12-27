# DOS for real-mode programs

## What it is

DOS's kernel for real-mode programs on the
[16-bit processor's real mode](../x86/cpu16.md#real-mode), in
`src/emulation/dos/kernel.cpp` (`dos::Kernel`) and
`src/emulation/dos/real_program.cpp` (`dos::readRealProgram`). It loads
MZ and COM programs and keeps what is real mode's own: memory in DOS's
chain of memory control blocks, programs' PSPs and environments,
children and overlays, a program's end, and the vector table. The rest
of interrupt 21h, the files, the console and the clock, is
[the 32-bit machine's](files.md), shared through `dos::Caller`. It's
item D22 of the [expansion plan](../../expansion-plan.md#d-dos-games);
the machine it goes in, with the BIOS, is D23's.

## What Reluva supports

### Loading

- **COM files** *(published)*: of at most FF00h bytes, at the PSP's
  100h; CS, DS, ES and SS the PSP, IP 100h, SP FFFEh (or the block's
  top) with a 0 there, so that `RET` reaches the PSP's `INT 20h`.
- **MZ programs** *(published)*: the header's size of its image (its
  last page's bytes, 0 a whole page), the image a paragraph past the
  PSP, each relocation's segment word plus the load segment, SS:SP and
  CS:IP from the header; DS and ES the PSP. The block is the largest
  free one, cut to the image and the header's most paragraphs
  (FFFFh, all of it); too little for its least is error 8.
- **The environment** *(published)*: its own block before the PSP's,
  the strings, an empty one, a count of 1 and the program's whole path.
- **The PSP** *(published)*: `INT 20h` at 0, the segment after its
  memory at 2, the end's address and the handlers for 23h and 24h at
  0Ah, 0Eh and 12h, the parent's PSP at 16h (the first program's its
  own, as COMMAND.COM's is), the 20 handles at 18h (CON, CON, CON, AUX,
  PRN), the environment at 2Ch, the handles' count and address at 32h,
  the DOS version at 40h, `INT 21h` and `RETF` at 50h, the two FCBs
  from the command tail's first two words at 5Ch and 6Ch, and the tail
  at 80h. The disk transfer area is the PSP's 80h.
- **The blocks' names**: each of a program's blocks carries its name,
  as DOS 4 on writes it, for `MEM` and the like.

### Memory

- **Memory control blocks** *(published)*: 'M', or 'Z' for the last;
  the owner's PSP, 0 when free; the size in paragraphs; from 100h to
  640K by default. Programs that walk the chain find it as DOS's.
- **48h, 49h and 4Ah**: the first block that fits, cut to size; a
  freed block joined to the free ones after it at the next allocation
  or growth; on failure, error 8 with BX the largest block, or the most
  the block could be. A block that isn't one is error 9; a broken
  chain is error 7 to 4Ah, and to 48h no room, error 8 *(from the code)*.
- **58h**: the strategy kept but every allocation the first fit; no
  upper memory to link.

### Programs

- **4B00h, a child** *(published)*: its program read and loaded as the
  first was, its environment the block's segment or a copy of its
  parent's, its tail from the block. The parent's SS:SP is kept in its
  PSP at 2Eh, and the child starts with DS and ES its PSP.
- **4B03h, an overlay**: a COM file's bytes whole, or an MZ's image
  relocated by the block's factor, at the block's segment, with no PSP.
- **Ending** (00h, 4Ch, `INT 20h`): a child's blocks freed and the
  files it opened closed; its handlers for 22h to 24h put back from its
  PSP; its parent back on its stack, going on at the child's end
  address (PSP 0Ah) with CF clear; 4Dh gives the code. The first
  program's end ends the run: the processor yields, then halts.
- **Staying resident** (31h, `INT 27h`): the PSP's block cut to DX
  paragraphs (27h: DX bytes), at least 6, its other blocks and files
  kept; 4Dh's AH is 3.
- **50h, 51h, 62h**: the PSP set and read.
- **25h and 35h**: the vector table at 0 written and read.

### Interrupts

DOS's handlers are native ones in the vector table, so a program's own
handler can chain to them: 20h, 21h, 27h, 28h (idle), 2Fh (nothing
resident answers, AX as it was), 22h, 23h (Ctrl+Break, ignored) and 24h
(a critical error fails the call, AL 3).

## What it leaves out

- **The BIOS and the machine**: video, the keyboard, the timer and the
  other devices come with D23. Interrupt 21h's keyboard input (01h,
  07h, 08h, 0Ah) waits for them.
- **FCBs' file functions** (0Fh to 28h): reported, error 1. The PSP's
  FCBs are filled, nothing reads through them.
- **Each program's own handles**: the files are one table, the
  32-bit machine's; a child's are closed at its end by what it opened,
  and the PSP's handle table isn't read.
- **4B01h** (loading without running, for debuggers), 26h and 55h (a
  PSP made by hand), 29h (a name parsed to an FCB), 52h's list of lists
  in real mode, and `CALL 5`, CP/M's entry at the PSP's 5: none.
- **Upper and high memory**, EMS and XMS: D24.
- **Programs loaded high** (an MZ whose most and least paragraphs are
  0): loaded low.
- **A PSP's previous PSP** (38h) is FFFFFFFFh, as for no SHARE.

## How it works

`Kernel::start` puts DOS's handlers in the vector table and makes one
free block from `firstBlock` to `memoryTop`, with a few bytes at
`dataSegment` (`CLI`, `HLT`) where the first program's end leaves the
processor. A function of 21h that is the kernel's is served on the
16-bit processor; the others go to `Interrupt21::serve` with the
processor as a `Caller`, with real mode's 16-bit offsets and counts.

EXEC and a child's end change stacks inside DOS's handler: EXEC puts a
frame on the child's new stack, its start and IF set, for the handler's
return to take; the end puts the parent's stack back, as it was at its
EXEC, with its frame's return address the child's end address.

## Sources and checks

- **Loading, the PSP, the environment, memory's blocks and EXEC**:
  Microsoft's *MS-DOS Programmer's Reference* (version 5) and Ralf
  Brown's Interrupt List: INT 21h's functions 25h, 31h, 35h, 48h to
  4Dh, 50h, 51h, 58h and 62h, its tables of the PSP and of a memory
  control block, and the MZ header's.
- **Confidence:** published, but for what's marked *(from the code)*,
  and seen with real programs, not traced: on the kernel alone, with
  every other interrupt answered by nothing,
  - CWSDPMI 0.90+, Quake's, prints its banner and ends;
  - Need for Speed II SE's `PROPANEL.EXE`, packed with PKLITE and a
    PKZIP self-extractor, unpacks itself and inflates its thirteen
    files;
  - Companions of Xanth's `XANTH.EXE` loads, runs, and stops at the
    video BIOS, which isn't there (D23);
  - Quake's `PDIPX.COM` looks for its packet driver and says it isn't
    there.

`common.unit.real_dos` checks it with hand-encoded programs:

- **COM**: its registers, its PSP's fields, both FCBs, its environment,
  the blocks and their name, what it writes, its end code, and halting
  after; and a program of one `RET`.
- **MZ**: its image relocated, its stack and start, its block cut to
  its most.
- **Memory**: shrinking, a block after the program's, too much asked
  for and the largest given, a block freed and joined again, and one
  grown too far.
- **EXEC**: a child with its tail and its parent's environment, its
  file closed at its end, 4Dh's code, and one kept resident with its
  blocks.
- **Vectors**: a program's handler for 21h over DOS's, chaining to it,
  and DOS's put back, its byte `IRET`.
- **Overlays**: a file's bytes, and an MZ relocated by the factor.
- **Errors**: a child that isn't there, 4B01h reported, and a program
  too big, or not there, given back its environment.

`common.unit.dos_files` and the DOS machine's tests check the shared
part of interrupt 21h, as before.

## Used by

Nothing yet: the real-mode machine (D23) will run it.
