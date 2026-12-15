# Wheel of Fortune 2003: the game's files

> **Status:** partial · **Code:** `src/engines/artech/detection.cpp`, `src/common/installshield.cpp` · **Checked against:** the English CD's files and its setup's header, and an install made from it · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, what each is for, how the English release
is told apart, and how the CD's setup installs them: the program, its
puzzles and its read-me on the hard disk; its data archives and movies
left on the CD.

## How it works

### The CD and the install

The CD's setup is InstallShield 6's
([installshield.md](../../../../../common/installshield.md)). Its header,
`data1.hdr`, lists 260 entries in 21 file groups. Of the game's, only the
program is packed in a cabinet (`data2.cab`); everything else is loose on
the CD, where setup copies it from.

| Group in `data1.hdr` | Files | Where on the CD | Installed |
|---|---|---|---|
| Program Executable Files | `Wheel3.exe`, `INF1.exe` | Packed in `data2.cab` | Yes |
| Questions | `Regular.bin`, `Bonus.bin` | Loose, at the top | Yes |
| Help Files | `License.txt`, `ReadMe.txt` | Loose, at the top | Yes |
| Data Files | `Data\Vanna.dat`, `Data\wheel.dat`, `Data\menus.dat` | Loose | No: an empty `Data` folder |
| Videos | 225 AVIs in `Video\` | Loose | No |
| Indeo Video Files | `Ir50_32.dll`, `Iac25_32.ax` | Packed in `data2.cab` | Into Windows *(inferred)* |

The other groups are setup's own (its script, its engine, its pictures).
`INF1.exe` is Infogrames' product registration. The install studied has
the program, the puzzles, the read-me, `INF1.exe` and an empty `Data`
folder, and nothing else: the game reads its archives and movies from
the CD *(inferred: its paths, `%sDATA\` and `%sVIDEO\`, and a "Please
insert CD-ROM." message, are in the program)*.

| File | What |
|---|---|
| `Wheel3.exe` | The game's program (565,248 bytes, built 25 August 2002) |
| `Regular.bin`, `Bonus.bin` | The puzzles: the main game's and the Bonus Round's |
| `Data\menus.dat`, `Data\wheel.dat`, `Data\Vanna.dat` | Archives of pictures, sprites, sounds and sequences; `Vanna.dat` is Vanna's voice |
| `Video\*.avi` | The movies: intros, prizes, the Bonus Round, contestants and Vanna |

### Telling the release apart

By the program and the biggest archive, the MD5 of their first 5,000
bytes and their sizes:

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `Wheel3.exe` | `ee5b48b6e0add5ac18d184f04ded0ebf` | 565248 |
| `Data\wheel.dat` | `7a9441d9862d7263ed4d6c46399fd8e0` | 105907440 |

On the CD, before it's installed, the program is in the cabinet: the
English one's entry gives its size, 565,248 bytes, and the MD5 of the
whole file, `852cadee71a582444da113b4fdf45990`, which the installed
program has too.

## In Reluva

- **Recognised:** a folder holding `Wheel3.exe` and `Data/wheel.dat`
  (any case) with those signatures is the English release; with only
  the names, and `Data/menus.dat`, it's "Wheel of Fortune 2003 (unknown
  release)". The install alone, without `Data`, isn't recognised: import
  the CD instead. In `src/engines/artech/detection.cpp` (`detectGames`).
- **Imported** from the CD, or a copy of it, the folder holding
  `data1.hdr` (`planImport`): the files of the groups Program Executable
  Files, Questions, Videos, Data Files and Help Files, but for
  `INF1.exe`, all in one folder as the CD lays them out (`Wheel3.exe`,
  `Data/`, `Video/`), so the game runs without the CD. The program comes
  out of the cabinet, its MD5 checked; the rest is copied. A file the
  header lists but the copy doesn't have is left out, and the import says
  which. The release is the English one when the cabinet's program has
  the size and MD5 in [Telling the release apart](#telling-the-release-apart).
- `reluva-tool import <CD folder> [destination folder]` shows what an
  import takes, and does it.

## Sources and checks

- **Where the facts come from:** the English CD's files and its
  `data1.hdr`, read by Reluva's reader; an install made from the CD;
  the program's text (`strings`).
- **How it was checked:** every loose file of the game's groups that
  the copy studied has matches the MD5 the header gives it (all but 22
  movies are there), and the program taken out of `data2.cab` is byte for
  byte the installed one. An import of the copy gives 211 files
  (564 MB), recognised as the English release. The unit tests
  (`artech.unit.detection`) import a CD laid out the same way, built in
  the test.

## Open questions

- **22 movies the header lists aren't in the copy of the CD studied:**
  `Video\VMS287.avi` to `VMS306.avi` (but `VMS290` and `VMS298`),
  `VMS308`, `VMS313`, `VMS313a` and `Winter1`. Whether the CD has them,
  and the copy lost them, isn't known; another copy of the CD would
  settle it.
- **The program names movies the CD doesn't have:** 63 of the 248 it
  names. 17 are among the 22 above; the other 46, `Video\ConExp\*` (36)
  and `Video\intro01.avi` to `intro10.avi`, aren't in the header either.
  Whether it plays them, and what it does without them, is for the hosted
  game to show.
