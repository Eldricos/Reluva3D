# Need for Speed III: testing

## Automated checks

### Unit tests

`tests/engines/nfs/unit/`, a file per topic, each a suite
`nfs.unit.<topic>`, on data built in the tests (never the game's files;
the builders are in `tests/engines/nfs/fixtures.h`):

| Suite | What it checks |
|---|---|
| `nfs.unit.detection` | Recognising the game, finding the CD's files, the listings, the game's files in archives; importing the install and the CD into one folder (its setup left out), the CD alone, and another game's CD refused; the Voodoo3 patch recognised in the install, applied from the CD to a game's folder and from its own folder to an import (made-up DLLs of its size) |
| `nfs.unit.formats` | RefPack, `.viv`, `.fsh` and the cockpit's, text, fonts, `.fce`, the sky, collision, sound banks, music, movies |
| `nfs.unit.track` | The Tracks page's models: lighting, weather, animation, reflections, placed sounds, headlights, the road frame, particles, the cars' effects and paint |
| `nfs.unit.computer` | The computer cars' gears, air, driving, catching up, pursuits, hits and the cops' calls |
| `nfs.unit.host` | The hosted game's force effects and THRASH's fog, Direct3D look and blends |

The shared code this game needs is tested with the rest of it:
`common.unit.x86_more` (exact FILD/FISTP, segment registers, the
readable first page, pokes), `common.unit.mmx`, `common.unit.drives`
(drives, a serial port), `common.unit.mixer`, `common.unit.ea_audio`,
`common.unit.prologic`, DirectSound 3D's model in `common.unit.windows`,
and the Glide stand-in's `common.unit.glide`,
`glide_more`, `glide_boards` and `glide_gpu`.

### The basic engine test

`nfs.engine` (`tests/engines/nfs/engine.cpp`), without the game's files:
an install and a copy of the CD made in code (a track, a car's archive,
pictures, strings, a sound bank, a movie, and a stand-in for the
executable), found as the launcher finds them, every page shown in turn
with keys, and the format readers on the same files; against its record
(`tests/engines/nfs/data/engine-record.txt`).

### The game-files test

With your own copy, `RELUVA_NFS3=<the install> ctest --test-dir build -L
gamedata`, the CD's files in a folder beside the install, of any name
(`NFS3-CD`, say): the first that holds `nfs3.exe` and the music
(`GameData/Audio/pc/*.mus`), as the engine finds it.
`tests/engines/nfs/gamedata.cmake` runs `reluva-tool nfs` commands on the
game, one step each:

| Step | What it runs |
|---|---|
| `release` | What the game is (`reluva-tool detect`), and whether the CD's files are beside it |
| `survey` | The game's files in the install and on the CD by name, size and MD5, as one checksum: `GameData`, `FeData`, `Patch` and the programs and DLLs at the top, not the CD's set-up extras (`redist`, `ad`, `setup`, `eDocs`...) nor what the game writes as it's played (replays, ghosts); the listing is left in the step's output folder as `files.txt`. And every file the engine reads, read and counted (`survey`) |
| `formats` | Every archive, picture, string table, font, model, track, collision file, sound, music section, movie frame and movie's sound decoded, each kind as a checksum (`survey -hash`) |
| `host` | The retail game run from the menus into a Hometown race by clicks, on an instruction clock (`host -deterministic 50000 -nomovie -native`, 3.5 billion instructions): its end state, its system calls and the last frame written (in the race), as checksums |
| `host_glide` | The same with its own Voodoo 2 renderer on the Glide stand-in (`-glide`) |
| `translation` | A translation pack's tables exported (`translation-export -language fr`) and exported again (nothing new), the English as its own translation through the check (0 problems), a made-up pack's (`-made-up -language qps`) check counts, and the main menu (frame 1536) as the game draws it, with the made-up pack and with the English as a pack (`host -translation`): the made-up pack's differs, the English's is the game's; about three minutes |
| `content` | Mod profiles over the install (`content-check`, below): the files seen with no profile, an empty one and a test mod, the program patched by the mod and run with it reading the mod's files, a car's archive rebuilt, a car added and its script's files, its writes in the profile's folder, the install, CD and mods unchanged |

The records, in `tests/engines/nfs/data/gamedata/<release>/`, hold only
counts and checksums. They were made on Linux with the US Classics CD's
install (`classics`), with its maths library, and matched on Windows 10
too ([Last checked](#last-checked), 28 November 2026). The hosted steps are
still to be run with Reluva's own maths functions, used since December
2026 ([maths.md](../../../../common/maths.md)).

**A baseline of your own in `reluva-viewer`'s Tests window**
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#the-tests-window)) is kept in a folder
per engine, this engine's in `<the window's folder>/nfs/`
(`RELUVA_GAMEDATA_RECORDS_ROOT`). One made from the command line with
`RELUVA_GAMEDATA_RECORDS` isn't found there: make it again in the window,
with **Make my baseline**, before making the changes it's to check.

**Mod profiles with the real game** (`reluva-tool nfs content-check
<install> [scratch folder] [instructions] [-package <file> <name>]...`;
[content-system.md](../../../../common/content-system.md),
P5.6): a content system of its own in the scratch folder, profiles
started as the launcher starts them. Every file the game's own Windows
functions list and read on C:, with an empty profile and with a test mod
(a changed `readme.txt`, a file added, copies of the front end's text
files, and a folder named as the first car's `car.viv` with a copy of
its first member, P6.6, a patch to `nfs3.exe`, P6.7, a script, P6.8,
writing a file from the mod's readme and a front-end text file again,
all agreed to as the player would, and a car added, P6.9d, the first
car's archive under serial number 99) against no profile: the
archive rebuilt from it must be the install's, byte for byte, the
script's file what it wrote, and the program patched as loaded; the program run with the mod on
the same clock as `host` (3 billion instructions unless told), which of
its files came from the mod and which from the cache (rebuilt
archives and the script's files), the added car among the mod's, and
any message the game shows, a run that ends before the clock does
counted as the game stopping; every
write in the profile's folder; and the install, CD and mods unchanged. The program runs only with a copy of the CD
beside the install, as it asks for its CD; without one the run is left
out. It is the game-files test's `content` step. Each `-package` is a
player's own package, a car's .zip or installer, imported as *Add Mod
Package* does and laid out as the car `<name>`, enabled above the test
mod: its files are listed, let through the comparison, and the run must
read its `car.viv` from it.

### What the automated checks don't cover

These need a person, or real hardware the tests don't have:

- **Two machines** racing over a LAN and over the internet: so far only
  two copies on one machine have played
  ([PLAN.md](PLAN.md#phase-5b-hosted-game-if-the-gate-passes), Still to
  do).
- **Playing by hand on a real system:** a real GPU with speakers, a pad
  and a wheel; how the force feedback feels on a real wheel (a real pad
  has been tried; PLAN.md, Force feedback and Still to do).
- **Sounds as heard:** the wall hits' sounds, measured but not listened
  to ([formats/col.md](formats/col.md#virtual-road-id-15-36-bytes-per-point)),
  and not matched in footage
  ([bnk.md](../../formats/bnk.md#seen-in-footage-november-2026)); the
  thunder queued with each lightning bolt, not listened for
  ([formats/hrz.md](formats/hrz.md#the-weather-against-footage-november-2026)).
- **A real Pro Logic decoder** of the time placing the voices behind:
  only the matrix's sums are measured ([UNCONFIRMED.md](UNCONFIRMED.md#inferred),
  [PLAN.md](PLAN.md#open-questions)).
- **A real Voodoo2's frames:** the Glide stand-in's dither and blend
  rounding are choices that only a real card's frames can settle
  ([systems/thrash.md](systems/thrash.md#dithering),
  [docs/common/graphics/glide.md](../../../../common/graphics/glide.md#open-questions)).
- **Other releases:** the original 1998 retail, the UK and German
  releases and patched copies, each with its own hashes
  ([UNCONFIRMED.md](UNCONFIRMED.md#guessed), [README.md](README.md)).
- **Split screen with two real controllers:** player 2's joystick was
  checked in `reluva-tool nfs host` alone, with split screen poked
  (PLAN.md, Player 2's joystick), not played from the game's own menus
  with two pads, nor with player 2's bindings changed in Game Controls.
- **The network under strain:** positional updates over a slow or lossy
  link, and a joystick's analogue controls over the network, which no
  run has used ([systems/net.md](systems/net.md#open-questions)).

## A playthrough by hand

1. Add the install (with the CD's files beside it) in the launcher; it's
   found as "Need for Speed III: Hot Pursuit (Classics)".
2. In `reluva-viewer <the install>`, Tab through the pages: the tracks and cars in
   3D, textures, strings, fonts, sounds, music and movies.
3. Started from the launcher, the game: the intro movie (Esc skips it),
   the menus with the mouse, a Single Race on Hometown; the HUD, the
   sound, the cars.
4. A Hot Pursuit race, and a race on another track by night and in the
   rain.
5. Two copies on two machines (or two addresses on one): a network race
   over TCP.
6. `renderer=glide` and `renderer=direct3d`: the same race, its look.
7. Two controllers, Player 2's set in Game Settings: a split-screen race,
   each pad driving its own car.
8. With *Manual Pause* on, Pause/Break in a single race pauses it; in a
   network race it doesn't.

### The launcher by hand

What the [launcher checklist](../../../../launcher-integration.md#checklist)
asks to be seen working, and what has been
(December 2026, `reluva` on a virtual X display without a GPU):

| Check | Seen | How |
|---|---|---|
| The icon (`nfs3.exe`'s) in the list | Yes | The launcher's list, its entry |
| The details panel | Yes | Developer, publisher, year, genre and theme as `nfs3.ini` has them |
| The window title | Yes | "Need for Speed III: Hot Pursuit", and "- Paused" with its reason while paused; with `title_version`, "- Version 27, 2.0" |
| Verify Game Files | Yes, in code | `nfs.engine`: an install, and an import with a damaged music file and movie, each named. On the import, every music file (19) and movie (4) read by `mus-info` and `mad-info` |
| A downloaded car offered to Add Expansion | Yes, in code | `nfs.unit.detection`: refused, `addons` says no expansion |
| Missing files, then restored | Yes | The install moved away: the entry dimmed, *Locate Game* in *Start*'s place; moved back, as before |
| Locate Game's folder picker | No | Its dialog wasn't driven |
| Added without its CD | Yes, in code | `missingParts`, by `nfs.engine`; the game itself refused to start (REVERSE_ENGINEERING.md, CD check) |
| Import: install alone, CD alone, both, with the Voodoo3 patch | Yes | `reluva-tool import`: the install alone asks for the CD; the CD alone or both are "everything the game needs"; with the patch, its `voodoo2a.dll` (110,592 bytes, for Glide 3) replaces the game's. The import started without the CD message box and drew its menus, and its renderer ran on `-glide -glideboard voodoo3` (1,019 frames) |
| Apply Patch, `addons` | Yes, in code | The patch is found in `Patch/Voodoo3` (above); `addons` says installed for the import's renderer and available for the install's (93,382 bytes) |
| Focus lost and regained | Yes | Another window focused: "Paused (focus lost)", no frames for 6 s; focused again, it went on |
| Pause/Break | Yes | With Network Play on, in the menus |
| Screenshot (F12) | Yes, without a GPU | A PNG of the game's 4:3 picture (1066x800 in a 1280x800 window) in the game's `screenshots/` |
| Screenshot of what a GPU presents | No | No GPU here |
| Resizing the window | Yes | 800x600: the picture scaled to it, and the size kept for next time |
| Fullscreen (Alt+Enter) | Not shown | With no window manager the window kept its size; to be seen on a desktop |
| Play statistics | Yes | After a run left with Ctrl+F5: `launch_count` up by one, `play_seconds` by the run's time, `last_played` its date; the list's Last Played and Time Spent Playing |
| Game Settings, Game Controls | Yes | Game Settings' NFS III options; Players 1 and 2's controllers; Game Controls with *Bindings For* both players |
| Live Action Preview, binding a controller or wheel | No | No controller here |
| Keyboard actions on a mouse button or a controller | Yes, in code | `nfs.unit.controls`; not yet played |

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 1 January 2027 | Classics (`27, 2.0`), with the CD, T65 | Linux | `reluva-tool nfs content-check -package kitt2.zip kitt -package 456g_e.exe 456g`: a fan's KITT from its .zip and EA's Ferrari 456M GT from its installer, each laid out as a new car and enabled, both `car.viv` read by the game at its start; 0 problems. Not raced |
| 28 December 2026 | Classics (`27, 2.0`), with the CD | Linux | After the second merge of main: `content` stops at its instruction limit at `0x0051117e`, not `0x00510b48`, the same 130 files opened, 3 of them the mod's; main's emulator changes since (natives' writes found by how they take the memory, among others) change where the same number of instructions ends. Its record made again; `translation` as recorded |
| 27 December 2026 | Classics (`27, 2.0`), with the CD, T31 | Linux | The new `translation` step passed, its record made: 2,465 lines in 3 tables, the English as a pack 0 problems, the made-up pack's 2,238 lines with letters Windows-1252 lacks (by design), 5 fonts written and a titles' alphabet of 26 letters. With made-up packs in Cyrillic and Greek and DejaVu Sans as their `font.ttf` (not committed), the main menu read in each script ([translation.md](../../../../common/translation.md#the-need-for-speeds)). The other steps weren't run again |
| 23 December 2026 | Classics (`27, 2.0`) | Linux | The window title's version, in `reluva`; Verify Game Files' music and movies; a downloaded car refused by Add Expansion |
| 23 December 2026 | Classics (`27, 2.0`) | Linux | The launcher by hand (above); the CD check; the imports; all the automated checks |
| 23 December 2026 | Classics (`27, 2.0`) | Linux | `nfs.unit`, `nfs.engine` and `gui.unit` passed. In `reluva-tool nfs host`, a split-screen race with two joysticks: player 2's car steered by the second alone. In `reluva` on a virtual display with Network Play on: Pause/Break paused the game and resumed it. `nfs.gamedata.release` passed; `survey`, `formats`, `host` and `host_glide` differed from the Windows records (`survey` and `host` differ the same way without this change) |
| 14 December 2026 | Classics (`27, 2.0`), with the CD, P6.9d | Linux | `nfs.gamedata.content` passed, its record made again: the test mod adds a car (`GameData/CarModel/Rluv`, the first car's archive with serial number 99), which the run read with the game's own. With the same serial number as the first car, the game stopped at "Duplicate cars found in carmodel folder!", which the check now counts. The other steps weren't run again |
| 13 December 2026 | Classics (`27, 2.0`), with the CD, P6.8 | Linux | `nfs.gamedata.content` passed, its record made again: the test mod's script asked about and allowed its settings level, its file the game's, and the run read `FeData/Text/arial10b.ffn` from the script's files, as the script wrote it again. The other steps weren't run again |
| 13 December 2026 | Classics (`27, 2.0`), with the CD, P6.7 | Linux | `nfs.gamedata.content` passed, its record made again: the test mod's patch to `nfs3.exe` (`0x43f43f`, the network dialog's store) asked about, agreed to and applied as the program loaded, the run as before. The other steps weren't run again |
| 13 December 2026 | Classics (`27, 2.0`), with the CD, P6.6 | Linux | `nfs.gamedata.content` passed, its record made again: the folder named as `GameData/CarModel/Amd7/car.viv` rebuilt the archive the same as the install's, and the program run with the mod opened it. The other steps weren't run again |
| 13 December 2026 | Classics (`27, 2.0`), with the CD | Linux | `nfs.gamedata`: `release` and the new `content` passed (the program run with the mod read `fedata/text/text.eng` and two fonts from it). `survey`, `formats`, `host` and `host_glide` differ from their records, the same at main's d591bc02c, before the content system's NFS III changes: the file listing (1,825 files), the counts, the end states' instruction and frame counts and the last frames written are the records', the survey's, `-hash`'s and end states' checksums not |
| 13 December 2026 | Classics (`27, 2.0`), the install without the CD | Linux | `reluva-tool nfs content-check`: 863 files, the same with an empty profile as with none, the test mod's two changes and nothing else, the install and mods unchanged. The program wasn't run: it asks for its CD, and none was there. The game-files test's steps all need the CD, so weren't run |
| 28 November 2026 | Classics (`27, 2.0`) | Windows 10 | `nfs.gamedata` passed, after the host's changes for NFS II SE (input delivered before the main thread's functions; a hook for file reads' time, not set for NFS III; the DirectX key, NFS II SE's only) |
| 13 November 2026 | Classics (`27, 2.0`) | Linux, after the merge into main | The automated checks; `reluva-tool nfs host` into a Hometown race natively and with `-glide`; a two-copy TCP race; the Tracks page |
