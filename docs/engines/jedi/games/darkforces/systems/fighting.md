# Dark Forces: weapons, shots and items

> **Status:** done · **Code:** `src/engines/jedi/world/weapon.cpp`, `shots.cpp`, `blasts.cpp`, `items.cpp`, `gear.cpp` · **Checked against:** the original's own code, frame by frame, with every weapon and through whole missions · **Confidence:** confirmed unless marked

## Overview

What the player fights with: the ten weapons, what flies from them and from the
enemies', explosions, and the items and gear found on the way. Who they fight is in
[enemies.md](enemies.md), what a hit takes from the player in
[moving.md](moving.md#harm), and how it all shows in [display.md](display.md).

Addresses are `DARK.EXE`'s. Lengths are the level's units, speeds units a second,
times seconds unless they're in ticks, of which there are 145 a second.

## How it works

### Chance

All that's left to chance in a mission draws from one row of numbers (`0x8a0ce`), a
shift register of 32 bits with the taps `0xa3000000`, in the order things are done.
A number from 0 to n is the one drawn if it isn't above n, and otherwise n times its
lower 16 bits, over 65,536 (`0x8a0ef`).

### The weapons

At `0x428f0`. *Uses* is of the supply for one shot, *Every* is the ticks between two
while the trigger is held, *Off* how far a shot may go off its way, to each
side, in parts of a turn of 16,384, and *Heard* how far enemies hear it.

| Key | Weapon | Uses | Every | Off | Heard | Its shot |
|---|---|---|---|---|---|---|
| 1 | Fists | | | | | A punch, three side by side |
| 2 | Bryar pistol | 1 energy | 71 | 22 | 45 | A bolt |
| 3 | Stormtrooper rifle | 2 energy | 21 | 86 | 50 | A bolt |
| 4 | Thermal detonators | 1 | | 45 | | |
| 5 | Imperial repeater | 1 power | 30 | 45 | 60 | A bullet |
| | the second way | 3 power | 37 | 45 | 60 | Three at once |
| 6 | Jeron fusion cutter | 1 power | 35 | 45 | 55 | A ball, from its four tubes in turn, to and fro |
| | the second way | 8 power | 68 | 45 | 55 | Four at once, fanned out |
| 8 | Mortar gun | 1 shell | 100 | 45 | 60 | A shell, 18 degrees up |
| 7 | I.M. mines | 1 | | | | Goes off after 3 seconds |
| | the second way | 1 | | | | Lit, from 3 seconds on, by who comes near |
| 9 | Stouker concussion rifle | 4 power | 115 | 0 | 70 | A wave |
| 0 | Assault cannon | 1 plasma | 35 | 45 | 55 | A ball |
| | the second way | 1 missile | 174 | 45 | 55 | A missile |

- **Aiming.** Shots fired the first way, and missiles, go to the nearest
  enemy within 5 degrees to either side of where the player looks, at whatever
  height, among those drawn in the last picture. The mortar, and what's fired several
  at once, go straight ahead.
- **Slow frames** cost nothing: a trigger counts the ticks, and what was due since the
  last frame is fired together, each put as far ahead as it would have gone.
- **A detonator** is thrown as hard as the button was held, from 0.4 to 0.8
  seconds, up to 100 units a second. The first way it goes off by what it strikes;
  the second way it bounces, and goes off after 3 seconds.
- **Changing** puts one down and takes the next up, in 10 steps each. Backspace takes the
  one before, F8 puts it away, F9 and F10 go through those the player has.
- **Empty,** it clicks. If weapons are to be mounted by themselves (Alt+F8), the best
  with something in it follows: assault cannon, fusion cutter, repeater, rifle, pistol,
  concussion rifle, mortar, detonators, or else the fists (`0x42e78`).
- **With a super charge** all goes at twice the pace, and only every other shot is paid
  for. It lasts 45 seconds, blinks four times with `quarter.voc`, and is over.
- **Their light** falls on what's near for as long as they flash
  ([drawing.md](drawing.md#light)).

### Shots

At `0x48794`. The harm is in the health's points; *Loses* is how much of it
goes, how often in ticks, till 1 is left; *Lasts* is in ticks.

| Shot | Harm | Loses | Speed | Lasts | Ends in |
|---|---|---|---|---|---|
| Fists' | 6 | | 230 | At once | Punch |
| Pistol's | 10 | 1 in 14 | 250 | 436 | Spark |
| Rifle's | 10 | 0.8 in 14 | 250 | 582 | Spark |
| Detonator | | | As thrown | 436 | Detonator |
| Repeater's | 10 | 0.3, nearly never | 270 | 582 | Bullet |
| Fusion cutter's | 15 | 0.6 in 29 | 100 | 1,456 | Its flash |
| Mortar's | | | 110 | 582 | Shell |
| Mine | | | | 436 lit | Mine |
| Concussion rifle's | | | 190 | 728 | Wave |
| Assault cannon's | 30 | | 100 | 582 | Its flash |
| Missile | | | 74 | 1,019 | Missile |
| Turret's *(from the code)* | 17 | 1 in 14 | 300 | 436 | Spark |
| Remote's | 1 | | 300 | 436 | Spark |
| Barrel's burst | | | | At once | Barrel |
| Seeking missile *(from the code)* | | | 58, and it turns to the player | 1,456 | Missile |
| Interrogation droid's | 10 | 1 in 14 | 100 | 1,165 | Its flash |
| Boba Fett's *(from the code)* | | | 90 | 1,456 | Fireball |

- **The repeater's bullets** were surely meant to lose their harm like the bolts. The
  program writes the loss, `0x4ccc`, a second time where the ticks between two losses
  go (`0x48c2c`), so none is lost in the time they fly.
- **What falls** (detonators, shells, mines) does so by 120 units a second, each
  second. A detonator keeps 0.45 of its speed off a wall, and 0.89 off a floor.
- **In a sector with a magnetic seal** (flag `0x4`) bolts, bullets and balls bounce,
  three times at most, a little off their way, and may then hit who fired them.
- **A sky takes** what flies into it, and water what falls in it, with a splash.
- **Past the player's ear,** within 15 units, a shot has a sound of its own.
- **What a shot strikes** is the first that its path comes within the radius of, in the
  farthest sector it gets to in the frame, and not in the nearest (`0x4a668`).
- **Mines.** One lit by who comes near does so within 15 units, and goes off a second
  later, with `beep-10.voc`. A level's own land mines (`LOGIC: LAND_MINE`) need the player
  within 20, and take 0.6 seconds. Hurt by 20 or more, a land mine goes off like a
  barrel (`0x3331d`).

### Explosions

At `0x4b890`, from the table at `0x4b7b0`. What's hurt gets the harm and the push in
full in the middle, and the less the farther, nothing at the edge, provided nothing
stands between.

| Explosion | Harm | Push | Reaches | Heard |
|---|---|---|---|---|
| Detonator | 60 | 50 | 30 | 50 |
| Mortar shell | 50 | 35 | 40 | 60 |
| Concussion's wave | 30, all the way | 30 | 25 | 60 |
| Missile | 70 | 70 | 40 | 70 |
| Fireball | 25 | 50 | 40 | 70 |
| Mine | 90 | 80 | 45 | 90 |
| Barrel | 60 | 120 | 40 | 60 |
| The barrel's second, unheard | 40 | 60 | 20 | 60 |
| A probe droid's end | 35 | 30 | 30 | 50 |

Sparks, flashes, punches and splashes harm nobody, and are heard 40 to 50 units
away, a punch 10. An explosion lights mines within 10 units, and tells its sector, and
those within an eighth of its reach, of itself, which opens what a script has it
open ([machinery.md](machinery.md#what-happens)). Of the fusion cutter's
and the cannon's flashes there are five at most.

### Barrels and scenery

A `BARREL` bursts once it has been hurt by 11 (`0x28464`). One set off by
another's explosion is thrown along, and bursts a second time a quarter of a second
later. `SCENERY` breaks at the first point, and leaves its broken picture, which is
as wide as it was (`0x28714`).

### Items

The player takes an item whose box they touch, 1.5 units further than they are wide
(`0x5af40`), one a frame. The screen flashes blue. From the table at `0x30e8a`:

| `LOGIC: ITEM` | Gives | Message |
|---|---|---|
| `RIFLE` | The rifle, 15 energy | 100, 101 with one already |
| `AUTOGUN` | The repeater, 30 power | 103, 104 |
| `MORTAR` | The mortar, 3 shells | 105, 106 |
| `FUSION` | The fusion cutter, 50 power | 107, 108 |
| `CONCUSSION` | The concussion rifle, 100 power | 110, 111 |
| `CANNON` | The assault cannon, 30 plasma | 112, 113 |
| `ENERGY`, `POWER`, `PLASMA` | 15, 10, 20 of it | 200, 201, 202 |
| `DETONATOR`, `DETONATORS` | 1, 5 | 203, 204 |
| `SHELL`, `SHELLS` | 1, 5 | 205, 206 |
| `MINE`, `MINES` | 1, 5 | 207, 208 |
| `MISSILE`, `MISSILES` | 1, 5 | 209, 210 |
| `SHIELD` | 20 of shields | 114 |
| `MEDKIT` | 20 of health | 311 |
| `BATTERY` | Half a battery | 211 |
| `RED`, `YELLOW`, `BLUE` | A key | 300 to 302 |
| `GOGGLES`, `CLEATS`, `MASK` | The gear; half a battery with the first and the last | 303 to 305 |
| `INVINCIBLE` | 45 seconds in which nothing harms | 306 |
| `SUPERCHARGE` | 45 seconds of a super charge | 307 |
| `REVIVE` | All the health and shields | 308 |
| `LIFE` | A life, up to 9 | 310 |
| `PLANS`, `PHRIK`, `NAVA`, `DATATAPE`, `DT_WEAPON`, `PILE` | A goal ([gol.md](../formats/gol.md#behaviour)); the sector called `complete` is told | 400, 401, 402, 406, 405, 312 |

Goals have `complete.voc`; the keys, gear and the four after them
`bonus.voc`; all others `key.voc`. What only fills up is left lying when it's full:
500 energy, 500 power, 400 plasma, 50 detonators, 50 shells, 30 mines, 20 missiles,
200 of shields, 100 of health, one full battery. A weapon the player didn't have is
taken in hand.

### Gear

| Key | What | A full battery lasts |
|---|---|---|
| F2 | Goggles, which show all at full light, in green | 120 seconds |
| F3 | Cleats, against slipping | |
| F4 | Mask, against gas, breathing with `mask1.voc` and `mask2.voc` every 2 seconds | 120 |
| F5 | Headlight ([drawing.md](drawing.md#light)) | 480 |

They use the battery together (`0x2ad50`). When it's empty all go off but the cleats.

## In Reluva

- `Weapon` (`src/engines/jedi/world/weapon.h`) is written as the original's task is: a
  coroutine (`turns.h`) that stops where the original waits, so that what the
  player does in between comes in at the same places.
- `Shots`, `Blasts` and `Items` have the tables above, `Gear` what's worn, and
  `Dice` (`dice.h`) the chance. `Belongings` is what an agent carries on
  ([darkpilo-cfg.md](../formats/darkpilo-cfg.md#record)).
- `reluva-tool jedi play` has `--armed` for all the weapons, and `--dice <n>` for
  where the chance starts.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given, and the levels.
- **How it was checked:** the original's own code was run in a processor emulator from
  its memory at a mission's start, enemies and all, and Reluva with the same hands,
  the same time and the same chance
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)). After each frame the
  chance, everything the player has, and every object's place, angles, picture and
  size were compared, to the last bit:
  - each weapon, both ways, also with a super charge, empty, and at frames of
    different lengths;
  - the Secret Base won eight times over, at all three difficulties, some 107,000 frames;
  - walks onto land mines, and shots, detonators and punches by them.

  All were the same. `jedi.unit.fighting` tries each on a level of its own.
- **Not compared:** what's heard, beyond which sound starts when; the shots of the
  bosses and turrets, marked above.
