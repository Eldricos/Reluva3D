# The Carmen Sandiego engine

Runs *Where in Time is Carmen Sandiego*, Brøderbund's DOS game of 1989,
reimplemented natively. It's an engine for that one game; its name leaves
room for another Carmen Sandiego game, if one is found to work the same
way. Engine id `carmen`, in `src/engines/carmen/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Where in Time is Carmen Sandiego | `carmentime` | Brøderbund, 1989 | DOS | None yet; worked out from the English "IBM Version 1.1", copyright 1989 and 1990 | Not yet recognised |

## Where it stands

Started from the template: it recognises nothing yet, and shows an empty
screen. The game's files are worked out ([formats/](#this-folder)), but not
yet read by Reluva. What comes next is in [PLAN.md](PLAN.md).

## Using it

There's nothing to play yet. The game will be added with *Add Game...* on
the folder its files are in: an installed copy, or the files of its
floppies together in one folder, which are the same. It needs no import,
as the game's installer only copies its files.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan: its phases, risks and decisions, and how a game goes |
| [formats/dat.md](formats/dat.md) | The `.DAT` files all the game's data is in |
| [formats/pictures.md](formats/pictures.md) | Pictures, their packings, and palettes |
| [formats/text.md](formats/text.md) | Texts, and the dictionary they're shortened with |
| [formats/places.md](formats/places.md) | The 48 places, their clues and treasures |
| [formats/sounds.md](formats/sounds.md) | Sounds, tunes and instruments |
| [formats/saves.md](formats/saves.md) | The roster, the Hall of Fame and saved cases |
| [formats/program.md](formats/program.md) | The program: its packing, and the texts and font in it |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the program's modules |

## Code

| Path | What |
|---|---|
| `carmen.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool carmen` commands (`reluva-tool help carmen` lists them) |

## Tests

- `reluva-tests carmen` runs its unit tests and its engine test
  (`tests/engines/carmen/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Chronoskimmer:** the player's time machine, and the game's main screen.
- **Place:** a country in one of four eras; there are 48
  ([formats/places.md](formats/places.md)).
- **Agent:** a player on the roster, with a rank and a saved case
  ([formats/saves.md](formats/saves.md)).
- **Bank:** 16 of VGA's 256 colours, given to one set of pictures
  ([formats/pictures.md](formats/pictures.md#behaviour)).
