# Avoid the Noid: the Noids, their rockets and their plane

> **Status:** done · **Code:** `src/engines/noid/game/noids.cpp` · **Checked against:** the original in DOSBox, film frame by film frame · **Confidence:** confirmed unless marked

## Overview

Noids walk the building's floors and its stairs, and knock down the player
they meet. Some carry a rocket launcher, and some rockets come by
themselves. On the roof a plane drops water balloons. Any of them costs a
pizza. A Noid Avoider clears them all away.

## How it works

Positions, screens and storeys are as on [the player's page](player.md).
There's room for 20 of them all, 56 bytes each from `DS:7432`. Each
moves and changes as the player does, by the same code
([a frame](player.md#a-frame)).

### Coming in

`0258:0145`. Each screen has a list of who comes, from where and how often,
and the most there may be at once
([program.md](../formats/program.md#layout)). Every frame, for each on the
list:

- A random number is drawn. One comes if its chance divides it.
- Only the first for which there's room tries, each frame.
- It fails if the player is on that storey and near that side: at 126 or
  less for the left, 168 or more for the right.

They start off the screen, at -50 or 340. A rocket flies 8 pixels below the
top of its storey.

When the player takes the stairs to another storey, whoever is off the
screen there on that side is gone: left of -12, or right of 306
(`0069:0b3c`).

### Walking about

They take the same stairs as the player, but don't leave for another
screen: off the right of storey 3 and the left of storey 1, they're gone. A
rocket is gone at any side. [Doors open for them](building.md#doors).

### What each does

`06d2:0532`, for those on the player's storey.

| Kind | At | Does |
|---|---|---|
| Any but what's thrown | Less than 7 pixels away | Pounces |
| Walking | Less than 55 away | Leaps, for 13 frames, as fast as it walked |
| With a launcher | More than 90 away | Fires, one frame in 18 (`rand() % 18 == 5`), but not at a player being blown up |

- **The random number for firing** is drawn every frame one is on the
  player's storey, near or far.
- **A walking Noid that has leapt past the player** turns round, up to three
  times. Those on the first two screens never do (`0258:0145`).
- **A leap isn't dangerous by itself:** only being less than 7 pixels away
  is.

### Pouncing

The player is safe while they jump, roll, fall, or are knocked down or
blown up already, and by the doors: at -4 or less, and at 298 or more.

Otherwise they turn the way the Noid faces and slide on that way, 4 pixels a
frame, until the ninth step of being knocked down. The Noid slides the other
way for three, and drops 9 a frame if it was in the air. The pizza is lost
when the Noid's own animation ends, as it leaves on its spring
(`06d2:000b`).

### Rockets

`09e6:0008`. One starts 15 pixels below the top of the Noid's storey, 24
right of its left side if it faces left and 18 left of it if it faces right.
It flies 12 a frame. The Noid stands still to fire, 18 pixels back, and then
comes forward again.

A rocket hits by what's on the screen, whatever the storey (`06d2:08a2`):

- The player is safe by the doors, as above, and while knocked down.
- The two sprites' rectangles have to overlap, and then the sprites
  themselves in more than three places, each 4 pixels wide and one high
  (`06d2:0a5a`).
- **Two oddities.** The count starts from a multiple of 8, but the player is
  drawn from one of 4, so the rocket's pixels in the four columns before
  the player may count too. With the player partly off the right side, it
  goes on at the left of the next row, as the screen's memory does. With a
  CGA neither happens: the sprites are drawn, and counted, from a multiple
  of 4.

The player then drops to the floor, if they were in the air, and the pizza
is lost when the smoke has cleared.

### The plane and its water balloons

Only the roof has them. Up to two planes at a time come in, with a chance of
one in three each frame, on storeys 3 and 2; but they fly 24 pixels higher
than a Noid would stand, 8 a frame.

- **They come from the right and the left by turns,** whatever the table
  says (`0258:030e`): from 340 or from -100, where they leave too. The
  first since the program started comes from the right.
- **A balloon is dropped** (`06d2:05e8`) between -38 and 180, one frame in
  five (`rand() % 5 == 3`), but not on a player who's soaked already. It
  starts 7 below the plane's top, 24 right of its left side if it flies left
  and 56 if it flies right, and falls 5 a frame (`09e6:0008`).
- **It bursts** on the roof, past 166 down (`0069:0fd4`), or on the player.
  Its splash is at 142 down, 12 further left, for eight frames. At the second
  the game stands still for [effect 6](../formats/sounds.md#behaviour).
- **It hits** as a rocket does, by what's on the screen (`06d2:08a2`). The
  splash does too, but only in more than 35 places.

The player is soaked: 8 further left if they face right, 2 higher the first
time, and down at 143 if they were in the air. The pizza is lost 21 frames
after the last hit.

### Noid Avoiders

`0069:1de8`. R, minus or the equals key uses one of the player's five: 75
notes of 10 ms each, a random number drawn for each, and then every Noid and
rocket is gone. Keys pressed meanwhile are forgotten. With none left, the
key only does that.

### Drawing

In this order (`0069:0776`): the player, the rockets and balloons, the other
Noids, the plane among them, the edges of open trap doors, furniture, doors.

## In Reluva

- `noid::Game` holds them: `findRoom`, `bringNoids`, `act` and what comes
  after are in `noids.cpp`, on the `Figure` and `Noid` of `figure.h`.
- They draw from the same random numbers as the rest of the game, in the
  original's order, so the same seed and keys give the same Noids.

## Sources and checks

- **Where the facts come from:** the program at the addresses given, and
  films of it made by DOSBox 0.74-3.
- **How it was checked:** on copies of the program whose random numbers
  start from a known seed, and which start on a chosen screen. Reluva's
  game, with the same seed and the same keys, was compared with each film:
  every picture it shows for more than a moment is in the film, in order and
  in time, with no pixel wrong. The films, 23 of them and over 19 minutes
  in all:
  - Screens 1, 3, 5, 7, 8 and 10 with nobody at the keys, for about a minute
    each: two to three pizzas lost on most, by Noids and by rockets.
  - Screens 3 and 7 with 38 and 37 keys chosen at random.
  - The roof, for a minute of two films: planes from both sides, balloons
    bursting on it and on the player, three pizzas lost.
  - Those of [doors, keys, trap doors, phones and the end of a
    game](building.md#sources-and-checks).
- The count of a rocket's overlap was also compared with the original's own
  routine, run by itself on 270 cases made at random: the same in all.
- `noid.unit.dangers` tests the rules on made-up data, `noid.unit.ending`
  the plane's, and the `play` step of `noid.gamedata` gets past the game's to
  the roof and the last door.

## Open questions

None now.
