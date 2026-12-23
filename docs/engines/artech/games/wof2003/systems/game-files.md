# Wheel of Fortune 2003: the game's files

> **Status:** partial · **Code:** `src/engines/artech/detection.cpp`, `src/common/installshield.cpp` · **Checked against:** the English CD's files and its setup's header, and an install made from it · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, what each is for, how the English release
is told apart, and how the CD's setup installs them: the program, its
puzzles, its data archives and its read-me on the hard disk; its movies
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
| Data Files | `Data\Vanna.dat`, `Data\wheel.dat`, `Data\menus.dat` | Loose | Yes |
| Videos | 225 AVIs in `Video\` | Loose | No |
| Indeo Video Files | `Ir50_32.dll`, `Iac25_32.ax` | Packed in `data2.cab` | Into Windows *(inferred)* |

The other groups are setup's own (its script, its engine, its pictures).
`INF1.exe` is Infogrames' product registration. The install studied has
the program, the puzzles, the read-me, `INF1.exe` and the `Data` folder,
its archives byte for byte the CD's, and no movies: the game reads them
from the CD, a CD-ROM drive labelled `WHEEL3`, its `DATA\` and `VIDEO\`
folders (`0x40d050`; [hosting.md](hosting.md#its-start-up-as-run)).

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
  release)". In `src/engines/artech/detection.cpp` (`detectGames`).
- **Discs Needed** (`missingParts`): an install is recognised, but has no
  movies, and the launcher won't add it as it is: without them a game
  never gets past its WINNER screen, nor is it kept (below). It asks for
  the CD instead, and imports the install with it. A folder with all 225
  movies in `Video/` passes.
- **Imported** from the CD, or a copy of it, the folder holding
  `data1.hdr` (`planImport`): the files of the groups Program Executable
  Files, Questions, Videos, Data Files and Help Files, but for
  `INF1.exe`, all in one folder as the CD lays them out (`Wheel3.exe`,
  `Data/`, `Video/`), so the game runs without the CD. The program comes
  out of the cabinet, its MD5 checked; the rest is copied. A file the
  header lists but the copy doesn't have is left out, and the import says
  which. The release is the English one when the cabinet's program has
  the size and MD5 in [Telling the release apart](#telling-the-release-apart).
- **Imported from an install** (`planImport`, `addToImport`): its own
  files, then, once the CD is added, the CD's that the install hasn't,
  the movies among them; the install's program is kept, so nothing comes
  out of the cabinet. From the CD alone, or with the install, the import
  waits (`ImportPlan::incomplete`) while a movie the CD's header lists
  isn't in the copy: the game can't be finished without them.
- **Without its movies**, as seen in a copy of the import without
  `Video/`, run on a fixed clock: the program puts up a "Video Warning"
  box for each movie it can't open (`LE_SEQNCR_GetAVIFileCharacteristics:
  Unable to open video file named ""`), which Reluva answers with its
  default button, Continue, and goes on: the main menu, a Solo Game's
  set-up, its board and turns. But when the game ended, the turns left
  alone as in the `solo-out` step, WINNER came up at about 250 seconds
  and was still there at 400, a click, Escape and Enter there doing
  nothing, and `wheel.ini` kept no game completed; with the movies,
  `solo-out` reaches the main menu within its 376 seconds, the game kept
  (*seen, not traced*). The original never gets this far: without its
  CD it asks for it at the start ([hosting.md](hosting.md)).
- `reluva-tool import <CD or install folder> [destination folder]` shows
  what an import takes, and does it. `reluva-tool artech verify <game
  folder>` runs Verify Game Files, and says whether the CD is needed.
- **Verify Game Files** (`gameFileChecks`): the program, both puzzle
  files and the three archives, each by its size and MD5 where the
  folder is the English release, else only there; each archive's table
  read and each puzzle file parsed; and every AVI in `Video/` (an
  install has none) starting as an AVI's RIFF. Each file at fault is
  named. Tested on `artech.engine`'s made-up install.
- **In the launcher:** its icon from `Wheel3.exe`; the name "Wheel of
  Fortune 2003", with no version (one release is known) or expansion;
  `ReadMe.txt` and `License.txt` under its documents. No patch,
  expansion or other language of it is known, so none is offered.
- **What the game writes:** `wheel.ini`, its players' records and the
  folders it was run from, beside the program; Reluva keeps it in the
  game's save folder, with anything else it writes to its drive C:
  ([hosting.md](hosting.md)). The program imports no registry
  functions, and writes no other profile (its imports list only
  `WritePrivateProfileStringA`).

## Sources and checks

- **Where the facts come from:** the English CD's files and its
  `data1.hdr`, read by Reluva's reader; an install made from the CD;
  the program's text (`strings`).
- **How it was checked:** every loose file of the game's groups that
  the header lists, all 239 on the copy studied, matches the MD5 the
  header gives it, and the program taken out of `data2.cab` is byte for
  byte the installed one. An import of the copy gives 233 files
  (604 MB), recognised as the English release, and the install is
  recognised as it too. The unit tests
  (`artech.unit.detection`) import a CD laid out the same way, built in
  the test.

## Open questions

- **The program names movies the CD doesn't have:** 46 of the 248 it
  names, `Video\ConExp\*` (36) and `Video\intro01.avi` to `intro10.avi`,
  in neither the header nor the CD. The `ConExp` ones are four each of
  nine people (`charlie1` to `charlie4`, `vanna01` to `vanna08`, John,
  Harry, Steve, Scott, Mark and Gary), opened only by screen 11 of the
  menus' set-up (0x412fe8), which the set-up never builds: it builds
  screens 0 to 9 (0x416d80) *(from the code)*. So they aren't played,
  the Contestant Exam's introduction included. `intro01` to `intro10`
  are named only by a table of pointers (0x478dc8) that nothing in the
  program reads *(from the code)*: they aren't played either. 23 of the CD's 225
  (`surprise.avi`, some `VFB*` and `VMS*`) aren't named in it: named some
  other way, or not used.
