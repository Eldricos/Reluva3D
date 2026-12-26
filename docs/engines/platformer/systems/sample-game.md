# Platformer: the sample game, Skyseed Valley

> **Status:** done · **Code:** `src/engines/platformer/sample/sample_game.cpp`, `src/engines/platformer/sample/music.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

Skyseed Valley is a short game made with the engine, to play, to learn
the engine from, and to start a game of one's own from: `reluva-tool
platformer new-game <folder> "<title>"` writes it, under any title. Four
sky seeds were stolen from the valley, one in each of four lands;
bringing them all home wins. A fifth level, a hidden grotto, is a bonus.
Its levels go from the first things to learn to the harder ones, with
signs saying how the new parts work where they first come, and each
shows some of what the engine does, as the table below says.

## How it works

### The world map

`world.lvl`, 48 x 34 tiles of grass, paths, rivers and trees, edged with
trees. The player starts at its bottom left (6,28) beside a sign. Three
rivers split it into four parts, each crossed only by a bridge with a
gate on it:

| Part | Its entrances | Its bridge's gate opens once |
|---|---|---|
| The south-west, where the player starts | Bramble Meadow (12,24), Crystal Caves (8,14), and a pair of teleporters (18,30 and 3,10), a short cut from near the start to the caves | Open from the start |
| The south-east, over the river down the middle | Moon Base (30,26) | Crystal Caves and Bramble Meadow are both done: the gate at 22,26 has `level=caves.lvl` and `needs=meadow.lvl` |
| The north-east, over the river across the east | Cloud Tops (38,6) | Moon Base is done (the gate at 36,12) |
| The north-west corner, over a river across it | The Crystal Grotto (6,3), played again as often as wanted (`replay=yes`) | The caves are left by their second way out, whose exit marks `crystal-way` (the gate at 12,6, `needs=crystal-way`) |

### The levels

| File | Name | What it shows |
|---|---|---|
| `meadow.lvl` | Bramble Meadow | The first things: walking, jumping and signs saying how; a beetle on a hill to bounce on with the pogo stick, which stuns it (`stomp=on`); cracked rock over a pit, broken by the pogo stick or a shot; a pit of spikes with a plank over it; a checkpoint; a hopper; a pole up to ledges with shots and a life; ledges in a stair to the red key gem, and its door; a flyer; a wall to climb by a ledge's edge or bounce over, with a room hidden in it: a Secret Area over hidden dirt (92,21 to 96,22) with points and a life; three backdrop layers, clouds, mountains and hills, at three speeds; a par of 75 seconds |
| `caves.lvl` | Crystal Caves | Lava and a bridge a switch across it puts over it, the switch worked by a shot (`by=shot`); a dropper; a checkpoint; a conveyor carrying against the way on; a spring up to a pole into the cave above; the blue key gem and its door; a hopper to bounce on (`stomp=on`); cracked rock over a second way out (15,13): an exit that marks `crystal-way` and puts the player on the map at the grotto's entrance; ledges down over a lake of lava, a sky seed on one; a switch whose bridge stays 300 ticks (`ticks=300`), and a pool of water before the exit; dark (`dark=70 light=72`), lit by the player, its torches, crystals and lava, and a light object (64 pixels) over the blue key's ledge, the last of its objects so that none before it moves in the list |
| `base.lvl` | Moon Base | The moon's surface and a charger outside, the planet in the sky as a backdrop layer that doesn't repeat; a guard, the green key gem on ledges above it; zapper beams in turn and one always on until a switch stops it; a floor plate that starts a platform over spikes and keeps it moving 600 ticks after it's left (`ticks=600`); the green gem's holder and the door it opens, a shooter's darts falling between; an arena: two walkers with the same `target`, one tough (8 shots, 5000 points) with its health shown as a bar (`boss=on`), opening the door to the exit once both are stunned; a pole up to the sky seed |
| `clouds.lvl` | Cloud Tops | Ledges in the sky, falling platforms, an island of ice with a spring up to a high cloud, a moving platform, a checkpoint, a walker to bounce on (`stomp=on`), a lift up to the high clouds, a flyer, a pole, a charger; a Cloud Puffer, the game's own enemy, hovering over the platform's way across and firing darts at the player in reach; two layers of the same clouds, repeated both ways, at two speeds; snow over it all (`weather=snow density=60`), light enough not to hide the way |
| `grotto.lvl` | Crystal Grotto | A short level of ledges over two pits of lava, the yellow key gem and its door, a walker to bounce on, a Grotto Leaper, the game's own enemy, on the floor under the ledges, against a par of 30 seconds: at its exit the tally gives the time bonus, and with game.ini's `items_bonus` one for every item taken |

Each of the four lands has its goal item, the sky seed; the grotto has
none, and isn't needed to win. Most enemies are there at every
difficulty; a few are added at Normal and Hard: in Bramble Meadow a
walker by the exit, and at Hard a walker before the wall as well; in
Crystal Caves a dropper in the upper cave; in Cloud Tops the charger.
Moon Base and the grotto are the same at each.

The ground of every level is laid as the engine's tile groups paint it
([art.md](art.md#the-tiles)): grass with its ends turned down, the caves'
and the base's floors with their ends, the moon's surface, poles, lava
and water, and the ground under a pole's foot its inside, so that
painting on with a group goes on in the same way.

Springs throw the enemies as well as the player, and water slows them
(game.ini's `enemy_springs` and `enemy_water`, on, as by default): the
beetle on Cloud Tops' island of ice walks onto its spring and is thrown
up, and lands on the island again, at each difficulty.

### Game.ini and its files

`goal_count=4`, `goal_name=sky seeds`, `items_bonus=2000`; `title.mid`,
`map.mid`, `meadow.mid` and `caves.mid` in `music/`; the four backdrop
pictures the engine draws, `mountains.png`, `hills.png`, `clouds.png` and
`planet.png` ([art.md](art.md#backdrop-pictures)), in the game's folder;
`story.txt`, `ending.txt` and `readme.txt`; and a demo,
`demos/meadow.txt`. It uses the engine's own tiles, sprites and sounds.

#### Its own enemies

game.ini makes two enemy types of its own
([game-ini.md](../formats/game-ini.md#enemy-types)), drawn, as the game
has no sprites of its own, as two of the engine's enemies they don't
move like:

| Type | Parts | Drawn as | Where |
|---|---|---|---|
| `puffer`, Cloud Puffer | Flies, staying where it's put (`speed=0`), in slow, small waves (`wave=6`, `wave_ticks=150`), not following the player (`follow=0`); 2 shots to stun, 500 points; fires a slow dart (`dart_speed=32`) at the player every 150 ticks, when the player is within 9 tiles across | The dropper | Cloud Tops, over the moving platform's way across (55,19) |
| `leaper`, Grotto Leaper | Walks at 6, and hops 44 high (a number below 8 more) every 50 to 80 ticks, when the player is within 5 tiles across; stunned by the pogo stick, 300 points; 16 pixels tall | The charger | The grotto, on the floor under its ledges (24,16) |

They show the parts together: a flyer that shoots, a walker that hops
near the player. Each was placed where the levels' routes pass them by:
the puffer's darts were watched flying past the player on the platform
at each difficulty, and the leaper stays below the ledges the route
crosses.

`story.txt` is three pages: the first two paragraphs, then a page with
`planet.png` to the left of its text, then a last line on a page of its
own (`[page]`). `ending.txt` is two pages, the first a short moving
scene ([game-ini.md](../formats/game-ini.md#moving-pages)): the
mountains slide down into place, the hero walks in from the left with
the last sky seed floating beside them, looks up as it rises into the
sky with the goal sound, and the words are typed out; a key brings it
to its end, and the next turns to the thank-you page. `readme.txt` says how to play
and, for each level, which parts to open in the editor to see how
they're made.

The demo plays Bramble Meadow through at Normal, as the title screen
shows it ([front-end.md](front-end.md#demos)): it bounces on the beetle,
breaks the cracked rock, crosses the spikes by the plank, shoots the
hopper and the flyer, climbs the pole, takes the red key, finds the
hidden room, bounces over the wall, takes the sky seed and goes in at
the exit; its presses are 2,106 ticks long. It was found by trying the level, written as
runs of presses ([demo.md](../formats/demo.md)), and is the same at each
play, as the game's simulation is.

`--empty` writes instead a game.ini and one level, `level1.lvl`, with
`final=1`, so that finishing it wins with the game's `ending.txt` once it
has one.

## In Reluva

`writeNewGame` (`src/engines/platformer/sample/sample_game.cpp`) builds
the levels in code, from a builder of letters, and writes them, with
game.ini, the texts, the backdrop pictures (`backdropArt`,
`src/engines/platformer/render/art.cpp`) and the demo (`sampleDemo`);
`sampleTune` (`src/engines/platformer/sample/music.cpp`) has the tunes. A
folder that already has a game.ini is left as it is.

## Sources and checks

- **Where the facts come from:** the engine's own design: its levels,
  texts, pictures and tunes are new.
- **How it was checked:** `platformer.unit.sample` plays each level
  through at Easy, Normal and Hard by presses, as a demo has them, to
  its exit with no life lost and its sky seed taken (the meadow's by the
  game's own demo, the caves both ways out). Easy's enemies are slower
  and Hard's quicker, so where Normal's presses meet an enemy at the
  wrong moment the way waits a moment or shoots it instead: at Easy, the
  meadow's start waits for its beetle, Moon Base's for its first guard,
  and Cloud Tops shoots the beetle before the lift; at Hard, the meadow
  shoots the beetle behind the red door, the caves wait for the beetle
  by the sky seed, Cloud Tops shoots the island's beetle and the one
  before the lift, and the grotto waits for its beetle. No level had to
  change for it, nor for the game's own enemies, placed after, nor for
  springs and water taking enemies: the ways and the meadow's demo are
  as they were, and the island's beetle is seen thrown by its spring;
  nor for the caves' dark and light and the clouds' snow, which are drawn
  alone, the light object put last; walks the map with each set of levels done,
  to find which entrances are open; and writes the game, finds nothing
  wrong in it by Check (its texts and pictures too), and reads the demo
  and the pictures back. `platformer.unit.formats` checks each level
  passes Check as built; `platformer.unit.autotile` that every tile of a
  group in its levels is what the group picks there. The levels were
  looked at drawn whole, and in play in the engine test, which plays
  into Bramble Meadow.

## Open questions

- Whether a person finds each level fair at each difficulty: the tests
  play them through at all three, but no person has
  ([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).
