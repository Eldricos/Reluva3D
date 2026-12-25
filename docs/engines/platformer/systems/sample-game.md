# Platformer: the sample game, Skyseed Valley

> **Status:** done · **Code:** `src/engines/platformer/sample/sample_game.cpp`, `src/engines/platformer/sample/music.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

Skyseed Valley is a short game made with the engine, to play, and to
start a game of one's own from: `reluva-tool platformer new-game <folder>
"<title>"` writes it, under any title. Four sky seeds were stolen from the
valley, one in each of its four levels; bringing them all home wins.

## How it works

### The world map

48 x 34 tiles of grass, paths, a river and trees. The player starts at
its bottom left beside a sign, and the paths lead to Bramble Meadow and
up to Crystal Caves. A gated bridge over the river opens once Crystal
Caves is done, on the way to Moon Base; another, once Moon Base is done,
to Cloud Tops. A pair of teleporters is a short cut from near the start
to Crystal Caves.

### The levels

| File | Name | What it shows |
|---|---|---|
| `meadow.lvl` | Bramble Meadow | A hill of slopes, a pit of spikes and a plank across it, a checkpoint, a pole up to ledges, the red key gem and its door, a wall to grab or bounce over; walkers, hoppers and a flyer |
| `caves.lvl` | Crystal Caves | Lava and the bridge a switch puts over it, a checkpoint, ledges up to a pole, the blue key gem and its door, ledges down over a lake of lava; droppers, flyers and a hopper |
| `base.lvl` | Moon Base | Zapper beams in turn and one on until switched off, a moving platform over spikes, the green gem's holder and the door it opens, a shooter's darts; chargers, a guard and a dropper |
| `clouds.lvl` | Cloud Tops | Ledges in the sky, falling platforms, an island of ice, a lift up to the high clouds, a checkpoint; one of each enemy that walks, hops, flies or charges |

Each has its goal item, the sky seed. Most enemies are there at every
difficulty; a few are added at Normal and Hard: in Bramble Meadow a
hopper, and at Hard a walker as well; in Crystal Caves a dropper; in
Cloud Tops the charger. Moon Base is the same at each.

### Game.ini and its files

`goal_count=4`, `goal_name=sky seeds`; `title.mid`, `map.mid`,
`meadow.mid` and `caves.mid` in `music/`; `story.txt`, `ending.txt` and
`readme.txt`. It uses the engine's own tiles, sprites and sounds.
`--empty` writes instead a game.ini and one level, `level1.lvl`, with
`final=1`, so that finishing it wins with the game's `ending.txt` once it
has one.

## In Reluva

`writeNewGame` (`src/engines/platformer/sample/sample_game.cpp`) builds
the levels in code and writes them, with game.ini and the texts;
`sampleTune` (`src/engines/platformer/sample/music.cpp`) has the tunes. A
folder that already has a game.ini is left as it is.

## Sources and checks

- **Where the facts come from:** the engine's own design: its levels,
  texts and tunes are new.
- **How it was checked:** `platformer.unit.formats` checks each level
  passes Check; the engine test plays into Bramble Meadow.

## Open questions

- Whether each level can be finished at each difficulty by a person
  ([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).
