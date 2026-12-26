# TerraGlyph: the game's files

> **Status:** partial · **Code:** `src/engines/terraglyph/detection.cpp` · **Checked against:** the files of the English GSP CD, and an install with The Learning Company's launcher · **Confidence:** confirmed unless marked

## Overview

This page says where Phantom of the Knight's files are, which ones the
program reads, and how a release is told apart. The installer copies only
the program and two small files to the hard disk. Everything else is read
from the CD as the game plays.

## How it works

### The install

The installed folder holds `Scooby.exe`, `binkw32.dll` and `object.ini`,
the same bytes as the GSP CD's copies, with The Learning Company's
launcher (`TLCRUN.EXE` and `TLCRUN.INI`) and the uninstaller. The
launcher's settings name the CD by a file it checks for
(`D:\INSTALL\TLC\380325.CD`), and its program as `D:\SETUP.EXE`.

### The CD

The GSP CD's root holds an autorun menu (`Play.exe`, `Setup.exe` and
`AUTORUN.INF`), the installer in `INSTALL`, a messaging program in
`messagemate`, an empty file named `phantom.cd`, a `ReadMe.txt`, and
the game in `scooby`. The readme is GSP's address for technical
support, nothing about the game; `INSTALL` holds a licence and an
`edfoc.txt` that's about another of The Learning Company's games,
ClueFinders. Neither is offered in the launcher as one of the game's
documents. The `scooby` folder:

| File | Size | What it is |
|---|---|---|
| `Scooby.exe` | 483,377 | The program, as installed |
| `BINKW32.DLL` | 286,208 | RAD's Bink library, as installed |
| `OBJECT.INI` | 28,788 | The rooms' objects: exits, what can be clicked, what needs an item, as text sections |
| `SCOOBY.ENG` | 2,823 | The program's own strings, in English, as text |
| `TGIFILE.ART` | 114,386,944 | The pictures |
| `MUSIC.DAT` | 104,324,228 | The music |
| `SFX.DAT` | 30,323,432 | The sound effects |
| `VOICE.DAT` | 140,813,312 | The voices |
| `BK.001` to `BK.067` | 276 to 12,150,216 each | 56 films, numbered with gaps (none for 012, 019 to 024, 050 to 053) |

The films are Bink's, revision `i` (their first four bytes are `BIKi`).
The three `.dat` files start with 1 and a number that may be a count of
their entries (17 in `MUSIC.DAT`, 282 in `SFX.DAT`, 768 in `VOICE.DAT`)
*(guessed)*. In `VOICE.DAT` and `MUSIC.DAT`, an entry at 0x800 begins
with a 32-bit number (perhaps its length in bytes), then 22,050, then a
byte that's 1 in `VOICE.DAT` and 2 in `MUSIC.DAT` (the channels) and
0x10 (16 bits) *(inferred)*. Their samples are plain 16-bit PCM: the
voices and the music in a run's recording were found in them, sample for
sample ([running.md](running.md#how-far-it-gets)). The rest of their
layout, and the art file's format, are yet to be worked out.

### Finding the CD

The program finds its CD by trying the drives from A: to Z:. It takes the
first that is a CD drive and has `Phantom.CD` at its root, and reads from
its `Scooby\` folder (0x43fee0, with the names from 0x42e730 and
0x42e740). Each file is read from one of two folders:

- **The program's own folder:** `object.ini`, read from the CD's
  `Scooby` folder when it isn't there (0x40ae67). It also writes its
  settings to `Scooby.ini` there (0x42e7d5) *(inferred: the folder is
  the one `object.ini` is tried in first)*. Its saves are not here, but
  in the player's documents folder
  ([running.md](running.md#how-far-it-gets)).
- **The CD's `Scooby` folder:** the art file, `TGIFILE.ART`, or
  `TGIFILE1.ART` to `TGIFILE5.ART` where it's split (0x433618); the
  films, `BK.001` to `BK.999` (0x437348); the three `.dat` files
  (0x435221 for `sfx.dat`); and the strings.

The strings file's ending is the system's language (0x43cf0b): the
program looks `GetSystemDefaultLangID`'s primary language up in a table
of 16 (0x46ff68), from `chi` to `swe`, and uses `ENG` for one not there.
English gives `SCOOBY.eng`, which Windows finds as `SCOOBY.ENG`.

### Telling a release apart

The English GSP CD is known by the first 5,000 bytes of `Scooby.exe`
(483,377 bytes) and `object.ini` (28,788 bytes). Its program's version
block says "Gold v1.16", file version 1.0.1.6. The install examined, with
The Learning Company's launcher, has the same three files, byte for byte.
Whether it was made from this CD or another isn't known.

## In Reluva

`detectGame` (`src/engines/terraglyph/detection.cpp`) recognises the
release by those two files, and any other by their names, as "unknown
release". `object.ini` tells this game from Jinx at the Sphinx, whose
program is also `Scooby.exe`.

*Import Game...* (`planImport`, `addToImport`) takes the game from:

- the CD, a copy of its files, or an image of it: the program and its two
  files from its `scooby` folder;
- the installed folder, for the program and its two files, with the CD
  added for the rest.

The import puts the program, `binkw32.dll` and `object.ini` at the top,
`Phantom.CD` in `cd/`, and every file the program reads from the CD's
`scooby` folder in `cd/Scooby/`: the art files, the `.dat` files, the
strings in every language there is, `object.ini` and the films. The
autorun menu, the installer, MessageMate and the CD's copies of the
program and Bink's library stay behind. A copy of the CD without
`phantom.cd` isn't taken for the CD, since the program wouldn't find it:
its `scooby` folder is taken as an install, and the CD is still asked
for. The program runs with `cd/` as its CD drive
([running.md](running.md#loading-and-starting)).

An installed folder without the CD's files isn't added to the library:
*Discs Needed* asks for the CD, as the game reads its pictures, sounds
and films from it (`missingParts`: `cd/Phantom.CD` and the art file, as
`TGIFILE.ART` or the first of a split one). *Verify Game Files*
(`gameFileChecks`) tells the release by the program and `object.ini`,
as detection does, then checks each of its files by its size, the 56
films among them, so that a film missing or a file cut short is named.
Another release has only the files every release has asked for, by
name: its pictures may be split, its strings in another language and
its films numbered otherwise.

## Sources and checks

- **Where the facts come from:** the files of the English GSP CD (its
  volume dated 16 February 2004) and an install with The Learning
  Company's launcher; `Scooby.exe`'s code, at the addresses given.
- **How it was checked:** `reluva-tool import` on the CD's image, then
  `reluva-tool detect` on what it made, which found the English
  release; the unit tests, `terraglyph.unit.detection` and
  `terraglyph.unit.import`, on made-up copies of the CD, its image and an
  install. Verify Game Files on the English import, whole, then on a
  copy with a film taken away and `SFX.DAT` cut short, which named
  both.

## Open questions

- What the `.dat` files and the art file hold, and how.
- Which releases there are besides the GSP CD, and whether their
  programs differ.
