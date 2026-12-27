# DJGPP programs

## What it is

How [the DOS machine](machine.md) runs a DJGPP v2 program: a
[COFF image](../coff.md) that DJGPP's go32 stub would load under a DPMI
host such as CWSDPMI. As for DOS/4GW, neither the stub nor the host's
program is run: the machine is them, and leaves the program as the
stub would. In `Machine::startCoff` (`src/emulation/dos/machine.cpp`).
It's item D18 of the [expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **The program's memory**: one block of the host's linear memory, as
  large as its sections and a page more, each section at its address
  from the block's base, the bss zeroed. CS (code) and DS, ES, SS and
  GS (data) are selectors over the block, so its addresses start at 0;
  EIP the entry point, ESP the block's end *(guessed)*: the start-up
  takes a stack of its own by `sbrk` before it calls anything.
- **The stub's information**, in DOS memory, FS over it: the 54h bytes
  as the file's stub has them, or, with no stub, stubedit's defaults (a
  256 KB stack, a 16 KB transfer buffer) *(guessed)*, and the fields the
  stub fills at its start *(from the code)*:

  | Offset | Size | What |
  |---|---|---|
  | 00h | 16 | "go32stub, v 2.0x" |
  | 10h | 4 | The block's size: 54h |
  | 14h | 4 | The least stack (stubedit's minstack) |
  | 18h | 4 | The memory block's handle, for 0503h and 0502h |
  | 1Ch | 4 | The block's size |
  | 20h | 2 | The transfer buffer's size (stubedit's bufsize, 2 KB to 63 KB) |
  | 22h | 2 | A data selector over the transfer buffer |
  | 24h | 2 | The transfer buffer's segment |
  | 26h | 2 | The PSP's selector |
  | 28h | 2 | A 16-bit code selector over the transfer buffer |
  | 2Ah | 2 | The environment's size, its strings and the program's path |
  | 2Ch | 8 | The program to run's base name (stubedit's runfile) |
  | 34h | 16 | argv[0] (stubedit's argv0) |
  | 44h | 16 | The DPMI host's program (stubedit's dpmi) |

- **The PSP and environment**, as for any program the machine starts:
  the command tail at 80h, the environment's selector at 2Ch.
- **Its exit**: DJGPP's last instructions free its selectors and its
  block and end with 4Ch from 16-bit code it copies to the transfer
  buffer and runs there, on a stack there: 16-bit protected-mode code,
  which the processor runs one instruction at a time
  ([the processor](../x86/cpu.md)).
- **What its library asks of DOS**: the true version (3306h) and
  TRUENAME (60h) from [the file layer](files.md); and the list of lists
  (52h), whose system file table the machine makes up from the files
  open as it's asked, for `fstat`, which reads an open file's size and
  time there ([the machine](machine.md)).

Not supported:

- **Real-mode callbacks** (DPMI's 0303h and 0304h): DJGPP's library asks
  for them for its own handlers of real mode's interrupts (Ctrl+Break,
  the mouse's callback); they fail, and it goes on without (item D26).
- **DPMI 1.0's 0507h and 0E01h**: setting the first page not present,
  for null pointers to fault, and the coprocessor's emulation; they
  fail, and DJGPP goes on: null pointers don't fault.
- **Running DJGPP programs as children** (EXEC), and its `!proxy` for
  long command lines.
- **Speed**: the program's segments have a base other than 0, so every
  instruction is interpreted, not run from the processor's cache.
- **Its own stub's work**: a stub that does more than load the image
  (an unstubbed program run through `go32-v2.exe`, a custom loader).

## Sources and checks

- **Where the facts come from:** DJGPP's documentation:
  [stubedit's](https://www.delorie.com/djgpp/doc/utils/utils_15.html)
  fields and their sizes, [the FAQ](https://www.delorie.com/djgpp/v2faq/faq15_8.html)'s
  16 KB transfer buffer, and the libc reference's
  [`_crt0_startup_flags`](https://www.delorie.com/djgpp/doc/libc/libc_124.html)
  and [`_go32_info_block`](https://www.delorie.com/djgpp/doc/libc/libc_451.html);
  the start-up's reads of the information block, its use of the
  selectors at 22h and 28h, and its exit, from the start-up code in
  Quake's shareware `QUAKE.EXE` (version 1.06), disassembled; DOS's
  list of lists, system file table, job file table, 3306h and 60h from
  [Ralf Brown's interrupt list](https://www.ctyme.com/intr/rb-2983.htm).
- **Confidence:** published for the information block's fields before
  18h and after 2Ah, with stubedit's sizes; its fields at 18h to 2Ah
  *(from the code)*; the stack at the block's end and a stubless
  program's defaults *(guessed)*.

`common.unit.dos_machine` checks it with programs built in the test:

- **"djgpp program"**: a stubbed program's data at its addresses from the
  block's base; the PSP's tail and the environment's size read from the
  information block; and its exit as DJGPP's is, 16-bit code copied to
  the transfer buffer and far-jumped to, with 16-bit operands,
  addresses, pushes and a near call, ending with its code; a program
  neither LE nor COFF refused.
- **"file table"**: 52h's list of lists, the system file table's entry
  for an open file (its size, its name, not a device) and the PSP's
  job file table leading to it.

Quake's shareware release (1.06) runs headless: its console, its pak
file found, a Sound Blaster 16 found and heard, and its first demo
played in 320 by 200. It isn't a listed game, and its files aren't part
of Reluva.

## Used by

[The DOS machine](machine.md), and through it the
[`dos` engine](../../engines/dos/README.md) and `reluva-tool dos-run`.
