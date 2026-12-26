# Dark Forces: the enemies

> **Status:** partial · **Code:** `src/engines/jedi/world/actor.cpp`, `actors.cpp`, `minds.cpp`, `mousebots.cpp` · **Checked against:** the original's own code, frame by frame, in fights and whole missions · **Confidence:** confirmed unless marked

## Overview

What each enemy is, and how it sees, hunts, shoots, is hurt and dies. A
level's `.o` names each one's logic ([o.md](../formats/o.md#sequences)); all else is
in the program. What they shoot is in [fighting.md](fighting.md#shots).

Addresses are `DARK.EXE`'s. Lengths are the level's units, times ticks, of
which there are 145 a second, and turns are of 16,384 parts.

## How it works

### The kinds

At `0x32450`:

| `LOGIC:` | Health | Speed | Fights with | Leaves |
|---|---|---|---|---|
| `I_OFFICER` | 9 | 7 | Pistol | Energy |
| `I_OFFICERR`, `Y`, `B` | 9 | 7 | Pistol | The red, yellow or blue key |
| `I_OFFICER1` to `9` | 9 | 7 | Pistol | A code card |
| `TROOP`, `STORM1` | 18 | 8 | Rifle | A rifle |
| `COMMANDO` | 27 | 9 | Rifle | A rifle |
| `G_GUARD` | 90 | 12 | An axe: 40, within 13 | |
| `REE_YEES` | 36 | 13 | Claws: 15, within 10; detonators from 30 to 100 | Detonators |
| `REE_YEES2` | 36 | 13 | Claws alone | |
| `BOSSK` | 45 | 9 | Concussion rifle, from 10 to 100 | One |
| `INT_DROID` | 45 | 6 | A needle: 5, within 30; else a ball | Power |
| `PROBE_DROID` | 45 | 6 | The rifle's bolts | Power; it explodes |
| `REMOTE` | 9 | 15 | Bolts of 1, to 50 | |
| `SEWER1` | 36 | 18 | Its mouth: 20, within 13 | |
| `MOUSEBOT` | 10 | 22 | Nothing | A battery |

A bolt is fired from up to 160 units, but for those with other numbers here. An
enemy's shot does half its harm to another enemy. Axe, claws, needle and mouth pass the
player's shields by.

### Asleep and awake

All are asleep at first. Every 72 ticks one looks for the player (`0x3353c`), and
wakes if it sees them within 20 units, or farther if they are before it: within 105 degrees
to each side for those that walk, and half a turn, which leaves nothing out, for
droids and what lives in the sewers. It tells all others within 150 units that can hear it.

A noise wakes them too: a weapon's, an explosion's
([fighting.md](fighting.md#the-weapons)), within its reach, wherever it gets to
through openings of at least half a unit (`0x5c8f8`). Five minutes after one last saw
the player it falls asleep again.

The first to wake calls out, and nobody else does for 2 seconds. Officers have four
calls and stormtroopers eight, which take turns.

### Seeing

At `0x334ac`. How far the player seems is how far they are, and:

- twice that for one who is crouching, less than 3 high;
- and up to 248 more for the dark: 8 for each of the sector's light levels below 31,
  where above 22 counts as 31; none with the headlight on.

At 256 or more they aren't seen, and from 200 on it's by chance. Then nothing may
be in the way from its eyes to the player's head or feet.

### Its parts

An enemy has up to six parts, each with its own turn to come (`0x25ff2`). Those
taken on later go first, and one that's busy keeps the rest waiting:

| Part | What it does |
|---|---|
| Being hurt (`0x27b60`) | Flinches, is thrown back, and dies |
| Attacking (`0x27144`) | Rests, looks, hits or shoots, and rests again |
| Hunting (`0x26aa0`) | Goes to 3 units from the player |
| Turning about (`0x26de4`) | The remote's: any way, every 2 seconds or less |
| Climbing (`0x26f08`) | A flier's: to somewhere from 1.5 under the player's eyes to 3.5 over them |

**Attacking.** It rests by chance up to a time of its own, 218 ticks at first and 291
after a shot, then looks. If it sees the player, no steeper than 50 degrees up or
down and in its reach, it faces them and shoots once its picture has come to it. The
shot goes to a unit under the player's eyes, each part of its speed off by up to 30 units
a second. That gets less by 2 a second as it goes on shooting, down to 9, so
one who has fought for long hits more often.

**Hunting.** It goes to a place near the player, a little to a side by chance, for a
time, and then chooses again. Out of sight, it knows where they really are for another
moment, and after that goes to where it last saw them. When a wall or another
stops it, it turns along that, one way or the other by chance.

**Being hurt.** Whoever is hurt stops, but for the Gamorrean guard and the droids, and
is thrown by twice the shot's push, or four times if it dies of it. By an explosion it's half
the push, and all of it. What it leaves drops 2 units aside, and is lost in water, as the body is.

### Moving

At `0x288c0`, `0x28bd8` and `0x28d2c`. They step up 3.5 and down 4 at most, and
fall if pushed. Fliers go down as far as 200. What throws them goes down
at each tick by a part. They stop at each other, and at the player.

### In the sewers

A `SEWER1` is unseen under water till the player comes near (`0x277ec`). It comes up,
bites if they are within 13, and dives again. Awake it hunts under water, at 18.

### Mouse droids

At `0x3a6e4`. One that sees the player within 25 units, or before it, dashes about for as
long as it does and 5 seconds more: any way by chance, and back when it runs into
something. It has `eeek-1.voc` to `eeek-3.voc`, and leaves a battery with its wreck
(`0x3afe8`).

### Ships and other paths

An object with `LOGIC: KEY` goes by its path ([vue.md](../formats/vue.md#behaviour)).

## In Reluva

- `Actors` (`src/engines/jedi/world/actors.h`) makes an `Actor` of each enemy, with the
  parts in `minds.h`; `Drive` (`actor.h`) moves it. `Mousebots` and `Flights` are
  the two kinds that have a way of their own.
- `Stage` (`stage.h`) is what they share: the scene, the clock, the chance, and
  who is told what.
- The generators of enemies, the bosses and the turrets aren't in it
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given, and the levels.
- **How it was checked:** as the weapons were
  ([fighting.md](fighting.md#sources-and-checks)), every object after each frame, the
  chance too:
  - 151 fights in the Secret Base from random places, 51 on easy and 100 on hard, and the
    missions won there;
  - fights beside a kind of enemy in the levels that have it: Ree-Yees 15,
    interrogation droids 7, probe droids 9, remotes 13, stormtroopers and commandos 40, Bossk 3.

  All were the same, but for one frame of a `SEWER1`'s angle.
  `jedi.unit.fighting` has all but the sewers' come for the player on a level of its own.
- **Not compared:** levels whose fights need an enemy that isn't in it yet, where the
  chance goes another way.

## Open questions

- **The sewer creature's angle:** in one fight it faced another way for a
  single frame. What the original turns it by there isn't known.
- **The other logics** (`KELL`, `BOBA_FETT`, `D_TROOP1` to `3`, `WELDER`, `TURRET` and
  `GENERATOR`): phase 9 of [PLAN.md](../PLAN.md#phases).
