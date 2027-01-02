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
    `addMsvcr71()`, `addMsvcr80()`, `loadMsvcp60()`, `loadMsvcp71()`
    (with `addMsvcr71()`, whose functions it imports) and `Winsock`. The parts are tried in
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
    as interfaces;
  - the renderers the program offers ([below](#the-renderers));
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

### The renderers

Each renderer is listed with its API, as the `renderer` key's values
([C](../../expansion-plan.md#c-choosing-the-graphics-api-and-the-voodoo-look)):
`direct3d`, `glide`, `opengl` or `software`. With it go a version, the
file that has it, and why: *imports* a library, *names* it in its data,
or *holds* an interface's ID. Each version is listed once a file, by an
import before a name before an ID. The files are:

- the program and the game's DLLs it imports;
- the game's DLLs in the program's folder that it doesn't import but
  names: by file name in the program's or its DLLs' data (NFS III's
  `d3da.dll`), or by the name without `.dll`, as a whole word, in an
  `.ini` file in the folder (UT2003's `D3DDrv.D3DRenderDevice`). A
  program loads such a DLL by `LoadLibrary` and asks it for its
  renderer. A DLL Reluva stands in for, or a known library, isn't one of
  them.

What counts:

- **Glide:** `glide.dll` or `glide2x.dll` (Glide 2), `glide3x.dll`
  (Glide 3).
- **OpenGL:** `opengl32.dll`; 3dfx's `3dfxgl.dll` (MiniGL) and
  `3dfxvgl.dll`.
- **Direct3D:** `d3d8.dll` (Direct3D 8), `d3dim700.dll`, `d3dim.dll`,
  `d3drm.dll` (Retained Mode). Without those, the newest main
  interface whose ID the file holds: `IDirect3D` is DirectX 2's and 3's
  (listed as Direct3D 3), `IDirect3D2` DirectX 5's, `IDirect3D3`
  DirectX 6's, `IDirect3D7` 7's and `IDirect3D8` 8's *(published)*. A
  program asks for the newest it was written for, and holds the older
  IDs of the SDK's library too *(inferred)*.
- **Software:** a file that draws into DirectDraw (`ddraw.dll`, or an
  `IDirectDraw` ID), WinG (`wing32.dll`) or DCI (`dciman32.dll`), and
  offers none of the above. A named DLL so is a software renderer. The
  program and its imported DLLs count only where no file offers 3D, as
  one with a 3D renderer may use DirectDraw only to show its frames.

This is a hint, not what the game will do:

- a software renderer built into a program that also has a 3D one isn't
  seen (Jedi Knight's and Mysteries of the Sith's own);
- a launcher or set-up program that only uses DirectDraw reads as
  software (Mysteries of the Sith's `SITH.EXE`);
- a program can name a library only to see whether it's there: NFS
  III's `nfs3.exe` names `glide2x.dll`, and draws with Glide through
  `voodoo2a.dll` and `voodooa.dll`;
- a renderer named only in the registry, or in a file that isn't an
  `.ini`, isn't found.

On the games we have *(seen, not traced)*:

| Program | Renderers |
|---|---|
| NFS III (`nfs3.exe`) | Glide 2 (names `glide2x.dll`); `d3da.dll`: Direct3D 5 (holds `IDirect3D2`); `softtria.dll`: software, DirectDraw; `voodoo2a.dll` and `voodooa.dll`: Glide 2 |
| NFS II SE | `NFS2SEA.EXE`: Glide 2; `NFS2SEN.EXE`: software, DirectDraw |
| LEGO Island (`ISLE.EXE`) | `LEGO1.DLL`: Direct3D Retained Mode, Direct3D 5 |
| LEGO Alpha Team (`LEGOATeam.exe`) | `NiDirect3d.dll`: Direct3D 7 |
| Mysteries of the Sith (`JKM.EXE`) | Direct3D 5 |
| UT2003 demo (`UT2003.exe`) | Direct3D 8; `D3DDrv.dll`: Direct3D 8; `OpenGLDrv.dll`: OpenGL (names `opengl32.dll`) |
| Flight Unlimited demo (`FLIGHT.EXE`) | software: DirectDraw, WinG |

These are the renderers the games' own settings offer, as their engines'
pages have them, but for Mysteries of the Sith's built-in software
renderer, and NFS III's for cards the copy has no DLL for (`ragea.dll`,
`powervra.dll`, named but not there) *(seen, not traced)*.

## How it works

The scanner makes a process as every hosting engine does, and one more
for each part, with that part turned on: fifteen processes with every
native function there is room for (`Cpu::kMostNatives`), made once, in
about a second together. An import is asked of each in turn, as binding
would find it (`Win32Process::importable`: a stand-in, or one given only
when imported), or among the exports of Reluva's own MSVCP60 or MSVCP71
where it's loaded. A COM class counts as there if creating it gives any answer but
"no such class", an interface if a stand-in registers it.

The IDs are found by their 16 bytes anywhere in each file, and the
libraries by their names as `media-needs` finds them, in 8-bit or 16-bit
characters with nothing before or after that could be more of a name
(`x86::guidBytes`, `x86::holdsGuids`, `x86::namesFile`, shared with it).

## Sources and checks

- **Where the facts come from:** the PE/COFF specification's headers,
  import directory and data directories (delay import, CLR), and
  Microsoft's page on the DLL search order. Which DirectX each Direct3D
  interface came with is from the DirectX SDKs' documentation and
  headers (`d3d.h`, `d3d8.h`). Which games load their renderers by name
  is from their files, above. What each part gives is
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
  nothing missing and no parts. Then the renderers: a program that
  names Glide and holds `IDirect3D2` and `IDirect3D3` (Direct3D 6), with
  DLLs beside it it names (one naming `glide2x.dll`, one importing
  DirectDraw), one an `.ini` file names (naming `OPENGL32.DLL`), one
  nothing names (importing `d3d8.dll`) and a copy of `glide2x.dll`: five
  renderers in order, its own DirectDraw not among them, nor the
  unnamed DLL nor the copy. A program with DirectDraw and WinG alone has
  two software renderers; one importing `d3d8.dll` and holding
  `IDirect3D8` has one. With the `.ini` matched as the name followed by
  a dot (as `namesFile` takes it, wanting no letter after), the test
  failed. Then a loop of DLLs, and the refusals: a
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
  game's [record](../../engines/windows/records.md).
- `reluva-tool windows draft`, whose [draft](../../engines/windows/drafting.md)
  takes its verdict and parts.
