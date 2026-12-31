# Windows for 16-bit programs

## What it is

`src/emulation/x86/win16.h` (`x86::Win16Process`): a Windows 3.1 task for
one 16-bit program, on [the 16-bit processor](cpu16.md) and with
[the loader](ne-loader.md), with stand-ins for the functions it calls: here,
`KERNEL` and DOS. [`USER` and `GDI`](win16-windows.md) and
[`MMSYSTEM`](win16-multimedia.md) have pages of their own, and
[win16-host.md](win16-host.md) is what runs a game on them for a player;
[the plan](../../win31-media.md#hosting-16-bit-programs) says what's to
come.

## What Reluva supports

- **Tasks and modules** (`win16.cpp`): the program segment prefix and
  environment (`GetDOSEnvironment`), `InitTask`, `LoadLibrary`,
  `GetModuleHandle`, `GetProcAddress`, `MakeProcInstance`, the version
  (3.10, on DOS 5.0) and the computer (`GetWinFlags`: a 386 in enhanced mode, with an x87),
  `Catch` and `Throw`, and `WIN87EM`'s start and end. `FreeLibrary` keeps
  the library. Only one task runs, so `WaitEvent` never waits.
- **Resources** (`win16_resources.cpp`): `FindResource`, `LoadResource`,
  `LockResource` and `FreeResource`, by number, by name, or by a number as
  a name (`#12`). One that's loaded twice is the same block until it's freed
  as often.
- **Memory** (`win16_memory.cpp`): the global and local heaps. A global
  block's handle is its first selector. A local heap grows its segment up
  to 64 KB.
- **Files** (`win16_files.cpp`): `_lopen` and its kind, and interrupt 21h's
  functions for files, folders, drives, interrupt vectors and ending the
  program, which `DOS3Call` gives too. DOS's search for files by a pattern
  is there, with several going on at once. Paths become this machine's through
  `mapPath`, which [the host](win16-host.md) gives; one of the program's
  folders may be several here, listed as one (`listedFolders`). Settings are
  read from and written to `WIN.INI`, or a file of the program's own, which
  is in Windows' folder if it's named without one.
- **Ports:** what's written to those of the DMA controller (0 to 0Fh) goes
  nowhere, as Windows runs that itself *(inferred)*.
- **Anything else** ends the run, named, when it's called:
  `KERNEL.103 isn't supported`, or `DOS function 73h`.

Differences from Windows:

- Movable blocks stay where they are until they're resized, and discardable
  ones aren't discarded, so there may be less room than Windows would find
  in the same memory.
- A drive always has 512 MB free, and interrupt vectors are kept but never
  called.
- Setting a file's attributes does nothing. The dates of files that are
  found are in UTC.
- A folder of the drive that has the program's own somewhere in it is found,
  though nothing else that would be beside it is.
- `Throw` only goes back to a `Catch` in the same window procedure, or in the
  program's code outside them all: Windows' own code in between, here C++,
  can't be left halfway. Any other ends the run, and says so. MFC catches
  what's thrown in a window procedure before it returns *(inferred)*, from
  its documentation of `CWinApp::ProcessWndProcException`.

## How it works

A function is given with its ordinal, its name and its arguments' sizes
(`provide()`), from which it takes them as they were declared, whatever
order the stack has them in.

What's in a local heap is kept outside the segment, so a program that
writes past a block can't damage the list. A movable block's handle is the
address of a word in the segment that holds the block's address *(guessed)*:
some programs read it without `LocalLock`.

`Catch` fills nine words, a `CATCHBUF`, whose meaning Microsoft doesn't
publish; here they're the return address, the stack, `BP`, `SI`, `DI`, `DS`,
and how deep the call was among window procedures.

DOS keeps what it needs to go on with a search in the first 21 bytes of the
block where it puts what's found; what they hold is its own business, and
here it's the search's number. The last 16 are kept, since a program needn't
say that it's done with one.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of Windows 3.1's
  functions; for `InitTask`,
  [Raymond Chen's article](https://devblogs.microsoft.com/oldnewthing/20071203-00/?p=24323);
  for interrupt 21h, the lists in
  [Ralf Brown's](https://www.ctyme.com/intr/int-21.htm). Ordinals are those
  of Open Watcom 1.9's import library, `windows.lib`, and `GetWinFlags`' bits
  of its header `win16.h`.
- `WIN87EM`'s function isn't documented. That it takes 0 to start, 2 to end
  and 3 for an error handler, and gives an error in the carry flag, is
  *(inferred)* from how Open Watcom's and Microsoft's C runtimes call it.
- `common.unit.win16` starts a program built in the test, which ends itself,
  and calls each function by itself.
- **Checked by hand** with SimAnt for Windows (1.34, 1992) and SimFarm for
  Windows (Maxis, 1.0c), which play, with their sound
  ([what was tried](win16-windows.md#sources-and-checks)).
- **Confidence:** published, unless marked.

## Used by

- **`simant`**: SimAnt's whole program
  ([running.md](../../engines/simant/systems/running.md)).
- **`simfarm`**: SimFarm's whole program
  ([running.md](../../engines/simfarm/systems/running.md)).
