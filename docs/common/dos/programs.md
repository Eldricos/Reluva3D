# Child programs and crash reports

## What it is

What happens around a DOS program's own code: a program that runs
another (interrupt 21h's EXEC, 4B00h) and waits for it, as a game's
menu starts the game, or a setup program its sound test; and what's
kept when a program ends with an exception it has no handler for, a
report of where it was, for a person to send. In
[the DOS machine](machine.md) (`src/emulation/dos/machine.cpp`), with
EXEC's block read by interrupt 21h
([the file layer](files.md), `src/emulation/dos/interrupt21.cpp`) and
each program's part of [the DPMI host](dpmi.md). It's item D16 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **EXEC (4B00h)** from protected mode, as DOS/4GW takes it: DS:EDX the
  program's name, ES:EBX a block with the environment's selector (0, the
  caller's environment) and the command tail's 16:32 pointer, its
  offset first *(inferred)*: DOS/4GW's guide says the block holds 16:32
  pointers, not where. From real mode (DPMI's 0300h), DOS's own block:
  a segment and a 16:16 pointer *(published)*.
- **The child**: an LE or LX program, bound or stubbed, loaded in the
  host's linear memory, with an environment and PSP of its own in DOS
  memory, started as the first program is (its PSP in ES, its
  environment, its path, its tail), in its own folder. Or `DOS4GW.EXE`
  itself, with the program and its arguments in its tail, which is how
  DOS/4GW runs a program that isn't bound *(published)*: the program
  is the tail's first word, `.EXE` added if it has no extension.
- **The parent waits**: it goes on from its EXEC when the child ends,
  with CF clear, AX 0 and every other register as it was, as DOS/4GW
  has only spawn's wait *(published)*. A child may run its own children.
- **The child's end** (4Ch or 00h): what the host gave it freed (its
  linear memory, its DOS memory, its descriptors), the vectors and
  exception handlers it set put back, the files it left open closed,
  and the parent's DTA and folder back, as a DPMI host ends a client.
  4Dh then gives AH 0 and AL the child's code, once *(published)*.
- **A child an exception ends**: one it has no handler for, or one its
  handler gives back to the host's default (0202h's), ends the child
  and not the run; the parent goes on, and 4Dh gives 00FFh
  *(guessed)*.
- **The errors**: 2 for a program not found, 8 for no room, 11 for one
  that isn't an LE program or has no start *(published)*.
- **BOUND** (62h) in 32-bit code: exception 5 when the index is outside
  its bounds, to a handler set by 0203h like any other, and to Windows
  programs as `EXCEPTION_ARRAY_BOUNDS_EXCEEDED`.
- **A crash report** (`Machine::crashReport()`): when an exception ends
  a program, the program (and the programs that ran it), the exception's
  number and name and what the processor said, CS:EIP and the object of
  the program it's in with the offset there, the eight registers,
  EFLAGS and the segment registers, the 16 bytes of code at EIP, eight
  doublewords of the stack, and where each object was loaded. For the
  host's default, the frame's CS:EIP, ESP and SS. The `dos` engine
  when an exception stops the game, keeps its report in the game's saves
  as `crash.txt` and says so; `reluva-tool dos-run` prints it.

Not supported:

- **Real-mode children**: an MZ program of 16-bit code, or a .COM one,
  is error 11. They're phase 5's.
- **EXEC's other kinds**: loading without running (01h) and overlays
  (03h) are error 1, invalid function, and reported.
- **Running a child without waiting**, or one that stays resident
  (31h): a resident child's end is taken as 4Ch's.
- **A child's own extender**: it shares the parent's host, its
  selectors and its flat segments, where under DOS/4GW each program
  has a client of its own.
- **The child's FCBs** in the block, and its environment past 32 KB.

## How it works

EXEC loads the child first: if it can't be read, isn't an LE program
or doesn't fit, the parent gets the error at once and nothing's
changed. Then the host's state is kept (`Dpmi::client()`: the vectors,
the exception handlers, the blocks and descriptors in use), the child's
memory taken, and its objects placed and fixed up there.

The child doesn't start inside DOS's handler. A handler of the
program's that chained to DOS's has DOS's results written to its frame
after DOS returns, so EXEC ends the processor's run there
(`Cpu::yield`), and the machine starts the child between runs, keeping
the parent's registers, segment bases, EIP and flags as they are then:
past its INT 21h, or in the host's handler about to return to its own.
A child's 4Ch ends the same way, so the parent comes back after DOS's
handler has finished with the child.

An exception that ends the child comes from the processor's fault or the
host's default handler, outside any of DOS's, so the parent comes back
at once. Either way the report is written first, from the machine's
state then.

## Sources and checks

- **Where the facts come from:** EXEC's block, its errors and 4Dh's
  result from [Ralf Brown's interrupt list](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2939.htm);
  the *DOS/4GW Programmer's Guide* in
  [Open Watcom's documentation](https://open-watcom.github.io/open-watcom-1.9/pguide.html)
  for EXEC's block of 16:32 pointers, only spawn's wait, and running
  `DOS4GW.EXE` with an unbound program; the DPMI 0.9 specification for
  a client's end; Intel's manuals for BOUND and the exceptions' names;
  Microsoft's documentation for `EXCEPTION_ARRAY_BOUNDS_EXCEEDED`.
- **Confidence:** published, but for the protected-mode block's layout
  *(inferred)* and 4Dh's 00FFh for a child an exception ended
  *(guessed)*. The report's form is Reluva's own. Not checked with a
  game: none supported runs another program.

`common.unit.dos_machine` checks it with programs built in the test:

- **"child programs"**: a parent runs a child by its name and through
  `DOS4GW.EXE` with the child in its tail; the child counts its runs,
  reads its tail's length from its PSP, hooks a vector, takes memory
  and leaves a file open; the parent goes on with CF clear, 4Dh gives
  7 each time and 0 when read again, and the vector, the memory and the
  files are as they were.
- **"child crash"**: a program that isn't there is error 2; a child
  that reads past the memory ends with exception 0Eh and its parent goes
  on, 4Dh giving 00FFh; the report names both programs, the exception,
  object 1's offset and the code.
- **"bound"**: an index within its bounds goes on, one past them is
  exception 5, which ends the run with its report.

## Used by

[The DOS machine](machine.md), and through it the
[`dos` engine](../../engines/dos/README.md) and `reluva-tool dos-run`.
