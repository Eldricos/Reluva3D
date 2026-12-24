# Star Wars: X-Wing Alliance

Game id `xwa`, on the [X-Wing engine](../../README.md); its code
is in `src/engines/xwing/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English retail, version 1.0, two CDs (Windows); `XWINGALLIANCE.EXE` linked 4 March 1999 | `XWINGALLIANCE.EXE` and `TGSMUSH.DLL` (`detectionTable`, `src/engines/xwing/detection.cpp`) | Imported from its CDs or their images, and plays |
| Other releases, and any patched version | The same two files present (`fallbackTable`): "unknown release" | Not seen |

Signatures, for detection (MD5 of the first 5000 bytes, size):

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `XWINGALLIANCE.EXE` (the game) | `e85e7b143cb6993242e02b5b9a2aeaac` | 2066944 |
| `Alliance.EXE` (the launcher) | `06cf0e4a6d39c7cf6e12c3b33f918ed8` | 598016 |
| `TGSMUSH.DLL` (the movie player) | `64f96f2361423d75ac22a490924e97d4` | 147456 |

### The install and the CDs

An install, and images of both CDs (`XWA__DISK_1`, 611,942,400 bytes;
`XWA_DISK_2`, 652,212,224), compared byte by byte *(confirmed)*:

| On the CDs | In the install | Notes |
|---|---|---|
| CD 1's `ALLIANCE/` (396 files) | The same paths | Every file the same bytes |
| `FLIGHTMODELS/`, `MISSIONS/`, `RESDATA/`, on both CDs | `FLIGHTMODELS/` (332 files), `MISSIONS/` (55), `RESDATA/` (38) | The same bytes |
| `WAVE/` | Not there | Speech and front end sounds, read from the CD. CD 1 has the prologue's, CD 2 battles 1 to 7's |
| `MOVIES/` | Not there | Read from the CD: the opening on both, the prologue's on CD 1, the battles' on CD 2. The install's own `MOVIES/` holds seven others, from `ALLIANCE/` |
| `INSTALL/` | The readme, the troubleshooting guide, the licence | And the installer's own files |
| `DISK1.ID`, `DISK2.ID` | `DISK1.ID` | Tell the CDs apart |

No file that's on both CDs differs between them, so an install can be
made from the CDs alone, and both are needed to play it through.

`MISSIONS/` holds 53 missions: a prologue of nine, and seven battles of
four to seven, by their files' names (`1B0M1FW.TIE` is the prologue's
first).

### Its files

What each kind is, by its name, its first bytes and the files the
program opened in the trial: *(inferred)* but where marked. Each gets a
page in `formats/` once it's read.

| Files | What they hold |
|---|---|
| `.OPT` | Ships and other 3D models |
| `.DAT` in `RESDATA/` | Groups of pictures |
| `.CBM` | The front end's pictures |
| `.TIE`, `.SKM` | Missions, and saved skirmishes |
| `.LST`, `.TXT` | Lists and text, a string's name between `!` marks before it *(confirmed)* |
| `.SNM`, `.SUB` | Movies: SMUSH, 640 by 480 at 15 frames a second, starting `SANM` *(confirmed)*, and their subtitles. Not the `ANIM` kind [Reluva reads](../../../../common/video/smush.md) |
| `.IMC` | Music, compressed, starting `MCMP` *(confirmed)* |
| `.ABP`, `.FNT` | Fonts |
| `.PLN`, `.PLO` | The computer pilots' plans |
| `.WAV`, `.FLC` | Sounds, animations |
| `.PLT`, `config.cfg` | A pilot, and the settings, as the game saves them *(confirmed)* |

## Where it stands

It's recognised, imported from its CDs and its files verified; it
plays by its own program in the x86 emulator
([systems/hosting.md](systems/hosting.md)): the movies, the menus, the
campaign's first mission and skirmishes, in scripted runs. Nobody has
played it through, and no battle that needs CD 2 has been flown.

## Using it

- **From the CDs:** *Import Game...* on CD 1, a copy of it or its image
  (`.iso`, or a cue sheet); then *Add Other Disc...* for CD 2. A folder
  holding both images gives both at once. It takes about 1.1 GB: the
  installer's files, and each CD's `WAVE/` and `MOVIES/` in `cd1/` and
  `cd2/`.
- **From an install:** it doesn't have the CDs' speech and movies, so
  *Add Game...* asks for them (*Discs Needed*) unless copies of the CDs
  are in its folder or beside it, or the settings `cd1path` and `cd2path`
  name them.

- **To fly:** a controller, or the mouse, or the arrow keys
  ([systems/controls.md](systems/controls.md)); the game's keys are in
  its `JOYSTICK.TXT` (*Documents*). Escape in flight opens its menu.
- **Pilots and settings** go in the game's save folder, the install left
  as it is. A mission under way isn't saved.
- **`commandline`** in the game's section of `reluva.ini` is what follows
  the program's name: `commandline=skipintro` leaves out the opening
  movies, which Escape skips too.

## This folder

| Page | What's in it |
|---|---|
| This page | The release, the CDs and the files |
| [systems/hosting.md](systems/hosting.md) | The retail program run in the x86 emulator |
| [systems/controls.md](systems/controls.md) | Its joystick, from a controller, the mouse or the keys |
| [PLAN.md](PLAN.md) | The goal, native or hosted, the phases, the decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
