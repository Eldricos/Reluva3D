# The Mystery of the Mummy: the game's files

> **Status:** partial · **Code:** `src/engines/phoenixvr/detection.cpp` · **Checked against:** the file lists of the English CD and of an install made from it, and the installer's log · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, what each kind is for, and how the release is
told apart. Every file is loose, with no archives and no compression of
their own beyond the formats'.

## How it works

### The CD and the install

The CD holds the installer (`SHSetup.exe`, its `autorun.inf` starting it)
and the game in a folder of its own, `The Mystery of the Mummy\`, laid out
as the installed game is. The installer, Frogwares' own program, copies
that folder's files to `C:\Program Files\Dreamcatcher\The Mystery of the
Mummy` and adds `sh.ini`, `Setup\SHSetup.exe` and `Setup\shremove.hst`
(the uninstaller's log: the shortcuts, folders and files it made). An
install holds all five levels, so the game needs nothing more from the CD
*(inferred)*.

It leaves behind 63 of the CD's 1,428 files: the developers' saves and
their pictures (`data\slot0.sav` to `slot5.sav`, `slot0.tga` to
`slot5.tga`, `data\LoadBack.tga`), old copies of scripts (`script.lst.bak`,
`script.rar`), Visual C++ project files (`level4\mirror.dsp` and the like),
a Photoshop file, a spare `level5\logos.4xm`, and pictures the scripts
don't name (letters and notes in `level3\` and `level4\`, which the game
reads from `data\EN\Sprites\Letters\`).

| Where | What |
|---|---|
| `game.exe` | The program: Phoenix VR 1.8p, 622,592 bytes |
| `Script.lst` | The first script, run at start: the logos, then the main menu |
| `Main_Menu.vr`, `Load_Menu.vr`, `Options_Menu.vr`, `LoadBack.vr` | The menus' pictures |
| `logos.4xm`, `credits.4xm` | The logos and the credits, as movies |
| `inter.tga` | A 640×480 picture of 16-bit colour |
| `data\` | What every level shares: the buttons and sliders (`b_*.tga`), fonts (`Courier8_14.tga`, `Courier9_17.tga`), pointers (`Sprites\cursor_*.tga`), the countdown's frames (`timer\`), and in `data\EN\` the English text (`items.txt`, `msgs.txt`, `tips.txt`, `winmsgs.txt`) and the letters' pictures |
| `level1\` to `level5\` | A level each: its `script.lst`, its places (`warp*.vr` with their hot spots `warp*.tst`), the inventory and menus as places of their own (`inventory.vr`, `save_menu.vr`), movies (`*.4xm`), sounds and music (`*.wav`), sprites (`*.tga`), and in `data\EN\` its English messages and voices |
| `sh.ini` | Written by the installer: `install=2`, and the CD's folder as `sourcepath` and `commonpath` |

The scripts name files in another case than the disc's (`warpAB.vr` beside
`warpab.tst`, `credits.4Xm` on the CD), so the game's names are matched
whatever their case.

### Telling the release apart

The CD's game folder and an install from it hold the same `game.exe` (MD5
`c200b4fe80cc8d618f902dcd185139ab`) and `Script.lst` (MD5
`b5c2c9005c90a53c6efee063820f2152`), which tell the English release.

## In Reluva

`src/engines/phoenixvr/detection.cpp` recognises the release by
`game.exe` and `Script.lst` (`variants()`), and any other folder holding
both as "(unknown release)". *Import Game...* takes the game's folder
from the CD's files, a copy of them, an install, or the CD's image, and
copies all of it but the leftovers named in
[The CD and the install](#the-cd-and-the-install) (`skippedByImport`); the
unused letters and the like come along, as they do no harm. No installer
is run, and `sh.ini` isn't needed.

## Sources and checks

- **Where the facts come from:** the file lists of the English CD and of
  an install made from it, compared; `Setup\shremove.hst` read as text.
- **How it was checked:** `reluva-tool detect` on the install; the
  import's unit tests (`phoenixvr.unit.import`).

## Open questions

- What `install=2` in `sh.ini` means, and whether a smaller install,
  reading levels from the CD, was offered.
