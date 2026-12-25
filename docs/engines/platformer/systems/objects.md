# Platformer: what's in a level

> **Status:** done · **Code:** `src/engines/platformer/game/objects.cpp`, `src/engines/platformer/game/actors.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

Everything in a level or a world map that isn't a tile is an object: a
line of the level's `[objects]` ([lvl.md](../formats/lvl.md#objects)),
placed and set in the editor's Objects layer. Each type below says where
it can go (a level, a map or both), and its properties, with their
defaults.

## How it works

### Every object

An item or an enemy with `skill=normal` is only there at Normal and Hard,
`skill=hard` at Hard only; the default, `easy`, is there at every
difficulty. An object stands on the bottom of its tile, in its middle.
Objects with an `id` can be the `target` of a switch, a holder or a
teleporter. A property not set takes its default, as does a choice that
isn't one of its own; a number outside its range is taken as the nearest
it can be, and one that isn't a number as its default.

### The player

| Type | Where | What | Properties |
|---|---|---|---|
| `start` | Both | Where the player starts; one in each level and map | |
| `checkpoint` | Level | Touched, it lights up, unless the player dies that tick; losing a life after, the player comes back at it, with the level as it was when it was touched, and a moment out of reach ([physics.md](physics.md#hazards)) | |
| `exit` | Level | Up at it leaves the level, finished | |
| `sign` | Both | Up at it (on a map, jump) shows its message | `text` (Hello!) |

### Items

Collected by touching. Points show their value rising from where they were.

| Type | What | Properties |
|---|---|---|
| `points` | Points | `value`: 100, 200, 500, 1000, 2000 or 5000 (100) |
| `drop` | Game.ini's `drops_for_life` of them make an extra life | |
| `life` | An extra life | |
| `ammo` | Shots, up to 99 | `amount` (5) |
| `key` | A key gem, for a door or a holder of its colour | `color`: red, blue, green, yellow (red) |
| `goal` | One of game.ini's `goal_count`; each is taken once in a game, and known by its tile | |

The score passing each multiple of game.ini's `extra_life` is an extra
life as well; lives go up to 99.

### Enemies

All but the shooter are fatal to touch while they aren't stunned, and
the dropper while it hangs isn't either. A shot stuns an enemy
once it has taken its `shots` (1; a charger's 2): it hops up, falls to
the ground and stays there, harmless, with stars over it.

| Type | What | Properties |
|---|---|---|
| `walker` | Walks to and fro at 8 units a tick, turning at walls and at edges | `dir`, `shots`, `skill` |
| `hopper` | Every half to over a second hops towards the player, a random height | `dir`, `shots`, `skill` |
| `flyer` | Flies to and fro at 10 units a tick, turning at walls, in waves 12 pixels up and down each second and a half; its middle height drifts towards a player within 10 tiles across | `dir`, `shots`, `skill` |
| `charger` | Walks; a player ahead of it within 8 tiles, at its height, it charges at 4 times the speed for 2 seconds or to a wall | `dir`, `shots` (2), `skill` |
| `dropper` | Hangs from the top of its tile, harmless; a player below it, within 2 tiles across and 10 down, it drops, waits a second where it lands (on a platform, riding it or falling off it) and climbs back a pixel a tick | `shots`, `skill` |
| `guard` | Walks to and fro; a shot only stops it for 40 ticks | `dir`, `skill` |
| `shooter` | Fixed, and can't be harmed; fires a dart each `interval` ticks (120) | `dir`: left, right, up or down; `interval`; `skill` |

A dart flies straight at 3 pixels a tick until it meets a wall, for 10
seconds at most.

### Platforms

| Type | What | Properties |
|---|---|---|
| `platform` | Two tiles wide; moves `speed` units a tick (12) in `dir` (right), or with `on=off` waits for a switch to start it; reverses rather than leave the level, on any side, or carry the head of the player standing on it out of the level's top | `id`, `on`: off or on at first (on), `dir`: any of eight directions or stop, `speed` |
| `arrow` | Unseen in play: a platform reaching it moves its way after; `stop` stops it | `dir` (up) |
| `fallplat` | Two tiles wide; sinks a pixel a tick while the player stands on it, to two tiles below the level at most, and rises back half a pixel a tick after. It sinks through tiles, but not those under the player's feet: it stops level with them, to rest there while the player stays | |

A platform is stood on from above only, by the player and by enemies,
and carries them with it, but not into a ceiling: lifted to one, they're
left under it, and fall once it has gone on through.
An arrow turns a platform when the middle of the platform's left tile
reaches its own.

### Mechanisms

| Type | Area | What | Properties |
|---|---|---|---|
| `switch` | | Up at it switches its target | `target` |
| `bridge` | 4 x 1 | The front tiles in its area come and go with a switch | `id`, `on`: off or on at first (off) |
| `holder` | | Takes a key gem of its colour, touched, and works its target, once | `color`, `target` |
| `door` | 1 x 3 | Its front tiles go when the player touches it with a key gem of its colour, or a switch or holder opens it; `color=none` takes no key | `id`, `color` (none) |
| `zapper` | 1 x 4 | A beam along its area (down a tall one, across a wide one), fatal while lit: on for `on_ticks`, off for `off_ticks`, starting `delay` ticks late; a switch turns it off and on, and with `on=off` it starts off | `id`, `on` (on), `on_ticks` (90), `off_ticks` (90), `delay` (0) |

A switch's target can be a bridge, a door, a platform (stopped and
started) or a zapper. A door or a holder takes one key gem, and each key
gem is one.

### The world map

| Type | Area | What | Properties |
|---|---|---|---|
| `entrance` | | Jump (or shoot, or pogo) on it to play its level; once done, it is marked, and can't be played again unless `replay=yes` | `level`, `replay` (no) |
| `gate` | 1 x 1 | Its front tiles go once its level is done | `level` |
| `teleport` | | Jump on it to go to its target teleporter | `id`, `target` |

### Checking a level

The editor's Check, and `reluva-tool platformer check`, say what a game
would play around: no Player Start or more than one, two objects with one
name, a type the engine hasn't, an object of a map in a level or of a
level in a map, a target that isn't there or isn't set, a level that isn't
in the game (the level's `next` among them), a level with no exit, a
value a property can't have (and what the game uses instead), two goal
items on one tile; and the files in `levels/`, `music/` and the game's
folder named so the game can't use them ([lvl.md](../formats/lvl.md#overview)).

## In Reluva

The types and their properties are `objectSpecs()` (`src/engines/platformer/game/objects.cpp`),
which the editor's panels are made from; `World::spawn` turns each into
what moves in play, and `World::tickActor` moves it
(`src/engines/platformer/game/actors.cpp`).

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.gameplay` checks each type in
  a level built for it; `platformer.unit.formats` checks that the
  sample's levels pass Check.
