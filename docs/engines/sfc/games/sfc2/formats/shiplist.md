# Star Trek: Starfleet Command II: the ship list (`shiplist.txt`)

> **Status:** decoded · **Code:** `src/engines/sfc/formats/ship_list.cpp` · **Checked on:** English retail 1.0 and 2.0.3.6, their files and programs · **Confidence:** from the code unless marked

## Overview

`Assets/specs/shiplist.txt` describes every ship, base, monster and
planet the game knows: its race and class, its crew, shields, weapons
and systems, its model and its icon. `MetaAssets/shiplist.txt` is the
same file (byte for byte in 1.0, and in 2.0.3.6). It is a spreadsheet
saved as tab-separated text ([text-tables.md](text-tables.md)): a
comment line, a line of 190 headings, then a line a row, every line
190 cells.

The game doesn't take the columns by their place but by their headings,
which it matches against 109 names of its own: of the file's 190, it
reads 150 (as below). The rest are the spreadsheet's own working.

## Layout

### How the game reads it

The reader (0x408297 in 1.0) takes the file a cell at a time (0x40809c):
up to the next tab or line end, with spaces, commas and tabs trimmed
from both ends.

1. Cells are skipped up to the first that says `Race`. From there, each
   cell is a heading, up to one that says `End`; the rest of that line is
   skipped. A heading must match one of the program's names exactly, case
   and all; one that doesn't is a column the game ignores.
2. Each line after is read one cell a heading, each cell by its
   heading's column, and the rest of the line skipped. A row whose race
   or class type isn't in the game's lists is left out, its remaining
   cells unread; every other row is a ship (a record of 0x6ac bytes).
3. Names (race, hull type, weapons...) are looked up without regard to
   case (0x407ff5, 0x40f66b): `PLaF` is `PlaF`. A name not in the list is
   stored as -1. Whole numbers are read with `sscanf`'s `%ld` (0x40803a),
   so `0.5` is 0, and an empty cell is the column's default; decimals with
   `%e` (0x408068).

A line of no more cells than headings would make the reader skip the
line after it too; neither version's file has one.

Of 1.0's 2,290 rows after the headings, the game keeps 1,333: 954 have
an empty first cell (blank lines, comments and a closing "This is the
last line. End of File."), and three Neutral stars (CY, CR, CW) have
the class type `NONE`. 2.0.3.6's keeps 1,390 of 2,347 *(confirmed)*.

### The columns

The program's names, built in 1.0 at 0x40697c (a 0x38-byte object each,
from 0x7f2060), in the file's order. Where a name is stored is an offset
in the ship's record.

| Heading | Read as | Meaning |
|---|---|---|
| Race | name, in the races (+0xc); the row is left out if unknown | Its empire |
| Hull Type | name, in the hull types (+0x10) | Its model's family *(inferred)* |
| Class | text | Its class's short name: `F-CA`, `K-D7` |
| Class Type | name, in the class types (+0x34); the row is left out if unknown | Its size and kind |
| BPV | whole number | Basic point value, its cost in Star Fleet Battles' terms *(inferred)* |
| Special Role | name, in the roles (+0x378) | A letter for a variant: C, D, S, M... |
| Year First Available, Year Last Available | whole numbers | The years it can be bought |
| Size Class | whole number, 4 if empty (+0x37c) | 1 to 6 |
| Turn mode | name, in the turn modes (+0x380) | `AA` to `H` |
| Move Cost | decimal (+0x384) | The power a hex of movement takes *(inferred)* |
| HET +2 Turns & Nimble, HET Breakdown | whole numbers | High-energy turns |
| Stealth (+ECM) | never read (below) | |
| Regular Crew, Boarding Parties Base and Max, Deck Crews, Total Crew, Min Crew | whole numbers | Its crew |
| Shield 1, Shield 2 _ 6, Shield 3 _ 5, Shield 4 | whole numbers, halved (0x40a53b) | The six facings: 1 fore, 2 right-fore, 3 right-aft, 4 aft, 5 left-aft, 6 left-fore. Shield 2 _ 6's value goes to both forward sides, Shield 3 _ 5's to both aft sides (+0x3a8 + 4 × facing) |
| Shield Total | not read | |
| Cloak | whole number | Its cloak's cost *(inferred)*; empty for most |
| 25 × Num, Heavy Weapon *n* or Weapon *n*, Arc | a count, a weapon's name, an arc's name | A weapon mount (below) |
| Probes, T Bombs Base and Max, Nuclear Mine Base and Max, Drone Control, ADD_6, ADD_12, Shuttles Size, Launch Rate, General Base and Max | whole numbers | Its stores and bays |
| Fighter Bay 1-4 | whole numbers (+0x5a4 + 4 × bay) | Fighters each bay holds *(inferred)* |
| Fighter Type 1-4 | text (+0x66c + 16 × bay) | A fighter of `ftrlist.txt`: `H-KillerBee.I` |
| Armor, Forward Hull, Center Hull, Aft Hull, Cargo, Barracks, Repair | whole numbers | Its systems' boxes *(inferred)* |
| R_L_Warp | whole number, stored twice (+0x5d0, +0x5d4) | Each of its two warp engines, left and right *(inferred)* |
| C_Warp, Impulse, Apr, Battery | whole numbers | Centre warp, impulse, auxiliary power, batteries |
| Bridge, Security, Lab, Transporters, Tractors, Mech Tractors, Special Sensors, Sensors, Scanners | whole numbers | Its systems |
| Explosion Strength, Acceleration, Damage Control, Extra Damage | whole numbers | |
| Ship Cost | decimal | 5 for every ship, in both versions *(confirmed)* |
| Refit Base Class | text | The class it is a refit of |
| Geometry | text | Its model: `assets/models/kca/kca.mod` |
| UI | text | Its outline in the interface: `KCA` |
| Full Name | text | |
| refits | text | The refits it has had: `Shield Power Ph1` |
| Balance | not read | |
| End | where the headings end | |

After `End`, nothing is read: an empty heading, `W1` to `W25`, `Weapon
BPV`, `FB1` to `FB4`, `Fighter Subtotal`, `System BPV`, `BPV Subtotal`,
`SFB Year First Available` and `SFB Year Last Available`, the
spreadsheet's working of a ship's BPV and the years of the board game
*(inferred)*.

The program also knows `Suicide Base` and `Max`, `ScatterPack Base` and
`Max` and `Wild Weasel Base` and `Max` (in both versions): the shuttle
bay's other loads beside General, given to it with General's (below).
Neither version's file has those columns, so every ship carries none.

**Stealth (+ECM).** The heading ends in a space, in the file and in the
program's name alike; but the reader trims the space off the cell, so
the two never match and the column is never read, though 119 of 1.0's
ships (127 of 2.0.3.6's) have a value in it. Seen in play: loading 1.0's
campaign, the HET Breakdown column's setter (0x4072c7) ran 1,333 times,
once a ship kept, and Stealth's (0x4072d4) never *(confirmed)*.

### In a battle

When a ship is made for a battle (0x40943f), its record's numbers become
its systems, each a count of boxes times 128, under the game's own
system numbers and names (1.0's names at 0x7b2f14); a system with none
isn't made. Seen in play: an F-FF's shields (18 in the file) arrive as
9 × 128 on each facing, and an enemy's as 7, 6, 4, 4, 4 and 6
*(confirmed)*.

| Columns | Becomes (the game's number and name) |
|---|---|
| Shield 1 to 4, by facing | 39-44, ForeShield, RightForeShield, RightAftShield, AftShield, LeftAftShield, LeftForeShield, in a group 38, ShieldGenerator |
| Cloak | 45, Cloak, and the number given to the ship as well (0x40a185) |
| Probes | 46, Probes |
| Shuttles Size | 48, ShuttleBay; Launch Rate, General Base and Max, Wild Weasel Base, ScatterPack Base and Suicide Base set on it |
| ADD_6, ADD_12 | 49 ADD_6, 50 ADD_12 |
| Armor | 52, Armor |
| Forward, Center, Aft Hull | 54-56, in a group 53, HullGroup |
| Cargo, Barracks | 57 Cargo, 58 Barracks |
| R_L_Warp (twice), C_Warp, Impulse, Apr | 60-64, LeftWarp, RightWarp, CenterWarp, Impulse, APR, in a group 59, EngineGroup |
| Battery | 65, Battery |
| Bridge | 67, Bridge, in a group 66, BridgeGroup |
| Lab, Transporters | 71 Lab, 72 Transporters |
| Tractors | 75, Tractors, in a group 73, TractorGroup |
| Sensors, Scanners, Special Sensors | 77-79, in a group 76, SensorGroup |
| Damage Control, Repair | 81 DamageControl, 82 InternalRepair, in a group 80 |
| Extra Damage | 83, ExcessDamage |
| (none) | 86-92, the seven officers, in a group 85, OfficerGroup |
| Fighter Bay 1-4 | together, as the weapon Fighters (20), each bay's count and Fighter Type given to it |
| 25 mounts | each a weapon at its arc, by the weapon's number in the weapons list |

Others go to the ship as numbers rather than systems: HET +2 Turns &
Nimble, HET Breakdown, Acceleration and Explosion Strength (0x4099b2 to
0x4099ed), Boarding Parties Base and Max (0x409ae1), T Bombs Base and
Max (0x409976), Drone Control (0x409bab), Turn mode, Move Cost, Size
Class and the years.

**Never used.** Besides Stealth, no code reads Total Crew, Nuclear Mine
Base or Max, or Mech Tractors outside the record's own copying and
saving (0x407000-0x40943f): their numbers are carried but have no
effect *(from the code)*. Mech Tractors would be 74, MechTractors, a
place the tractor group leaves empty.

### A weapon mount

Each of the 25 mounts is three columns, read in turn: `Num` (how many),
the weapon's name, and `Arc`. The first two are held by the reader
(0x40a572, 0x40a589); the arc's cell then stores all three at +0x3b8 +
16 × the mount's number (1-25): the count, the weapon and the arc
(0x40a5ae). Mounts 1-10 are headed "Heavy Weapon", 11-25 "Weapon", but
are read the same way.

### The game's lists

A name's place in its list is what's stored.

| List | Names | Where (1.0) |
|---|---|---|
| Races (18) | Federation, Klingon, Romulan, Lyran, Hydran, Gorn, ISC, Mirak, Orion, Monster, Tholian, LDR, WYN, Jindarian, Andro, Neutral, Mirror, All Races | 0x7afbd8 |
| Hull types (42) | FF, DD, CL, CA, DN, F, SB, BS, BT, KLP, KDP, KSD, MAM, MSG, MDM, MLC, MMT, MSS, XMN, FTR, SHT, Planet, Moon, Star, Asteroid, Plasma, Drone, KDEAD, ASF, ABH, AWH, FSH, KSH, RSH, LSH, HSH, GSH, ISH, ZSH, OSH, BOX, UNKNOWN | 0x7aec28 |
| Class types (20) | SHUTTLE, PF, FREIGHTER, CARRIER, FRIGATE, DESTROYER, WAR_DESTROYER, LIGHT_CRUISER, NEW_HEAVY_CRUISER, HEAVY_CRUISER, HEAVY_BATTLECRUISER, DREADNOUGHT, BATTLESHIP, LISTENING_POST, BASE_STATION, BATTLE_STATION, STARBASE, MONSTER, PLANET, SPECIAL | 0x7aecf0 |
| Special roles (8) | C, D, K, KM, M, S, R, NT | 0x7aecd0 |
| Turn modes (9) | AA, A, B, C, D, E, F, G, H | 0x7aed44 |
| Weapons (38; 41 in 2.0.3.6) | Phot, PhoF, Dis1-Dis4, DisF, Fus, FusF, HB, Hellf, PlaR, PlaS, PlaG, PlaF, PlaI, PlaD, ESG, PPD, Shuttles, Fighters, DroA-DroI, DroVI, Opt, OptW, Ph1, Ph2, Ph3, PhG, Ph4; 2.0.3.6 adds ADD6, ADD12, ADD30 | 0x7b3088 (0x825998 in 2.0.3.6) |
| Arcs (35; 37 in 2.0.3.6) | 1, 2, 3, Arc360, Arc240, Arc210, Arc180, Arc120, FA, RS, FRR, FLL, FH, RH, LS, FX, RX, RRR, LLR, FAR, FAL, ALL, RW, LW, FHR, FHL, RA, RWX, LWX, RP, LP, RAR, RAL, FLLX, FRRX; 2.0.3.6 adds KFX, FARA | 0x7b32b0 (0x825bc0) |

### Names the lists don't have *(confirmed)*

- **Special Role:** most rows leave it empty (869 in 1.0); and V (68),
  E (25), T (12), Q and q (8 each), P (8), L (5) and I (2) aren't in
  the list, so are -1 to the game like an empty one.
- **Arcs:** 1.0's file gives 40 mounts the arcs FXL, FXR, RXL and RXR,
  which 1.0 doesn't know; 2.0.3.6's file no longer uses them.
- **Weapons:** 2.0.3.6's file mounts ADD12 (132 times) and ADD6 (105),
  which only 2.0.3.6 knows. Every other weapon and arc in either file is
  in its program's list.

## In Reluva

- **Reading it:** `ShipList` (`src/engines/sfc/formats/ship_list.h`)
  reads it as the game does, by the rules above: the headings, the rows
  kept and left out, names as their places in the game's lists (given
  whether the install is 2.0.3.6), shields halved, mounts by Num, weapon
  and Arc. The whole-number columns are kept by heading, each with its
  default.
- **Commands:** `reluva-tool sfc ships <game folder>` reads it, takes
  the install as 2.0.3.6 by its `StarFleet2.exe`'s size, and counts the
  ships kept, the rows left out, the headings not read and the names the
  game doesn't know. `reluva-tool sfc table` shows the file's cells as
  they are.

## Sources and checks

- **Where the facts come from:** 1.0's `StarFleet2.exe`: the columns'
  names and their kinds from the objects its start-up code builds
  (0x40697c), each kind's reader (0x4068e6), the readers of the named
  columns and their lists, and the file reader (0x408297); 2.0.3.6's
  program for its longer weapon and arc lists and their lengths (41 and
  37), and its same 109 names. What each column becomes in a battle, from
  the ship's setters (0x4072a0 on) and the code that makes a ship for
  one (0x40943f), with the system names it uses. The meanings marked
  *(inferred)* are from the headings and the values.
- **How it was checked:** both versions' files read by `sfc ships`, the
  counts the same as a separate count of their rows (1,333 kept of 1.0's
  2,290, 1,390 of 2.0.3.6's 2,347); every name in the kept rows looked
  up in its program's lists. 1.0 hosted, `-fixed-clock`, from a
  campaign save to its first battle: the setters counted as the list
  loads, and the shields' values watched as each ship is made.
- **Unit test:** `sfc.unit.formats` (ship list), on a file built in the
  test; `sfc.gamedata.formats` records `sfc ships` on the game's own.

## Open questions

- How each system's boxes work in a battle once made: damage, power,
  repair. The systems' pages are still to come.
- How the battle's ship display draws a facing's strength as its row
  of dots.
- What the special roles the list lacks (V, E, T, Q, q, P, L, I) were
  meant for; to the game they are none.
- How 2.0.3.6 treats ADD6 and ADD12 named in a mount, beside the ADD_6
  and ADD_12 columns' systems.
