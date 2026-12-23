# The 16-bit loader

## What it is

`src/emulation/x86/ne_loader.cpp` (`x86::NeLoader`): puts 16-bit Windows
programs and DLLs ([NE files](../ne.md)) in the memory of
[the 16-bit processor](cpu16.md) and joins them to each other and to what
C++ gives them. `src/emulation/x86/segment_memory.cpp`
(`x86::SegmentMemory`) hands out that memory. There's no Windows behind it
yet: [the plan](../../win31-media.md#hosting-16-bit-programs) says what's
to come.

## What Reluva supports

- **Segments,** all loaded at once and never moved or discarded, and every
  kind of relocation Microsoft documents.
- **Imports** by ordinal and by name, from C++ first and then from other
  files, DLLs that import from each other included. One that nothing gives
  is listed (`missing()`), and ends the run with its name when it's called.
- **Starting:** the registers a program starts with, and each DLL's own
  start, after those of the DLLs it uses.
- **Exported functions' prologues,** and thunks for them
  (`MakeProcInstance`).
- **Blocks of more than 64 KB:** a selector for each 64 KB, 8 apart. The
  first also reaches all of it with 32-bit offsets.
- **Not supported:** a second instance of a program, unloading one module by
  itself, and modules that load themselves (flag 0x800), which are refused.

## How it works

**The automatic data segment** holds the program's variables, then its
stack, then its local heap. The heap gets less than it asks for if the
segment would pass 64 KB.

**An instance handle** is the selector of that segment, and a **module
handle** that of a copy of the file's header. A module without such a
segment has its module handle for both.

**A function's prologue** has to set DS to its own module's data. Compilers
start exported ones with 3 bytes that copy DS to AX (`PUSH DS`, `POP AX`,
`NOP`, or `MOV AX, DS`, `NOP`), and load DS from AX a little later. As it
loads a module, Windows changes those bytes:

- where all share one data segment, as in DLLs, to `MOV AX,` that segment;
- where each instance has its own, to three `NOP`s. AX then has to be right
  before the call, which is what a thunk is for: `MOV AX, instance`, and a
  jump to the function.

Any other start is left as it is.

**A program starts with** BX the stack's size, CX the heap's, DI its
instance, SI the previous instance (0), DS and SS its data, ES the program
segment prefix, and AX and BP 0.

**A DLL's start is called with** DI its instance, DS its data, CX the
heap's size and AX its module handle, and gives 0 in AX if it can't start.
ES:SI, its command line, is null *(guessed)*.

## Sources and checks

- **Where the facts come from:** Microsoft's Knowledge Base:
  [Q65122](https://jeffpar.github.io/kbarchive/kb/065/Q65122/) for the
  file, the data segment and a DLL's start,
  [Q69894](https://jeffpar.github.io/kbarchive/kb/069/Q69894/) for its
  registers, and
  [Q105137](https://techshelps.github.io/MSDN/KB/Source/win16sdk/q105137.htm)
  for prologues. Raymond Chen's articles, for
  [a program's registers](https://devblogs.microsoft.com/oldnewthing/20071203-00/?p=24323)
  and [thunks](https://devblogs.microsoft.com/oldnewthing/20180423-00/?p=98575).
- That the first selector of a large block reaches all of it is
  *(inferred)*: programs then may use 32-bit offsets, and none can tell but
  by a fault it doesn't get. What flag 0x800 stands for is *(guessed)*.
- `common.unit.ne_loader` loads and runs a program and a DLL built in the
  test, joined by ordinal and by name, and files that are wrong in each way.
- **Checked by hand** on a program and a DLL written in C and made with Open
  Watcom 1.9, with its own start-up code: calls to the DLL, a callback
  through a thunk, and x87 arithmetic in both gave the right sum. The few
  Windows functions it needs were stood in for.
- **Confidence:** published, unless marked.

## Used by

- No engine yet.
