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

| Files | What they hold | Read by Reluva |
|---|---|---|
| `.OPT` | Ships and other 3D models | [opt.md](formats/opt.md) |
| `.DAT` in `RESDATA/` | Flight's pictures, in groups | [dat.md](formats/dat.md) |
| `.CBM` | The front end's pictures | [cbm.md](formats/cbm.md) |
| `.BMP`, `.FLC` | A few of the front end's pictures and animations. `REBLOGO.FLC` is no animation, but Autodesk Animator's settings | [flic.md](../../../../common/video/flic.md) |
| `.TIE`, `.SKM` | Missions, and saved skirmishes | [missions.md](formats/missions.md) |
| `.PLT` | A pilot, in the save folder | [pilot.md](formats/pilot.md) |
| `.LST`, `.TXT` | Lists and text | [text.md](formats/text.md) |
| `.SNM`, `.SUB` | Movies: LucasArts' 16-bit SMUSH, and their subtitles | [movies.md](formats/movies.md) |
| `.IMC` | Music, in parts the game moves between | [music.md](formats/music.md) |
| `.ABP`, `.FNT` | Fonts | [fonts.md](formats/fonts.md) |
| `.WAV` | Sounds, and on the CDs speech | Yes, plain Windows sound |
| `PAIPLAN.PLN`, `PAIPLAN.PLO` | The computer pilots' plans, as text and as the game made of it | No |
| `SPEC.RCI`, `NEWPAL.ACT`, `XWAHS.TBL` | Not known, a palette of 256 colours, and the best scores *(inferred)* | No |
| `.PLT`, `config.cfg` | A pilot, and the settings, as the game saves them | No |

## Where it stands

It's recognised, imported from its CDs and its files verified; it
plays by its own program in the x86 emulator
([systems/hosting.md](systems/hosting.md)): the movies, the menus, the
start of each of the campaign's 53 missions and skirmishes, alone and
between two copies over the network, in scripted runs. With missions
changed to be won at once, the campaign goes on to its end. Nobody has played
it through ([TESTING.md](TESTING.md#a-playthrough-by-hand)).

Its pictures, models, missions, texts, music, sounds and movies are read,
and shown in the data viewer (`reluva-viewer`). The game doesn't need
that to play: its own program reads them.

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
- **To change the controls:** *Game Controls*; every command and
  steering can be any key, mouse or controller input
  ([systems/controls.md](systems/controls.md#changing-the-controls)).
- **To skip the opening movies:** turn off *Opening Movies* in the game's
  settings, or press Escape as they play.
- **To draw on the graphics card:** *3D Drawing* in the game's settings,
  and with it the picture's size, smoothing and *Widescreen*
  ([systems/hosting.md](systems/hosting.md#on-the-graphics-card)).
- **To play with others:** *Multiplayer* in the combat simulator, over
  TCP/IP, each on a copy of Reluva
  ([systems/multiplayer.md](systems/multiplayer.md#in-reluva)).
- **`commandline`** in the game's section of `reluva.ini` is what else
  follows the program's name.

## This folder

| Page | What's in it |
|---|---|
| This page | The release, the CDs and the files |
| [formats/](formats/) | What each kind of file holds |
| [systems/hosting.md](systems/hosting.md) | The retail program run in the x86 emulator |
| [systems/controls.md](systems/controls.md) | Its keys and joystick, from a controller, the mouse or the keyboard, and changing them |
| [systems/multiplayer.md](systems/multiplayer.md) | How copies find each other and play together |
| [PLAN.md](PLAN.md) | The goal, native or hosted, the phases, the decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
