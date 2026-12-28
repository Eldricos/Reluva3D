# DOS Glide

## What it is

3dfx's Glide 2 as a DOS game calls it. A game that links Glide
dynamically doesn't hold it: the DOS extender, DOS/4GW, loads
`GLIDE2X.OVL` (the library for the 3dfx board that's in the PC) when the
game starts, and fills in the game's imports from it. Reluva doesn't load
that file. [The DOS machine](machine.md#dos-glide) fills in the imports
itself from Reluva's own Glide 2 ([Glide](../graphics/glide.md)), the
same one as a Windows game's `glide2x.dll`. This is item D30 of the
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
imports are resolved then. It's made once per machine, so a child program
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
  That the overlay is an LE library and the module is named `GLIDE2X`
  is *(inferred)* from those notes and the LE format's imports. It's
  to be confirmed on a game's own program.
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
- `common.unit.le` still checks that an import with no answer is
  refused, naming the module.

- **Confidence:** the library's role published, its name, format and
  calling convention inferred, as no DOS Glide game has run yet.

## Used by

- [The DOS machine](machine.md#dos-glide), with `dos-run -glide`, and
  the dos engine's host (`HostOptions::glide`), which no game's record
  sets yet.
