# Parker Brothers Classic Card Games: the game's files

> **Status:** done · **Code:** `src/engines/hasbroclassic/detection.cpp`, `src/engines/hasbroclassic/classiccard_files.cpp` · **Checked against:** the files of the English CD's image and an install made from it · **Confidence:** confirmed unless marked

## Overview

This page says where the game's files are, which ones it uses, and how a
release is told apart. The program, its pictures, its texts and its sound
effects are on the hard disk. The movies and the music stay on the CD.

## How it works

### The install and the CD

The game's own files are on the CD in two InstallShield 5 cabinets
([installshield.md](../../../../../common/installshield.md#installshield-5)):
`Card/data1.cab` has the card games', and `Shared/data1.cab` what they
share with the board games' collection. The full list, with sizes, is in
[research/files.md](../research/files.md).

| Files | Where | What |
|---|---|---|
| `ClassicCard.exe`, `SMACKW32.DLL` | install; the cabinets | The program, and RAD's Smacker player for its movies |
| `Anim/`, `Data/`, `Fonts/`, `Menu/`, `Sounds/`, `Wav/` | install; the cabinets | The characters, texts, fonts, menus, sound effects and voices |
| `ReadmeCard.txt` | install; the CD, in the cabinets too | The readme |
| `Ace Smacks/*.smk` | CD only | 20 movies |
| `Wav/*.wav` | CD only | Six tunes. The install's `Wav` folder has other files: the characters' voices |
| `Classic.pal` | CD only | An empty file, by which the program knows its CD |

`ToggleDirectDraw.exe`, `PBUninst.exe`, a shortcut to the MSN Gaming Zone
and the two `.isu` logs are in an install too, and no part of the game.

### Finding the CD

The program searches every drive from C: up for `Classic.pal`
(`0x403313` to `0x403547`), and asks for the CD if none has it. It takes
a movie from `<drive>:\Ace Smacks\` (`0x562576`).

### The movies it plays

The names are in the program, which holds both collections' code. The flag
at `0x7028cc` says which of the two it is, and is 0 for the card games:

- `ClassicIntro` first, then `Cards_Intro_final` with the flag at 0 and
  `Board_Intro_final` otherwise (`0x5625ee` to `0x562644`).
- `Mix_AceTALK01`, from `0x5625bf`.
- A tutorial a game, from a table of names at `0x5afd20`, ten to a
  collection: the flag times 10, plus the game's number (`0x55fae5`).

So the card games play twelve of the twenty, and the other eight are the
board games' *(from the code)*.

### Telling a release apart

By `ClassicCard.exe` and `Menu/ClassicCard.mnu`, the script of the menu
its nine games start from. The board games' collection has a program and
a menu of its own, `ClassicBoard.exe` and `ClassicBoard.mnu`
*(from the code)*, so the two stay apart even installed in one folder.

Only the English CD has been seen.

## In Reluva

- **Detection** knows the English release by the MD5 of the first 5,000
  bytes of those two files, and their sizes. Any other release with both
  is found by their names, as "(unknown release)". The CD's root isn't a
  folder to run from, so it isn't detected: it's imported.
- ***Import Game...*** takes the game from the CD, a copy of the CD, the
  CD's image, or an install, and from a folder holding some of these side
  by side. The game's files go to the top of the game's folder, laid out
  as an install. The CD's twelve movies, its music and `Classic.pal` go to
  `cd/`, from which the CD's drive is to be played, so that the two `Wav`
  folders stay apart. From the CD or its image the files come straight
  out of the cabinets, and the release is known before anything is
  copied.
- **What isn't imported:** the installer's files, the shortcut,
  `ToggleDirectDraw.exe`, DirectX, the five Windows DLLs that are in
  `Shared/data1.cab`, and the board games' eight movies (136 MB). Nor are
  the players and saved games of an install that's been played.
- **A copy of the CD that isn't whole**, with a cabinet that can't be
  read, isn't imported until the CD, its image or an install is added.
- **Missing Content:** an install alone is enough to play, without the
  movies and the music. The launcher says which of the two aren't in
  `cd/`, or aren't all there, and how to add them.
- **Verify Game Files** checks the size of each of the 324 files the game
  uses of an install of the English release, and of the CD's files that
  are in `cd/`. If fewer than half of the 324 are as they should be it's
  taken for another release, and only the few files any would have are
  asked for, by name.
- `reluva-tool detect <folder>`, `reluva-tool import <source>` and
  `reluva-tool hasbroclassic verify <game folder>` show all three at work.

## Sources and checks

- **Where the facts come from:** the CD's image and an install made from
  it, compared byte for byte; `ClassicCard.exe` at the addresses given.
- **How it was checked:** `hasbroclassic.unit.detection` and
  `hasbroclassic.unit.import`, on a CD, an image and an install built in
  the tests; and with the game's own files,
  `hasbroclassic.gamedata.import`: all 324 files imported from the CD's
  image are the install's, byte for byte.

## Open questions

- What the program does when a movie or a tune isn't there: to be seen
  once it runs in the engine ([PLAN.md](../PLAN.md#phases), phase 4).
- Whether other releases' files are the same.
