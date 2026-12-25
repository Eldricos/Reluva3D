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
is between them. A key, a mouse button, or a joystick's button or hat
pressed and let go between two ticks is held for the next one, so no tap
of them is too short to count; a gamepad's button is held so once a
frame has seen it, and a stick counts only as it's held at the tick
([front-end.md](front-end.md#in-reluva)). Positions
and speeds are in units, a sixteenth of a pixel, so a tile is 256 units
across. The player is 10 pixels wide and 22 tall, their position the
middle of their feet.

### Walking and the ground

On the ground the player walks at `walk` a tick, at once, and stops at
once; on ice the speed changes by 1 a tick, so they slide. The feet
follow the ground up to 6 pixels up and 8 down from one tick to the next,
which is what takes them up and down slopes and steps; more than that
down, and they fall. A wall no more than 6 pixels high is a step, not a
wall.

Held up or down for a third of a second, standing still, the view moves
up 64 pixels or down 72, to see what's there.

A platform carries the player up only while their head has room: lifted
to a ceiling, they're left under it, and fall once the platform has gone
on through it ([objects.md](objects.md#platforms)).

### Jumping

A jump starts at `jump` up and, while jump is held, keeps that speed for
up to `jump_hold` ticks: a tap is a small jump, held a high one. Then
`gravity` a tick is added, to at most `max_fall`. In the air, left and
right steer, by `air` a tick; let go, the player slows by 1 a tick. A
ceiling stops a jump. Down and jump together, on a floor that's solid only
from the top or on a platform, drop through it, 4 pixels down; off a
platform with ground nearer than that under it, onto the ground. The
platform isn't a floor to the player again until they are beside it,
wholly below it, or above it again standing or going up: one moving down
faster than they fall is dropped through as well, and one jumped up
through from under it is landed on.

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

A hazard tile, an enemy that isn't stunned (but a shooter, or a dropper
still hanging), a dart and a lit zapper beam are fatal to touch
([objects.md](objects.md#enemies)); the player's body for this is 2
pixels narrower each side, 3 lower at the head and 1 higher at the feet,
so that a near miss is one. A hazard tile
that is also solid stops the body at its face, so it kills when the player
is pressed against it: stood on, bounced on with the pogo stick, walked
into, or bumped into from below.
The player is thrown up and off the screen, through everything, and after
100 ticks the life is lost. Falling below the level's bottom loses it too,
after 50.

Back at a checkpoint after a life lost (and, trying a level in the editor,
back where they started), the player blinks for 90 ticks, a second and a
half, in which enemies, darts and zapper beams can't kill them, so that
what was beside the checkpoint can't take every life in turn. Hazard
tiles and falling out still do. A checkpoint isn't lit on a tick the
player dies. Without one, a level is started afresh.

### The numbers

Each is a game's `[player]` in game.ini ([game-ini.md](../formats/game-ini.md#player)):

| Name | Default | What it gives |
|---|---|---|
| `walk` | 24 | 1.5 pixels a tick, 90 a second |
| `air` | 2 | From still to walking speed in 12 ticks, in the air |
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
diagonal. A tile is a wall on each side it's solid from; walking down,
any solid tile is one, whatever its sides. The map's edges are walls.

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
