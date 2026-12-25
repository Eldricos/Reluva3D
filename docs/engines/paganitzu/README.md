# The Paganitzu engine

Paganitzu is a puzzle game for DOS by Keith Schuler, published by Apogee
Software in 1991 in three parts, each a game of its own. Reluva writes the
game anew rather than run its programs. Engine id `paganitzu`, in
`src/engines/paganitzu/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Part 1: Romancing the Rose](games/paganitzu1/README.md) | `paganitzu1` | Apogee Software, 1991 | DOS | 1.01, 1.02 | Recognised |
| [Part 2: Quest for the Silver Dagger](games/paganitzu2/README.md) | `paganitzu2` | Apogee Software, 1991 | DOS | 1.02 | Recognised |
| [Part 3: Jewel of the Yucatan](games/paganitzu3/README.md) | `paganitzu3` | Apogee Software, 1991 | DOS | 1.02 | Recognised |

## Where it stands

The launcher recognises each part and checks its files. None can be played
yet: starting one says so. What comes next is in [PLAN.md](PLAN.md).

### In the launcher

- **Add Game...** takes a part's folder as it is. There is nothing to
  import: the game came on floppies, and its folder is all of it.
- **One folder may hold all three parts,** as each names its files after
  itself (`PAGA1.007`, `PAGA2.007`). Each is found as a game of its own.
- **A release is told** by its two programs (`.001`, `.002`) and its rooms
  (`.007`). A folder with other versions of these is taken for an unknown
  release.
- **Verify Game Files** checks each file's size and start for a release it
  knows, and that each file is there for one it doesn't. A damaged program
  or rooms file therefore isn't named: it makes the release an unknown one.
- **The icon** is one the launcher draws, as the DOS programs hold none.
- **Not offered yet,** as the game can't be played: Game Controls,
  Continue Game, the launcher's pause and the frame cap.

## Using it

Each part's page says which folder to add:
[Part 1](games/paganitzu1/README.md#using-it),
[Part 2](games/paganitzu2/README.md#using-it),
[Part 3](games/paganitzu3/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [PLAN.md](PLAN.md) | What the files show so far, the plan, its risks and decisions |
| [games/](games/) | A folder per part, for what is that part's own |

The parts are revisions of one program, with the same kinds of file, so a
page on what they share goes in this folder.

## Code

| Path | What |
|---|---|
| `paganitzu.cpp` | The `MetaEngine` (the parts' names, making an `Engine`) and the `Engine` |
| `detection.cpp` | The parts and their releases, and checking their files |
| `metadata/` | What the launcher says of each part |
| `tools/` | `reluva-tool paganitzu` commands (`reluva-tool help paganitzu` lists them) |

## Tests

`reluva-tests paganitzu` runs its unit tests and its engine test
(`tests/engines/paganitzu/`). What they cover, and what to check by hand:
[Part 1's TESTING.md](games/paganitzu1/TESTING.md).

## Terms

- **Part:** one of the three games. The game also calls them episodes.
- **Room:** a level, one screen of 16 x 12 cells.
