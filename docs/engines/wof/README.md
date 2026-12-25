# The Wheel of Fortune engine

Rebuilds ShareData's *Wheel of Fortune* of 1987 for DOS as a native
program. It's for this one game. Engine id `wof`, in `src/engines/wof/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Wheel of Fortune | `wof` | ShareData, 1987 | DOS | The first edition, English (`MENU.EXE` of 7 May 1987, 61,172 bytes) | Recognised; not playable yet |

A folder with the same six files, but other contents, is taken as *unknown
release*. ShareData's later editions haven't been looked at.

## Where it stands

- The game is recognised, and Verify Game Files checks it.
- Starting it says that it can't be played yet.
- How the original works is written up, most of it from its code, in
  [formats/](#this-folder) and [systems/](#this-folder). What's next is in
  the [plan](PLAN.md).

## Using it

**Add Game…** with the folder holding the game's files. There's nothing to
import: copy them off their floppy disk into any folder.

- **Needed:** `MENU.EXE`, `WHEELS.DAT`, `VALUES.DAT`, `GIRL.DAT`,
  `CHAMPS.DAT` and `ANSWERS.DAT`.
- **`CLIST.DAT`,** the champions, is there only once someone has won.
- **A copy that's been played** is as good as a new one: the game marks its
  puzzles as used in `ANSWERS.DAT`, so that file isn't expected to be as it
  was sold.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/menu-exe.md](formats/menu-exe.md) | The program: how it's packed, and the tables in it |
| [formats/pictures.md](formats/pictures.md) | The wheel, its wedges, the hostess and a heading |
| [formats/answers.md](formats/answers.md) | The puzzles, and which are used |
| [formats/clist.md](formats/clist.md) | The champions list's file |
| [systems/playing.md](systems/playing.md) | The rules: turns, the wheel, letters, solving, the bonus round; random numbers and keys |
| [systems/computer-players.md](systems/computer-players.md) | How the computer plays |
| [systems/champions.md](systems/champions.md) | Who's kept in the champions list |
| [systems/screen.md](systems/screen.md) | Colours, the board, the hostess, and where the rest goes |
| [systems/sound.md](systems/sound.md) | The tunes, the effects and the timer |
| [research/](research/README.md) | The program's functions, by address |
| [PLAN.md](PLAN.md) | The phases to build it, and what was decided |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `wof.cpp` | The `MetaEngine`: recognising the game, checking its files |
| `metadata/` | The game's details, for the launcher |
| `tools/` | `reluva-tool wof` commands (`reluva-tool help wof` lists them) |

## Tests

- `reluva-tests wof` runs its unit tests and its engine test
  (`tests/engines/wof/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Game,** in the puzzle file: four puzzles in a row, played together
  ([answers.md](formats/answers.md)).
- **Tick:** a 64th of a second, which the game measures time in
  ([sound.md](systems/sound.md#the-timer)).
- **Wedge:** one of the wheel's 24 parts
  ([playing.md](systems/playing.md#the-wheel)).
