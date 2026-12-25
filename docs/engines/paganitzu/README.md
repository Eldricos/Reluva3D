# The Paganitzu engine

Paganitzu is a puzzle game for DOS by Keith Schuler, published by Apogee
Software in 1991 in three parts, each a game of its own. Reluva writes the
game anew rather than run its programs. Engine id `paganitzu`, in
`src/engines/paganitzu/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Part 1: Romancing the Rose](games/paganitzu1/README.md) | `paganitzu1` | Apogee Software, 1991 | DOS | 1.01, 1.02 | Played whole, from its title to its ending |
| [Part 2: Quest for the Silver Dagger](games/paganitzu2/README.md) | `paganitzu2` | Apogee Software, 1991 | DOS | 1.02 | Played whole, from its title to its ending |
| [Part 3: Jewel of the Yucatan](games/paganitzu3/README.md) | `paganitzu3` | Apogee Software, 1991 | DOS | 1.02 | Played whole, from its title to its ending |

## Where it stands

The launcher recognises each part and checks its files, and all of them can be
read: the data viewer shows the rooms, the pictures, the messages and the
sounds. All three can be played whole, as the originals play: their story and
title, all 20 rooms, the ending and the high scores, with the menu, codes, saved
games and sounds, on EGA or CGA. What comes next is in [PLAN.md](PLAN.md).

### In the launcher

- **Add Game...** takes a part's folder as it is. There is nothing to
  import: the game came on floppies, and its folder is all of it.
- **One folder may hold all three parts,** as each names its files after
  itself (`PAGA1.007`, `PAGA2.007`). Each is found as a game of its own.
- **A release is told** by its two programs (`.001`, `.002`) and its rooms
  (`.007`). A folder with other versions of these is taken for an unknown
  release.
- **Verify Game Files** checks each file's size and start for a release it
  knows. For one it doesn't, it reads each file whole, but for the programs.
  A damaged program that still starts as one therefore isn't named: it makes
  the release an unknown one.
- **The icon** is one the launcher draws, as the DOS programs hold none.
- **Graphics** in a part's options is EGA or CGA, which its own setup asks.
- **Game Controls, Continue Game, the launcher's pause and the frame cap**
  are offered for each part.

## Using it

Each part's page says which folder to add:
[Part 1](games/paganitzu1/README.md#using-it),
[Part 2](games/paganitzu2/README.md#using-it),
[Part 3](games/paganitzu3/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [formats/rooms.md](formats/rooms.md) | The rooms, and what each number in them is |
| [formats/tiles.md](formats/tiles.md) | Tiles, digits and other small pictures |
| [formats/picture-libraries.md](formats/picture-libraries.md) | The large pictures' libraries |
| [formats/messages.md](formats/messages.md) | Every line of text, its place and colours |
| [formats/font.md](formats/font.md) | The letters, drawn by BASIC's `DRAW` |
| [formats/programs.md](formats/programs.md) | The few texts that are in the programs |
| [formats/saves.md](formats/saves.md) | Saved games and high scores |
| [formats/bsave.md](formats/bsave.md) | The files BASIC saved from memory, which several of these are |
| [systems/title.md](systems/title.md) | The logos, the story, and the title with its menu and pages |
| [systems/ending.md](systems/ending.md) | The endings, and Part 2's scene after room 10 |
| [systems/game-loop.md](systems/game-loop.md) | A room from its start to its end, and the order in which things move |
| [systems/al.md](systems/al.md) | Al, and what each thing he walks into does |
| [systems/creatures.md](systems/creatures.md) | Spiders, snakes and spikes; Part 2's crawlers, wraiths, burners and levers; Part 3's worms, shooters and devils |
| [systems/room-events.md](systems/room-events.md) | Hints, inscriptions and what single rooms do |
| [systems/score-and-lives.md](systems/score-and-lives.md) | Points, lives, the bonus and the high scores |
| [systems/menu.md](systems/menu.md) | Keys, the menu and its codes |
| [systems/sounds.md](systems/sounds.md) | The sounds |
| [research/](research/README.md) | Working notes: address maps of each part's programs |
| [games/](games/) | A folder per part, for what is that part's own |

The parts are revisions of one program, with the same kinds of file, so a
page on what they share goes in this folder.

## Code

| Path | What |
|---|---|
| `paganitzu.cpp` | The `MetaEngine` (the parts' names, making an `Engine`) and the `Engine` |
| `detection.cpp` | The parts and their releases, and checking their files |
| `formats/` | A reader for each kind of file; `files.cpp` knows which each part has |
| `game/` | What the parts share of the rules and the state, saved games and high scores, and their sounds; nothing of time or the screen |
| `part1/`, `part2/`, `part3/` | What a part has of its own: its rules, its state and what a save holds of it, how it's shown (`Stage`), its ending and scenes |
| `render/` | The pictures play needs, drawing with them, and the ways one appears |
| `audio/` | The PC's speaker, a sound after another |
| `ui/` | A part played: its story and title, its passes and what's shown of them, how scenes are told, the menu and the keys |
| `metadata/` | What the launcher says of each part |
| `pages/` | The data viewer: rooms, pictures, messages and sounds |
| `tools/` | `reluva-tool paganitzu` commands (`reluva-tool help paganitzu` lists them) |

## Tests

`reluva-tests paganitzu` runs its unit tests and its engine test
(`tests/engines/paganitzu/`), and ctest its game-files test for each part. What
they cover, and what to check by hand:
[Part 1's TESTING.md](games/paganitzu1/TESTING.md),
[Part 2's](games/paganitzu2/TESTING.md) and
[Part 3's](games/paganitzu3/TESTING.md).

## Terms

- **Part:** one of the three games. The game also calls them episodes.
- **Room:** a level, one screen of 16 x 12 cells.
- **Cell:** a place in a room, counted from 1 at the top left, 16 to a row.
- **Pass, half:** the steps the game runs in: a pass is two halves, a half
  2 ticks of the PC's clock.
- **Al:** Alabama Smith, whom the player moves.
