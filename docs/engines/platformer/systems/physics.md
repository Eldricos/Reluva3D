# Platformer: how the player moves

> **Status:** done · **Code:** `src/engines/platformer/game/player.cpp`, `src/engines/platformer/game/world.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The player walks, jumps, bounces on a pogo stick, climbs poles, grabs the
edges of ledges and pulls up onto them, and shoots ahead, up, or (in the
air or on a pole) down. On the world map, they walk in eight directions
instead, and jump to go into a level.

## How it works

### Units and ticks

The game moves in ticks, 60 a second, whatever the frame rate; drawing
is between them. Positions and speeds are in units, a sixteenth of a
pixel, so a tile is 256 units across. The player is 10 pixels wide and
22 tall, their position the middle of their feet.

### Walking and the ground

On the ground the player walks at `walk` a tick, at once, and stops at
once; on ice the speed changes by 1 a tick, so they slide. The feet
follow the ground up to 6 pixels up and 8 down from one tick to the next,
which is what takes them up and down slopes and steps; more than that
down, and they fall. A wall no more than 6 pixels high is a step, not a
wall.

Held up or down for a third of a second, standing still, the view moves
up 64 pixels or down 72, to see what's there.

### Jumping

A jump starts at `jump` up and, while jump is held, keeps that speed for
up to `jump_hold` ticks: a tap is a small jump, held a high one. Then
`gravity` a tick is added, to at most `max_fall`. In the air, left and
right steer, by `air` a tick; let go, the player slows by 1 a tick. A
ceiling stops a jump. Down and jump together, on a floor that's solid only
from the top (or a moving platform), drop through it.

### The pogo stick

Pogo starts bouncing, on the ground or in the air, and pressed again stops
it. Each landing is a new bounce of `pogo`, or `pogo_high` with jump held,
which keeps its speed while held for up to `pogo_hold` ticks. On the pogo
the speed across doesn't fall away when left and right are let go, and
its bounce clears a wall a jump can't.

### Poles

Up beside a pole's middle (or down, standing on top of it) takes hold of
it. Up climbs at `climb`, down slides at `slide`, off its bottom onto the
ground or into the air. Jump leaps off it, with half a held jump's time.
Shooting on a pole is in any direction, up, down or across.

### Ledges

Falling against a wall whose top is between the player's hands now and
where they were the tick before, holding towards it, they grab its edge:
it has to be solid from the top and that side, flat, and have room above
for them. Up or jump pulls them up, in 24 ticks, first up and then
across; down or away lets go.

### Shooting

A shot costs one of the player's shots and goes at `shot` for up to
`shot_ticks`, at most one each 14 ticks. With none left, the gun clicks.
It goes up with up held, down with down held in the air, otherwise ahead.
It stops at a wall, and stuns or stops what it hits
([objects.md](objects.md#enemies)).

### Hazards

A hazard tile, an enemy that isn't stunned, a dart and a lit zapper beam
are fatal to touch; the player's body for this is 2 pixels narrower each
side and 3 lower at the head, so that a near miss is one. The player is
thrown up and off the screen, through everything, and after 100 ticks the
life is lost. Falling below the level's bottom loses it too, after 50.

### The numbers

Each is a game's `[player]` in game.ini ([game-ini.md](../formats/game-ini.md#player)):

| Name | Default | What it gives |
|---|---|---|
| `walk` | 24 | 1.5 pixels a tick, 90 a second |
| `jump`, `jump_hold`, `gravity` | 56, 10, 4 | A held jump about 3½ tiles high, a quick tap about 1½ |
| `max_fall` | 72 | 4.5 pixels a tick |
| `pogo`, `pogo_high`, `pogo_hold` | 52, 62, 14 | A bounce about 1¼ tiles high, one with jump held about 5 |
| `climb`, `slide` | 16, 40 | 1 and 2.5 pixels a tick |
| `shot`, `shot_ticks` | 80, 90 | 5 pixels a tick, 450 pixels at most |

### The view

The view keeps the player in its middle fifth across. Up and down it
settles on them once they stand, a sixth of the way each tick, and moves
before only to keep them between a fifth from its top and three
twentieths from its bottom. A level smaller than the view is in its middle.

### The world map

On the map the player walks at 20 units a tick, 14 each way on a
diagonal, and any solid tile is a wall, whatever its sides.

## In Reluva

`World::tickPlayer` and what it calls (`src/engines/platformer/game/player.cpp`);
the tiles' collisions, `floorBetween`, `moveAcross` and `moveUp`, in
`src/engines/platformer/game/world.cpp`; the view's `Camera::follow` in
`src/engines/platformer/render/view.cpp`.

## Sources and checks

- **Where the facts come from:** the engine's own design; the numbers
  were set to make the sample's levels work.
- **How it was checked:** `platformer.unit.physics` checks each move on
  levels built for it.

## Open questions

- Whether the numbers feel right to a person playing
  ([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).
