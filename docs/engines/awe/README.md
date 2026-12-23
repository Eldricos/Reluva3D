# The AWE engine (Agatha Christie games)

Engine id `awe`, in `src/engines/awe/`.

## Games

AWE Productions made three Agatha Christie adventures for The Adventure
Company on what looks like one engine, grown from game to game:

| Game | Year | Status |
|------|------|--------|
| Murder on the Orient Express (`motoe`) | 2006 | first target: [games/motoe/](games/motoe/README.md) |
| And Then There Were None (`attwn`) | 2005 | second: [games/attwn/](games/attwn/README.md), playable; the older version (scenes and saves are `.ac1`) |
| Evil Under the Sun (`euts`) | 2007 | third: [games/euts/](games/euts/README.md), playable; Orient Express's code grown on (scenes and saves are `.ac3`) |

As with id Tech 3, one Reluva engine (`src/engines/awe/`, `awe` in
`engines.cfg`) serves the family. What the shared code needs to know of
each game is in a table (`games.h`); each game's own code is in a folder of
its own (`motoe/`, `attwn/`, `euts/`), as docs/ADDING_AN_ENGINE.md lays engines out.
Orient Express was built first, then And Then There Were None, then Evil
Under the Sun.

## Where it stands

- Murder on the Orient Express plays from a new game to the end credits:
  [games/motoe/](games/motoe/README.md#where-it-stands).
- And Then There Were None plays from a new game to the credits, its
  four endings too:
  [games/attwn/](games/attwn/README.md#where-it-stands).
- Evil Under the Sun plays from a new game to the credits:
  [games/euts/](games/euts/README.md#where-it-stands).

## Using it

Each game's page says how to add it and play it:
[Murder on the Orient Express](games/motoe/README.md#using-it),
[And Then There Were None](games/attwn/README.md#using-it),
[Evil Under the Sun](games/euts/README.md#using-it).

### In the launcher

The launcher's checklist ([launcher-integration.md](../../launcher-integration.md#checklist)),
for all three games, in `awe.cpp`:

| Item | What the games have |
|---|---|
| Game details | `metadata/<game>.ini`: each fact's source beside it; languages left blank, as only the English releases are known |
| Icon | The program (`motoe.exe`, `ac.exe`, `euts.exe`), then the `ac.ico` the setup puts beside it |
| Name and window title | The plain name; the release (1.0 or Patch 1) and English from the files' signatures |
| Verify Game Files | The release's files, every scene through the scene reader, And Then There Were None's `.act` text |
| Saves and backups | Everything under the game's save folder: `Saved.Games/` (the saves and their pictures), `options.ini` (the options, the registry's in the original), `screenshots/`. The original keeps its saves in the install's own `Saved Games` folder; Reluva doesn't read those: copy them into its folder to use them |
| Game Controls | The key shortcuts each game has (I, F2 and F3; P, S and L, except in And Then There Were None). The mouse, the wheel and Escape stay the game's: the game draws its own pointer, and Escape is its menu and movie skip and, at the main menu, the way back to the launcher |
| The game's own controls | Launcher Only: the registry settings hold no keys |
| Several games | Yes |
| Discs Needed, Missing content | Neither: the setups copy everything the games read, and they never read the CDs once installed |
| Import | From the CDs (two, or Evil Under the Sun's three): Import Game waits until every CD is added. No patch is offered: Reluva can't run the patches' installers; a patch 1 install is recognised and shown as installed |
| Options | None: the games' own Options screens have them |
| Documents | `readme.txt` |
| Players, driving, joystick events | One player; raw joystick events |
| Continue Game | The game's saves, listed and loaded as the game's own load screen does |
| Manual pause, frame rate | Yes, and 30-60 frames a second, outside puzzles and movies: the puzzles' drags and timers haven't been checked for a pause, so focus loss doesn't pause one either |
| Screenshots | The launcher's Screenshot Shortcut (F12 by default). The developers' code box is on F12 too: set the shortcut to another key to reach it ([games/motoe/systems/developers.md](games/motoe/systems/developers.md)) |
| Mouse | Never released from the window: every menu is the game's, inside it |

What each game has been checked for by hand is in its TESTING.md.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [formats/](formats/) | What every game on it shares: [Granny 2 (`.gr2`)](formats/gr2.md), the model and animation files of RAD Game Tools' Granny 3D, whose runtime (`granny2.dll`) the games call |
| [games/](games/) | A folder per game, for what was worked out from it |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it. So far
everything but Granny was read from Murder on the Orient Express.

## Code

| Path | What |
|---|---|
| `awe.cpp` | The `MetaEngine` and the `Engine` |
| `games.h`, `games.cpp` | What the shared code needs to know of each game, and the detection table |
| `formats/` | The files every game on it reads: scenes (`.ac2`), Granny models, Bink movies, saves, tables |
| `game/` | The shared game: scenes, actors, the walk grid, scripts, dialogue, the story, saves |
| `render/`, `ui/` | Drawing the scenes, and the game's screens |
| `motoe/`, `attwn/`, `euts/` | Each game's own code: its puzzles, and for And Then There Were None its acts, journal and inventory |
| `pages/` | The data viewer's pages (in `reluva-viewer`) |
| `tools/` | `reluva-tool awe` commands (`reluva-tool help awe` lists them) |

## Tests

- `reluva-tests awe` runs its unit tests and its engine test
  (`tests/engines/awe/`).
- A game-files test, with your own copy of each game: see
  [motoe's TESTING.md](games/motoe/TESTING.md#the-game-files-test-with-your-own-copy-of-the-game),
  [attwn's](games/attwn/TESTING.md#the-game-files-test-with-your-own-copy-of-the-game)
  and
  [euts's](games/euts/TESTING.md#the-game-files-test-with-your-own-copy-of-the-game).
