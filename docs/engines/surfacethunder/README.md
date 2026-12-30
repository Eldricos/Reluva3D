# The Battleship: Surface Thunder engine

Battleship: Surface Thunder (Hasbro Interactive, 2000), by Meyer/Glass
Interactive: the board game's Classic mode in 3D, and Arcade Battleship,
a real-time naval action game. An engine for this one game, whose own
program, `Battleship2.exe`, is to be run in Reluva's x86 interpreter
with Windows and DirectX stood in for ([PLAN.md](PLAN.md)). Engine id `surfacethunder`, in `src/engines/surfacethunder/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Battleship: Surface Thunder | `surfacethunder` | Hasbro Interactive, 2000 | Windows | English 1.0 (`Battleship2.exe`, `Data.mgf`); any other by its files' names, as an unknown release | Plays, in its software renderer: the intro, menus and Classic against the computer seen so far |

## Where it stands

It recognises the English 1.0 release, and other releases by their
files' names, and imports the game from its CD, an install, or both, into
one folder ([systems/game-files.md](systems/game-files.md)). It reads
the archives every data file is in ([formats/mgf.md](formats/mgf.md)),
and its data viewer shows what they hold: its pictures
([formats/mgp.md](formats/mgp.md)), sprites ([formats/mgs.md](formats/mgs.md)),
fonts ([formats/mgfont.md](formats/mgfont.md)), text
([formats/mgtext.md](formats/mgtext.md)), sounds and music
([formats/mgsnd.md](formats/mgsnd.md)), its movies, its 3D models ([formats/npf.md](formats/npf.md)) and its
maps ([formats/gmb.md](formats/gmb.md)) and its scripts
([formats/gle.md](formats/gle.md)). Started, it
plays the game's own program in the x86 emulator, in its software
renderer: the intro, the menus, Classic Battleship against the
computer and over the network, each played to its end, and Arcade's
missions have been seen running
([systems/running.md](systems/running.md)). The plan is in
[PLAN.md](PLAN.md).

## Using it

*Import Game...* in the launcher, with the CD (or a copy of it), takes
the game's files out of the CD's cabinet and copies its movies and music
beside them, 214 MB, into a folder of its own; it needs no CD after.
Started from an install folder, *Add CD or installed game...* adds the
CD. *Add Game...* recognises an install folder as it is, but without the
CD's `RESOURCE` folder the game won't be able to run from it.

For network play, choose HOST TCP/IP or JOIN TCP/IP in Classic
Battleship. To join, ADD an entry on the TCP/IP screen with the host's
IP address or name, select it and press OK; a host on the local network
or on the same machine is found by any entry. A host's router has to
pass UDP port 47624 on to it for players from outside.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| `formats/` | A page per file format: [mgf.md](formats/mgf.md), the archives every data file is in; [mgp.md](formats/mgp.md), the pictures and their compression; [mgs.md](formats/mgs.md), the sprites; [mgfont.md](formats/mgfont.md), the fonts; [mgtext.md](formats/mgtext.md), the text; [mgsnd.md](formats/mgsnd.md), the sounds and music; [npf.md](formats/npf.md), the 3D models; [gmb.md](formats/gmb.md), the missions' maps; [geo.md](formats/geo.md), the missions' grids; [mgtile.md](formats/mgtile.md), the terrain files the game doesn't read; [gle.md](formats/gle.md), the missions' scripts; [slg.md](formats/slg.md), two of them as their editor saved them; [sai.md](formats/sai.md), the tables of the scripts' commands |
| `systems/` | A page per part of how the game behaves: [game-files.md](systems/game-files.md), the game's files and importing them; [running.md](systems/running.md), running the game's own program; [scripts.md](systems/scripts.md), what each of the scripts' commands does; [arcade-play.md](systems/arcade-play.md), Arcade's rules of play: shots, crates, sinkings and the results |
| `research/` | Working notes: address maps, raw findings, notes on recordings |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |

## Code

| Path | What |
|---|---|
| `surfacethunder.cpp` | The `MetaEngine` (name, detection, importing, making an `Engine`) and the `Engine` |
| `formats/mgf.cpp` | Reading the MGF archives |
| `formats/map.cpp` | Reading the `.gmb` maps and `.geo` grids |
| `formats/model.cpp` | Reading the `.npf` models |
| `formats/picture.cpp` | Reading the `.mgp` pictures and the models' textures, and their compression |
| `formats/sprite.cpp` | Reading the `.mgs` sprites and `.mgFont` fonts |
| `formats/script.cpp` | Reading the `.gle` scripts and `.slg` layouts |
| `formats/sound.cpp` | Reading the `.mgSnd` sounds and `.mgMusic` pieces |
| `formats/text.cpp` | Reading the `.mgText` files |
| `host/game_process.cpp` | The game's program in the x86 interpreter: its drives, registry and stand-ins |
| `host/player.cpp` | The game played: its program on a thread of its own, its frames, sound and input |
| `pages/` | The data viewer, in `reluva-viewer` and `reluva-tool` only: a page per kind of file |
| `detection.cpp` | Recognising the release, and finding and importing the game's parts: an install, the CD's cabinet and its `RESOURCE` folder |
| `tools/` | `reluva-tool surfacethunder` commands (`reluva-tool help surfacethunder` lists them) |

## Tests

- `reluva-tests surfacethunder` runs its unit tests and its engine test
  (`tests/engines/surfacethunder/`).
- The game-files test, with your own copy of the game
  (`RELUVA_SURFACETHUNDER`, `ctest -L gamedata`): see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).
