# Platformer: how the player moves

> **Status:** done · **Code:** `src/engines/platformer/game/player.cpp`, `src/engines/platformer/game/world.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The player walks, jumps, bounces on a pogo stick, climbs poles, grabs the
edges of ledges and pulls up onto them, and shoots ahead, up, or (in the
air or on a pole) down. A game can give them more to climb: ladders and
vines, walls to cling to and jump off, and ropes to swing on, each
only where the game's tiles, game.ini or objects have it. On the world map, they walk in eight directions
instead, and jump to go into a level. Two can play together, in one view
([two players](#two-players)).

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
once; on ice the speed changes by 1 a tick, so they slide. A conveyor
carries them its way at `conveyor` a tick as well, walking or still, but
not in the air; the kind of floor is the tile under the middle of their
feet, and a platform is none. The feet
follow the ground up to 6 pixels up and 8 down from one tick to the next,
which is what takes them up and down slopes and steps; more than that
down, and they fall. A wall no more than 6 pixels high is a step, not a
wall.

Held up or down for a third of a second, standing still or on a pole,
the view moves up 64 pixels or down 72, 3 pixels a tick, to see what's there; hanging from
a ledge, down does the same ([the view](#the-view)).

A platform carries the player up only while their head has room: lifted
to a ceiling, they're left under it, and fall once the platform has gone
on through it ([objects.md](objects.md#platforms)).

### Jumping

A jump starts at `jump` up and, while jump is held, keeps that speed for
up to `jump_hold` ticks: a tap is a small jump, held a high one. Then
`gravity` a tick is added, to at most `max_fall`. In the air, left and
right steer, by `air` a tick; let go, the player slows by 1 a tick. A
ceiling stops a jump.

A jump is a new press, not one held from before. Two allowances make it
forgiving: for `coyote` ticks after walking off an edge, or after the
floor goes from under the player, a jump pressed still jumps, as from the
ground, though not after a jump, a drop through a floor, letting go of a
pole or a ledge, or the pogo stick, nor for a player placed in the air at
the level's start or a respawn, who hasn't yet stood on a floor; and a jump pressed in the air in the
last `jump_buffer` ticks before landing (the tick of landing among them)
jumps on the tick after it lands, held or not, as a press on the ground
would. Jump held since the last jump never jumps again by itself. With
down held, a jump kept for landing drops through a plank or platform
instead, as on the ground; on the pogo stick, jump only makes the bounce
higher. Each is off at 0.

Down and jump together, on a floor that's solid only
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

Landing on breakable tiles breaks what was landed on, each tile in four
pieces with a sound: on a flat top, those under the feet; on a slope,
the slope's tile under the middle of the feet, the one the feet follow,
so a breakable slope goes and the flat top beside it stays. The fall goes
on where they were: onto the floor below, or through. Off a spring the bounce is `spring`.

In a game that makes the pogo stick something found, pogo does nothing
in a level until a power-up gives it ([objects.md](objects.md#abilities)).

### Springs

Standing on a spring, the player is thrown up the tick after at
`spring` (80: about 3 tiles), kept while jump is held for up to
`pogo_hold` ticks (about 7½ tiles); a jump pressed on it, or just before
landing on it, is the same throw.

An enemy that falls (all but the flyer and the shooter, and a game's own
type without gravity or that flies) is thrown up the tick after it lands
on a spring, the tile under the middle of its feet, at `spring` too:
about 3 tiles, with no jump to hold it longer. It keeps moving across as
it would in the air, so a walker that comes to a spring goes up and over
it and lands on along its way, turning at an edge again only once it's
down. A stunned enemy lying on a spring stays there, and one on a
platform isn't on the tile.
`enemy_springs=0` in game.ini's `[game]` has enemies walk over springs
instead ([game-ini.md](../formats/game-ini.md#game)).

### Water

With the middle of their body in a water tile, the player is in water:
they walk at `water_walk`, and steer to it in the air; they sink by
`water_gravity` a tick to at most `water_fall`, and a faster fall slows to
it by 6 a tick, with a splash. A jump in water is a stroke up at `swim`,
pressed as often as wanted; with the head out of the water, at its top,
it's a whole jump, to leave it. The pogo stick stops in water, and
pogo pressed there doesn't start it. Shots and darts go through water as
through air. Water isn't fatal: fatal water is tiles drawn as water whose
kind is `hazard`. In a game that makes swimming something found, water
up to the middle of the body is fatal until a power-up gives it
([objects.md](objects.md#abilities)): the player drowns as they'd be
where swimming starts.

An enemy that falls, as for springs, or any enemy stunned, is in water
with the middle of its body in a water tile, as the player is. There it
walks, hops across and charges at its speed times `water_walk` over
`walk` (half, as the game's numbers are: at least 1); it sinks by
`water_gravity` a tick to at most `water_fall`, at least 1 a tick so
that nothing hangs in the water when `water_gravity` is 0; and a faster
fall slows to that by 6 a tick, as the player's. What throws it up (a
hop, a spring, being stunned) does so at half the speed, and going up it
slows by the air's 4 a tick, so a hop in water is about a quarter as
high as out of it: a hop of 36 rises 144 units in air and 32 in water. The
flyer, the shooter, and a game's own type without gravity or that
flies, move in water as in air. `enemy_water=0` in `[game]` has every
enemy move in water as in air ([game-ini.md](../formats/game-ini.md#game)).

A rising liquid's water ([objects.md](objects.md#scripted-events)) is
water under its top, in its area's columns, as a water tile is, for the
middle of the body and the head alike: the player and enemies swim and
drown in it as in water tiles, its top as the water's top, a unit at a
time as it moves. Its lava is a hazard, [below](#hazards).

### Poles

Up beside a pole's middle (or down, standing on top of it) takes hold of
it. Up climbs at `climb`, down slides at `slide`, off its bottom onto the
ground or into the air. Jump leaps off it, with half a held jump's time.
Shooting on a pole is in any direction, up, down or across.

### Ladders and vines

A `kind=ladder` tile ([tiles-ini.md](../formats/tiles-ini.md#tilesini))
is a ladder. Up, with the middle of the body or the feet on one, takes
hold of it, standing or in the air, where the player is: unlike a pole,
which puts them at its middle, a ladder is a whole tile wide, and can
be more. Up and down climb at game.ini's `ladder` (16 units a tick, a
pixel), up stopped by a ceiling; left or right climbs along it at that
speed while there's more ladder that way, the next tile, and else steps
off at once, at a walk, into the air. Down onto ground, a platform or a
crate, they stand; another ladder's top below is climbed on through.
Off its bottom into the air, they fall. Jump leaps off, with half a held
jump's time, as off a pole. Shooting on one is in any way, up, down or
across, as on a pole, and stops the climb while the shot shows; shot
down from in its top tile, a shot goes on down it. The
view settles on a player on one as on one standing.

A ladder tile with no ladder tile above it is its top, and a floor from
above, as a tile solid on top is: climbed up out of it, the player
stands on it; walking, they walk over it; jumped up into from under,
they pass through it. Down, standing on it, takes hold, 4 pixels into
it, as a pole is from its top. Enemies don't climb: they walk over a
ladder's top as a floor, and through the rest, as does all that falls.
On a world map a ladder tile is nothing but what its `solid` says.

A `kind=vine` tile is climbed as a ladder, but held by the hands: it
hangs, from a ceiling or a branch, and has no top to stand on. Up holds
it with the hands in one; climbing up stops with the hands at its top
or the head at the ceiling, and down past its end, the hands leaving
it, lets go. A vine or net drawn as a game likes, a chain, a web, is
this kind.

A ladder and a pole differ in this: a pole is a line, held at its
middle, slid down fast (`slide`), its top no floor; a ladder is a tile
wide or more, climbed the same speed up and down, along, and its top
stood on. Both are climbed by the same code's jump and shooting.

### Clinging to walls

In a game with `wall_cling=1` in game.ini's `[player]` (it's 0, off,
unless set), a player falling against a wall, held towards it, clings
to it, if it's a wall of tiles beside the hands, flat, solid on that
side, and neither `kind=slick` nor a hazard; a box shut is such a wall.
Crushers, crates and platforms, which move, aren't clung to, nor is a
wall in water. A ledge's edge in reach is caught before the wall is
clung to. Clinging, they slide down at `cling_slide` (8 units a tick,
half a pixel; 0 holds them still), onto the floor below, and fall on
from the wall's end. Let go of, or away pressed, they fall, as they do
slid down into water; down lets go and keeps them off walls for 20
ticks. Jump kicks them off, away
from the wall, at `wall_kick` (32, 2 pixels a tick) across and a jump
up with half a held jump's time; for 12 ticks, or till they land, the
kick, not the player's steering, takes them, so that held towards the wall they're
carried off it, and can cling to one across from it. There's no
shooting while clinging, as there's none hanging from a ledge. Each of
two players clings alone.

### Ropes

A rope ([objects.md](objects.md#crates-and-ropes)) is taken hold of
with Up, the hands within 6 pixels of it and at least 8 pixels below
where it hangs, standing or in the air; the player's speed along its
swing goes into it. On it, the hands are at their place along it, the
body hanging from them; left and right swing it, and up and down climb
it at `ladder`, not into a wall; down past its end lets go. Jump lets
go with its swing's speed where they held it, across and up or down, to
96 units a tick at most, and half a jump up; for 20 ticks, or till they
land, that speed, not the player's steering, takes them, and for 15 no rope, pole, ladder
or ledge is caught. There's no shooting on a rope.

**God Mode and No-Clip** ([front-end.md](front-end.md#debug-keys)):
God Mode changes nothing of climbing; No-Clip lets go of a ladder, vine,
wall or rope, and flies.

### Ledges

Falling against a wall whose top is between the player's hands now and
where they were the tick before, holding towards it, they grab its edge:
it has to be solid from the top and that side, flat, and have room above
for them, a crusher there filling it as tiles would, and one come down
there while they climb makes them let go
([objects.md](objects.md#scripted-events)). Up or jump pulls them up, in 24 ticks, first up and then
across; away lets go, and so does down, once it's let up: held for a
third of a second it looks down instead, and the player still hangs.

### Shooting

A shot costs one of the player's shots and goes at `shot` for up to
`shot_ticks`, at most one each 14 ticks. With none left, the gun clicks.
It goes up with up held, down with down held in the air, otherwise ahead.
It stops at a wall, and stuns or stops what it hits
([objects.md](objects.md#enemies)); a breakable tile whose side it meets
breaks, in four pieces with a sound. In a game that makes shooting
something found, shoot does nothing, and clicks no empty gun, until a
power-up gives it ([objects.md](objects.md#abilities)). A game's own
weapon has its own speed, time, rate, shots at once and their fan,
fired a press at a time or held ([objects.md](objects.md#weapons)).

### Hazards

A hazard tile, an enemy that isn't stunned (but a shooter, a dropper
still hanging, or one with Pogo Stuns landed on from above on the pogo
stick), a dart and a lit zapper beam are fatal to touch
([objects.md](objects.md#enemies)); the player's body for this is 2
pixels narrower each side, 3 lower at the head and 1 higher at the feet,
so that a near miss is one. A hazard tile
that is also solid stops the body at its face, so it kills when the player
is pressed against it: stood on, bounced on with the pogo stick, walked
into, or bumped into from below. A rising liquid's lava hurts as a
hazard tile does once the hurt box reaches under its top
([objects.md](objects.md#scripted-events)).
Caught between a crusher and the floor, a platform, another crusher or
a ceiling, or pushed by an auto-scroll's edge into a wall, the player is
crushed: the life is lost,
with health too.
The player is thrown up and off the screen, through everything, and after
100 ticks the life is lost. Falling below the level's bottom loses it too,
after 50.

Back at a checkpoint after a life lost (and, trying a level in the editor,
back where they started), the player blinks for 90 ticks, a second and a
half, in which enemies, darts and zapper beams can't kill them, so that
what was beside the checkpoint can't take every life in turn. Hazard
tiles and falling out still do; but in a game with health
([objects.md](objects.md#health)) hazard tiles don't, in that moment as
in a hit's ([below](#knock-back)), since spikes there would take its
health at once. A checkpoint isn't lit on a tick the
player dies. Without one, a level is started afresh.

### Knock-back

In a game with health ([objects.md](objects.md#health)), a hit that
leaves some throws the player up at `knock_up` (32, 2 pixels a tick)
and away from what hit them at `knock_back` (24, a walk's speed): away
from the middle of the enemy or beam, the way a dart was going, or, from
a hazard tile, back the way they faced. They're in the air, as after a
jump, and steer nothing till they land or 20 ticks have gone, nor grab a
pole in that time. With 0 for both, they're only stopped where they are.
They're then out of reach for `hurt_ticks` (90), hazard tiles included.

### The numbers

Each is a game's `[player]` in game.ini ([game-ini.md](../formats/game-ini.md#player)):

| Name | Default | What it gives |
|---|---|---|
| `walk` | 24 | 1.5 pixels a tick, 90 a second |
| `air` | 2 | From still to walking speed in 12 ticks, in the air |
| `jump`, `jump_hold`, `gravity` | 56, 10, 4 | A held jump about 3½ tiles high, a quick tap about 1½ |
| `coyote`, `jump_buffer` | 6, 6 | A tenth of a second each, to jump just off an edge and to press it just before landing |
| `max_fall` | 72 | 4.5 pixels a tick |
| `pogo`, `pogo_high`, `pogo_hold` | 52, 62, 14 | A bounce about 1¼ tiles high, one with jump held about 5 |
| `climb`, `slide` | 16, 40 | 1 and 2.5 pixels a tick |
| `shot`, `shot_ticks` | 80, 90 | 5 pixels a tick, 450 pixels at most |
| `conveyor` | 12 | Three quarters of a pixel a tick: half the speed walking |
| `spring` | 80 | About 3 tiles up, 7½ with jump held |
| `swim`, `water_walk`, `water_gravity`, `water_fall` | 20, 12, 1, 16 | A stroke up of about 13 pixels; half the speed walking; sinking a pixel a tick at most |
| `knock_back`, `knock_up`, `hurt_ticks` | 24, 32, 90 | With health, a hit's throw, a walk's speed across and about a tile up, and a second and a half out of reach |
| `ladder` | 16 | A pixel a tick up, down and along a ladder or vine, and up and down a rope |
| `wall_cling`, `cling_slide`, `wall_kick` | 0, 8, 32 | Off; with it on, half a pixel a tick sliding down a wall, and 2 pixels a tick across jumping off it |
| `push`, `rope_pump` | 8, 48 | Half a pixel a tick pushing a crate; a rope swung higher each tick it's pushed its way ([objects.md](objects.md#crates-and-ropes)) |
| `boost_jump`, `boost_walk` | 130, 150 | A jump boost's jump and a speed boost's walk, in percent: about 6 tiles high held, and 2¼ pixels a tick ([objects.md](objects.md#boosts)) |

### The view

Across, the view keeps a point 48 pixels (3 tiles) ahead of the player
in its middle fifth, so that walking it shows 176 pixels ahead and 144
behind. Ahead is the way they face, once they have faced it for 24
ticks: turning back and forth quicker than that leaves the view where it
is. The point moves round to the other side eased, an eighth of the way
each tick, 1 to 3 pixels at a time.

Up and down it settles on them once they stand, on the ground, a pole or
a ledge, a sixth of the way each tick, and moves before only to keep them
between a fifth from its top and three twentieths from its bottom.
Falling 2 pixels a tick or faster, that bottom margin grows, eased as
across, until 4 tiles show below the feet; landed, it shrinks back. Up
and down held move it on from where it settles ([walking](#walking-and-the-ground)).

All in whole pixels, a step each tick, so that it's the same each time.
The level's edges stop it, and a level smaller than the view is in its
middle.

Those are the defaults of game.ini's `[view]`, which can change each:
the lead and how soon and how quickly it turns, the middle's width,
where the feet settle and how quickly, the margins at the top and
bottom, the falling lead, and looking up and down
([game-ini.md](../formats/game-ini.md#view)). The fractions are taken
of the view's size in percent, rounded down, so that the defaults
are the fractions above to the pixel. Whatever they are, the player
stays in the view: a lead and middle that would leave them outside it
across stop at its edge, and the falling lead stops with the head at
the top's margin.

While an auto-scroll goes ([objects.md](objects.md#scripted-events)),
the view along its way is on the middle of the 320 x 200 pixels it keeps
the players in, whatever the screen's size: as it begins, it eases
there a quarter of the way each tick, then once within 8 pixels it goes
with it; across its way the view follows as above. The world, not the
view, keeps the players in it, so that the play is the same on any
screen. A screen shake moves the picture alone, a few pixels from the
view's place, which is as without it.

### Two players

In a two-player game ([front-end.md](front-end.md#two-players)) both
are in one level on one screen, the second drawn in other colours. Each
moves as above, by their own controls; each tick the level's things
move first, then the first player, then the second, so that the same
presses play the same. They don't push or stand on each other.

The view is one, not split: two players side by side on a 320-pixel
screen are better shown together than in two strips 160 wide that each
show less ahead than one player gets. While both are in the level and
no further apart than 17 tiles across and 10 up and down, it keeps to
the middle between them: it eases there, a quarter of the way across
and a sixth up and down each tick, and keeps both at least 8 pixels
inside it. Those distances fit both in the narrowest screen,
320 x 200; they're the world's, not the screen's, so that a wider
screen plays the same. Further apart, the view keeps to the first
player as for one, easing over to them. After 2 seconds that far apart
the second is brought to the first, once the first stands on the
ground, and blinks for the 90 ticks of a respawn, out of reach of
enemies; with the first out of the level or falling, the view keeps to
the second and nobody is brought. The left-behind one is brought, not
the view split or the first held back, because it keeps the game
moving and can't trap anyone: they're put where the first is standing.

On the map there's one walker, whom either player steers: their
presses are taken together.

### The world map

On the map the player walks at 20 units a tick, 14 each way on a
diagonal. A tile is a wall on each side it's solid from; walking down,
any solid tile is one, whatever its sides. The map's edges are walls.
Water on a map is such a wall; a gate over it that needs swimming opens
it ([objects.md](objects.md#the-world-map)).

## In Reluva

`World::tickPlayer` and what it calls (`src/engines/platformer/game/player.cpp`);
the tiles' collisions, `floorBetween`, `moveAcross` and `moveUp`, in
`src/engines/platformer/game/world.cpp`, a ladder's top in
`World::tileAt`; ladders, vines, clinging and ropes in
`src/engines/platformer/game/climbing.cpp` (`tryGrabClimb`,
`tickLadder`, `canCling`, `tickCling`, `tryGrabRope`, `tickRope`); enemies on springs and in
water in `World::fall` and `World::walk`, with `enemyInWater` and
`enemyUp` (`src/engines/platformer/game/actors.cpp`); the view's
`Camera::follow` in `src/engines/platformer/render/view.cpp`, with
`followTwo` for two players, keeping to `World::scrollView` while an
auto-scroll goes. A crusher's walls are in `moveAcross` and `moveUp`, a
rising liquid's top in `World::liquidAt` and `lavaIn`
(`src/engines/platformer/game/events.cpp`). Two players' turns and the second brought
back are `World::tick` and `World::keepTogether` (`kApartX`, `kApartY`,
`kApartTicks` in `src/engines/platformer/game/world.h`).

## Sources and checks

- **Where the facts come from:** the engine's own design; the numbers
  were set to make the sample's levels work. Knock-back is an idea of
  the genre; its numbers were chosen here, a throw that clears an
  enemy's width before the player steers again, and the steering locked
  only in the air, so that a throw onto the ground doesn't leave the
  player stuck. Ladders, vines, clinging to walls with a jump off them,
  and ropes to swing on are ideas of the genre, each a choice a game
  makes, so that one in the plainer style of its early games, poles and
  ledges alone, has none; how each works was decided here: a ladder
  held where the player is and climbed along, since it's wide, rather
  than centred as a pole, and stepped off at once at its side so that
  one a tile wide doesn't hold the player a moment; its top a floor the
  world makes of the tile, so that a game needs no second tile for it;
  a vine held by the hands, as it hangs; a wall clung to only while
  held towards, so that letting go is as easy as pressing away, with a
  kick's steering locked long enough that held the same way the jump
  still leaves the wall; and a rope a pendulum in whole numbers, as
  everything the world moves is, let go of with the speed of its swing
  so that a swing is a way across a gap. The numbers were set by
  playing: a ladder as fast as a pole climbed, a slide slow enough to
  aim a kick, and a kick that clears a tile.
- **How it was checked:** `platformer.unit.twoplayers`' `camera` case
  has both in the view while they're near, the first in it once they're
  too far apart, and the second brought to the first after
  `kApartTicks`; its `map` case has either player steer the one walker.
  `platformer.unit.physics` checks each move on
  levels built for it, conveyors, springs, water and breakable tiles
  among them; its `view numbers` case changes `[view]`'s lead, middle,
  settling place, falling lead and looking, and finds the view moved as
  each says; its `view keeps the player` case sets them to their ends
  and finds the player in the view each tick, walking, turning, looking
  and falling. `platformer.unit.enemies` throws the engine's walker and
  a game's own off a spring by game.ini's `spring`, leaves a flyer over
  one and a stunned walker on one as they'd be without it, slows a
  walker in water by `water_walk` to `walk`, makes a hop there a quarter
  as high and a dropper's fall slow from its first tick in it, leaves a
  flyer and a walker without gravity as in air, plays every kind of
  enemy over springs and water with `enemy_springs=0` and
  `enemy_water=0` tick for tick as over plain ground and air, and plays
  on the same from a game saved mid-bounce and mid-sink;
  `platformer.unit.climbing` climbs a ladder tick by tick at `ladder`,
  stands on its top, takes hold from it with down and climbs down to the
  floor, jumps and steps off it, climbs along one two tiles wide and
  shoots down from it, from its top tile too, and has a walker walk over
  its top; climbs a vine
  to its ceiling and lets go past its end; clings to a wall, slides at
  `cling_slide`, kicks off at `wall_kick` and is carried away held
  towards it, lets go, lets go slid into water, and clings to neither a
  slick wall nor any in a game without `wall_cling`; swings on a rope; has two players on one
  ladder; lets No-Clip fly off a ladder; and plays each on the same from
  a game saved mid-climb, mid-slide and mid-swing;
  `platformer.unit.sample` finds the cloud island's beetle thrown up by
  its spring. `platformer.unit.events` checks swimming and drowning in a
  rising liquid's water, its lava's hurt, being crushed, and the view on
  an auto-scroll's on a narrow and a wide screen. `platformer.unit.health` checks the knock-back: thrown
  up and away from a walker, steering nothing, then out of reach.

## Open questions

- Whether the numbers feel right to a person playing
  ([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).
