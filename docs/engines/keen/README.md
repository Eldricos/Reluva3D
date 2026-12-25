# The Commander Keen engine

id Software's platform games of 1990 and 1991, in which an eight-year-old in a
football helmet defends the Earth: levels run and jumped through, chosen from a
map. Reluva plays episodes 1 to 5. Engine id `keen`, in
`src/engines/keen/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Marooned on Mars](games/keen1/README.md) | `keen1` | Apogee Software, 1990 | DOS | English 1.31 | Playable |
| [The Earth Explodes](games/keen2/README.md) | `keen2` | Apogee Software, 1990 | DOS | English 1.31 | Playable |
| [Keen Must Die!](games/keen3/README.md) | `keen3` | Apogee Software, 1990 | DOS | English 1.31 | Playable |
| [Secret of the Oracle](games/keen4/README.md) | `keen4` | Apogee Software, 1991 | DOS | English 1.4, EGA | Playable |
| [The Armageddon Machine](games/keen5/README.md) | `keen5` | Apogee Software, 1991 | DOS | English 1.4, EGA | Playable |

Episodes 1 to 3 are *Invasion of the Vorticons*, and 4 and 5 *Goodbye,
Galaxy!* The launcher names each by the series, its number and its own
title: "Commander Keen 1: Marooned on Mars".

The two sets run on two different programs, with hardly a file format in
common. One Reluva engine serves both, as they share a CD, the EGA and the
launcher's side. Episode 6 (*Aliens Ate My Baby Sitter!*) and *Keen Dreams*
aren't recognised.

## Where it stands

All five are recognised, imported and their files checked, and everything in
the files can be looked at and listened to. Episodes
[1](games/keen1/README.md), [2](games/keen2/README.md),
[3](games/keen3/README.md), [4](games/keen4/README.md) and
[5](games/keen5/README.md) can be played from title to ending. What comes next
is in [PLAN.md](PLAN.md).

## Using it

- **From the CD:** *Import Game...*, and choose the CD, a copy of it, or
  either of the folders its games are in. The window lists every game
  found: choose one, and it's copied into a folder of its own. Do it again
  for the next.
- **From a folder on the computer:** *Add Game...*. With several of the
  games in the folder, the launcher asks which.

Each game is an entry of its own in the library.

- **The data viewer** shows a game's levels, tiles, sprites, pictures and
  texts, and plays its sounds and music: `reluva-viewer <game's folder>`. With
  several of the games in the folder it opens the first, so give it the folder
  of an imported one. Its keys are at the foot of its window.
- **`reluva-tool keen export <folder> <game id> <new folder>`** writes the same
  as PNG and WAV files.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [systems/](systems/) | How the games run: the clock, a step's order, objects and random numbers, for [episodes 1 to 3](systems/vorticons-steps.md) and [4 and 5](systems/galaxy-steps.md); and what else episodes 1 to 3 share: [Keen](systems/vorticons-keen.md), [tiles](systems/vorticons-tiles.md), [the map](systems/vorticons-map.md), [menus](systems/vorticons-menus.md), [the screen](systems/vorticons-screen.md); [episode 1's creatures](systems/vorticons-creatures.md). What 4 and 5 share besides: [Keen](systems/galaxy-keen.md), [a game from start to end](systems/galaxy-session.md), [the title and help](systems/galaxy-title.md), [menus](systems/galaxy-control-panel.md), [windows](systems/galaxy-windows.md) |
| [formats/](formats/) | The files, a page to each kind; [files.md](formats/files.md) says which there are, and leads to the rest |
| [games/](games/) | A folder per game, for what was worked out from it: [2's](games/keen2/README.md#this-folder), [3's](games/keen3/README.md#this-folder), [4's](games/keen4/README.md#this-folder) and [5's](games/keen5/README.md#this-folder) creatures, maps and endings are there |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `keen.cpp` | The `MetaEngine` (name, making an `Engine`) and the `Engine` |
| `releases.cpp` | The five games, and each file of the release Reluva knows |
| `detection.cpp` | Recognising the games, importing them, and checking their files |
| `picture.cpp`, `rlew.cpp`, `dos_screen.cpp`, `files.cpp` | What all five share: pictures, runs of words, text screens, finding a game's files |
| `vorticons/` | Reading episodes 1 to 3's files (`data.h` has all of a game's), and playing them: `console` is the computer, `scene` and `windows` draw, `world` is a level, `overworld` the map, `title` and `cutscene` the rest. `episode1/` to `episode3/` have what each has of its own |
| `galaxy/` | The same for episodes 4 and 5 (`data.h`, `console`, `scene`, `world`), where `keen` is what he does, `objects` and `movement` run and move everything, `canvas` has windows and words, `control_panel` the menus, `session` a game and `title` what's before it. `episode4/` and `episode5/` have what each has of its own |
| `pages/` | The data viewer, and the list of everything in a game that it and `export` go through |
| `metadata/` | What the launcher says of each game |
| `tools/` | `reluva-tool keen` commands (`reluva-tool help keen` lists them) |

Shared code [unpacks the programs](../../common/lzexe.md), puts
[EGA pictures](../../common/graphics/ega.md) together, and sounds
[the PC speaker](../../common/audio/pc-speaker.md) and
[AdLib](../../common/audio/adlib.md).

[tools/keen-re/](../../../tools/keen-re/README.md) has the scripts the games
were worked out with, one of which plays an original step by step.

## Tests

- `reluva-tests keen` runs the unit tests and the engine test
  (`tests/engines/keen/`), on made-up files.
- A test on your own copy of each game: `RELUVA_KEEN1=<folder>` to
  `RELUVA_KEEN5=<folder>`, then `ctest --test-dir build -L gamedata`.
- What they cover, and what to check by hand, is in each game's `TESTING.md`
  (episodes [1](games/keen1/TESTING.md), [2](games/keen2/TESTING.md),
  [3](games/keen3/TESTING.md), [4](games/keen4/TESTING.md) and
  [5](games/keen5/TESTING.md)).
