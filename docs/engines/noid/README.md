# The Avoid the Noid engine

For Avoid the Noid, the pizza delivery game of 1989 for DOS, and no other
game. It can't be played yet: Reluva finds it and checks its files. It's to
run on code of Reluva's own, not its own program. Engine id `noid`, in
`src/engines/noid/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Avoid the Noid | `noid` | ShareData, 1989 | DOS | 1.1, EGA, English | Not playable yet: found, and its files checked |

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
| `tools/` | `reluva-tool noid` commands (`reluva-tool help noid` lists them) |

## Tests

- `reluva-tests noid` runs its unit tests and its engine test
  (`tests/engines/noid/`).
- `noid.gamedata` checks the game's own files.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Bank:** `MDIDF.BIN`, the music's instruments and songs in one file.
