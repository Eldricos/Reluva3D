# Dark Forces: moving in a level

> **Status:** partial · **Code:** `src/engines/jedi/world/player.cpp`, `collision.cpp`, `mission.cpp`, `src/engines/jedi/game/mission_play.cpp` · **Checked against:** the original's own code, frame by frame, in all 14 levels of the copy at hand · **Confidence:** confirmed unless marked

## Overview

How the player walks, crouches, jumps, falls and is stopped, what does harm to
them, and how a mission begins and ends, with its words and sounds. Weapons and
items are in [fighting.md](fighting.md), who's in the way in [enemies.md](enemies.md),
and what moves in the level in [machinery.md](machinery.md).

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

Floors, walls, falls and an enemy's hand (`0x2750c`) take from the health alone. Of a
shot or an explosion (`0x2ecf0`) the shields lose half, then what's left of them says how much goes
through: nothing from 50 up, and below that more the less there is, up to all of
it; then they lose the other half. Only whole ones are kept, so
that the least harm costs one.

`health1.voc` is heard every half second at most. At 0 the player is dead, with
`kyledie1.voc` where it wasn't a fall, gas or crushing.

### Dying

The dead sink down, look up and to the side. Space or Esc starts them
again (`0x2f010`), three times in a mission; after the third it's over, and
the briefing comes again. They start with all their health, at the last *safe place* they were in: the
level's objects of the class `SAFE`, in the sectors flagged so (`0x15704`), or
where the mission began. The level stays as it was.

### The end

A mission is won once an elevator has come to a stop marked `COMPLETE`. Message 461
says so, after 4 seconds 462, how to go on, and after 30 again (`0x12a65`). Nothing
stops: *Next Mission* in the menu that Esc opens ends it
([menus.md](menus.md#the-menu-in-a-mission)). The agent then has the next, and
the difficulty it was won at (`0x1999c`).

### What two missions have of their own

The program knows two levels by their names (`0x29594`):

- **Jabba's Ship** (`JABSHIP`) takes all weapons, supplies and other things away as it begins (`0x29a10`), and leaves the
  health and the fists. They're in an item called `PILE` (`0x2a7d4`): whoever takes it has them back
  but for the Nava card, with those found meanwhile, and the best weapon they've had in hand.
- **The Gromas Mines** (`GROMAS`) are never quite dark: the player gives off light by 30 levels of 31 near them, as if
  a lamp were always on (`0x29a99`).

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

A few are never as loud as the rest, by a number of 127: `remote-2.voc` 40 (`0x32165`), `phase1c.voc` and
`phase2c.voc` 100, and `phase3c.voc` 120 (`0x3bed2`, `0x3d88d`, `0x3f63d`) *(from the code)*.

### Keys and mouse

Which keys and buttons do what is in `JEDI.CFG`
([jedi-cfg.md](../formats/jedi-cfg.md#fourth-part-the-controls)). In strafe mode
the turning keys step aside, and so does the mouse. The mouse turns by
where it has gone, 2 parts of a turn for each step; walking by it goes by how
fast it's moved, and is 32 times a push, a held key's too (`0x2ae00`, `0x2bd3e`).

### The joystick

It's read once a frame (`0x2c2d4`), if the settings say that it's used.

- **A stick** goes by 16 steps to each side (`0xe5ca0`): nothing up to the 5th, then a tenth more with each up to 0.8
  at the 13th and 14th, and all of it at the last two.
- **A button clicked once** counts for as long as it's held, but not if it's pressed within 29 ticks, a fifth of a
  second, of having been let go. Then it's one clicked twice, for as long as that's held.
- **The hat** is all of the way or nothing.

A push from it (`0x2c578`) is a key's, times how far it's held. Where both push the same way, the greater counts.
It turns at each tick (`0x2fa43`) as a key does, times as much, and so it looks up and down: the hat's up looks
down.

### Settings that change play

- **The super shield** keeps the player from shots, which fly off, and explosions (`0x2abec`, `0x2accf`, `0x2ed56`), but
  not from floors, walls, falls and an enemy's hand. The status display shows 200 while it's on.
- **Whether the head moves,** and *Automatically Mount Weapon* ([fighting.md](fighting.md#the-weapons)).

## In Reluva

### More pictures than frames

*Frame Rate* is Reluva's own, and as the game at first. As the display, pictures are also drawn between the game's
frames (`InBetween`, `src/engines/jedi/game/in_between.h`). The frames themselves are run as before, by the same
clock. Only what goes by the last picture, the map and which enemy a shot turns towards, can be a moment's difference.

- **What's shown** is how it was 2 ticks ago, the shortest a frame can be. That's always between the last two
  frames, so nothing has to be guessed. It's a 70th of a second later than it would be.
- **What moves in between:** the player's eyes; floors, ceilings, walls and their textures; whatever stands or flies, and
  how models are turned; and the weapon. Sprites change their pictures, and light and the displays change, once a frame.
- **What goes farther than 20 in a frame** is put there at once, as by a chute.

### The code

- `Mission` (`src/engines/jedi/world/mission.h`) runs a level: its `Player`,
  `Collision` and `Machinery`, from a `PlayerControls`, what the hands do.
- `MissionPlay` (`src/engines/jedi/game/mission_play.h`) puts it on the screen, with
  `MissionControls`, `MissionWords` and `MissionSounds`, and the menu over it.
- `reluva-tool jedi play` runs one without a window from keys and how
  long each is held; `reluva-tool jedi menus` does it by way of the menus.

## Sources and checks

- **More pictures than frames:** in 500 frames of the Secret Base, drawn once in between, each frame's last picture was
  that without, to the pixel, and the player's way was the same. By the tests: `jedi.unit.extras`.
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

  Blows, shots and explosions were compared with the fights
  ([fighting.md](fighting.md#sources-and-checks)). `jedi.unit.moving` and
  `jedi.unit.missions` try each on a level of their own.
  - The joystick, in three levels: 12 random walks of 5,808 frames, with it held all ways and keys pressed as
    well, and the enemies there.
- **Not compared:** the mouse's steps, how a joystick's buttons are timed, and how loud sounds are, in the running
  original. They're from its code.

## Open questions

- How many steps DOS's mouse driver made of a hand's move at each sensitivity:
  [UNCONFIRMED.md](../UNCONFIRMED.md#inferred).
