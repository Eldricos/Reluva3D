# Dark Forces: the enemies

> **Status:** done · **Code:** `src/engines/jedi/world/actors.cpp`, `actor.cpp`, `minds.cpp`, `loners.cpp`, and a file for each of the bosses and machines · **Checked against:** the original's own code, frame by frame, in fights and whole missions · **Confidence:** confirmed unless marked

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
| `KELL` | 180 | 9 to 24 | Its bite, within 20, and its leap | |
| `D_TROOP1` | 180 | 30 | A sword, within 15 | |
| `D_TROOP2` | 350 | 15, flying 60 | Plasma and missiles | Plasma and missiles |
| `D_TROOP3` | 750 | 25, flying 70 | Plasma and seeking missiles | |
| `BOBA_FETT` | 200 | As he flies | Fireballs | |
| `TURRET` | 60 | Fixed | Bolts of 17, to 140 | |
| `WELDER` | 130 | Fixed | Its spark, within 35 | |

The mouse droids and those after them have a way of their own each, from
[Mouse droids](#mouse-droids) on. Bite, leap, sword and spark all do 20 of harm, past
the player's shields (`0x2ecf0`).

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

### The bosses

These, the Dark Troopers among them, look for the player every 145 ticks while asleep, and see them
through any dark, if nothing is in the way. Once they've lost them, they go to where they last saw
them, or near it, for some 30 seconds, and then about where the player really is, for longer at a
time whenever something stops them.

One whose object has `BOSS:` sets the sector called `boss` going as it dies, or `mohc` for a
`D_TROOP3` (`0x2693c`). That's how the levels open the way on, or end.

**Kell dragons** (`0x38cfc`) come for the player at one of four paces: 9, 12, 16 or 24. It's the faster the
farther the player is (from 25, 45 and 60), the angrier it is and the less health it has left. Each hit makes
it angrier by 20, and each explosion by 40, up to 100. Within 20 it bites, and 3 times in 10 backs off for
half a second. From 55, on nearly the same height, it may leap to where the player is, and does harm if
they're still within 20 as it lands. One hit in 5 makes it flinch.

**The first Dark Troopers** (`D_TROOP1`, `0x3be2c`) run at the player and strike with the sword within 15, then go
around them and strike again, or change sides. 7 times in 10 one throws a shot back with
its arm, unless it's an explosion. It goes off at a right angle to the way the shot had, not
to where it came from. A thermal detonator does half its harm.

**The second and third** (`D_TROOP2`, `0x3d804`, and `D_TROOP3`, `0x3f5b4`) come on foot, or 4 times in 10 through
the air, with `rocket-1.voc`. Within 100 units of the player and facing them, one chooses: 4 times in 10 a
missile at the player's eyes, or six seeking ones from the third, spread 10, 30 and 50 degrees to
each side; and else up to 21 shots of plasma, a fifth of a second apart, aimed ahead of the
player's steps. Then it goes around them. One hit in 10 makes it flinch. The second leaves plasma
and missiles, but not in water.

**Boba Fett** (`0x37dd8`) flies all the time. His jet pushes him by up to 220 units a second, each
second, against a fall of 150, and he tilts to go along (`0x25988`, `0x2583c`). In a fight he does one of three
things for a time: goes straight at the player for 5 seconds, stays above them for 10, or
goes around them for 15 and turns back every 2. How high changes by chance, but at most 25 units over the player's
feet. He shoots every 2 seconds at most, ahead of the player's steps, and within 25
units four times a second.

### Turrets and welding arms

**Turrets** (`0x33fc4`) notice the player as others do, to every side, and shoot from up to 140 units, each
part of the shot's speed off by up to 5. They turn to every side, but only 40 degrees up or down. After 3 seconds
without the player they go back to how they were put. One with less than 8 health left turns about
and shoots till it's destroyed. A turret is a model: one that were a picture couldn't tilt, and wouldn't shoot.

**Welding arms** (`0x3b184`) wake with the player within 40. Twice a second at most, the arm turns to
them, and as it gets there it sparks, 19 units from its foot.

### Generators

At `0x338f4` and `0x33c58`. An object with `LOGIC: GENERATOR` and an enemy's logic isn't seen itself, and
makes such enemies, awake, where it stands. Its settings are in [o.md](../formats/o.md#sequences). It waits
`DELAY:` seconds first, and then before each try `INTERVAL:` seconds and up to half as many more by chance. A
try makes one, unless

- as many of its enemies as `MAX_ALIVE:` says are alive;
- the player is nearer than `MIN_DIST:`, or farther than `MAX_DIST:`;
- or could see one 7 units high there.

It's over once it has made as many as `NUM_TERMINATE:` says. With each it takes away one enemy's body,
if there is one the player doesn't see; a boss' stays (`0x33a38`). What it made goes to sleep after `WANDER_TIME:`
seconds and up to half as many more, or 120 and up to 60. `MASTER: OFF` has it wait for the machinery's
`MASTER_ON`, told to its sector.

### Things that drift

An object with `LOGIC: UPDATE` (`0x8ac28`, `0x8ae8c`) turns by `D_PITCH:`, `D_YAW:` and `D_ROLL:` degrees a
second, and is carried by the floor or the water that it's in or on; only a wall stops it. Its `FLAGS:` have 2
for one that falls, and 8, 16 and 32 for each of the three turns.

### Ships and other paths

An object with `LOGIC: KEY` goes by its path ([vue.md](../formats/vue.md#behaviour)).

## In Reluva

- `Actors` (`src/engines/jedi/world/actors.h`) makes an `Actor` of each enemy, with the
  parts in `minds.h`; `Drive` (`actor.h`) moves it.
- `Loners` (`loners.h`) has those with a way of their own, from the mouse droids on. Each is a
  `Loner` (`loner.h`) whose routine is a coroutine, as in the original it's a task that waits in the
  middle of what it does. `Drifters` and `Flights` are the things that drift, and go by paths.
- `Stage` (`stage.h`) is what they share: the scene, the clock, the chance, and
  who is told what.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given, and the levels.
- **How it was checked:** as the weapons were
  ([fighting.md](fighting.md#sources-and-checks)), every object after each frame, the
  chance too:
  - 151 fights in the Secret Base from random places, 51 on easy and 100 on hard, and the
    missions won there;
  - fights beside a kind of enemy in the levels that have it: Ree-Yees 15,
    interrogation droids 7, probe droids 9, remotes 13, stormtroopers and commandos 40, Bossk 3;
  - each boss, each Dark Trooper, turrets and welding arms, fought to their death with a player who
    can't be harmed, and against one who does nothing;
  - generators in the nine levels that have them, 1,500 frames each;
  - random hands from random places in all 14 levels, and the way to each mission's end
    ([TESTING.md](../TESTING.md#against-the-originals-own-code)).

  All were the same, but for one frame of a `SEWER1`'s angle.
  `jedi.unit.fighting` has all but the sewers' come for the player on a level of its own, and
  `jedi.unit.bosses` the bosses, the machines and the generators.
- **Not compared:** how loud Boba Fett's jet is
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)).

## Open questions

- **The sewer creature's angle:** in one fight it faced another way for a
  single frame. What the original turns it by there isn't known.
