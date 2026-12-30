# The compatibility scan (windows-needs)

## What it is

`src/emulation/x86/windows_needs.h`, `windows_needs.cpp`: `x86::WindowsScanner`
looks at a Windows program without running it and says what it needs to
run hosted, and which of that Reluva has: every function the program and
the game's own DLLs import, the COM IDs they hold, the graphics, sound and
input libraries they name, and a verdict. `reluva-tool windows-needs
<game folder|file.exe> [-all]` prints it for each program in a folder.
It's the first thing to look at for a Windows game Reluva doesn't list.
It grows from [`media-needs`](media-libraries.md), which looks at the
graphics, sound and input libraries alone and stays as it was.

## What Reluva supports

- **Each import**, of the program and of each of the game's DLLs it
  imports, is one of:
  - *stood in for* in every hosted process: the stand-ins a
    `Win32Process` starts with, MSVCRT (`addMsvcrt`) and the graphics,
    sound and input libraries as a hosting engine gives them by default;
  - *stood in for with* a part a host turns on, named as the host turns
    it on: `addDrive()`, `useHostThreads()`, `useEraGdi()`,
    `Machine::directX8`, `Machine::a3d`, `Machine::voodoo`,
    `Machine::voodooOpenGl`, `Machine::directMusicMixer`,
    `Machine::directShowMixer`, `provideXpCalls()`,
    `useUnicodeWindows()` (with the XP-era calls), `addMsvcr70()`,
    `addMsvcr71()`, `addMsvcr80()`, `loadMsvcp60()` and `Winsock`. The parts are tried in
    that order, and the first that has it is named;
  - *does nothing*: Glide's functions that are there and do nothing
    (`_grSplash@20`);
  - *the game's*: exported by one of its DLLs;
  - *missing*: nothing has it, or the game's DLL doesn't export it.
- **The game's DLLs** are found as
  [`loadProgram`](windows.md#executables) finds them: in the program's
  folder, each after those it imports from, those Reluva stands in for
  left out even if the game has a copy. A DLL found nowhere is listed as
  missing, with its functions.
- **The parts** a host turns on for the imports, in the order above, and
  the loader's: `Loader::staticTls` for an image with thread-local
  storage, `Loader::tlsCallbacks` too for one with callbacks.
- **The hints**, listed with where each is found but left out of the
  verdict:
  - the COM classes and interfaces whose IDs the files hold, from
    `media-needs`' list and every interface Reluva stands in for: a
    program holds the IDs of an SDK library it was linked with, used or
    not;
  - Direct3D's device types whose IDs they hold (`IDirect3DHALDevice`),
    as a program asks for those by `EnumDevices` and `CreateDevice`, not
    as interfaces: the start of [C4](../../expansion-plan.md)'s renderers;
  - the known libraries named in their data and not imported, as a
    program loads one by `LoadLibrary`, usually only if it's there;
  - the instruction sets the program and each of the game's DLLs use
    ([below](#the-instruction-sets)), as a program checks CPUID before
    taking a path for MMX or SSE, and has one for a processor without.
- **The verdict:** *nothing missing* (with the parts named), *gaps* (a
  missing import or DLL, DLLs importing from each other in a loop, or
  delay-loaded imports, which aren't bound), or *not hosted*, with why:
  a DOS program (`reluva-tool dos-classify` says how it runs), a 16-bit
  Windows program, a 64-bit or non-x86 one, a .NET one, or a DLL.
- **Not supported:**
  - instructions after SSE3 (SSSE3 and later), which the
    [disassembler](disasm.md) doesn't decode: the sweep takes them for
    data and goes on a byte later;
  - a packed or encrypted program shows only what its unpacker imports;
  - what a function does once called: one stood in for may not do all a
    game asks of it, so *nothing missing* is where a run starts, not a
    promise;
  - the stand-ins a hosting engine adds for its own game (LEGO Island's
    and the like): a supported game can show gaps its engine fills.

### The instruction sets

For the program and each of the game's DLLs, the scan counts the
instructions of each set (as the [disassembler](disasm.md) names them,
386 to SSE3) in two ways, with where the first of each is:

- **Followed** from where the code is entered, through every direct
  call and jump:
  - the entry point and the exports;
  - the code a relocation in data points at (vtables, tables of
    callbacks);
  - an instruction's relocated immediate (`push offset WndProc`);
  - a switch's jump table, read from the jump through it (`jmp dword
    ptr [eax*4 + table]`) while each entry points at code (and, where
    the image has relocations, is one).

  A relocated memory operand isn't followed: it's data, such as the
  constants a compiler puts after a function. A path ends at a `ret`, a
  `jmp`, `hlt`, `ud2`, `int3` or anything that isn't an instruction.
- **Swept** through the executable sections from end to end, a byte on
  past anything that isn't an instruction. This finds code reached only
  through pointers the followed count can't see, as in an image without
  relocations, but also data in those sections taken for code.

A set is marked *runs* if [Reluva's processor](cpu.md) runs its
instructions: up to MMX, with the Pentium Pro's CMOV, FCMOV, FCOMI and
long NOP. Not yet: its hint NOPs, `SYSENTER`, `RDPMC`, the MMX
extensions, 3DNow! and SSE on, which come with
[E17 to E20](../../expansion-plan.md). Each is counted to 8 million
instructions a file, past which the scan says it stopped.

On the games tried, the one set beyond MMX followed was a real path.
LEGO Alpha Team's `NiMain.dll` tests CPUID's SSE bit, then tries
`movaps` under an exception handler, so with Reluva's CPUID it doesn't
take it. The sets found only by the sweep were tables and constants
*(seen, not traced)*:
- Flight Unlimited's `fisttp` (SSE3) is a table of doubles after a `ret`;
- LEGO Island's SSE and SSE3 in `LEGO1.DLL` are switches' tables after
  their functions.

## How it works

The scanner makes a process as every hosting engine does, and one more
for each part, with that part turned on: fifteen processes with every
native function there is room for (`Cpu::kMostNatives`), made once, in
about a second together. An import is asked of each in turn, as binding
would find it (`Win32Process::importable`: a stand-in, or one given only
when imported), or among the exports of Reluva's own MSVCP60 where it's
loaded. A COM class counts as there if creating it gives any answer but
"no such class", an interface if a stand-in registers it.

The IDs are found by their 16 bytes anywhere in each file, and the
libraries by their names as `media-needs` finds them, in 8-bit or 16-bit
characters with nothing before or after that could be more of a name
(`x86::guidBytes`, `x86::holdsGuids`, `x86::namesFile`, shared with it).

## Sources and checks

- **Where the facts come from:** the PE/COFF specification's headers,
  import directory and data directories (delay import, CLR), and
  Microsoft's page on the DLL search order. What each part gives is
  Reluva's own, read from its processes, so the scan can't disagree with
  what a host would get.
- **Confidence:** from the code for what Reluva has; published for the
  formats.
- `tests/common/windows_needs.cpp` (`common.unit.windows_needs`), on
  images made by `tests/support/pe_writer.h` in a folder of their own:
  a program importing a stand-in, one from `useHostThreads()` and one
  from `Machine::directX8`, two from the game's DLL (one it exports, one
  it doesn't), one from a DLL that isn't there and a function nothing
  has, with the DLL's own import scanned: each where it should be, the
  parts in order, the verdict gaps. Then the hints: `IDirect3D7`'s ID, the
  HAL device's, an unknown one, and three names (`glide2x.dll`,
  `a3d.dll`, and one that only ends in `glide2x.dll`), with the verdict
  nothing missing and no parts. Then a loop of DLLs, and the refusals: a
  DLL, a DOS program, a file that isn't a program and one that isn't
  there. Thread-local storage and delay-loaded imports aren't in the
  test images.
  The instruction sets, on a program made with relocations, a callback
  pushed and a jump table:
  - followed: the MMX of a function called, the SSE2 of the callback and
    the 3DNow! of the jump table's case;
  - only swept: SSE in code nothing reaches, and SSE3 in a constant
    after a function that an `fld` reads;
  - without the relocations, the case is still followed, the callback
    only swept.
- Seen on games, by hand: LEGO Island's `ISLE.EXE` reads nothing missing
  with `useHostThreads()`, and LEGO Alpha Team's `LEGOATeam.exe` nothing
  missing with `Machine::a3d` and `loadMsvcp60()`, as their engines turn
  on; Flight Unlimited's `FLIGHT.EXE` shows eight gaps, the clipboard's,
  the console's input, `SetSysColors` and `DosDateTimeToFileTime`
  *(seen, not traced)*.

## Used by

- `reluva-tool windows-needs`. No engine: it's for a developer, before a
  game's record ([E15](../../expansion-plan.md)) or a draft of one
  ([G18](../../expansion-plan.md)).
