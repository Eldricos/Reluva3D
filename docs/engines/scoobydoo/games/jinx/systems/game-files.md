# Scooby-Doo! Jinx at the Sphinx: the game's files

> **Status:** partial · **Code:** `src/engines/scoobydoo/detection.cpp`, `src/engines/scoobydoo/scoobydoo.cpp` · **Checked against:** the files of the English GSP CD and an install made from it · **Confidence:** confirmed unless marked

## Overview

This page says where the game's files are, which ones it reads, and how
a release is told apart. The program and a smaller copy of the art,
sound and films are on the hard disk. The full-size copies stay on the CD.

## How it works

### The install and the CD

The installer copies the CD's `Jinx` folder as it is, with no cabinets
or compression: the installed files match the CD's byte for byte.
Everything else the game reads stays in the CD's root. The full list,
with hashes, is in [research/files.md](../research/files.md).

| File | Where | What |
|---|---|---|
| `Scooby.exe` | install; CD `Jinx\` | The game's program. It draws through GDI and `DrawDib` (no DirectDraw), plays sound through DirectSound and movies through `MCIWnd` |
| `Mummy.mms` | install; CD `Jinx\` | MMFW Scripts: the scenes and the game's logic |
| `HD.MMP`, `HD.MMA`, `Mummy_HD.MMF` | install; CD `Jinx\` | MMFW Pictures, Sounds and Films: the parts kept on the hard disk |
| `Mummy.MMP`, `Mummy.MMA`, `Mummy.MMF`, `Mummy_02.MMF` | CD only | MMFW Pictures, Sounds and Films: the rest, 368 MB |
| `TLClogo.AVI`, `IBSlogo.avi`, `WBlogo.AVI` | CD only | The publishers' and the developer's logos |
| `wall*.BMP` | install; CD `Jinx\` | Desktop wallpapers; the program doesn't name them |
| `TLCRUN.EXE`, `TLCRUN.INI` | install | TLC's launcher: it checks for the CD (`INSTALL\TLC\380849.CD`) and runs the CD's `SETUP.EXE` |
| `Play.exe` (also as `Setup.exe`), `INSTALL\` | CD only | The autorun menu and the installer, with DirectX 8, QuickTime 5 and Acrobat Reader 4 setups |

### The names the program reads

`Scooby.exe`'s string table holds the names of its resource files, from
string 16248 on:

| Strings | Names |
|---|---|
| 16248 | `Mummy.MMS` |
| 17248, 17249 | `Mummy.MMP`, `Hd.mmp` |
| 18248, 18249 | `Mummy.MMA`, `Hd.mma` |
| 19248 | `Mummy.MMQ` |
| 22248 to 22251 | `Mummy.MMF`, `Mummy_01.MMF`, `Mummy_02.MMF`, `Mummy_HD.MMF` |

`Mummy_01.MMF` is on the CD: 97,978,720 bytes, 19 films numbered from
1000 (`ChaseScenePart_1.flm` first), its checksum and time stamp what the
program expects. The first copy of the CD these pages were written from
lacked it, its upload having failed. The program can't start without
it: it looks for it on each drive, stops if it isn't there, and checks a
time stamp of its own for it, as for the other files
([running.md](running.md#the-resource-files-time-stamps)). `Mummy.MMQ`
isn't on the CD.
The program doesn't look for `Mummy.MMQ` as it starts, in a run
*(confirmed)*. String 475, `JINX`, is the CD's volume name: the program finds its
CD by comparing each drive's label with it
([running.md](running.md#finding-the-cd-and-the-files)). String 501
refuses a display of 256 colours or fewer: the game wants 16-bit colour
or more.

### Telling a release apart

The program and its scripts, `Scooby.exe` and `Mummy.mms`, are the same on
the CD and in the install. The series' other games may also call their
programs `Scooby.exe` *(guessed)*, but `Mummy.mms` is this game's own:
it's named after the game's working title, Mummy.

### Other releases

Besides the GSP CD these files come from, the game was sold as
*(published)*:

- **The Learning Company's CD,** first in the US, dated 19 October 2001,
  and in the UK, dated 16 November 2001 and again 14 June 2002.
- **A Polish release,** *Scooby-Doo: Piramidalna zagadka*, in 2003.
- ***Scooby-Doo! Mystery Adventures*,** a box of three CDs with
  *Showdown in Ghost Town* and *Phantom of the Knight*.

None of their files was at hand to compare. Reluva finds any of them
that has `Scooby.exe` and `Mummy.mms` as "(unknown release)". A
translation would at least have its own scripts, lines and films
*(guessed)*.

## In Reluva

- **Detection** (`src/engines/scoobydoo/detection.cpp`) knows the
  English release by the MD5 of the first 5,000 bytes of `Scooby.exe` and
  `Mummy.mms`, and their sizes. Any other release with both files is
  found by their names, as "(unknown release)". The CD's root isn't a
  folder to run from, so it isn't detected: it's imported.
- ***Import Game...*** takes the game from the CD, a copy of the CD, the
  CD's image (a cue sheet or an `.iso`), or an install, and from a folder
  holding some of these side by side. The game's files (`Scooby.exe`,
  `Mummy.mms`, the three `HD` files) go to the top of the game's folder.
  The CD root's resource files and logos go to `cd/`, from which the CD's
  drive is to be played. An install alone lacks the CD's files: the
  import says so, and isn't done until **Add CD or Installed Game...**
  adds the other part.
  The wallpapers, the launcher, the uninstaller and the installer aren't
  copied. `Mummy.MMQ` is copied if a release has it. A copy of the CD
  without `Mummy_01.MMF` isn't imported until it's added, as the game
  won't start without it.
- **Discs Needed:** a folder whose `cd/` lacks `Mummy.MMP` or
  `Mummy_01.MMF` (an install as its installer left it, say) isn't added
  as it is. The launcher asks for the CD and imports the game with it.
  The game plays its drive D: from `cd/` alone.
- **Verify Game Files** asks for every file in the table above that the
  game reads, the logos included. Of the GSP CD's release, each must
  have its size, and the resource files' tables must read and match it
  ([mmfw.md](../formats/mmfw.md)). Of another release, each must be
  there and its tables read. `Mummy.MMQ`, which this CD hasn't, isn't
  asked for.
- **Nothing else for the launcher:** there's no content the game plays
  without (without the CD it can't be played at all), no patch or
  expansion is known, and no document is offered. The one readme, the
  CD's `ReadMe.txt`, is GSP's support notice, and the import leaves it
  on the CD. The launcher's icon is `Scooby.exe`'s own.
- `reluva-tool detect <folder>` and `reluva-tool import <source>` show
  both at work.

## Sources and checks

- **Where the facts come from:** the CD's files and an install made from
  it, compared byte for byte; `Scooby.exe`'s string table, read with a
  short resource-reading script.
- **The other releases:** the listings of the Centre for Computing
  History, Giant Bomb, Spong and Filmweb, and Wikipedia's page on
  *Scooby-Doo! Mystery Adventures*.
- **How it was checked:** `scoobydoo.unit.detection`,
  `scoobydoo.unit.import` and `scoobydoo.unit.mmfw`'s *verify*, on
  folders and an image built in the tests; Verify Game Files and Discs
  Needed by hand on the GSP CD's files, whole and without `cd/`;
  and by hand, `reluva-tool import` from the GSP CD's files, with the
  result detected as the English release.

## Open questions

- Whether the other releases' files are the same as the GSP CD's.
