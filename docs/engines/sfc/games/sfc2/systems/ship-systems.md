# Star Trek: Starfleet Command II: a ship's systems in a battle

> **Status:** partial · **Code:** none yet; `src/engines/sfc/formats/ship_list.h` reads the numbers they're made from · **Checked against:** English retail 1.0, hosted in Reluva's x86 emulator, a campaign battle; 2.0.3.6's program read for how it differs · **Confidence:** from the code, with the counts and the display seen in play

## Overview

A ship's systems are made from its row in `shiplist.txt` when a battle
starts ([shiplist.md](../formats/shiplist.md#in-a-battle)): each a count
of boxes. This page says how they are kept, how damage reaches them
through the shields and the damage chart, how they make power, and how
the battle's display shows the shields. Repair isn't traced yet.

## How it works

### Boxes and slots

- **Units.** A system holds its boxes as 128 to a box; a point of
  damage is 64 of those units on the way into the shields (0x43b76a
  shifts it left 6), so a shield facing of half the file's number of
  boxes stops the file's number of points *(from the code)*.
- **Slots.** The systems' object (vtable 0x722030 in 1.0) files each
  system it makes at +0x584 + 4 × a slot number, given with the system
  (0x442fa7, 0x443752); the damage chart names systems by these slots
  *(from the code)*. Those the builder (0x40943f) gives:

  | Slot | System |
  |---|---|
  | 0 | Bridge group |
  | 5 | Sensor group: Sensors, Scanners, Special Sensors |
  | 8 | Hull group: forward, center, aft |
  | 12 | ExcessDamage |
  | 13 | Transporters |
  | 14 | Tractor group |
  | 16 | ShuttleBay |
  | 18 | Engine group: left, right and center warp, impulse, APR |
  | 24 | Battery |
  | 25 | Lab |
  | 26 | Barracks |
  | 27 | Cargo |
  | 28 | Shield group, the six facings |
  | 35, 36 | ADD_6, ADD_12 |
  | 38 | Armor |
  | 39 | Cloak |
  | 40 | Damage control group: DamageControl, InternalRepair |
  | 43 | Officer group |
  | 51 | Probes |
  | 52-76 | Weapon mounts 1-25 (0x409a02 to 0x409a90) |

### Damage

A hit reaches the ship's damage method (vtable +0x5c, 0x415e45), which
passes it to the systems' object (+0x23c, 0x44585d) with the direction
it came from, the points and a type *(from the code)*:

1. **The facing.** The direction picks one of six facings (0x44cff2),
   1 fore round to 6 left-fore; a hit on all six at once (mask 0x3f) is
   split evenly among them.
2. **The shields** (slot 28, 0x43b76a) take it in 64ths of a box: first
   the reinforcement pool (+0x74), then the facing's shield if it is up
   and working; what's left comes back as whole points.
3. **Armor** (slot 38) takes what's left next, a point a call
   *(from the code)*.
4. **The damage chart**, a point at a time. Two six-sided dice from the
   battle's random numbers (0x86a794) choose a row, 2-12; the row's
   column, kept for each row, chooses a system. If that system has a box
   left, it loses one; if not, the column moves on and the next is
   tried. Past the thirteenth column the point goes to 0x4472aa, not
   traced *(from the code)*.

Points that pass the shields are kept at +0x9a8. Hits of types 5 to 7
first roll a single die, and on a 1 take a special result instead: a
random heavy-weapon mount on a 10, others for 2, 3, 11 and 12 not
traced (0x445dc2) *(from the code)*.

### The damage chart

At 0x7b2394 in 1.0: 11 rows of 13 entries, each the system's code in
the low seven bits and a flag in 0x80 *(from the code)*. Each row's
place is kept in 11 bytes at 0x869db8 and set back to the first column
when the time (0x86a7e8) passes the ship's +0x948, so a volley walks
down a row and the next one starts it again *(from the code)*. A flagged
entry (bold below) is passed over once it has been hit, so takes one
box a volley, where an unflagged one is hit again by the next point on
that row *(inferred)*.

| Roll | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 2 | **Bridge** | **Bridge** | **Sensor** | **Dam con** | **C hull** | L warp | Transp | Tractor | Shuttle | Lab | F hull | R warp | Excess |
| 3 | **Heavy A** | **Phaser** | Impulse | L warp | R warp | C hull | Shuttle | **Dam con** | C warp | Lab | Battery | Phaser | Excess |
| 4 | **Phaser** | **Transp** | R warp | Impulse | F hull | C hull | L warp | APR | Lab | Transp | Probe | C warp | Excess |
| 5 | **R warp** | C hull | Cargo | Battery | Shuttle | **Heavy B** | L warp | Impulse | R warp | Tractor | Probe | Weapon | Excess |
| 6 | F hull | Impulse | Lab | L warp | **Sensor** | Tractor | Shuttle | R warp | Phaser | Transp | Battery | Weapon | Excess |
| 7 | Cargo | F hull | Battery | C warp | Shuttle | APR | Lab | Phaser | Warp | Probe | C hull | Weapon | Excess |
| 8 | C hull | APR | Shuttle | R warp | **Scanner** | Tractor | Lab | L warp | Phaser | Transp | Battery | Weapon | Excess |
| 9 | **L warp** | F hull | Cargo | Battery | Lab | **Heavy A** | R warp | Impulse | L warp | Tractor | Probe | Weapon | Excess |
| 10 | **Phaser** | **Tractor** | L warp | Impulse | C hull | F hull | R warp | APR | Lab | Transp | Probe | C warp | Excess |
| 11 | **Heavy B** | **Phaser** | Impulse | R warp | L warp | F hull | Tractor | **Dam con** | C warp | Lab | Battery | Phaser | Excess |
| 12 | **Bridge** | **Bridge** | **Scanner** | **Probe** | **F hull** | R warp | Transp | Shuttle | Tractor | Lab | C hull | L warp | Excess |

What each code hits, by the code that applies it (0x4463f3)
*(from the code)*:

| Code | In the table | Hits |
|---|---|---|
| 0-76 but 12 | Transp (13), Shuttle (16), Battery (24), Lab (25), Cargo (27), Probe (51) | The system in that slot, if it has a box |
| 12 | Excess | Cargo while it has a box; then ExcessDamage, and four more of its boxes when 0x414539 gives under 10; never when the ship's +0x6b8 object gives 21 or 23 at +0x870, the hull types Planet and Star *(inferred)* |
| 77 | Weapon | Rolls 2d6 again: 4-6 as Heavy B, 8-10 as Heavy A, else as Phaser |
| 78 | Heavy A | The first of mounts 1-10, from a random one, whose weapon passes its +0x7c test |
| 79 | Heavy B | The same, by its +0x78 test |
| 80 | Warp | A warp engine, chosen by the hit's side |
| 81 | Phaser | One of mounts 11-25, from a random one |
| 82 | F hull | Forward hull, else aft hull, else Barracks |
| 83 | A hull | Aft hull, else Barracks (not in the table) |
| 84 | C hull | Center hull, else as 83 |
| 85, 86, 87 | L, R, C warp | That warp engine |
| 88, 89 | APR, Impulse | That engine |
| 90, 91, 92, 98 | Bridge | The bridge group's bridge (+0xfc) |
| 93, 94, 95 | Sensor, Scanner | Sensors, Scanners, Special Sensors (95 not in the table) |
| 96, 97 | Dam con | DamageControl, InternalRepair (97 not in the table) |
| 99 | Tractor | The tractor group |

What sets Heavy A's weapons apart from Heavy B's isn't traced: the
board game's chart, which this one follows in shape, has a torpedo and a
drone column *(guessed)*.

### Power

The display's POWER is a point for each engine box: an F-FF's 15 is
its two warp engines of 6 and impulse of 3, with no APR. SYSTEMS showed
7.0 at speed 0 with the shields up *(confirmed)*. How the Battery
stores it, and what each system draws, aren't traced.

### The shields on the display

The ship display draws each facing as a gauge of seven dots, not a dot
a box: an F-FF, 9 boxes a facing, showed seven on every facing with its
shields up, as did an F-DER of 10, 9 and 8; a damaged facing's dots
were darker *(confirmed)*. That the dots show the facing's strength
against its most is *(inferred)*.

### In 2.0.3.6

2.0.3.6 adds ADD6, ADD12 and ADD30 to its weapons (38-40 at 0x825998),
so the system numbers after them move up 3 (the shield group is 0x29 at
0x40a46e, Cloak 0x30); and it no longer makes the ADD_6 and ADD_12
systems, so Armor stays 0x34 and Barracks 0x3a. The ADD_6 and ADD_12
columns are still read into the record (+0x570, +0x574; 0x407610,
0x40761d), but nothing makes a system of them: a ship's ADD racks come
only from its mounts *(from the code)*. 127 of the 128 ships in its file
with an ADD_12 number also mount ADD weapons *(confirmed)*.

## In Reluva

Not yet: `ShipList` reads the numbers, and nothing yet makes systems of
them or plays a battle.

## Sources and checks

- **Where the facts come from:** 1.0's `StarFleet2.exe`: the builder
  (0x40943f) and the systems' object's methods (vtable 0x722030); the
  damage path from the ship's damage method (0x415e45) through the
  shields (0x43b76a) to the chart (0x7b2394) and the code applying its
  entries (0x4463f3). 2.0.3.6's program for the ADD systems. The board
  game's published chart only as a guide to what Heavy A and Heavy B
  might be, marked *(guessed)*.
- **How it was checked:** 1.0 hosted, `-fixed-clock`, from a campaign
  save to its first battle and some fire: the damage method watched (77
  hits of 1 to 9 points, mostly type 0, 29 passing the shields; armor
  never reached, as neither ship had any), the display's POWER and
  SYSTEMS read, and the shield dots counted in screenshots.

## Open questions

- Repair: how DamageControl and InternalRepair restore boxes, and how
  fast.
- What happens to a point past the chart's last column (0x4472aa), and
  the special results of types 5 to 7.
- What tests +0x78 and +0x7c ask of a weapon, which tell Heavy A from
  Heavy B.
- How power is shared among the systems, and what the Battery holds.
