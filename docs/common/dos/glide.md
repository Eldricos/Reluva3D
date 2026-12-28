# DOS Glide

## What it is

3dfx's Glide 2 as a DOS game calls it. A game that links Glide
dynamically doesn't hold it: it has the DOS extender load `GLIDE2X.OVL`
(the library for the 3dfx board that's in the PC), either as the game
starts, filling in its imports, or later, through the extender's module
loader, asking for each procedure by name. Reluva doesn't load that file.
[The DOS machine](machine.md#dos-glide) answers both ways itself from
Reluva's own Glide 2 ([Glide](../graphics/glide.md)), the same one as a
Windows game's `glide2x.dll`. This is item D30 of the
[expansion plan](../../expansion-plan.md#d-dos-games) (C13 in its
graphics part).

## What Reluva supports

- **The library**: with `Machine::Settings::glide` set to a board, a
  program's imports from the module `GLIDE2X` are served by `Glide2Dll`,
  on the board the setting names. Without the setting, the program
  doesn't load, as a fixup imports from a module DOS hasn't; that's what
  a PC without a Voodoo would do with a game built only for one.
- **Imports by name** *(inferred)*, in two forms:
  - as `glide2x.dll` names them, decorated as stdcall's are
    (`_grDrawTriangle@12`), the procedure popping its arguments;
  - as C names them (`_grDrawTriangle`, or without the underscore), the
    caller popping them. It's the same procedure, given an entry of its
    own that pops none.
- **Refused**, with the procedure's name: an import by ordinal (no
  published list gives the library's numbers), a name in Watcom's
  register convention (ending in `_`, its arguments in registers), and a
  procedure `Glide2Dll` hasn't.
- **The monitor**: `Machine::frame()` is the Voodoo's front buffer from
  `grSstWinOpen` to `grSstWinClose`, as a direct-colour frame, unless
  `grSstControl` deactivated it; otherwise the VGA's, as the card's
  pass-through cable did. The host and `dos-run` show and save
  `frame()`. It's made again after a swap, a clear, or a draw to the
  front buffer, not at each call.
- **The module loader** *(from the code)*, as GTA's 3dfx demo (DOS/4GW
  Professional, 1997) uses it: the kernel's selector from int 21h
  AX=FF00h DX=78h in GS, a package named `LINEXE_LOADER` in its list,
  and its procedures `LINEXE_LOADMODULE`, `LINEXE_FREEMODULE`,
  `LINEXE_GETMODHANDLE` and `LINEXE_GETPROCADDR`. Only `GLIDE2X` loads;
  the names it's asked for are matched to `Glide2Dll`'s exports
  regardless of case, as the demo asks in capitals
  (`_GRSSTWINOPEN@28`). Each call goes to `Machine::log`.
- **16-bit objects**: an LE object without the 32-bit flag gets a
  segment of its own, starting at its first byte, and its 16-bit fixups
  are offsets in that segment. The demo's thunk to the loader's 16-bit
  procedures is one.
- **Memory**: Glide's guest blocks (linear frame buffer copies, the
  mip-map records) come from 8 MB set aside below the VGA's memory
  (`Machine::kGlideBytes`), out of what DPMI gives out. A machine with
  less than that above the program's start is refused with "the
  machine's memory is too small for the Voodoo's".
- **Files**: `gu3dfGetInfo` and `gu3dfLoad` read the program's own
  files by their DOS paths, made whole from the current folder.
- **Saving the machine** ([machine state](../state.md)): refused, "it
  has used Glide", once any Glide procedure has been called, as the
  pipeline's buffers and textures aren't part of the saved state.
- **Not covered**: Glide linked into the program (static Glide, which
  drives the board's registers itself), Glide 3 and Glide 2.1 from DOS,
  and the Voodoo Rush's windowed mode (DOS has no windows).

## How it works

`loadLe` (`common/le.cpp`) asks `LeLoadOptions::import` for each fixup to
an import: the module's name as the file gives it, the ordinal, and the
procedure's name from the import procedures' table. `Machine::place`
answers through `importGlide`. That looks the name up in
`GlideDll::exports()`. For a bare name it matches the decorated name with
any argument size, and asks `GlideDll::cdeclExport`, which makes a native
calling the same function and popping nothing. A fixup that wants an
import's selector is refused, as a flat program's imports have none of
their own.

`placeGlide` makes the library before the program is placed, as its
imports are resolved then.

### The module loader

`ModuleLoader` (`emulation/dos/module_loader.cpp`) builds, in a page of
Glide's memory, the three segments the demo walks:

- the kernel's, whose word at 42h is a 16:16 pointer to the first
  package: next (none), a far pointer to its name, then at 10h the count
  of procedures and a far pointer to them;
- the package's data: the procedures, 8 bytes each (a far pointer to the
  name, then one to the code), their names, and "DLL modules not
  supported" with "DOS/4GW" before it, which the demo looks for and
  changes before it loads a module;
- the package's code: a 4-byte stub per procedure, `int FEh; retf`, the
  interrupt being DPMI's host call. Its segment is under 100h bytes, so
  the demo leaves its code alone.

The demo calls a procedure on a 16-bit stack, with its arguments after
the far return: a far pointer to the path for `LINEXE_LOADMODULE`, and
the handle, the name's selector and the result's for
`LINEXE_GETPROCADDR`. The result is the procedure's 16:32 address in the
flat code segment, which the demo checks and then jumps to directly.
`residentInterrupt` hands the host call to `ModuleLoader::call` before
anything else, and answers FF00h with GS set to the kernel's selector
when the loader is there, that is, with `Settings::glide` set. It's made once per machine, so a child program
EXEC starts uses the same board and state. Glide's lines for the log
("not implemented" the first time) go to `Machine::log`, which `dos-run`
prints.

## Sources and checks

- **The loader's role** *(published)*: DOS/4GW loads `GLIDE2X.OVL` for
  a dynamically linked game, from the game's folder, then from the
  folders on `PATH`. Players' and emulator projects' notes say so: VOGONS'
  [Voodoo 2 DOS Glide compatibility matrix](https://www.vogons.org/viewtopic.php?p=400724),
  DOSBox-X's
  [3dfx set-up guide](https://dosbox-x.com/wiki/Guide:Setting-up-3dfx-Voodoo-in-DOSBox%E2%80%90X)
  (read for what it says about the files, not its code), and
  [How to play 3Dfx Glide games in DOS](https://www.jamesfmackenzie.com/howto/how-to-play-3dfx-voodoo-glide-games-in-dos/).
  That the overlay is an LE library named `glide2x` is
  *(confirmed)* on GTA's demo's `GLIDE2X.OVL`, whose resident names are
  the Glide procedures, decorated as stdcall's and in capitals. That a
  game may also import from it is *(inferred)*: the demo doesn't.
- **The module loader** *(from the code)*: by disassembly of GTA's
  `DEMOFX.EXE`. Its binding code finds the kernel by FF00h, the package
  by name, the procedures by the names it holds, and checks and changes
  the strings and code described above; its thunk (object 4) makes the
  16-bit stack and the far call. Nothing else of DOS/16M's kernel is
  made, only what that code reads.
- **The calling convention** *(inferred)*: `glide2x.dll`'s exports are
  stdcall's. For DOS, Glide 2's header (`3dfx.h`) chooses the convention
  by compiler, and the published copies don't settle which one Watcom
  builds used. So both stdcall's and C's names are taken, and the
  register convention is refused with its name, rather than called
  wrongly.
- **Checked** by `common.unit.dos_glide`, on an LE program built in the
  test that imports by name:
  - It runs `grGlideInit`, `grSstWinOpen` at 640x480, `grBufferClear`
    to red by C's convention, then `grBufferSwap`. Its stack is the same
    after as before, and `frame()` is 640x480, red, in place of the
    VGA's.
  - After `grSstWinClose`, `frame()` is the VGA's again.
  - Saving is refused once Glide has been used.
  - Refused: such a program without the Voodoo, a Watcom name, a
    procedure that isn't there, an import by ordinal, and a machine too
    small for Glide's memory.
  - DOS/16M's module loader, by a program that does as the demo does:
    FF00h, the package walked, `LINEXE_LOADMODULE` and
    `LINEXE_GETPROCADDR` called from a 16-bit object with a 16:16
    return, then the procedure found called. Without the Voodoo, GS
    stays the flat data's.
- `common.unit.x86_more` checks that a PUSH of an immediate with an
  operand-size prefix pushes a word, as the demo's far calls need.
- **Run** with `dos-run -glide voodoo1 -keys 8:1c,12:1c,16:1c,20:1c` on
  GTA's 3dfx demo: it loads `glide2x.ovl` through the loader, finds the
  21 procedures it asks for, and plays, drawn by Glide (728 frames and
  about 250,000 triangles in 50 seconds).
- `common.unit.le` still checks that an import with no answer is
  refused, naming the module.

- **Confidence:** the library's role published, its name and format
  confirmed, the module loader from the code of one game, which plays,
  importing from the library inferred.

## Used by

- [The DOS machine](machine.md#dos-glide), with `dos-run -glide`, and
  the dos engine's host (`HostOptions::glide`), which no game's record
  sets yet. GTA's 3dfx demo runs with it.
