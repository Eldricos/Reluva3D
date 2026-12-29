# SimAnt: mods

> **Status:** done · **Code:** `src/engines/simant/content.cpp`, `src/engines/simant/game_folders.cpp`, `src/engines/simant/host.cpp`, `src/engines/simant/release_files.cpp`, `src/engines/simant/tools/content.cpp`, `src/emulation/x86/content_patch.cpp` · **Checked against:** the English 1.34 install, with the content check below · **Confidence:** confirmed

## Overview

The game is `SIMANTW.EXE`, a 16-bit Windows program run on Reluva's
Windows 3.1 ([running.md](running.md)). A mod is a folder of files the
program finds in its folder in place of the release's of the same names
([content-system.md](../../../common/content-system.md)). A mod can also
carry patches to `SIMANTW.EXE`, which the player agrees to before they
are applied, as for the other hosted games (P6.7). The game has no mod
system of its own.

## How it works

The program reads its files by name from `C:\GAME`, the game's copy
([running.md](running.md)): its four databases (`SHARED`, `WINGANT`,
`MWINNT` and `SOUND`, each a `.DAT` and an `.NDX`), its fonts `FONT1` to
`FONT4` and `FONTRES.FON`, its help `SIMANT.HLP`, and its tunes in
`SOUND`. It loads no DLLs of its own: `COMMDLG.DLL` and `MMSYSTEM.DLL`
are Windows', which Reluva gives.

Its code is in ten segments, given selectors as it loads, so a place in
it is a segment and an offset, as a disassembler shows it (`7:a668`),
not an address in a flat image as a Win32 program's is.

## In Reluva

- **The folder** (`GameFolders`): `C:\GAME` reads the profile's layers
  over the game's copy, the highest layer's file first; a name a layer
  hides (a choice against it) is the one below's. Its writes still go to
  the saves folder, as without a profile.
- **Patches** (`reviewPatches`, `isProgram`): only `SIMANTW.EXE` can be
  patched. An edit's address is the segment's number in the file, from
  1, in its upper 16 bits and the offset in its lower 16: `000a03c3` is
  `10:03c3`. Each edit has to stay inside its segment, as the file sizes
  it or as the program asks for it in memory, whichever is larger. The
  patches the player agreed to are applied to the program as it is
  loaded, before it runs. It is always read from the release.
- **What a profile plays** (`startContent`): without a profile, the
  official layers the game is set to play. With one, its mods' folders,
  and the files its scripts write above them.
- **Where a mod's files go** (`contentLayout`): the databases, the help
  and the fonts at its top (`*.dat`, `*.ndx`, `*.hlp`, `font1` to
  `font4`), and its `SOUND` folder, as the release spells it.
- **The release's files** (`officialFiles`): 46, signed by their first
  5,000 bytes and their size: all 17 files of the install but
  `SIMANTW.SYM`, a debugger's list of the program's names that it never
  reads, and the 29 tunes in `SOUND`.
- **The player's own** (`secretFiles`): `SIMANT.CFG`, the display and
  sound the game was last set to, is never kept in a mod made from a
  copy of the game.
- **Scripts** (`scriptLimits`): a mod's Lua scripts may write any file
  but the program, a patch or a script. They may read and write up to
  64 MB; the largest file, `WINGANT.DAT`, is 379,458 bytes.

## Sources and checks

- **Unit tests:** `simant.unit.game_folders` (*layers*) checks the
  layers and a hidden name; `simant.unit.content` checks what can be
  patched and written, the layout, the release's 46 files and a start
  without a profile; `common.unit.ne_loader` (*content patch*) checks a
  patch's segment and offset on a loaded program, and the edits it
  refuses: another program's file, a segment it hasn't, or a place past
  a segment's end.
- **With the game's files:** `reluva-tool simant content-check <game
  folder> <scratch>` is the `content` game-files step
  ([TESTING.md](../TESTING.md)). It starts the game as the launcher
  does, and runs the program each time to its title. With an empty
  profile the program finds the same 47 files as with none. A test mod's
  copy of `SHARED.DAT` is opened from the mod, and its patch to
  `SIMANTW.EXE` (the first letter of `Do capture debug?`, at `10:03c3`,
  a question the game doesn't ask as it starts) is in place as it loads.
  A rival's `WINGANT.DAT`, chosen against, is taken from the release.
  Safe mode plays the release alone, and the game's folder and the mods
  are unchanged after.
