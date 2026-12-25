# The Clue: Master Detective engine

Will play the DOS game of 1989, rewritten, from the player's copy. So far it
goes from the title to the choice of players. It's for this one game. Engine
id `cluemd`, in `src/engines/cluemd/`.

It isn't [Clue: Murder at Boddy Mansion](../clue/README.md), the Windows game
of 1998, which has an engine of its own.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Clue: Master Detective | `cluemd` | Virgin Mastertronic (Leisure Genius), 1989 | DOS | English | Its opening, menus and choice of players; not played yet |

Another release for DOS is taken as *unknown release*, by its files' names.
The Amiga, Atari ST, Apple II and Commodore 64 versions are other programs,
which this doesn't run.

## Where it stands

- The game is found by *Add Game...*, with its details.
- *Verify Game Files* checks every file Reluva needs of it.
- `reluva-viewer` shows everything read from them: the screens, the cards,
  the figures, the font, the text and the board.
- It starts: the title, the two scenes in the study, the four menus, and
  the choice of who plays which suspect.
- *[ Start ]* says that the game itself can't be played yet, as the menus say
  of saving, loading and printing. What comes next: [PLAN.md](PLAN.md).

## Using it

**Add Game…** with the folder holding `EGACLUE.EXE`: the one the game was
installed to (`\CLUE`), or the floppies' files copied into one folder.

- **No importing:** the floppies' own installer only copies every file to
  one folder, so there's nothing to unpack.
- **From two floppies,** copy both into the same folder.
- **Its icon** is one the launcher draws: DOS programs have none.
- **The mouse** does everything, but for typing names. A press, Enter or
  Escape cuts each scene of the opening short.
- **A controller** can move the pointer: Game Controls, in the launcher.
- **To see its files,** run `reluva-viewer` on the folder. Tab goes to the
  next page, Escape leaves, and each page lists its own keys.
- **No manual** came with the copy looked at, so none is offered.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/files.md](formats/files.md) | What each file is, and how the game is recognised |
| [formats/pictures.md](formats/pictures.md) | The screens, the cards, the figures and the font |
| [formats/program-data.md](formats/program-data.md) | The text, the board and the pointers, in the program |
| [formats/saves.md](formats/saves.md) | The saved game |
| [systems/interface.md](systems/interface.md) | The opening, the menus, the alerts and the choice of players |
| [research/](research/README.md) | Working notes: the programs, by address |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `cluemd.cpp` | The `MetaEngine`, and the `Engine` |
| `detection.cpp` | Recognising the game, and checking its files |
| `formats/` | Reading the pictures, the font, the text, the board and the pointers |
| `game/` | The game from start to end, its players, and its files, loaded from its folder |
| `render/` | The screen, and drawing on it |
| `ui/` | The pointer and input, the menus, the alerts, and the screens before the game |
| `pages/` | The data viewer's pages |
| `metadata/` | What the launcher says of the game |
| `tools/` | `reluva-tool cluemd` commands (`reluva-tool help cluemd` lists them) |

## Tests

- `reluva-tests cluemd` runs its unit tests and its engine test
  (`tests/engines/cluemd/`).
- `cluemd.gamedata` checks the game's own files.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).
