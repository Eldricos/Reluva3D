# Dark Forces: moving in a level

> **Status:** partial · **Code:** `src/engines/jedi/world/player.cpp`, `collision.cpp`, `mission.cpp`, `src/engines/jedi/game/mission_play.cpp` · **Checked against:** the original's own code, frame by frame, in all 14 levels of the copy at hand · **Confidence:** confirmed unless marked

## Overview

How the player walks, crouches, jumps, falls and is stopped, what a floor does to
them, what they pick up, and how a mission begins and ends, with its words and
sounds. Weapons, enemies and most items aren't in it: they're phase 7's
([PLAN.md](../PLAN.md#phases)). What moves in the level is in
[machinery.md](machinery.md).

Addresses are `DARK.EXE`'s. Lengths are the level's units, of which the
player is 5.8 high; heights grow downwards.

## How it works

### Time

The clock goes 145 times a second: 1,193,182 Hz over 8,192. At each tick the
player turns and falls. All else is once a frame, which
takes at least 2 ticks, by how long the last one took.

### Walking

| What | How much |
|---|---|
| Forward, back | 256 units a second, each second |
| Aside | 192 |
| The most | 32 units a second, less 4 for each unit the player is bent; 25 in water |
| Speed mode | Twice the push, the way and the turning. Not on ice or in water |
| Slow mode | Half of them |
| Turning | `0x22` of the 16,384 parts of a turn at each tick |
| Looking up and down | `0xd55` a second, to 45 degrees |

Without a push a speed goes down at each tick, by a part (`0x2b1a8`,
`0x2d17c`): on a floor to `0xf999` of 65,536, on snow or with cleats to
`0xf333`, on ice to `0xffbe`, in the air to `0xfef9`. Under half a unit a second it's 0. On ice
a push is `0x11eb` of itself, and in the air 1 in 256.

The camera is at the top of the player, and nods by up to three quarters of a
unit as they walk.

### In the way

The player is 1.8 wide to each side (`0x5b3a4`). They fit where the floor is
at most 3.5 higher than their feet and the ceiling 1 over their head. A wall's third
flags word may let them up any step (`0x1`), or never through (`0x2`);
it's enough for one side of an opening to say so (`0x1482e`).

What stops them, wall or object, they go along, trying up to four times in a frame,
and are pushed out of a wall they're in by up to 4 units a second (`0x33ecc`). A
step to the north or south alone isn't seen: for that they need one to the
east or west too, or up or down, which there nearly always is.

Second heights count as floors. A walkway is one for who is over it, and under it a
ceiling; in water they stand on the bottom.

### Crouching

Standing up takes 8.25 units a second, and crouching goes at 11.4, twice that in
speed mode and half in slow mode, down to 2. Under a low ceiling they stay as low
as it needs.

### Jumping and falling

- **A jump** starts at 43.5 units a second, from the ground alone, with `jump-1.voc`; the
  key has to be let go of before the next.
- **Falling** goes faster by about 1 unit a second at each tick.
- **A long fall,** with 55 units to go at more than 60 a second, has `fall.voc` till
  the ground.
- **Landing** has `land-1.voc` from 4 units up, or `swim-in.voc` in
  water. The knees bend by how fast it was. At over 107 units a second, if they bend all the way,
  it takes twice what's over that from the health.

### Carried

A conveyor, and a wall that slides under the player's feet, give them its speed on
top of their own; in water, `0xcccc` of 65,536 of it (`0x35df4`). Off it that speed goes
down as their own does. Of two conveyors in one sector the way across counts
of both, and that along the map's height of the last *(from the code)*.

### Harm

The player starts with 100 of health and 100 of shields.

| What | A second | |
|---|---|---|
| Floor flag `0x800` | 5 | On the ground |
| `0x1000` | 10 | On the ground |
| Both: gas | 5 | Also in the air, with `choke.voc` every 2 seconds |
| A wall with flag `0x2000` | 20 | While they push against it |
| Being crushed | 10 | With `crush.voc`; the shields count |

Floors, walls and falls take from the health alone. Of a blow or a shot
(`0x2ecf0`) the shields lose half, then what's left of them says how much goes
through: nothing from 50 up, and below that more the less there is, up to all of
it; then they lose the other half. Only whole ones are kept, so
that the least harm costs one *(from the code)*.

`health1.voc` is heard every half second at most. At 0 the player is dead, with
`kyledie1.voc` where it wasn't a fall, gas or crushing.

### Dying

The dead sink down, look up and to the side. Space or Esc starts them
again (`0x2f010`), three times in a mission; after the third it's over, and
the briefing comes again. They start with all their health, at the last *safe place* they were in: the
level's objects of the class `SAFE`, in the sectors flagged so (`0x15704`), or
where the mission began. The level stays as it was.

### Items

The player takes an item whose box they touch, 1.5 units further than they are
wide (`0x5af40`). Those that matter without weapons:

| Item | Message | Sound | |
|---|---|---|---|
| `RED`, `YELLOW`, `BLUE` | 300 to 302 | `bonus.voc` | The keys |
| `CLEATS` | 304 | `bonus.voc` | No more slipping |
| `PLANS`, `PHRIK`, `NAVA`, `DATATAPE`, `DT_WEAPON`, `PILE` | 400, 401, 402, 406, 405, 312 | `complete.voc` | A goal ([gol.md](../formats/gol.md#behaviour)); the sector called `complete` is told |

### The end

A mission is won once an elevator has come to a stop marked `COMPLETE`. Message 461
says so, after 4 seconds 462, how to go on, and after 30 again (`0x12a65`). Nothing
stops: *Next Mission* in the menu that Esc opens ends it
([menus.md](menus.md#the-menu-in-a-mission)). The agent then has the next, and
the difficulty it was won at (`0x1999c`).

### Words

A message (`TEXT.MSG`) is in the upper left, at 4, 10, in `GLOWING.FNT`
(`0x4dc53`, `0x1b874`). Those of importance 0 and 1 stay for 8 seconds, others for
3. One gives way only to another that matters as much or more
([msg.md](../formats/msg.md#behaviour)).

### Sounds

A sound from a place is as loud as can be up to 30 units away, and not heard from
150 (`0x23f9a`). How far to a side it is goes by where it is from
where the player looks, in steps of `0x200` of a turn's 16,384 parts, each 6 of the 64 the
pan has to a side; it's in the middle when it's behind. Those that go on and on follow the player's
moves, and the others stay as they started.

### Keys and mouse

Which keys and buttons do what is in `JEDI.CFG`
([jedi-cfg.md](../formats/jedi-cfg.md#fourth-part-the-controls)). In strafe mode
the turning keys step aside, and so does the mouse. The mouse turns by
where it has gone, 2 parts of a turn for each step; walking by it goes by how
fast it's moved, and is 32 times a push, a held key's too (`0x2ae00`, `0x2bd3e`).

## In Reluva

- `Mission` (`src/engines/jedi/world/mission.h`) runs a level: its `Player`,
  `Collision` and `Machinery`, from a `PlayerControls`, what the hands do.
- `MissionPlay` (`src/engines/jedi/game/mission_play.h`) puts it on the screen, with
  `MissionControls`, `MissionWords` and `MissionSounds`, and the menu over it.
- `reluva-tool jedi play` runs one without a window from keys and how
  long each is held; `reluva-tool jedi menus` does it by way of the menus.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given, and the
  levels.
- **How it was checked:** the original's own code was run in a processor emulator
  from its memory at each mission's start
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)), and so was
  Reluva's, with the same hands and the same time between frames.
  The player's place, height, angle, health and the sounds they make were
  compared after each frame, to the last bit:
  - In all 14 levels, ten random walks each, from random places, with frames of 2
    to 15 ticks.
  - The Secret Base from its landing to its end: 5,114 frames, by its keys, doors,
    lifts and switches, with the plans taken and the ship's stop reached.

  `jedi.unit.moving` and `jedi.unit.missions` try each on a level of their own.
- **Not compared:** the mouse's steps, words and sounds in the running original,
  and what blows do to the shields. They're from its code.

## Open questions

- How many steps DOS's mouse driver made of a hand's move at each sensitivity:
  [UNCONFIRMED.md](../UNCONFIRMED.md#inferred).
