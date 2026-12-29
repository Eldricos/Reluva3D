# Scooby-Doo! Jinx at the Sphinx: mods

> **Status:** done · **Code:** `src/engines/scoobydoo/content.cpp`, `src/engines/scoobydoo/host/game_process.cpp`, `src/engines/scoobydoo/release_files.cpp`, `src/engines/scoobydoo/tools/content.cpp`, `src/common/content_folders.cpp` (`driveLayers`) · **Checked against:** an import of the English GSP CD, with the content check below · **Confidence:** confirmed

## Overview

The game is `Scooby.exe`, run in the x86 interpreter
([running.md](running.md)). A mod is a folder of files the program
finds through its drives in place of the release's of the same names
([content-system.md](../../../../../common/content-system.md)). A mod
can also carry patches to `Scooby.exe`, which the player agrees to
before they are applied, as for the other hosted games (P6.7). The game
has no mod system of its own.

## How it works

The program reads its resource files by name from two drives: C:, the
game's folder, and D:, the CD, found by its label `JINX`
([game-files.md](game-files.md)). An import keeps the CD's files in its
`cd` folder, which is D:. It loads no DLLs of its own: its sound and
films are its own code, and DirectX is Windows'.

## In Reluva

- **The drives** (`GameProcess`): C: reads the profile's layers over the
  game's folder; D: reads each layer's `cd` folder over the import's,
  through `driveLayers`, the same as Ultimate Yahtzee's disc, now shared
  by both. A mod's `cd/Mummy.MMP` is what the program reads as
  `D:\Mummy.MMP`.
- **Patches** (`reviewPatches`, `isProgram`): only `Scooby.exe` can be
  patched. The patches the player agreed to are applied to it as it is
  loaded, before it runs.
- **What a profile plays** (`startContent`): without a profile, the
  official layers the game is set to play. With one, its mods' folders,
  and the files its scripts write above them.
- **Where a mod's files go** (`contentLayout`): the release's resource
  files at its top (`*.mms`, `*.mmp`, `*.mma`, `*.mmf`), and its `cd`
  folder, as the release spells it.
- **The release's files** (`officialFiles`): the 13 files of the game as
  Reluva imports it, signed by their first 5,000 bytes and their size:
  the program, the four resource files on the disk, and the CD's six
  resource files and three logo films.
- **The player's own** (`secretFiles`): `Scooby.ini`, the launcher's
  choices as the game reads them, and `My Documents/`, the players'
  saves, are never kept in a mod made from a copy of the game.
- **Scripts** (`scriptLimits`): a mod's Lua scripts may write any file
  but the program, a DLL, a patch or a script. They may read and write
  up to 256 MB, since a script that remakes a resource file reads it
  whole, and `cd/Mummy.MMP` is 107 MB.

## Sources and checks

- **Unit tests** (`scoobydoo.unit.content`, *drives*): a mod's `hd.mmp`
  is read as `C:\HD.MMP`, and its `CD/mummy.mmp` as `D:\MUMMY.MMP`; a
  file it hasn't is the release's on both drives.
  `yahtzee.unit.content` checks `driveLayers` itself.
- **With the game's files:** `reluva-tool scoobydoo content-check <game
  folder> <scratch>` is the `content` game-files step
  ([TESTING.md](../TESTING.md)). It starts the game as the launcher
  does, and runs the program each time. With an empty profile the
  program finds the same 13 files as with none. A test mod's copy of
  `Mummy.mms` is opened from the mod, and its patch to `Scooby.exe` is
  applied as it loads. A rival's `cd/Mummy.MMP`, chosen against, is
  taken from the release. Safe mode plays the release alone, and the
  game's folder and the mods are unchanged after.
