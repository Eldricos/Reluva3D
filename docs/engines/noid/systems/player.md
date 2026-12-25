# Avoid the Noid: the player and the building

> **Status:** done · **Code:** `src/engines/noid/game/player.cpp`, `game.cpp` · **Checked against:** the original in DOSBox, film frame by film frame · **Confidence:** confirmed unless marked

## Overview

The player walks, runs, jumps and rolls through a building of thirty
floors, three to a screen, from the street to the roof. Stairs beyond the
sides of the screen join the floors.

## How it works

Positions are in pixels, of a sprite's top left corner. A *screen* is one of
twelve, as [elsewhere](../README.md#terms), and a *storey* one of its three.

### A frame

In this order (`0069:0494`):

1. The [clock](building.md#the-clock), then the
   [joystick](controls.md#the-joystick), then the keys.
2. [Noids coming in](noids.md#coming-in). Then each in turn: what it does
   about the player, moving, the next step of its animation.
3. The player moving, and the next step of their animation.
4. Another screen, if the player left this one, or a pizza lost.
5. [Trap doors, the phones' rings, keys taken](building.md), then drawing.
6. The score, then the wait ([screens.md](screens.md#time)).

### Keys

`0525:00eb`. The keypad does the same without Num Lock.

| Key | Does |
|---|---|
| Left, Right | Speed up that way by 4, up to 8 a frame |
| Up | At a door, the same towards the stairs up; elsewhere, jump |
| Down | At a door, towards the stairs down; elsewhere, roll |
| Space | Jump the way the player faces |
| Home, PageUp | Jump left, jump right |
| Insert | Roll the way the player faces |
| End, PageDown | Roll left, roll right |
| Enter, A | Use the [phone](building.md#phones) or [door](building.md#doors) there |
| R, minus, equals, plus | Use a [Noid Avoider](noids.md#noid-avoiders) |

- **At a door** is left of 12 or right of 280. The stairs up are on the
  right, but on the middle storey, on the left.
- **Speed** changes only while standing, walking or running (`0525:000a`).
  At 4 the player walks, at 8 they run, and at 0 they stand.
- **A leap** starts from anything but another leap, a fall or a blow. It
  turns the player, who keeps their speed.
- **One leap after another:** a roll asked for during a jump, or a jump
  during a roll, starts at the ninth step of the one under way, if no other
  key comes after it.
- **Use,** standing with nothing there, shows the player turning away
  (`0069:129b`).

### Moving

`0069:0b3c`. The player moves by their speed each frame; a leap from
standing moves them 6. A jump rises 9 a frame for two frames and comes down
as fast from its seventh step to its ninth (`06d2:000b`).

- **Shut doors** stop the player at 12 and at 280; at 242 when a Noid has
  knocked them down to the right.
- **The street** ends at 0. Past 285 is the building's first screen.
- **The roof** ends at 0 too, and past 285 leads back down. Its left side has
  an oddity: walking left at 12 or less, the player is put at 12 and stopped,
  as by a shut door, while a plane or a balloon is there at storey 2, from
  -17 to 11. The original has no row of doors for the roof, and reads on into
  its note of who's in a doorway (`7a86`).
- **Elsewhere** the sides are at -50 and 340, both off the screen:

| Storey | Left | Right |
|---|---|---|
| 3 | to storey 2 | up, to the next screen's storey 1 |
| 2 | to storey 3 | to storey 1 |
| 1 | down, to the storey 3 of the screen below | to storey 2 |

  The player comes out facing the other way, at -20 or 320, or at -50 or
  340 on another screen, and goes on as fast as before. On the street and
  the roof they come out of its door, at 256.

The first time on each screen above the first is worth 150 points
(`0969:0006`).

### Animations

Each row of the program's table ([program.md](../formats/program.md#animations))
is a list of sprites, one a frame; every second row faces left.

| Rows | What |
|---|---|
| 0, 1 | Standing |
| 2, 3 | Running |
| 4, 5 | Walking |
| 6, 7 | Jumping, 13 steps |
| 8, 9 | Rolling, 10 steps |
| 10, 11 | Knocked down |
| 12, 13 | Blown up |
| 14, 15 | Falling through a trap door, steps 6 to 12 over again on the way |
| 16, 17 | Unlocking a door, 24 steps |
| 18, 19 | Turning away from a wall, 11 steps |
| 20, 21 | Hit by a [water balloon](noids.md#the-plane-and-its-water-balloons), 21 steps |

Sprites lower than 31 pixels are drawn that much lower, but in a jump, a
fall and a hit by a balloon (`0069:0a02`). Some start 4 pixels further left
than the player is.

### Drawing

`0069:0776`. The player goes behind the Noids, the furniture and the doors,
which are drawn over them. The last 8 pixels on each side with stairs are put
back as they were, so nobody shows there. With a CGA it's the last 4, and the
mark below is as wide.

On the building's floors a white mark 8 pixels wide and 2 high at both sides
of the screen tells the player's storey. It's 11 pixels below their top, and
beyond 300 and -8 it climbs or sinks a pixel for each they go
(`0069:1c1a`).

## In Reluva

- `noid::Game` is all of it, a frame at a time, and draws the screens; the
  player is in `player.cpp`. It knows nothing of windows or time, so a run
  can be repeated exactly.
- `reluva-tool noid play` plays the game with keys at given times, and saves
  its screens.

## Sources and checks

- **Where the facts come from:** the program at the addresses given, and
  films of it made by DOSBox 0.74-3.
- **How it was checked:** six films of the original, on copies of the
  program without Noids, phones, trap doors or its clock, four of them
  without shut doors too. Keys were sent at known times; one film has 42
  chosen at random. Reluva's game, given the same keys within a few frames,
  shows what the films do, in order and in time, with no pixel wrong: 1,045
  pictures over 1,458 frames, on the street, floors 1 to 6, 10 to 12 and 28
  to 30, and the roof. Passed over were the fades' own pictures, and 30 that
  DOSBox caught half drawn, none of which it held for more than two of the
  film's. Then with everything in the building, as
  [the Noids'](noids.md#sources-and-checks).
- `noid.unit.game` tests the rules on made-up data. The `play` step of
  `noid.gamedata` goes from the street to the roof on the game's.

## Open questions

None.
