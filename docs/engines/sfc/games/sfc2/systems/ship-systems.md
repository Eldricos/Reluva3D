# Star Trek: Starfleet Command II: a ship's systems in a battle

> **Status:** partial · **Code:** none yet; `src/engines/sfc/formats/ship_list.h` reads the numbers they're made from · **Checked against:** English retail 1.0, hosted in Reluva's x86 emulator, a campaign battle; 2.0.3.6's program read for how it differs · **Confidence:** from the code, with the counts and the display seen in play

## Overview

A ship's systems are made from its row in `shiplist.txt` when a battle
starts ([shiplist.md](../formats/shiplist.md#in-a-battle)): each a count
of boxes. This page says how they are kept, how damage reaches them
through the shields and the damage chart, how they are repaired, how
they make and store power, and how the battle's display shows the
shields.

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
   tried. A point that runs past the thirteenth column is lost: the call
   there (0x4472aa) only writes a line to a debug log, when one is open
   (0x869e2d). Once ExcessDamage has no box left, the rest of the hit's
   points are dropped (0x4461a6) *(from the code)*.

Points that pass the shields are kept at +0x9a8.

**Hits of types 5 to 7** never use the chart: the test meant to send
some of them there (0x445c9a) lets none through. Each point rolls a die
instead (0x445c59) *(from the code)*:

| Die | Hits |
|---|---|
| 1 | Rolls 2d6: 2 or 12 the bridge, 3 Scanners, 11 Sensors; 4 a HvyWpn mount and 7 a Phaser mount, either only one that can bear on the hit's direction (the weapon's +0x1ec); 10 a Drone mount; 5, 6, 8 and 9 nothing |
| 2 | Rolls again: 1 Impulse, 2 APR, 3 or 4 a warp engine (by the hit's side, else the center), 5 or 6 nothing |
| 3-6 | Nothing |

**What the types are** isn't settled. In the battle watched every hit
was type 0 but five of type 8. Besides types 5 to 7 above: 6 and 7
don't change how the two sides stand to each other, as the others do
(0x415ec3); 8 and 10 first ask whether the ship is cloaked and, if so,
call its cloak (0x415e7a); a seeking weapon launched as type 5 is made
type 0 (0x41cc62); and one sender, on a world object, deals 10,001
points as type 12 (0x412bb6) *(from the code)*.

### The damage chart

At 0x7b2394 in 1.0: 11 rows of 13 entries, each the system's code in
the low seven bits and a flag in 0x80 *(from the code)*. Each row's
place is kept in 11 words at 0x869db8, shared by every ship, and set back to the first column
when the time (0x86a7e8) passes the ship's +0x948, so a volley walks
down a row and the next one starts it again. After a hit, a flagged
entry (bold below) moves the row on, so it takes one box a volley; an
unflagged one keeps the row's place, so the next point on that row
hits it again (0x4461b1) *(from the code)*.

| Roll | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 2 | **Bridge** | **Bridge** | **Sensor** | **Dam con** | **C hull** | L warp | Transp | Tractor | Shuttle | Lab | F hull | R warp | Excess |
| 3 | **Drone** | **Phaser** | Impulse | L warp | R warp | C hull | Shuttle | **Dam con** | C warp | Lab | Battery | Phaser | Excess |
| 4 | **Phaser** | **Transp** | R warp | Impulse | F hull | C hull | L warp | APR | Lab | Transp | Probe | C warp | Excess |
| 5 | **R warp** | C hull | Cargo | Battery | Shuttle | **HvyWpn** | L warp | Impulse | R warp | Tractor | Probe | Weapon | Excess |
| 6 | F hull | Impulse | Lab | L warp | **Sensor** | Tractor | Shuttle | R warp | Phaser | Transp | Battery | Weapon | Excess |
| 7 | Cargo | F hull | Battery | C warp | Shuttle | APR | Lab | Phaser | Warp | Probe | C hull | Weapon | Excess |
| 8 | C hull | APR | Shuttle | R warp | **Scanner** | Tractor | Lab | L warp | Phaser | Transp | Battery | Weapon | Excess |
| 9 | **L warp** | F hull | Cargo | Battery | Lab | **Drone** | R warp | Impulse | L warp | Tractor | Probe | Weapon | Excess |
| 10 | **Phaser** | **Tractor** | L warp | Impulse | C hull | F hull | R warp | APR | Lab | Transp | Probe | C warp | Excess |
| 11 | **HvyWpn** | **Phaser** | Impulse | R warp | L warp | F hull | Tractor | **Dam con** | C warp | Lab | Battery | Phaser | Excess |
| 12 | **Bridge** | **Bridge** | **Scanner** | **Probe** | **F hull** | R warp | Transp | Shuttle | Tractor | Lab | C hull | L warp | Excess |

Codes from 77 on have names in the program, which its damage log
writes (0x4472aa, a switch on the code, table at 0x447506); the table's
headings are short forms of them, "C hull" for `kCenterHull_ForDamageOnly`
and so on. Below 77 a code is a system's slot, named the same way
(`kTransporterHardPoint` for 13). What each code hits, by the code that
applies it (0x4463f3) *(from the code)*:

| Code | In the table | Hits |
|---|---|---|
| 0-76 but 12 | Transp (13), Shuttle (16), Battery (24), Lab (25), Cargo (27), Probe (51) | The system in that slot, if it has a box |
| 12 | Excess | Cargo while it has a box; then ExcessDamage, and four more of its boxes when 0x414539 gives under 10; never when the ship's +0x6b8 object gives 21 or 23 at +0x870, the hull types Planet and Star *(inferred)* |
| 77 | Weapon (`kAnyWeapon`) | Rolls 2d6 again: 4-6 as HvyWpn, 8-10 as Drone, else as Phaser |
| 78 | Drone | The first of mounts 1-10, from a random one, whose weapon passes its +0x7c test |
| 79 | HvyWpn | The same, by its +0x78 test |
| 80 | Warp (`kAnyWarp`) | A warp engine, chosen by the hit's side |
| 81 | Phaser | One of mounts 11-25, from a random one |
| 82 | F hull | Forward hull, else center hull, else Barracks |
| 83 | C hull (not in the table) | Center hull, else Barracks |
| 84 | A hull (not in the table) | Aft hull, else as 83 |
| 85, 86, 87 | L, R, C warp | That warp engine |
| 88, 89 | APR, Impulse | That engine |
| 90, 91, 92, 98 | Bridge, flag bridge, emergency bridge, auxiliary control (`kAuxilliaryControl`) | All the same in 1.0: the bridge group's bridge (+0xfc) |
| 93, 94 | Sensor, Scanner | Sensors, Scanners |
| 95 | (no name; not in the table) | Special Sensors |
| 96 | Dam con | DamageControl |
| 97 | (no name; not in the table) | InternalRepair |
| 99 | Tractor | The tractor group |

So the hull group keeps its members as forward (+0x58), aft (+0x5c),
center (+0x60), taking the names as right *(inferred)*; and since 83
and 84 are never in the table, the chart's hull hits (82) take forward
hull, then center.

The weapon's two tests read its number in the weapons list (+0xc, set
by +0x2c at 0x504c20) *(from the code)*: Drone's (+0x7c, 0x44c7ca)
passes the drone racks (DroA to DroVI, 21-30), the Hellbore (9) and the
ESG (17); HvyWpn's (+0x78, 0x44c7ae) passes every other weapon from 0 to
20, the Shuttles and Fighters among them. Phaser mounts are 11-25
whatever they hold.

The ESG's mount is a `tESG2` (vtable 0x72b330) *(from the code)*. Its
sphere's radius, 0 to 3, is kept in the low three bits of its byte
+0x100: bit 0 for radius 0, bit 1 for 1, bit 2 for 2, and none for 3.
The vtable's +0x244 (0x4caab6) sets it, and +0x23c (0x4caa93) reads it.
The ESG panel's RADIUS buttons call +0x244 on each ESG mount, calling
+0xf0 first when +0xf8 doesn't return 1 (0x486702). +0xf8 (0x431595)
returns the mount's byte +0x45, its being online: after the panel's
OFFLINE switch it read 0, after a RADIUS button 1 again, and an ESG
offline was left charged through the pilot's Z volleys *(confirmed)*.
The mount also streams `fNumberofBanks` (+0x4c4), `fCurrentBank`
(+0x4c8), `fBankUsedthisTimeSlice` (+0x4c0), and a `fRecoverTimer` and
`fESGDurationTimer` for each bank (from +0x480 and +0x490, 0x4ca4f9).
The ship's systems keep `fDesiredESGRate` at +0x704, after
`fDesiredPhaserRate` (+0x6d8). What the rate does wasn't traced.

### Repair

Each system that can be repaired keeps its health as 128 a box (+0x10,
its most at +0x14) and its repair fields, by the names the game's own
serializer gives them (0x4382f0) *(from the code)*:

| Offset | Name | What |
|---|---|---|
| +0x58 | `fSubSystemToRepairID` | In a group, the member being repaired |
| +0x5c | `fRepairMode` | Nonzero while it is being repaired (bit 0x10 alone doesn't count, 0x4316d6) |
| +0x60 | `fExcessRepair` | Repair points given and not yet spent |
| +0x6c | `fStandardRepairCostPerBox` | Points a box costs |
| +0x70 | `fStandardRepairCostPerHealth` | The same for a 128th of a box |
| +0x74 | `fRepairToThisHealth` | How far repair goes |
| +0x78 | `fHowImportantAmIToRepair` | Its weight when a group chooses |

- **Spending points** (+0x15c, 0x437f6f): points given add to
  `fExcessRepair`; while it holds a 128th's cost and the health is short
  of `fRepairToThisHealth`, a 128th is restored. A group passes them to
  the member it is repairing, chosen at random, weighted by its missing
  health times `fHowImportantAmIToRepair` (0x437e9b) *(from the code)*.
- **What a box costs**, seen: a shield 1, APR 4, impulse 5, warp 10,
  phasers 3 or 4. The weights seen: warp 2, phasers 12 or 30, the others
  1 *(confirmed)*.
- **Damage control** works each tick (vtable +0x98, 0x433bb0):
  - **Shields:** a damaged facing is put under repair by itself (mode 4)
    and given 0.5 points a second (0x433abd), so a box in 2 seconds. It
    is 0.75 when the Lab (slot 25) reports 4 or more (+0x24), and 0.5
    more when the science officer is at level 5 (+0x188)
    *(from the code)*; 0.5 seen *(confirmed)*.
  - **Engines** under repair are given 3.2 points a second: a warp box
    in about 3 seconds, impulse 1.6, APR 1.25 *(confirmed)*. For 3
    seconds after an emergency repair, the first of them gets 32 a
    second instead (0x433d2c) *(from the code)*. If no engine
    is under repair and one is damaged, it chooses one (0x433de6).
- **The officers** are kept in their group (slot 43) as engineering
  (+0x58), science (+0x5c), security (+0x60), weapons (+0x64), helm
  (+0x68), communications (+0x6c) and the captain (+0x70), by the classes the
  group makes (0x435170) *(from the code)*. The group passes each tick
  to each of them (0x4354d2).
- **The engineering officer** repairs one system at a time, the next on
  its list (+0x100, the list from +0x104), at a rate set as it starts
  (0x4361f7) *(from the code)*:
  - the number for DamageControl's boxes (0x433a37): 0 or 1 box give 0,
    then 1, 2, 3, 4, 4, 5, 6, 7, 8, 9 for 2 to 11, and 10 for 12 or more;
  - times its level's factor (+0x80): 0.5 at level 1, 1.875 at 4, 1.5
    at 5, and 1 otherwise.

  Each repair it starts uses one of its charges (+0xb0); the first time,
  it is given the same DamageControl number as charges, at most 8
  (0x436077). A phaser bank was seen repaired at 1 and at 3 points a
  second *(confirmed)*; that these are the numbers for 2 and 4 boxes at a
  factor of 1 is *(inferred)*.
- **Emergency repair:** the Engineering panel's command (0x47f3e5) uses
  one of the engineering officer's charges (0x417667) and starts damage
  control's 3 seconds of 32 points a second on an engine
  *(from the code)*.
- **InternalRepair** is made, and the chart can hit it (code 97, which
  the chart never names), but no code in 1.0 was found that reads it
  for repair: DamageControl's boxes alone set the rates
  *(from the code)*.

### Power

The display's POWER is a point for each engine box: an F-FF's 15 is
its two warp engines of 6 and impulse of 3, with no APR. SYSTEMS showed
7.0 at speed 0 with the shields up *(confirmed)*.

- **Sharing it** (0x445317, each tick): the systems' object keeps what
  each use wants and gets, by its serializer's names (0x443caf):
  `fPowerUsedForSpeed` (+0x79c), `fDesiredPowerForSpeed` (+0x7c0),
  `fPowerUsedForShields` (+0x7e4), `fDesiredPowerForShields` (+0x808),
  `fExcessPower` (+0x850), `fTotalDesiredPower` (+0x874),
  `fTotalPowerUsed` (+0x898) and `fEnginePowerRatio` (+0x904). It
  shares the power out in five passes, by priority from 1 to 5
  (0x4454f0); what's left over charges the Battery, and what's short is
  drawn from it (0x4455cc) *(from the code)*.
- **Priorities:** five uses each have one, in bytes from +0x9b4, all 5
  at the start (0x44281e). Each pass serves speed if its priority is the
  pass's (and the ship wants speed), then the other requests at that
  priority (a list from +0x4), then the shields if theirs is
  (0x445507, 0x44553a). The Engineering panel sets them (0x47f15d on,
  through vtable +0x270, 0x4475c5), each as 5 less its control's value,
  from controls 0x10062 to 0x10066 *(from the code)*. The panel's
  pictures name five priorities, Engine, Weapons, Shield, Tractor and
  Electronics (`F#A3_EnginePriority_bmp` and on, in `sprites.q3`):
  speed (use 1, control 0x10062) and shields (4, 0x10064) are read as
  such, and the rest, by the same order, are weapons (0), electronics (2)
  and tractors (3) *(inferred)*.
- **The Battery** holds at most a point a box: its boxes are its
  capacity (+0x38), its charge at +0x3c. Charging (0x4317ab) adds up to
  the capacity; drawing (0x431809) gives the asked amount times the
  tick, at most the charge, and nothing while +0xc0 is 0
  *(from the code)*.

### The shields

The shield group (slot 28) holds its six facings at +0x5c to +0x70,
forward first and then round to the right, the order hits pick them
in; each facing is a system of its own (vtable 0x72130c) with its
strength at +0x10 and its most at +0x14, in 128ths of a box like the
others' health (0x480 for an F-FF's nine boxes) *(confirmed)*. Surveyed
through a fight against one raider, the forward facing fell to 0x2e8
and the left-aft to 0x416 while the rest stayed whole, as the raider
was ahead and then astern, and both were back at their most 2,000
frames later.

### The weapons' reach

Each weapon mount (slots 52 to 76) keeps its weapon's number in the
shiplist's weapons list at +0xc: 0 for photons, 33 for Ph-1, 35 for
Ph-3 *(confirmed: an F-FF's two tubes and three phasers, against its
row)*. What a weapon reaches is in the program's tables of range
brackets, as distances (a tenth of them the range shown) *(from the
code)*:

| Weapon | Brackets' table | Last edge | Reach (range) |
|---|---|---|---|
| Ph-1 (33) | 0x7c567c, 11 | 760 | 76 |
| Ph-2 (34) | 0x7c56d8, 8 | 515 | 51.5 |
| Ph-3, Ph-G (35, 36) | 0x7c571c, 6 | 160 | 16 |
| Ph-4 (37) | 0x7c5784, 13 | 1010 | 101 |
| Photons (0) | 0x7c5a10, 7 | 310 fired as they come | 31 |
| Hellbore (9) | 0x7c5564, 7 | 410 | 41 |

The phasers' table is chosen by weapon at 0x4cdae4. The photon tube's
own test (0x4cf31f), on the distance to its target and the way it's
fired (+0x100): as they come, within 310 (50 for a tube whose +0xfc is
12); overloaded (1), within 90; proximity (3), from 90 to 560.

A hellbore is armed by the photon tube's test: what it holds (+0x3c)
reaching what its shot takes (+0x38), 6 seen in a Dragoon's
(`tHellbore` slot 126, 0x4cd0d4, which its readiness test at 0x4ccbd7
asks where the tube's compares the two itself) *(from the code)*.

The hellbore's table is given it by its class's own code (`tHellbore`'s
vtable at 0x72b81c, slot 140: 0x4ccbb2, the 7 edges handed to 0x4c5b65)
*(from the code)*. Its damage by bracket is slot 110 (0x4ccb47): 20,
17, 15, 13, 10, 8, 4 and then 0 (0x7c554c) fired normally; 30, 25, 22,
19 overloaded, within the fourth bracket's edge of 90 (0x7c555c). The
other weapons' tables (0x7c5460, 0x7c5d4c) are used by code of
`tFusionCannon` and `tPPD` *(seen, not traced)*: edges of 250 and 410.

The disruptor's table is handed over as the hellbore's is (0x4c84f9: 9
edges at 0x7c4e78, to 0x4c5b65): 10, 20, 30, 50, 90, 160, 230, 310 and
410. Its range test (0x4c803f) fires an overloaded disruptor (+0x100
1) only within 90 (0x7c4e88), the fifth edge, so range 9 *(from the
code)*. Its other ways compare with a table by the mount's +0xfc
(0x7c4e44), not read.

### Arming disruptors

A disruptor holds what it has at +0x3c against the 2 its shot takes
at +0x38, and 4 overloaded *(confirmed)*. A Mirak battleship's filled
at about 2.1 every 1,000 frames under red alert at its launch speed,
overloaded at about 3.8, and held full till fired. At full speed they
drained, about 1 every 1,000 frames, to empty ([hosting.md](hosting.md),
Desecration as the Mirak) *(confirmed)*. The game's `AllWeaponsOverload`
key, unbound in `bindings.ini`, overloaded all three at once once it
was bound; the weapons panel's OVERLOAD changes only the weapons
selected *(confirmed)*.

### Arming photons

A photon tube fires only once the energy it holds, at +0x3c, has
reached what its shot takes, at +0x38: the tube's readiness test
(0x4cf62b) answers 8, not ready, while it's short (0x4cf64d). Setting
the way it's fired (0x4cf734) puts 4 there for a shot as it comes or a
proximity shot, and 8 for an overload, with 2 or 4 at +0xd8
*(from the code)*. Surveyed on Nor Iron Bars A Cage, an F-BB's five
tubes each held 4 at +0x38; armed, +0x3c stood at 4 until the tube
fired, then fell to 0 and climbed again, about 1.6 every 1,000 frames
in a fight, so some 2,500 frames to arm *(confirmed)*. Two of the
tubes stayed armed from frame 17,000 to 20,000 with the ISC cruisers
astern, out of their arcs.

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

`ShipList` reads the numbers; nothing yet makes systems of them or plays
a battle. The battle reader the pilot uses (`Battle`, in
[battle.md](battle.md)) reads a hosted game's shield facings and its
mounts' weapons as above, and each weapon's reach.

## Sources and checks

- **Where the facts come from:** 1.0's `StarFleet2.exe`: the builder
  (0x40943f) and the systems' object's methods (vtable 0x722030); the
  damage path from the ship's damage method (0x415e45) through the
  shields (0x43b76a) to the chart (0x7b2394) and the code applying its
  entries (0x4463f3); repair from the repairable systems' methods
  (0x437e9b, 0x437f6f) and damage control's tick (0x433bb0); power from
  the sharing code (0x445317) and the Battery's (0x4317ab, 0x431809).
  The fields' names are the game's own, from its serializers; the
  chart codes' names from its damage log (0x4472aa); the officers by
  their classes' names; the priorities by the Engineering panel's
  pictures; the shields' facings and the weapons' range tables from the
  surveys below and the weapons' code (0x4cdae4, 0x4cf31f). 2.0.3.6's
  program for the ADD systems.
- **How it was checked:** 1.0 hosted, `-fixed-clock`, from a campaign
  save to its first battle and some fire: the damage method watched (77
  hits of 1 to 9 points, mostly type 0, 29 passing the shields; armor
  never reached, as neither ship had any), the display's POWER and
  SYSTEMS read, and the shield dots counted in screenshots. A second
  run the same way to frame 20,720 watched repair: 8,792 grants of
  points, each system's cost and weight read as it was repaired, and the
  rates against the tick's length. A third, with the player's systems
  surveyed at four frames, for the facings and mounts.

## Open questions

- What each damage type is, and so when types 5 to 7 apply: only 0 and
  8 were seen, and no table of their names was found.
- The weapon, tractor and electronics priorities' places (0, 2, 3) are
  inferred from the panel's order, not seen.
- Why level 4 gives the engineering officer more than level 5; what the
  levels are called in play.
