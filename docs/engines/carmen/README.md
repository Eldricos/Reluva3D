# The Carmen Sandiego engine

Runs *Where in Time is Carmen Sandiego*, Brøderbund's DOS game of 1989,
reimplemented natively. It's an engine for that one game; its name leaves
room for another Carmen Sandiego game, if one is found to work the same
way. Engine id `carmen`, in `src/engines/carmen/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Where in Time is Carmen Sandiego | `carmentime` | Brøderbund, 1989 | DOS | "IBM Version 1.1", English, copyright 1989 and 1990 | A whole career can be played, from the first case to the last, and a case saved and gone on with. A person hasn't yet played it through |

## Where it stands

Reluva recognises the game, checks its files, and reads everything in them:
all 927 resources, and the font and the palette in its program. The
[data viewer](#the-data-viewer) shows them.

Started, the game goes from its [title and credits](systems/title.md),
through Acme's building at night, to the [lift](systems/lift.md), which
rides to every floor, and into the [rooms](systems/building.md) behind its
doors. An agent signs Personnel's form, or signs in at their floor's desk,
is kept on the roster from one time to the next, and gets a
[Chronoskimmer](systems/chronoskimmer.md). On it they play
[cases](systems/case.md), as many as they like, won or lost, and can save one
and go on with it. By those they win they have [a career](systems/career.md),
through its seven ranks and the Hall of Fame to their retirement. Every
screen compared so far is the original's to the pixel, and its [sounds and
tunes](systems/sound.md) are the original's, as a Sound Blaster, an AdLib or
the PC's speaker plays them. What comes next is in [PLAN.md](PLAN.md).

## Using it

The game is added with *Add Game...* on the folder its files are in: an installed copy, or the files of its
floppies together in one folder, which are the same. It needs no import,
as the game's installer only copies its files.

It's found by all nine files it reads (`src/engines/carmen/detection.cpp`),
so a folder that lacks one, such as a single floppy's, isn't taken for the
game. Once it's added, *Verify Game Files* names each file that's missing
or damaged. The three files it writes aren't looked at.

Another version isn't recognised, as where its program keeps the texts and
the font isn't known. To add one, unpack its program with `reluva-tool
mz-info`, find those places, and list them with its files in `releases()`.

### Options

In the launcher's *Game Settings*:

| Option | What it does |
|---|---|
| *Sound Device* | What the sounds and tunes play on: Sound Blaster (at first), with digitised sounds; AdLib, with the PC speaker's sounds and the same tunes; or PC Speaker, for all of them |
| *Show Encyclopedia Answers* | On (at first), the answer is shown below the question on the game's encyclopedia that comes with a new rank. Off, it's to be looked up in the book, as in the original; five wrong answers end the game, and the case doesn't count ([systems/career.md](systems/career.md#the-test)) |

### Controls

Each can be changed in the launcher's *Game Controls*, to any key, mouse or
controller input.

| Control | At first |
|---|---|
| The pointer | The mouse, or a controller's left stick |
| Choose | The left mouse button, Enter, or a controller's lower button |
| Cancel | The right mouse button, Esc, or a controller's right button |
| To the button at a side | The arrow keys, or a controller's d-pad |
| To the next button | Space, or a controller's right shoulder |
| The roster's page before, its next page | Page Up, Page Down |
| Delete from the roster | Delete |
| Mouse or keyboard mode | Tab |
| Sound on or off | Ctrl+S |
| Show the version | Ctrl+V |
| Quit | Ctrl+Q |

How they work is in [systems/screen.md](systems/screen.md#choosing-something).
A name is typed on the keyboard, whatever its keys do otherwise.

### Saves

The agents and their cases are kept as the original keeps them, in the
player's saves folder for the game ([formats/saves.md](formats/saves.md)). To
go on with agents of the original, copy its `DETECTIV.DAT`, `HALLFAME.DAT`
and `SAVEGAME.DAT` there.

An agent has one saved case at most: *Abort*, then *Save Case*. They're asked
about it when they next sign in, and going on with it, or not wanting it,
uses it up. Leaving the game in any other way gives the case up.

## The data viewer

`reluva-viewer <game folder>` shows what's in the game's files, a page at a
time. Tab goes to the next page, and Esc leaves.

| Page | What it shows | Keys |
|---|---|---|
| Places | Each place with its picture, its object and all its texts | Left and Right: the place; Up, Down, Page Up and Page Down: its texts |
| Pictures | Every picture in its colours, with the file, id and set it's from | Left and Right: the picture; Page Up and Page Down: the set, or ten on where there's none; Up and Down: the file; Z: the size; B: colour 0 left out |
| Texts | The program's version, then every list of texts, written out | Left and Right: the list; Up, Down, Page Up and Page Down: its lines |
| Sounds | Every sound and tune | Up, Down, Page Up and Page Down: the sound; Space: play or stop |

On every page Home and End go to the first and last. One sound isn't
played, as the game gives it one of four speeds
([systems/sound.md](systems/sound.md#digitised-sounds)).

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
| [systems/screen.md](systems/screen.md) | The screen, its windows and bubbles, the controls, time and chance |
| [systems/sound.md](systems/sound.md) | The sound: its devices, what plays when, and the tunes' driver |
| [systems/title.md](systems/title.md) | The title, the credits and the building |
| [systems/lift.md](systems/lift.md) | The hall and the lift |
| [systems/building.md](systems/building.md) | The rooms: Personnel, the desks, the roster, the Lab, the Lounge and the Hall of Fame |
| [systems/chronoskimmer.md](systems/chronoskimmer.md) | The Chronoskimmer: how it opens, its menus, trips, and the end of a case |
| [systems/case.md](systems/case.md) | A case's rules: the joins between the places, the trail, clues, evidence, hours |
| [systems/career.md](systems/career.md) | A career: the ranks, the encyclopedia question, the Hall of Fame, and retiring |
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
| `formats/` | Readers: the program and what's in it (the font, the pointer, texts, animations), the resource files, pictures and palettes, texts, places, sounds; and the agents' files, which it writes too |
| `audio/` | The sounds and tunes as each device plays them, and AdLib's driver |
| `game/` | The game as it's played: the screen and its time, the title, the lift, the rooms, the agents and their roster, the Chronoskimmer and its parts, a case's rules, what comes of solving one, animations, chance |
| `render/` | Drawing: pictures and text on a canvas |
| `ui/` | The controls, the windows and the speech bubbles |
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
- **Join:** a way from one place to another
  ([systems/case.md](systems/case.md#which-places-are-joined)).
- **Henchman, accomplice:** who turns up where the thief has just been, and
  who gives a warning where the thief is.
- **Bank:** 16 of VGA's 256 colours, given to one set of pictures
  ([formats/pictures.md](formats/pictures.md#behaviour)).
