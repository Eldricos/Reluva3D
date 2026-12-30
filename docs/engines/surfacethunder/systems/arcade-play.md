# Battleship: Surface Thunder: Arcade's rules of play

> **Status:** partial · **Code:** none: the game's own program plays its missions · **Checked against:** the code, the missions' maps and the object dumps of the runs in [running.md](running.md) · **Confidence:** from the code unless marked

## Overview

What the program does with shots, crates, rafts, sinkings and the
results screen in Arcade's missions, read in its code to answer the
questions the missions' runs left ([running.md](running.md)). The
places are (x, z); speeds are units an hour of game clock, which
moves 33 ms a frame in the run command's fixed mode.

## How it works

### Objects' classes and flags

An object's class (+0x18) is the first number of its map's kind 5
record ([gmb.md](../formats/gmb.md)): ships take it from their
template's +0x20 (0x43d1ed), statics from +0x10 (0x43d499). Its side
(+0x8) is the second number: 1 the player's, 2 the enemy's, 3 hostile
to both (0x4024e0), 100 scenery. The fourth number's flags become the
object's (0x43d173 to 0x43d1a9):

| Kind 5 flag | Becomes | Meaning |
|---|---|---|
| 0x1 | flag 0x4000 | Can't be harmed |
| 0x4 | flag 0x8000 | Flying: shells pass it by, air rockets look only for it |
| 0x8 | byte +0xd4 bit 0x4 | A mission target, which `ANYMSN` counts (0x43d180 ships, 0x43d5e9 statics, the only places that set it) |
| 0x80 | flag 0x2 | Hidden |

### The results screen

The results (0x41b980) add the game clock (0xbb4188) into 0xc6f120
and six counters, 0xc6f0e8 to 0xc6f0fc, into 0xc6f100 onward, and
write each with `%d` into its control: ships 0x1003b, air units
0x1000d, turrets 0x10042, structures 0x1000b, and the life rafts'
"x out of y" 0x1000f (which control is which label is *(inferred)*;
every count checked fits). All of it is zeroed at a mission's start
(0x40b330, 0x40b520: 0xbb4180 to 0xc6f123).

Only side 2 is counted:

| Count | Counted by | What |
|---|---|---|
| Ships | 0x427330 (table 0x427378) | First-table class 0 to 5 |
| Air units | 0x427330; 0x431a1b | First-table class 6, 7, 17, 18; and one for anything an air rocket brings down |
| Structures | 0x427330 | First-table class 13 to 16, 19, 25 |
| Turrets | 0x42ded0 (table 0x42df0c) | Statics class 0 to 6 |
| Structures | 0x42ded0 | Statics class 8, 9, 26, 27, 28 |

- The first table's counts run in 0x427410, which every sinking goes
  through (20 callers: shells, mines, depth charges, collisions, the
  scripts' `SINK` and `GIVEDAMAGE`), whoever did the sinking. Ships made
  during play count too.
- Statics count only when the player's own shot destroys them
  (0x43205c), not by torpedoes or depth charges (0x43206d), and once
  (0x432099). Statics of class 25, `EnemyBase`, `Recharger` and
  `ZeppelinRocket`, are never counted; first-table class 25, such as
  `OilRig`, is.
- An air rocket adds one air unit itself, calls 0x427330, which adds
  another for class 6, 7, 17 or 18, and removes the object
  (0x431a1b to 0x431a67): such an air unit downed by a rocket counts
  twice.
- Rafts delivered (0xc6f0fc) go up one at a port (0x4036ee). The total
  (0xc6f11c) is made as the map loads (0x43d391 to 0x43d401): a life
  raft (class 9) adds 1, class 19 adds 5, a transport (class 5) 2 if
  it is side 2 or not a mission target.
- Each raft delivered adds `RescueValue` (5000) to the score
  (0xbb420c), one every `RescueRate` (250 ms) at a port (0x4036c0).
- The time is the clock in ms when the results are made, written
  `%d:%02d`, or `%d:%02d:%02d` past an hour (0x41b9b3 to 0x41ba5a).
  The clock goes 33 ms a frame with 0xbb4180 bit 0x40, otherwise by
  `GetTickCount` up to 100 ms, and stands still with bit 0x10
  (0x4254a0).

### Crates

A crate's class picks its power-up through the table at 0x47b5e4
(0x425f60). The map's crates are statics from `BShipStatic.gmb`:

| Crate | Template | Class | What it does |
|---|---|---|---|
| `CrateXtraLife` | 123 | 0xb | One more ship (0xbb41fc) |
| `CrateHealth` | 106 | 0xc | Health to the most, armour included (0x4262d3) |
| `CrateArmor` | 107 | 0xd | The most up by `ArmorPower` (10000) for the rest of the mission, twice at most (0x42609f, 0x427bb0) |
| `CrateInvincible` | 108 | 0xe | No damage for `InvincibleUseRate` (10 s) |
| `CrateSpeed` | 109 | 0xf | Top speed up by `SpeedPower` (2500), twice at most (0x4260f5) |
| `CrateTurbo` | 110 | 0x10 | Top speed doubled for `TurboUseRate` (10 s) |
| `CrateRapid` | 111 | 0x11 | Rapid fire, for its use rate |
| `CrateAirRockets` | 112 | 0x12 | Air rockets |
| `CrateDepthCharge` | 113 | 0x13 | Depth charges |
| `CrateFlame` | 114 | 0x14 | The flamethrower |
| `CrateMine` | 115 | 0x15 | Mines |
| `CrateSonar` | 116 | 0x16 | Sonar, for its use rate |
| `CrateSubCall` | 117 | 0x17 | A sub to call |
| `CrateTurret` | 122 | 0x18 | A gun mount (0x426fb0, not followed further) |
| `CrateHalfHealth` | 1030 | 0x1d | Adds `GreenHealthPoints` (3000), up to the most (0x426252) |

- The weapons (rockets, depth charges, flames, mines, sub call) fill
  their slot to full (0x42672c) and are refused while it is full
  (0x426408, 0x42636a). The timed ones (rapid fire, invincibility,
  sonar, turbo) act the moment they are taken, by bits of 0xbb422c
  (0x426511), and go once clock less the time taken passes their use
  rate in seconds (0x425ef0, every frame); taken again they start
  over.
- `CrateHalfHealth`'s 3000 is doubled with 0xbb4340 at 0 and halved at
  2; that setting also scales ships' most (0x43deee), so it is the
  difficulty *(guessed)*. It isn't taken at full health unless the ship
  is burning (0x4261fd). Health, half health and invincibility put out
  a fire (0x426225, 0x426308, 0x426027).
- Things that sink drop crates (0x426aa0): classes 0 to 3, 6, 7, 0x11
  and 0x12 `PowerupShipReleaseCount` (1), 0xd to 0x10
  `PowerupStructureReleaseCount` (2), on one roll under
  `PowerupSpawnPercentage` (30 in 100). A dropped crate (templates 1005
  to 1019, first table) is health 41 in 100, half health 45, invincible
  5, speed 3, turret 3, armour 2, rapid 1 (0x47b590), never rockets,
  and sinks after `PowerupLifeTime` (15000 ms).

How near:

- A map crate is taken (0x425180) when its height and the ship's are
  within 0.1 and one of four points on the ship is within the crate's
  +0xe8 (1.0): the bow, the stern, and two points a quarter of the
  model's length ahead, a quarter of its width to each side
  (0x427740, 0x427680), measured as 0.9604 × the larger difference +
  0.3978 × the smaller (0x43c180). For `Battleship0` those are 2.276
  ahead, 1.317 astern, and 1.14 ahead 0.23 aside. The ship's middle is
  not one of them. A sub, at -0.5, fails the height test.
- A dropped crate is taken when the middles are within its +0xe4, 2.0
  (0x426cc0).
- A raft is taken only by colliding (0x4252a0, then 0x402830): the
  middles within half the two lengths summed (2.81 for the battleship),
  and an end of one inside the other's box (0x424f00). That puts a
  raft's middle within about 1.0 of the battleship's centre line
  *(inferred)*. A sub under water collides with no raft (0x42530c).
  Fifteen can be aboard (0x402889).

### Shots

Each weapon sits on a mount, a model object with +0xbc bit 0x1 of the
weapon's kind (0x437b50), and its mount number gives its arcs (0x430f50,
table 0x431140): 0 and 2 ahead and both sides, 1 and 3 astern and both
sides, 4 and 5 starboard, 6 and 7 port, 8 to 11 ahead. The player's
are from `ShipData.ini` (0x43dd90): large guns on 0 to 3, small on 4 to
7, flames 8 and 9, rockets 10 and 11, depth charges 12, mines 13.
`FrontBackFireRadius` is never read.

- **Guns** aren't aimed (0x432bf0): each shell flies from its mount to a
  point at the weapon's range (`SideFireRadius`, 8) along the heading,
  ±70° or 180° (0x432fdc). Its path is tested in eight steps a frame
  against each target's box, turned to the target's heading (0x431fb0,
  0x4323c0). The same side takes nothing (0x432120). Second-table
  objects are tested only for the player's shots (0x432055).
- What the computer aims: `MAIN FIRE` on a ship leads its target by
  its speed and the shot's flight (0x405ae7), and fires the broadside
  within 10° of the led point (0x405480). Air units, subs and PT boats
  aim at where the target is (0x405b8a); bombs drop within 4.0
  (0x405be5) and fall straight down.
- **Under water** (flags 0x100, 0x200): only torpedoes hit (0x431fff).
  Depth charges sink to `DCBlastDepth` (-1) and then hurt what is under
  water within 2.5 (0x431488, 0x4314c7), (2.5 - distance) × damage ×
  0.4. Map mines pass a sub under water by (0x402b1d). Bombs check no
  depth: they hurt the player's ship within `BombBlastRadius` (4),
  under water or not (0x43136e). Torpedoes and depth charges never hit
  the second table (0x432064 to 0x43207b).
- **Mines** in a map go off for the nearest enemy first-table object
  within their +0xe4 (1.0) (0x404140), not one under water. PT boats
  set them off unharmed (0x404259). A ship's mine weapon (`SEC FIRE`)
  lays one where it is while it has fewer than `MinesPerShip` (32)
  (0x405da7); each lasts `MinesLifeTime` (60000 ms) (0x43098b) and goes
  off inside an enemy ship's box.
- **Air rockets** fly ahead at twice their speed (0x430bb4), burst
  about 3 above where they started (0x431962), and hurt the first flyer
  whose distance less its model's half-length (+0x12c) is under
  `AARocketBlastRadius` (1) (0x4319a2), every 33 ms of
  `AARocketPuffTime`. Nothing but flyers.
- **Flames** reach half their range, 5, within 10° of the bow
  (0x43336a). On a first-table object they start a fire (0x42b1a0),
  `FireDamage` (200) a second (0x430370); on a static they do 200 at
  once (0x432346). A ship holds four fires at once and a static one
  (+0x5c, set by the makers at 0x43dbd9 and 0x43d842); +0x60 counts
  those burning, up as one starts (0x42b273) and down as it ends
  (0x42910a).
- The player has at most `MaxRapidAmount` (2) salvos in the air, 4
  with rapid fire (0x433680).

### Throttle and speed

The throttle's target (+0x1a4) moves by +0x1ac (2000) a frame for Up
(0x438500) and Down (0x438560), Down stopping at -top / 1.75, and the
speed (+0x19c) follows it by the same step (0x423be0). The top
(0x427b70) is +0x1a8 (10000) plus speed crates × 2500, plus +0x1a8
again with the turbo; while the turbo lasts the target is set to the
top every frame (0x4026a0). While the ship sinks the target is set to
0 every frame.

### Sinking and coming back

Once the player's ship has sunk (0x4350a0, every frame), with a ship
left, one comes back (0x4343a0): health to its most, armour not added,
flags to 1, invincibility given (0x434469). The place (0x427e50) is
where it sank if that is free, else rings 2 apart, 36 headings each:
free means no iceberg (class 12) within 4 and no ground there or 20°
either side (0x402f10). Gates, piers and ships aren't tested.

Two objects collide only if neither is under water (0xc8300) or one
is fixed (0x4000000) (0x4252a0), and the contact damage of PT boats,
icebergs and flames goes through the same test (0x424220): a sub under
water is touched only by fixed things, such as ports. A collision
with a gate sends the other object back to where it
started the frame, its throttle zeroed (0x424a2d, 0x427e10); with an
iceberg both are undone (0x424a09). Every moving object is turned off
ground after its move (0x423fe0, 0x423e30), and only flyers are
spared that, under water or not. Ground is where the terrain's two
heights (0x43a4e0, 0x43a370) are above the object's level, [[+0xcc]+4]
made whole: -0.05, so 0, for every ship, the sub among them.

### The sub

The player's sub is made at the shallow depth, flag 0x100 (0x426988),
and has no way to change it: Page Up and Page Down's "Sub Surface" and
"Sub Submerge" in `ultimate.kef` name no action in the program's table
(0x47c8c8), so they are dropped (0x446d93), and only the computer and
`SUBMERGE` dive or surface subs (0x4025f0). Under water its air falls
by `SubAirUseRate` a second, and at none the battleship takes over
(0x4256d0, 0x402770) where the sub is, with its heading and health.
The battleship waits where it was left, never moved (0x424d40 passes
over flag 0x2). Use Power-up does nothing while the player is the sub
(0x4382ba).

## In Reluva

The game's program plays its missions itself; Reluva runs it
([running.md](running.md)).

## Sources and checks

- **Where the facts come from:** the program's code, read
  disassembled; the missions' maps and the templates in `BShipShip.gmb`
  and `BShipStatic.gmb`; the tweaks .ini files; the object dumps left
  by the missions' runs.
- **How it was checked:** the class table at 0x427378 and the rocket's
  double count, the top speed, the kind 5 flag 0x8, the sub's health
  copied to the battleship, and that the program holds no "Sub
  Surface", read a second time. The counts were held against the
  results of the third, fourth, fourteenth, sixteenth and twentieth
  missions' runs. The shells' geometry was worked out from the code's
  numbers, not run.

## Open questions

- Whether a flame on a ship 5 ahead does burn it, as the code says:
  no run has put one there.
