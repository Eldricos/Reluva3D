# Game++: how units move

> **Status:** partial · **Code:** `src/engines/gamepp/world/unit_motion.cpp`, `src/engines/gamepp/world/routes.cpp` · **Checked against:** the hosted game's first tutorial · **Confidence:** confirmed

## Overview

A unit's script says where it's to go. The program finds the way and
turns, slopes and moves it. Walkers and vehicles go round steep ground and
each other; what flies goes straight.

## How it works

All of it works in single precision, as Direct3D sets the processor to,
and angles are 65,536ths of a turn. A unit has a Position, and a UnitMove
(`0x1c9`) of 160 words with everything below: what it wants, how fast it
gets there, and what it's at.

### Once a frame: where next

`0x3c8`/`0x2d` (0x576a80). The way has two parts (0x592cb0):

1. **From region to region.** The land is in rectangles of cells alike
   ([maps.md](../formats/maps.md)). Entering one costs half its width and
   depth, a whole number, times how hard the unit's script says that kind
   of ground is; 0 is closed. If the goal itself is closed, it's moved to
   the first open cell on the straight way back (0x594300).
2. **From cell to cell** (0x593480), to the region after next, or the
   goal in the last. If the straight way to the goal is all as hard, it's
   taken as it is (0x593ea0). Otherwise the way is looked for in a square
   round both ends, with up to 10 cells more on each side and 48 in all.
   A step costs the cell's hardness, and 1.414 times as much aslant. The
   unit then goes for the third cell on the way, or the first if the way
   starts aslant or the ground has just stopped it.

It looks again when its goal changes, when it's within 20 of the cell it
goes for, and when the ground stops it. Its script turns it towards that
cell and sets its speed.

On the same occasion the unit leans on the ground, by its height a radius
ahead and behind and half a radius to each side; its height above the
ground eases to what's wanted; and its shield grows back.

### Once a step: how far

`0x3c8`/`0x28` (0x5761e0):

1. Yaw and speed go towards what's wanted, by no more than half of what's
   left and no more than a step.
2. It moves the way it faces, if the cell it comes to is open. If not it
   moves along *x* alone, or along *z* alone, or not at all, and turns
   towards the best of the cells beside it.
3. Its height is the ground's ([landscape.md](landscape.md)), and what
   its script adds.

### Round each other

Before that it looks 10 ahead for another unit in its way
([units.md](units.md); 0x6a39d0, 0x6a4010). One going elsewhere that's
still four radii off is let be. Otherwise the one with the lower priority,
or the later number, gives way:

| How near | Gives way: speed, turn | The other: speed, turn |
|---|---|---|
| 2 radii | 0, towards what it wanted | 0.6, 24 |
| 6 radii | 0.2, 2 | 0.8, 16 |
| Further | 0.6, 3 | 1, 16 |

A turn is in fifties of an angle a step. It aims 22.5° aside, to the side
the other isn't on, and another 11.25° every fourth step; past 146° it
tries the other side. Once it's clear it turns back little by little.

### In a group

A group's places (`0x1c8`/`0xf`, 0x5929a0) are three abreast and three
deep, two more at each row's ends, and one behind: 16. They're 2 apart,
times a scale of the script's, and face the way the group goes.

### Turrets

A turret's yaw goes a whole step at a time towards its aim, and stops at
the nearer of its two limits, which turn with the hull (`0x3c8`/`0xf`,
0x575460).

## In Reluva

`Routes` finds the ways, and `UnitMotion` does the rest, on the script's
own words. A unit's route is kept beside them, by the object the UnitMove says
it's of: the terrain's script asks for the routes of ordered units
(`0x1c8`/`0xa`), not their own. The word the program has a route's number
and length in has only the number here.

What the scripts ask of the machine for it, and the sines and angles, are
in [scripts.md](scripts.md).

## Sources and checks

- **Where the facts come from:** the addresses above, in `focom.exe` 1.0;
  the scripts, for what each word of a UnitMove is for; and the hosted
  game.
- **How it was checked:** the hosted program was made to note every
  unit's Position and UnitMove before and after each of these commands,
  for 120 seconds with the first tutorial in the last 80. The same words
  put through `UnitMotion` came out bit for bit the same for all 9,716
  steps, and for 10,285 of 10,286 frames. In the one left, the unit was
  on a route another command (`0x1c8`/`0xa`) had found, which wasn't
  noted.
- Groups' places, turrets, and units that fly or are blocked by more than
  one other are only as read from the program.
- **Automated tests:** `gamepp.unit.units`, over made-up ground.

## Open questions

- Whether a unit circles a building in the original too. In the third
  tutorial a walker went round a tower for hundreds of frames: the next
  place on its way lay inside it, and a new way is only looked for from
  within 20 of that. The landscape's map of where units can go doesn't
  have buildings in it, in the scripts either.
