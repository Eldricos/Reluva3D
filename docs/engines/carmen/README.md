# The Carmen Sandiego engine

Runs *Where in Time is Carmen Sandiego*, Brøderbund's DOS game of 1989,
reimplemented natively. It's an engine for that one game; its name leaves
room for another Carmen Sandiego game, if one is found to work the same
way. Engine id `carmen`, in `src/engines/carmen/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Where in Time is Carmen Sandiego | `carmentime` | Brøderbund, 1989 | DOS | "IBM Version 1.1", English, copyright 1989 and 1990 | Recognised and checked, its files shown in the data viewer; not playable yet |

## Where it stands

Reluva recognises the game, checks its files, and reads everything in them:
all 927 resources, and the font and the palette in its program. The
[data viewer](#the-data-viewer) shows them. Started, the game only says it
can't be played yet. What comes next is in [PLAN.md](PLAN.md).

## Using it

There's nothing to play yet, but the game can be added, with *Add Game...*
on the folder its files are in: an installed copy, or the files of its
floppies together in one folder, which are the same. It needs no import,
as the game's installer only copies its files.

It's found by all nine files it reads (`src/engines/carmen/detection.cpp`),
so a folder that lacks one, such as a single floppy's, isn't taken for the
game. Once it's added, *Verify Game Files* names each file that's missing
or damaged. The three files it writes aren't looked at.

Another version isn't recognised, as where its program keeps the texts and
the font isn't known. To add one, unpack its program with `reluva-tool
mz-info`, find those places, and list them with its files in `releases()`.

## The data viewer

`reluva-viewer <game folder>` shows what's in the game's files, a page at a
time. Tab goes to the next page, and Esc leaves.

| Page | What it shows | Keys |
|---|---|---|
| Places | Each place with its picture, its object and all its texts | Left and Right: the place; Up, Down, Page Up and Page Down: its texts |
| Pictures | Every picture in its colours, with the file, id and set it's from | Left and Right: the picture; Page Up and Page Down: the set, or ten on where there's none; Up and Down: the file; Z: the size; B: colour 0 left out |
| Texts | The program's version, then every list of texts, written out | Left and Right: the list; Up, Down, Page Up and Page Down: its lines |
| Sounds | Every sound and tune | Up, Down, Page Up and Page Down: the sound; Space: play or stop |

On every page Home and End go to the first and last. The tunes for sound
cards are listed but not played yet
([formats/sounds.md](formats/sounds.md#in-reluva)).

`reluva-tool carmen page` writes a page as a PNG, after the keys given.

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
| `carmen.cpp` | The `MetaEngine`, as the launcher sees the game, and the `Engine` |
| `detection.cpp` | The releases: their files, and where their programs keep what Reluva reads; finding and verifying them |
| `game_data.cpp` | The game's files opened together: what each resource is, and the colours of each picture |
| `formats/` | Readers: the program and the font in it, the resource files, pictures and palettes, texts, places, sounds |
| `pages/` | The data viewer's pages |
| `metadata/` | The game's details for the launcher |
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
