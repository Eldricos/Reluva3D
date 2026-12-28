# DOS's files and interrupt 21h

## What it is

DOS's services as a program calls them, in `src/emulation/dos/`. The
file layer (`files.cpp`, `dos::Files`) is DOS's files without
registers: paths made whole from the current drive and folder, handles
to open files, a folder's listing and DOS's error codes, all on the
host's files through the `mapPath` the engine gives. Interrupt 21h for
a 32-bit program (`interrupt21.cpp`, `dos::Interrupt21`) is on it, and
so are [Win16](../x86/win16.md)'s `_lopen` and its interrupt 21h for
16-bit programs. Interrupt 21h's functions reach the program's
registers through `dos::Caller`, so [DOS for real-mode
programs](real-mode.md) shares them on the 16-bit processor. They're the first half of item D5 of the
[expansion plan](../../expansion-plan.md#d-dos-games), for DOS programs
on the [32-bit processor](../x86/cpu.md#dos-programs).

## What Reluva supports

- **Paths**: made whole and in capitals from the current drive and
  folder, `/` taken as `\`, `.` and `..` worked out (never above the
  top), another drive's current folder its top one; the current folder
  changed only to one that's there.
- **Handles** from 5 (0 to 4 are the standard devices) to 254: open to
  read, write or both; make anew, or only if not there; close, read,
  write, move the position from the start, here or the end; a write of
  nothing cutting or lengthening the file to the position; a second
  handle to the same file and position, or one at a given number; a
  file's time and date, read and set.
- **NUL**, the device, in any folder and with any extension, as DOS's
  device names are *(published)*: opened or made, it reads nothing and
  takes every write, on the host's own null device, so no file is
  made; IOCTL 00h gives it as a device, NUL (8084h); its attributes are
  read as there. A Borland C++ program's start-up writes to it, and the
  MechWarrior 2 demo's installer would otherwise leave a file named
  NUL in the game's folder. The other devices' names (CON, AUX, PRN,
  COM1 and the like) are files.
- **Files and folders**: delete, rename (also to another folder), make
  and remove a folder (not the current one, nor one with anything in
  it), and the attributes: read only from the host's permissions,
  archive for every file, folder.
- **A folder's listing** by a pattern with DOS's wildcards, matched as
  DOS matches 8.3 names: name and extension apart, `?` any character or
  none at the end, `*` filling the rest of its part with `?`, and a
  pattern with no extension matching only names with none
  *(inferred)*. Only 8.3 names are listed; folders only if asked; `.`
  and `..` first in a folder but the top one, for a pattern of all
  wildcards. One of the program's folders may be several of the host's
  (`listedFolders`), the first's name winning.
- **Interrupt 21h** for a 32-bit program, its pointers DS:EDX, DS:ESI
  and ES:EDI and its counts ECX's 32 bits, as DOS/4GW's extended
  functions take them:

  | Functions | What they do |
  |---|---|
  | 00h, 4Ch | End the program: its exit code, the files closed, the processor's run yielding; a child's, its parent on ([child programs](programs.md)) |
  | 02h, 06h, 09h | The console's output |
  | 01h, 06h-08h, 0Bh, 0Ch | The console's input, the BIOS's key buffer read as interrupt 16h's 00h reads it (the machine's `key`): an extended key a 0 and then its scan code; 01h echoes its character; 06h with DL FFh and 0Bh don't wait; 01h, 07h and 08h wait for a key by going back to their INT, interrupts on, where the caller can (the 32-bit machine's program); 0Ch empties the buffer, then runs AL's input function |
  | 0Dh, 68h | Write the disk buffers: they always are |
  | 0Eh, 19h | The current drive; 26 drives |
  | 1Ah, 2Fh | The disk transfer area, for 4Eh and 4Fh |
  | 1Ch | A drive's allocation, as 36h has it: 32 sectors a cluster, 512 bytes each; AL FFh for no drive; DS:BX's media byte not given |
  | 25h, 35h | An interrupt's handler: kept, and set as the processor's gate |
  | 2Ah-2Dh | The date and time, from the machine's clock; 2Ch's hundredths from the BIOS's ticks, where the machine gives them (`hundredths`); setting them changes nothing |
  | 30h | The version, DOS 5.0 |
  | 33h | Ctrl+Break checking (off), the boot drive (C), and the true version (06h): 5.0, no flags |
  | 36h | A drive's free space: 512 MB of 1 GB |
  | 37h | The switch character: 00h gives '/', 01h's setting it is taken and kept to none, as DOS 5 does *(published)* |
  | 38h | The country's conventions, the United States': its 34 bytes, code 1; setting one isn't supported |
  | 39h-3Bh, 47h | Make, remove and change folders; the current one |
  | 3Ch, 3Dh, 5Bh, 6Ch | Make and open files |
  | 3Eh-42h, 45h, 46h | Close, read, write, delete, move the position, duplicate handles |
  | 43h | A file's attributes; setting them changes nothing |
  | 44h | IOCTL 00h, 01h, 08h, 09h and 0Eh: what a handle is; a drive, as the machine says it is (`driveKind`): a hard disc, not removable nor on a network; a CD, removable, and remote (09h's DX bit 12), as MSCDEX's drives are; each its only letter (0Eh's AL 0); none, error 15 |
  | 4Bh | EXEC (00h): a child program run, as the machine does it ([child programs](programs.md)) |
  | 4Dh | The last child's end and code, once |
  | 4Eh, 4Fh | A search through the DTA |
  | 56h, 57h | Rename; a file's time and date |
  | 59h | The last error |
  | 60h | TRUENAME: a path made whole, in capitals |

  Reading handles 0 to 4 gives nothing; writing 1 and 2 is the
  console's output, which the machine shows or keeps. Interrupt 2Fh
  answers nothing, as a machine with nothing resident on the multiplex.

Not supported:

- **Functions not in the table**, and 43h's and 57h's other
  subfunctions: they give error 1, invalid function, and are passed to
  the machine (`onUnsupported`) to name. Among them are the FCB
  functions, the memory functions (48h-4Ah), EXEC's other kinds (4Bh's
  01h and 03h) and 0Ah's line input.
- **Waiting on the 16-bit machine**: its DOS can't go back to the INT,
  so 01h, 07h and 08h with no key waiting give 0 at once.
- **Ctrl+C**: 01h and 08h don't look for it, and 0Bh doesn't either.
- **A saved machine** keeps no half-read extended key: one saved
  between a key's 0 and its scan code loses the scan code.
- **Sharing and locking**: 3Dh's sharing bits and 5Ch are not kept.
- **Attributes kept**: a made file's attributes in CX, and setting them,
  change nothing on the host; hidden and system files aren't listed
  apart.
- **A handler hooking interrupt 21h** by 25h, on its own: the gate is
  set, but the processor still takes INT 21h here first, so a program
  can't chain DOS through it, and 35h gives a vector never set as
  selector 0, offset 0. Under [the DPMI host](dpmi.md), 25h and 35h are
  its 0205h and 0204h, and a handler chains to DOS's own.
- **Real mode's vectors**: from real mode (DPMI's 0300h), 25h and 35h
  are refused; they're DPMI's 0201h and 0200h.

## How it works

`Files` keeps the current folder, whole and ending in a backslash
(`C:\GAME\`), and the open files by handle. A path is made whole, then
given to `mapPath` as the host's, with whether it's for writing, so the
engine can keep what a program writes apart from the game's files: a
folder's search then lists both, what the program wrote first, so it
finds the game's own files in a folder it has written to. A
path `mapPath` won't give is "file not found", or "access denied" to
make. A duplicated handle shares the host's file and so its position,
as DOS's handles to one system file table entry do. Each write is
flushed, so another handle to the file sees it, and a program that's
never closed its files has them written.

Results that can fail are DOS's error codes, negative; Win16's and the
32-bit interrupt's functions turn them into the carry flag and AX.

A search (4Eh) lists the folder at once into a search of its own, its
id kept in the DTA's first 21 bytes, which DOS keeps for itself
*(published)*; 4Fh reads the id back from the DTA and gives the next.
Each found file fills the DTA as DOS's does from 15h: its attribute,
time, date, size and name. At most 256 searches are kept, the oldest
dropped first, for programs that never finish one. A failed 4Eh is
"path not found" if the folder isn't there and "no more files" if it
is.

Times and dates are DOS's packed ones, in UTC: the hour, minute and
two-second count, and the year since 1980, month and day; before 1980,
1 January 1980.

From real mode (`realInterrupt`, which DPMI's 0300h calls), DS and ES
are real segments, their bases 16 times their values, and offsets and
counts are 16 bits, whatever the upper halves hold.

4Ch yields the processor's run (`Cpu::RunEnd::kYield`), so whoever runs
the machine sees the end after the instruction, with `exitCode()` set.

## Sources and checks

- **Where the facts come from:** the functions, their registers and
  their error codes from [Ralf Brown's interrupt list](https://www.ctyme.com/intr/int-21.htm);
  the extended (32-bit) registers from the *DOS/4GW Programmer's
  Guide* in Open Watcom's documentation (its interrupt 21h functions); the DTA's and the date
  and time's layout from Microsoft's *MS-DOS Programmer's Reference*.
- **Confidence:** published, NUL's information word too, but for a
  pattern with no extension
  matching only names with none *(inferred)*, from DOS's padded 8.3
  names, and 59h's class, action and locus, which are a file's whatever
  the error *(guessed)*.

`common.unit.dos_files` checks it:

- **Paths**: made whole, `..` above the top, another drive's top
  folder, changing folder and drive; DOS's pattern matching with `?`,
  `*` and no extension.
- **Handles**: making, writing (there on the host before it's closed),
  a duplicate sharing the position, reading at the end, cutting and
  lengthening by a write of nothing; the errors for a missing file and
  folder, a path not given, a folder opened, a bad access code, a file
  that's there for 5Bh, writing a file open to read; setting and reading
  a time and date; closing every file; attributes, rename, delete, and
  making and removing folders, the current one refused.
- **The listing**: by pattern and name, 8.3 names only, folders when
  asked, `.` and `..` but at the top, a missing folder empty.
- **A program**: x86 code making a file, writing it with ECX's count,
  moving to its start, reading it back, closing it, opening one that
  isn't there (CF and error 2), writing a `$` string and ending with
  exit code 7, the run yielding there; on all three of the processor's
  paths (one at a time, the cache's loop, native code).
- **The functions by their registers**: the version, date and time;
  changing folder and reading it back; a search through the DTA to its
  end, with nothing found and a missing folder; 6Ch's actions; IOCTL;
  42h's DX:AX; handle 1 as the console; 25h and 35h; an unsupported
  function's error and report; 59h; interrupt 2Fh and others.

`common.unit.dos_machine` checks it on drives with the writes kept
apart: "search after writes", a search finding the game's file and
folder after the program has made a file beside them; "nul", NUL
in a folder with an extension and bare, its attributes, its IOCTL word,
a write taken and a read of nothing, and no file named NUL anywhere;
and "console input", keys put in the BIOS's buffer read by 0Bh, 08h,
07h, 06h and 01h, an extended key in two reads with its E0h hidden, a
read with none waiting going back to its INT with interrupts on, and
0Ch emptying the buffer before its function.

Terra Nova's demo's setup (a DOS/4GW program) reads its menu's keys
with 08h; with them it saves its settings and the game reaches its
briefing *(seen, not traced)*.

Fable's game-files tests run on it through the DOS machine. Win16's
programs run on the file layer too, and Win16's tests and SimAnt's
game-files tests pass on it.

## Used by

- [Win16](../x86/win16.md): `_lopen` and its kind, and interrupt 21h for
  16-bit programs.
- [The DPMI host](dpmi.md): interrupt 21h from protected mode, and from
  real mode through 0300h.
- [The DOS machine](machine.md), its drives, and through it
  [the `dos` engine](../../engines/dos/README.md).
