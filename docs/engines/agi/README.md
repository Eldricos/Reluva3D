# The AGI engine

The Adventure Game Interpreter is Sierra On-Line's engine for the
adventures it made in the 1980s: a general program that plays a game
written as scripts, pictures, animated figures and sounds. Reluva
reimplements it natively, for a family of games; each game's pages are in
`games/`. Engine id `agi`, in `src/engines/agi/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Mixed-Up Mother Goose](games/mumg/README.md) | `mumg` | Sierra On-Line, 1987 | DOS | English, AGI 2.915 | Recognised, all its files read, and its pictures, views and text drawn; not yet playable |

Sierra made over a dozen games on AGI *(published)*. No other has been
looked at; each would get a folder in `games/` once a copy has been
checked. A game that isn't in the table isn't recognised.

## Where it stands

Reluva finds Mixed-Up Mother Goose, checks its files, and reads all that's
in them. It draws its pictures, its views and its messages as the original
does, in the data viewer so far: starting the game only says that it can't
be played yet. The plan is in
[games/mumg/PLAN.md](games/mumg/PLAN.md).

## Using it

[Mixed-Up Mother Goose's page](games/mumg/README.md#using-it) says how to
add it.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [games/](games/) | A folder per game, for what was worked out from it: [mumg](games/mumg/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `agi.cpp` | The `MetaEngine` (what the launcher asks of the engine) and the `Engine` |
| `detection.cpp`, `detection.h` | The releases it recognises, and checking an install's files |
| `formats/` | Reading the games' files: the directories and volumes (`resources`), the scripts (`logic`, `code`, `commands`), pictures, views, sounds, words, objects and saved games |
| `graphics/` | Drawing: pictures and cels on the canvas, the screen, and messages laid out and in their windows |
| `metadata/` | What the launcher says of each game |
| `pages/` | The data viewer's pages, in `reluva-viewer` |
| `tools/` | `reluva-tool agi` commands (`reluva-tool help agi` lists them) |

## Tests

`reluva-tests agi` runs its unit tests and its engine test
(`tests/engines/agi/`). What they cover, and what to check by hand:
[Mixed-Up Mother Goose's TESTING.md](games/mumg/TESTING.md).

## Terms

- **Resource:** one of a game's scripts, pictures, views or sounds, known
  by its kind and a number from 0 to 255
  ([resources.md](games/mumg/formats/resources.md)).
- **Logic:** a script, with the messages it shows
  ([logic.md](games/mumg/formats/logic.md)).
- **Picture:** a room's background, as the steps that draw it
  ([picture.md](games/mumg/formats/picture.md)).
- **Canvas:** where pictures and figures are drawn before they're shown,
  with a colour and a priority for each pixel
  ([drawing.md](games/mumg/systems/drawing.md)).
- **Priority:** how far to the front something is drawn, or a mark on the
  ground, 0 to 15 ([drawing.md](games/mumg/systems/drawing.md#priorities)).
- **View:** a figure or a thing, in the drawings it's animated with: cels,
  in loops ([view.md](games/mumg/formats/view.md)).
- **Volume:** a file resources are kept in (`vol.0`, `vol.1`...), first
  made to fit a floppy disk *(inferred)*.
