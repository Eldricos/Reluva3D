# The Avoid the Noid engine

For Avoid the Noid, the pizza delivery game of 1989 for DOS, and no other
game. It can't be played yet: Reluva finds it, checks its files and reads
what's in them. It's to run on code of Reluva's own, not its own program.
Engine id `noid`, in `src/engines/noid/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Avoid the Noid | `noid` | ShareData, 1989 | DOS | 1.1, EGA, English | Not playable yet: found, its files checked, and all of them read |

Another release for DOS is taken as *unknown release*, by its files' names.
A version 1.0 is listed by PixelatedArcade, and a box for CGA and Hercules
by Eli's Software Encyclopedia; neither has been seen here. The Commodore
64 game is another program, which this won't run.

## Where it stands

- **Add Game...** finds it, and shows its name, version and details.
- **Verify Game Files** checks every file of version 1.1, and names each
  that's missing or damaged.
- Starting it only says that it can't be played yet. What comes next is in
  [PLAN.md](PLAN.md).

## Using it

**Add Game...** with the folder holding `NOID.EXE`. The game came on
floppies as one folder of files, so there's nothing to install or import:
copy the disk's files into a folder.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/packed.md](formats/packed.md) | How its pictures and music are packed |
| [formats/pictures.md](formats/pictures.md) | Its pictures, sprites and their masks |
| [formats/sounds.md](formats/sounds.md) | Its songs, tunes, effects and laughs |
| [formats/program.md](formats/program.md) | The tables in its program: floors, animations, phones |
| [PLAN.md](PLAN.md) | What's to be done, in what order, and what was decided |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `noid.cpp` | The `MetaEngine` (detection, checking files) and the `Engine` |
| `formats/packed.cpp` | Unpacking its files |
| `formats/picture.cpp` | Reading and drawing pictures and sprites |
| `formats/speaker_sounds.cpp` | Reading the effects and laughs |
| `formats/program.cpp` | Reading the tables in `NOID.EXE` |
| `game_data.cpp` | All of the above from one folder, and drawing a floor |
| `tools/` | `reluva-tool noid` commands (`reluva-tool help noid` lists them) |

## Tests

- `reluva-tests noid` runs its unit tests and its engine test
  (`tests/engines/noid/`).
- `noid.gamedata` checks the game's own files.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Bank:** `MDIDF.BIN`, the music's instruments and songs in one file.
- **Screen:** one of 12: the street, ten of three floors each, the roof. The
  code calls it a floor, as the program numbers them.
- **Storey:** one of a screen's three, 1 at the bottom.
- **Tune:** a list of notes for the PC speaker, where a *song* is the
  AdLib's.
- **Wave:** a place Noids come in: which storey and side, what kind, how
  often.
