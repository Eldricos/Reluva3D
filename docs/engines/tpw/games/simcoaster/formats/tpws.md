# SimCoaster: saved parks (`.TPWS`)

> **Status:** partial · **Code:** `src/engines/tpw/formats/saved_park.cpp` · **Checked on:** the US release's one save, `Data/PreBuilt/prebuilt.TPWS`, and the 21 of a player's short game of Land of Invention · **Confidence:** inferred unless marked

## Overview

A park saved by the game is a `.TPWS` file. The game ships one,
`Data/PreBuilt/prebuilt.TPWS` (37,718 bytes), a Land of Invention park
with a network of path and a queue, which is the path a new park there
starts with ([paths.md](../systems/paths.md#where-path-can-go)). After a
short header the park's whole state is one zlib stream, 1,692,641 bytes
inflated: much of it the game's structures written as they lay in
memory, padding and all (runs of 0xCD, a debugging build's fill for
memory never set). Of the state, the park's grid of cells is worked
out, and of each cell a few fields; of the records after it, the
objects', the people's, the bank's, the challenges' and the research
lab's in part.

Six more were set beside it: a player's saves of a short game of Land
of Invention, made at its start (`Day1`), some 20 days on with two staff
hired (`Day20`), after buying a ride (`NewRide`), a shop (`Shop`) and a
roller coaster (`Coaster`), and the game's own `autosave` *(confirmed)*:
what each holds is what the player said was done before it, every one.
They are in the player's folder under the world's (`science/Day1.TPWS`),
beside `restart.TPWI` ([beside the saves](#beside-the-saves)).

Fifteen more came later from the same game, each named for what was
done before it (`NewHires`, `ScientistHired`, `StaffRoomBuilt`,
`ObjectiveCompleteNotAdvanced` and the rest, to 11 May 2000), eleven
with a screenshot of the save loaded. Set beside each other, record by
record, they show the park's clock ([below](#the-parks-clock)), its
monthly accounts, the objects' build dates and wear, and what the
visitors spend.

## Layout

All numbers little-endian.

### The file

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 500 |
| 0x04 | 4 | 0x1301 |
| 0x08 | 1 | 0 |
| 0x09 | | "Version: Beta_21", then CR LF and two zeros |
| 0x1D | | A copyright notice in UTF-16, to its two zero bytes, then zeros |
| 0x61D | 8 | Not worked out |
| 0x625 | | The state's chunk |

The state's chunk:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | `BILZ` |
| 0x04 | 4 | The state's size, inflated *(confirmed)* |
| 0x08 | 4 | The chunk's size, from its tag: to the file's end *(confirmed)* |
| 0x0C | 16 | 15, 9, 0, 0: not worked out |
| 0x1C | | A zlib stream (`78 9C`), which inflates to the state's size *(confirmed)* |

### The state

At 4, a size; at 8, that many bytes of what's been built, a log, it
seems ([below](#the-build-log)): the log grows by just the bytes of
each thing built, the size with it, in every save *(confirmed)*. Then
some 6 KB not worked out, then the grid, then records each with a number and a four-letter tag stored
backwards, most a second tag after it, also backwards
([the records](#the-records)).

### The build log

What's been built, one step after another, each step a byte and what it
takes; the prebuilt park's log builds its path, its queue and its
objects, a new game's adds to it *(inferred)*:

| Step | Then | What |
|---|---|---|
| 0x05 | 2 bytes | An object of that number (`05 50 04` the TV ride, 1104), bought: the four bought, each where its object first appears *(confirmed)* |
| 0x0A | 2 bytes | Turning it to that angle, degrees: the shop's three turns, 90, 180, 270, before it's laid at 270 *(confirmed)* |
| 0x0F, 0x14 | 2 bytes each | A press and a release at cell (x, y): a run of path between them, and each object's own placing, one pair at its first cell (the tree's at (50, 20)) *(inferred)* |
| 0x55 | 2 bytes, 1 byte, text | Naming the object of that handle: its length, then UTF-16 characters (`55 B2 0E 06` "Pipe 2" in the prebuilt park, the fountain at (49, 29)'s handle 0xEB2; `55 26 12 06` "Rocket", the coaster's) *(confirmed)* |
| 0x50 | as 0x55 | The same while it's typed, it seems: "Rocking" before "Rocket" *(guessed)* |
| 0x44 | 2 bytes | 15 after the coaster's bought, between two 0x43 steps, as many as its track's supports in the grid: its track's pieces, it seems *(guessed)* |

The rest (0x00, 0x01, 0x03, 0x04, 0x1E, 0x23, 0x37, 0x3C, 0x43, 0x45
with their bytes) aren't worked out: 0x23 takes 1 for a ride, else 0,
and 0x1E 0, but 3 for the coaster. The log is building only: hiring,
research, the admission fee and repairs add nothing to it, in all 21
saves *(confirmed)*. Each time the park is loaded the game puts a step
0xE7 and 128 zeros at the log's head (two in `Day1`, six by
`ResearchBuilt`), and `43 01 00`, `43 02 00` at its end *(inferred)*.

### The grid

128 × 128 cells, column by column of the park's cells: cell (x, y) is
the record y × 128 + x, (x, y) as the settings number them
*(confirmed)*: the tiles below are the world's attribute map's, every
one. The grid
has no tag; it ends where the first tagged section (`EATC`, with its
size) begins, and starts at the first byte from which 16,384 whole
records run on to there.

A record is 86 bytes of the cell's own, then −1 (`FF FF`). Thirteen of
them have an entry of 10 bytes before the 86: (1, −1), (1, 0) or
(3, −2) and zeros, heights perhaps *(guessed)*; those cells are kind 7,
the rest kind 3.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Its kind: 3, or 7 with an entry before |
| 1 | 1 | Flags, not worked out (0x01, 0x10, 0x40 in some) |
| 2 | 1 | Bits: 0x40 on land the park doesn't own yet, cleared on the 1,722 cells (x 1 to 50, y 48 to 83) that opening the mission's gates gives it *(inferred)*; 0xC0 outside the park |
| 8 | 2 | On path: nine bits, the cell and its eight neighbours, which are path, it seems (0x1FF in a path's middle) *(inferred)* |
| 4 | 1 | On a queue: its cells' order, counting up from the ride (0x36 to 0x3A) |
| 11 | 2 | Whose cell it is: the handle of the object it's part of, as the object's record has it ([the objects](#the-objects)), 0 for none. On a ride's, a feature's and an obstacle's cells, its entrance and exit, and an obstacle's margin *(confirmed)*: thirteen objects' handles, each on its own cells; on 53 cells of path, 1110's (the ride at (17, 17)), and on five the robot's, not worked out |
| 13 | 1 | What's built: 0 nothing, 1 path, 2 a queue; 1 on the entrance's path and on the recording's, 2 on a short run to a ride beside the path *(inferred)* |
| 17 | 1 | The piece it's drawn as. On a queue: 2 straight, 4 a bend, 5 where it meets the path. On path, its texture's number in the world's texture table: 9 `cnr1`, 10 and 20 `edg1` and `edg2`, 11 `icn1` and the rest *(confirmed: all 76, [paths.md](../systems/paths.md#the-textures))* |
| 21 | 2 | That piece's angle, degrees: 0, 90, 180 or 270. At 0 a path's corner opens east and south, at 90 south and west: an angle turns east (+x) towards south (+y), as every corner of the prebuilt park's does *(inferred)* |
| 25 | 1 | What fills it: 0 bare land, 1 path, 3 a queue, 4 an object, 9 and 10 an attraction's entrance and exit (its shape's `2` and `N`), 5 a margin kept clear about the lake, the river, the plaza, the park's edges and the attractions behind hoardings, 7 outside the park, as they lie drawn as a picture of the park *(inferred)*; 8 an obstacle's cells, its handle on them (the lake's 211, the fallen trees' 64, the gates' 16), and the bridge's, under a handle no object has *(inferred)*; 30 outside the gates: the plaza and the forecourt up to them, tiles 0x90 and 0x94, no one's, `base.MD2`'s, where the park's ground has none *(confirmed)*: [lnd.md](lnd.md#the-cells); 21 a track's support, under the ride's handle: fifteen of the coaster's, about its track *(inferred)*, and three of the log mill's beside it |
| 44 | 1 | Under a track's support (fill 21), the support's number, 1 up *(inferred)*: the coaster's 15 |
| 46 | 1 | The cell's tile of the world's attribute map *(confirmed)* |
| 51 | 1 | On an object's first cell, its number among the park's things: the robot's 33, the TV ride's 44, the shop's 48, the coaster's 52, the number a visitor going there has ([the people](#the-people)) *(confirmed)*; elsewhere it changes as people walk over |
| 53 | 1 | 1 on an obstacle's cells and some margins, 0 once the obstacle's gone: blocked, it seems *(inferred)* |
| 60 | 1 | Under a track's support, another number, 81 more than its own (82 to 96), not worked out |
| 73 | 1 | The park's own land's ground, 55 (bare land's piece), 8 on its edge; 0 where the park doesn't own it: 0 to 55 on the 1,722 cells the gates open *(inferred)* |

The rest vary but aren't worked out: some trace the river, the lake and
the obstacles.

The prebuilt park's cells: 76 path, 5 queue, its tiles Land of
Invention's. Its path runs two cells wide from the entrance's two cells
up to y 42, with branches, as the recording's new park has it as its
briefing closes (2:34), the same shape *(confirmed)*. Its queue leads
from the path at (47, 24) along to (43, 24), turns, and ends at the
entrance of the Giant Robot Swing, a ride the recording shows standing
there at the start.

### The records

After the grid, each record starts with a number (4 bytes), then a
tag, backwards, and most a second tag, also backwards; their sizes
aren't given, a record running on to the next one's start. The
number isn't a size: `PARK`'s is 13 and it runs 76,621 bytes
*(confirmed)*. In order:

| Number | Tags | What |
|---|---|---|
| 37 | `EATC` | After its tag, how many `TMDL` records the state has, less one (or the count itself in seven of the 22 states); its number, before the tag, one more than that (but 56 in `ObjectiveCompleteNotAdvanced`) *(inferred)* |
| 3 | `LDMT` `EJBO` ("TMDL", "OBJE") | An object, 24 of them ([the objects](#the-objects)) |
| 1 | `LDMT` `SREP` ("PERS") | A visitor, it seems ([the people](#the-people)) |
| 5, 4, 7, 6, 8, 20 | `LDMT` with `DNAH`, `HCEM`, `RAUG`, `RTNE`, `ESER`, `DRAG` ("HAND", "MECH", "GUAR", "ENTR", "RESE", "GARD") | A handyman, a mechanic, a guard, an entertainer, a scientist, a gardener ([the people](#the-people)) |
| 21, 22 | `TMDL` with `OBJH`, `CUTS` | Empty: their heads only, the same in all 22 states *(confirmed)* |
| 19 | `TMDL` `CHHQ` | The challenges ([below](#the-challenges)) |
| 17 | `TMDL` `UIMS` | Empty, likewise *(confirmed)* |
| 16 | `TMDL` `BANK` | The bank ([below](#the-bank)) |
| 15 | `TMDL` `WEAT` | The weather, it seems: two entries of 17 bytes, a kind and a quality (80, then 68, 61, in the settings' 40 to 95), the first copied to the second as March begins *(guessed)* |
| 23 | `TMDL` `TRNR` | Empty, likewise *(confirmed)* |
| 14 | `TMDL` `RLAB` | The research lab ([below](#the-research-lab)) |
| 13 | `TMDL` `PARK` | The park ([below](#the-park)) |
| 12 | `TMDL` `TAGS` | The player's letters: at 0x10 their count, then 3,628 bytes each, newest first, two numbers and the text in UTF-16: the welcome letter, the mission's done added on Proceed, the robot's "about to break down" from its breakdown until its repair *(confirmed)* |
| 11 | `TMDL` `ADVI` | The advisor's waiting lines: 21 bytes each from 0x18, an object's handle and number, the line, its priority (100 to 10,000); the robot's (1101) line 64 at its breakdown *(guessed)* |
| 10, 9 | `TMDL` with `MEHQ`, `STAF` | `STAF` the staff: a slot of 12 bytes for each kind, from 0x12 (handyman 1 to gardener 6), each stamped at each month's start once one of that kind is hired, in a clock of 23 a day: wages paid, it seems *(inferred)* |
| 0 | `DONE` | The end of the `TMDL` records |
| 7 | `WRLD` `SCPT` | Not worked out |
| 0 | `SPSC` `PTCL` | The park's clock ([below](#the-parks-clock)), then the particle effects under way ([below](#the-particle-effects)) |
| 0 | `PART`, `MESS`, `KAME`, `SOUN` | Not worked out |
| 0 | `ADVS` | The sound: at 0x2C from its tag 100, 75, 60 and 75, `sound.sam`'s `DefaultVolume` for effects, music and speech after a 100 *(inferred)*; then the sound banks' folders |

Between `MESS` and `KAME`, among more not worked out: `SYSR` with the
game's build date, "17:55:58Dec 14 2000"; the bytes `KARTFLY_`, then
1, 400 and 400 bytes of zeros, a go-kart's or water ride's track, it
seems, none laid *(guessed)*; the world's kinds of object with their
names and folders (`Giant Waterwheel`,
`data\levels\science\Rides\wateride\`); and each ride's script by
name (`EventMap.rse`). Then `COAS` `ADV_` (34) and the sound banks'
folders (`\data\global\sound\cat_rides`). None for visitors: the
prebuilt park has none.

The prebuilt park has no track laid: the grid has none, the
waterwheel's cells only its own and its margin's, and its record's
slots are empty *(inferred)*.

### The records' heads

Every `TMDL` record but an object's goes on, after its tags, as an
object's does: 0x80 and 0x80 where an object has its place (0.5, 0.5,
"kept aside"), then two numbers a step apart either side of one between
(`OBJH` 12 and 14, `CUTS` 11 and 13, `UIMS` 9 and 11, down to `MEHQ` 1
and 3), the record's neighbours in a list, it seems *(guessed)*.

### The bank

`BANK`, after its head:

| Offset | Size | Field |
|---|---|---|
| 0x14 | 4 | The admission fee: the settings' `InitialAdmissionFee`, 25, then 30 from `GateCostAndBrokenRide`, which raised it; that month's admissions add up at 25, then 30 *(confirmed)* |
| 0x18 | 4 | 47,375 |
| 0x20 | 4 | 1 |
| 0x24 | 4 | 47,375 again |
| 0x2C | 4 | −2,625: 47,375 less 50,000, the settings' money |

| 0x30 | 32 × 8 | The loans on offer, below |
| 0x130 | 4 | 7, not worked out |

0x18 is the park's money, as the HUD shows it on each save loaded: §
50,000, 50,050, 48,785, 48,115 and 37,584, all five *(confirmed)*; and
the later saves' exactly in ten of eleven screenshots, the
eleventh § 10 more after a moment's play *(confirmed)*;
§ 1,265 less once the TV ride (§ 1,200) is bought with its queue
*(inferred)*. 0x2C is the money less 52,625 in all seven saves
*(confirmed)*: the money gained since the park began, carried on from
the prebuilt park's −2,625, not started again, it seems *(inferred)*.
0x24 is the money too, but 25 and 50 short in two saves, not worked
out.

A loan, 32 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 0, but 1 on the fourth (§ 10,000): taken, perhaps *(guessed)* |
| 4 | 4 | Its amount |
| 8 | 4 | Its APR, percent |
| 12 | 4 | Its months |
| 16 | 4 | Its monthly repayment |
| 20 | 8 | Zeros |
| 28 | 4 | Its lender, in `LOANNAMES.str` |

The eight are the settings' `LoanInfo[0]` to `[7]` in order, their
amounts, rates and months the general settings', their lenders Land of
Invention's own (0, 3, 2, 10, 6, 5, 11, 7) *(confirmed)*. Each
repayment is its amount × (1 + APR)^(months ÷ 24) ÷ months, rounded
down: § 100,000 at 20% over 36 months § 3,651, § 18,000 at 23% over 24
§ 922 *(confirmed)*: all eight. A new park's money is the settings'
50,000 whatever the save's, as the recording's is.

### The challenges

`CHHQ`, after its head, holds the world's ten challenges in its
settings' order (`ChallengesInThisLevel`, Land of Invention's 2, 4, 5,
14 and the rest), 125 bytes each, packed without padding; each its
settings' in `Data/Challenges.sam` *(confirmed)*, all ten, every field
below:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `Type` |
| 4 | 4 | `TargetTime` |
| 8 | 4 | `TargetVal` |
| 12 | 4 | `TargetVal2` |
| 16 | 4 | `TargetObj` |
| 24 | 4 | `CashPrize` |
| 32 | 1 | `CheckAtEndOnly` |
| 43 | 4 | `DaysDelay` |
| 51 | 4 | `MaxDaysTilTrigger` |
| 55 | 4 | `GracePeriodLimit` |
| 88 | 4 | `TriggerData` |
| 92 | 4 | `GTPrize` |
| 96 | 4 | `SharePrize` |
| 100 | 4 | `SharePriceEffectWon` |
| 104 | 4 | `SharePriceEffectLost` |
| 108 | 4 | `Sender` |
| 112 | 4 | Its number (`ScriptIndex`) |
| 116 | 4 | `MissionNeededToActivate` |
| 120 | 4 | `PromoGiven` |

The rest are zeros in all ten; none is offered yet.

### The research lab

`RLAB`, after its head, lists the world's research projects, 50 of
them, 32 bytes each; then 6,000 bytes or so unset, and a few numbers,
85 twice among them, the settings' `Research.StartingWorkLoad`, it
seems *(guessed)*. A project:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The attraction's number |
| 2 | 1 | Its kind: 0 a ride, 1 a shop, 2 a sideshow, 3 a feature, 4 an upgrade or add-on, 6 a facility (the Info Kiosk, the Security Camera); the rides on sale have 4 *(inferred)* |
| 6 | 1 | Its `Research.Group` *(confirmed)* |
| 7 | 1 | On a ride on sale: 1 where it has an `Upgrades[1]`, else 2, it seems *(guessed)* |
| 8 | 4 | Its research cost, a float: its `Upgrades[0].CostOfResearch`, 300 for a ride without (the Bungee's), and for a ride on sale 100, its `Upgrades[1].CostOfResearch` *(confirmed)* |
| 12 | 4 | 1 or 2, not worked out |
| 20 | 4 | Its `Research.Type` (unset on a ride on sale) *(confirmed)* |
| 24 | 4 | Its consultant's kind, `RStaff[0].SType` *(confirmed)* |

The 50 are Land of Invention's rides, features, shops, sideshows,
facilities and add-ons, the rides first; the special rides among those
on sale. At 0x10 in a project, a float, its progress: the Electric
Shooter's (1303, cost 150) 1.74, 10.44, 18.56, 23.78, 24.36 save by
save once it's started *(confirmed)*.

From the `LDMT`, at 0x206B the projects' count: 50, then 51 on
Proceed, which adds the next mission's obstacle, the lake (1703), kind
5, cost 100, as `miss01`'s `Obstacle.Type` and `ResearchEffort`
*(confirmed)*. At 0x2078 the project under way, −4 for none, 44 once
the shooter's started *(inferred)*; at 0x2077 a byte, 1 once a scientist
is hired; at 0x206F, 85, then 58 once research starts *(guessed)*.

### The park

`PARK`, after its head: 4, 32, 32, 128, 128, then a grid of 32 × 32
squares of four cells, 61 bytes each: the square's first cell's x and
y, its size (4, 4), then two floats and seven numbers, each after a
zero byte, every one −999 in the prebuilt park, unset, it seems
(statistics of the visitors there, perhaps) *(guessed)*. Then empty
lists, then six times, 8 bytes each, Windows' `FILETIME`s (100 ns from
1601), the game's dates: 0x0001BF53EB256D40, which most of the records
have, is 1 January 2000 00:00, the day a park opens. The fifth, 0x30
before `TAGS`'s tag (0x12B29 from `PARK`'s), is when the park last built
something: it's the latest of its objects' build times
([the objects](#the-objects)) in all sixteen saves with objects built
*(confirmed)*. The sixth, 0x12B31, is when it last hired: the latest of
its staff's hire times ([the people](#the-people)), 1 January 2000 till
anyone's hired *(confirmed)*. Neither is the park's date:
`ResearchBuilt` and `ScientistHired` both last built on 16 April, 3:55,
their HUDs 17 and 19 April; the date is the clock's
([below](#the-parks-clock)).

Each of the squares' fields is a number, then a byte, 1 where it's set:
−999 and 0 unset. The seventh (0x33 in a square) counts its cells
filled by path, a queue, an object, an entrance or an exit, exactly, in
every square looked at; the fifth, about its cells people walk on
*(inferred)*.

From the `LDMT`:

| Offset | Size | Field |
|---|---|---|
| 0xF468 | 5 × 5 | The park's measures now, each a number and its set byte: the visitors in the park (42 at `ObjectiveCompleteNotAdvanced`, its objective 40), its rides (6, then 8, brought up to date now and then), its toilets, it seems, and its value (4,379, 5,898, 14,818 and on) *(inferred)* |
| 0xF486 | 21 × 589 | The monthly accounts, below |
| 0x12B01 | 4 | Visitors ever arrived: 2 to 74 *(confirmed)* |
| 0x12B05 | 4 | Visitors arrived this month, from 0 on its 1st *(confirmed)* |
| 0x12B39 | 4 | The admission fee again: 0 until the first visitor, then 25, then 30 *(inferred)* |

The monthly accounts are 21 lists, each the last month's place in it,
144 (its months), a byte, the month so far at 9, then 144 months from
13, the first January 2000. A month's closed on its 1st: the save after
each 1st has one more. The lists, by number:

| List | What |
|---|---|
| 0 | The money at the month's close (48,285, 36,889, 36,975, 36,666) *(inferred)* |
| 2 | The park's value *(inferred)* |
| 3 | All spent: more than its parts by 90, 1,746, 40 and 70, the path, the coaster's track and the research no list has *(confirmed)* |
| 4 | Wages, on the 1st (120, 214, 214) *(confirmed)* |
| 6 | All taken: lists 7 to 11 added up, all four months *(confirmed)* |
| 7 to 10 | Admissions (75, 400, 700, 475), rides, sideshows (March's 120, 12 plays at § 10), shops *(confirmed)* |
| 12 | Building: January's 1,700 the TV ride's 1,200 and the shop's 500; February's 10,100 the coaster's 9,000, the calm ride's 1,000 and the plant's 100 *(confirmed)* |
| 13 | Running costs, on the 1st (100, 250, 310, 290) *(inferred)* |
| 14 | The visitors in the park at the month's close *(inferred)* |
| 15 | The visitors arrived that month (3, 16, 28, 19: the admissions ÷ 25) *(confirmed)* |
| 16 | The rides (6, 8, 8, 8) *(inferred)* |
| 18 | A float, 50, 75.68, 78.95, 76.43: the park's rating, perhaps *(guessed)* |

Lists 1 (always 100), 5 and 11 (always 0), 17, 19 and 20 aren't worked
out.

### The park's clock

The park's date is a number at 0x14 from the particle effects' tag
(`CSPS`, after `DONE`): 597 on a new park's first day, 24,848 by the 11th
of May, 184 a day; days since 1 January 2000 are (the number − 589) ÷
184, rounded down. It gives the HUD's date in all eleven screenshots,
and no other rate does; any start from 587 to 591 fits them, 589 taken
between. Each save's last built and last hired fall before it, all 21
*(inferred)*. The staff's month stamps count in 184 ÷ 8, 23 a day
([the records](#the-records)): 715 on 1 February, 1,383 on 1 March,
2,097 on 1 April, 2,788 on 1 May, 29, 31 and 30 days apart
*(confirmed)*. The `MESS` section's numbers at 4 and 8 go up some 5,712
a day, milliseconds of play, it seems, and at 0x10 after its `KOLC`, the
computer's own clock in milliseconds, which jumps between sittings
*(inferred)*.

### The particle effects

`SPSC` is 76,256 bytes in every save. From 0x3C after its tag, slots of
320 bytes, each as an effect of the particle library is
([plb.md](plb.md)): its name at 0x118. In `autosave` the first 26 are
named, `Fire`, `BigSmokePuff`, `LaserRing`, `FW1explosion` and others;
each is a copy of its effect in `Tp2.plb`, its colours the same, word 3
its number there (`BigSmokePuff` 92), all 26 *(confirmed)*. Words 1, 3,
5 to 8, 14 to 16, 25 to 27, 52 and 53 differ from the library's: its
state, where it is and how far on, it seems *(guessed)*. The slots after
them aren't effects, not worked out.

None of the other records not worked out holds a run of the settings'
numbers: every `.sam` of the game's Data and its attractions' set
against the state, value by value and in order, finds only the
challenges, the loans and the volumes above *(confirmed)*.

### The people

A person's record has the same tags and number as an object's, and
falls among the objects', after one or another of them: three visitors
after the coaster's, a handyman after the TV ride's; why there, not
worked out. A visitor's, `PERS`, is 0x27B bytes, a handyman's, `HAND`,
0x596, a mechanic's, `MECH`, 0x592, a guard's, `GUAR`, 0x598, an
entertainer's, `ENTR`, 0x590, a scientist's, `RESE`, 0x58C, from the
tag; a gardener's, `GARD`, runs 0x592 to the next record:

| Offset | Size | Field |
|---|---|---|
| 8 | 2 | Where they are, x in cells, 8.8 fixed point, as an object's *(inferred)*: the staff about the path |
| 10 | 2 | y, likewise |
| 0x1C | 4 | Another place, x and y as above: where they're going, perhaps *(guessed)* |
| 0x1A4 | 64 | A member of staff's name, 32 UTF-16 characters: Dan Blackstone, number 11 of `HANDYMAN_NAMES.str`; Austin Ellis, number 22 of `MECHANIC_NAMES.str` *(confirmed)*; John Miles, the guard, as the screenshot's tooltip names him over him (`NewHires`) |
| 0x1F8 | 8 | When they were hired, a `FILETIME`: the guard and entertainer 12 and 13 February, the scientist 19 April, the day its screenshot shows *(confirmed)* |

A visitor's, from the `LDMT`:

| Offset | Size | Field |
|---|---|---|
| 0x1B8 | 4 | Their money: one visitor's 652, 642, 632, 612, 602 save by save *(confirmed)* |
| 0x1C0 | 4 | A float from 0 to 100, 50 on arriving: their happiness, it seems *(inferred)* |
| 0x1D4 | 1 | The thing they're at or going to, by its number in the grid ([the grid](#the-grid)): those queuing for the robot, the TV ride, the coaster, the crane and the toilets *(confirmed)* |
| 0x1D6 | 1 | How many times they've paid *(inferred)* |
| 0x1F7 | 4 × 4 | The last four things they went to, the newest first *(inferred)* |
| 0x26A | 2 | All they've spent, admission with it: 25, 35, 45, 65, 75 as their money goes down; 30 for those who came once the fee was 30 *(confirmed)* |

At 0x1BC a number that counts down, below 0 when they head for the
gates, their time left, it seems *(guessed)*. A visitor who reaches the
gates stays, still: their record isn't removed, so the count only grows
*(inferred)*. No thought of theirs is found.

The mechanic's, while one's called to the broken robot: at 0x1C their
place to go, (43.5, 26.5), the robot's entrance; at 0x586 the robot's
number, 33, 0 otherwise *(inferred)*.

None in a new park; the two staff from the save after they were hired
on; visitors 2, 3, 6 and 9 as the game goes on, then 77 by May. A
visitor's has no name there. The other kinds' tags are their names
backwards, as the first two's are: `RAUG` from `NewHires`, which hired a
guard and an entertainer (`RTNE`), `ESER` from `ScientistHired`, `DRAG`
from a gardener hired on 24 April *(confirmed)*.

### The objects

Each object the park has is a record of the section tagged `LDMT` then
`EJBO` ("TMDL", "OBJE"), after the grid. From the `LDMT`:

| Offset | Size | Field |
|---|---|---|
| 8 | 2 | Its first cell's x, 8.8 fixed point: the cell and a half |
| 10 | 2 | Its first cell's y, likewise |
| 16 | 4 | Its angle, degrees |
| 20 | 2 | Its number: its settings' `Info.Id` (`rides/robot/robot.sam`'s 1101), as `Data/Objects.txt` allots them (1100s rides, 1400s features, 1700s obstacles), each an object of the world's *(confirmed)* |
| 22 | 4 × 7 | When it was bought: year, month, day, day of the week (0 Sunday), hour, minute, second; the park's own, 1 January 2000, a Saturday (6) *(confirmed)*: every object bought, on the day of the save after it |
| 0xCC | 2 | Its handle, which its cells have ([the grid](#the-grid)) *(confirmed)*: its first cell's, y × 128 + x + 1, the robot's 0xD2B at (42, 26), 13 objects; on the bouncy ride's and the toilets' a row less, its entrance's row, not worked out |
| 0xCE | 2 | Its entrance's cell, likewise: the robot's `2`, 0xD2C *(confirmed)* |
| 0xD4 | 2 | The cell where its queue meets the path; a shop's, the path's cell before its entrance *(inferred)* |
| 0xD6 | 2 | 1 while a ride runs: the robot's 0 while broken, 1 once repaired *(inferred)* |
| 0xDA | 2 | Its exit's cell (`N`); a shop's and a toilet's, its entrance's *(inferred)* |
| 0xEC | 1 | A ride's capacity: its `Upgrades[0].InitCapacity` (the robot's 8, the waterwheel's 3) *(confirmed)*: the five rides |
| 0xED | 1 | A ride's duration: its `Upgrades[0].InitDuration` where it has one (40), else 3 *(confirmed)*: the five rides |
| 0xEE | 1 | 60 on every ride, not worked out |
| 0xE4 | 4 | Its running cost: its `Upgrades[0].RunningCost` (the robot's 60, the shop's 20) *(confirmed)*: seven kinds |
| 0xE8 | 4 | The robot's 0, 3, then 4 at its breakdown: its breakdowns, perhaps *(guessed)* |
| 0xF4 | 4 | A shop's and a sideshow's cost of goods, its `InitCostOfGoods` (the shop's 10, the crane's 20) *(confirmed)* |
| 0x100 | 4 | A ride's price: its `UsageInfo.InitPricePerUse` (the robot's 10, the tour ride's 35) *(confirmed)*: the five rides; a shop's and a sideshow's likewise (30, 20), a toilet's 0 |
| 0x111 | 4 | A float, 100 in all |
| 0x115 | 4 | Its working life left, a float: its `Info.WorkingLife`, else 100 (the robot's 75, the log mill's 95) *(confirmed)*; going down with use, the robot's to 71, the bouncy ride's from 40 to 37 *(inferred)* |
| 0x119 | 4 | Its condition, a float: the robot's 100, 94 and down to 9 when it broke, 100 once the mechanic's been *(inferred)* |
| 0x11D | 1 | 1 while it's broken down: the robot's in the two saves between its breakdown and its repair *(confirmed)* |
| 0x133 | 8 | When it was built, a `FILETIME`; the park's own, 1 January 2000 or unset *(confirmed)*: the latest is the park's last built |

At 0x140, a ride's, a shop's and a sideshow's histories: 13 of 0x85
bytes, each its last place (0 to 29), 30, 1, a byte, then 30 numbers.
The first is its takings, the third its riders: the robot's 8, 5, 2 and
6 riders took 80, 50, 20 and 60, every slot its price times its riders
*(confirmed)*. The rest aren't worked out.

Then its name, at 0x3C: UTF-16 characters four bytes apart, with older
text between them where the buffer was written twice ("Giant " and
"Swing" alternating, then "Robot"), so not to be read as it is; and
much more, not worked out. A ride's record is 0x15D7 bytes from its
number, anything else's 0x148: a ride's has ten slots of 30 bytes and
six of 144 more, each starting −1 and the rest unset (0xCD) in the
prebuilt park's. The prebuilt park has 24: 14 placed,
among them the Giant Robot Swing at (42, 26), the Electric Fountain at
(49, 23), three rocks, the mission's fence (1700) at (41, 48) and four
more obstacles, and four rides in the park's other areas; ten kept
aside at (0.5, 0.5), the gates (1601) and others the game places
itself, it seems *(inferred)*.

An object's first cell is the corner its model is laid from: its model
covers x and z from 0 to 10 a cell of its shape (the robot's 40 by 50,
its `Info.Shape` four cells by five) *(confirmed)*. The robot's cells
in the grid are its shape turned end over end, its last row, `*2N*`,
at y 26: its first cell is that row's first, its entrance `2` at
(43, 26) by the queue's end.

A new object's record goes first, before the rest: the bus (1600) at
the head of a new game's, the TV ride's before it, then the shop's, then
the coaster's *(confirmed)*. A shop's record is as long as a ride's,
0x15D7.

### Beside the saves

- `restart.TPWI`, in the world's folder beside the saves: the same
  format, the park as the game began, 24 objects without the bus, its
  money 50,000 *(confirmed)*; to start the park again from, it seems
  *(guessed)*.
- A `.GMS` beside the world's folder for each save, by the same name:
  the player's game, the missions and worlds, the options and the
  park's day of the year ([gms.md](gms.md)).
- `addrbook.dat`, empty, and `outbox/outbox.dat`, 4 bytes of zeros: not
  worked out.

## In Reluva

`SavedPark` (`src/engines/tpw/formats/saved_park.cpp`) reads a save's
version, inflates its state and reads the grid (each cell's kind,
flags, tile, what's built on it and fills it, its piece and angle) and
the objects, the people (each one's role, place and name), the bank's
money and admission fee, the park's date by its clock, and when the
park last built and hired. `Park` lays the prebuilt park's path, queue and objects
over a new park of the world it matches, an obstacle's cells taken as
an object's are
([paths.md](../systems/paths.md)), and `ParkScreen` draws them.

Reluva's own saved games aren't `.TPWS`: this format can't be written
while most of it is unknown ([reluva-saves.md](reluva-saves.md)).

`reluva-tool tpw tpws-check <game folder> [save] [-objects]` reads the
prebuilt park, or another save (in the game's Data, or a file), and
says what's in its grid, how many objects it has (and, with `-objects`,
lists them, and the staff), which world's it is, its money, its people,
its admission fee, its date and when it last built and hired; the game-files test runs it (`tpw.gamedata.saves`). The unit tests
(`tpw.unit.formats`) read a save built in the test, and fail a cut one.

## Sources and checks

- **Where the facts come from:** the one save, `prebuilt.TPWS` of the US
  release (November 2026), and a player's 21 saves and restart file of
  a short game, each made after what they said was done (December 2026),
  set beside each other, record by record and byte by byte: its chunk inflated; the grid found by the
  period of its records; its fields by drawing each byte of every cell as
  a picture of the park, and setting them beside the world's attribute
    map and the recording; the objects by their numbers, against the
  world's objects' settings and models' sizes; the bank's, challenges'
  and research projects' numbers set beside the general settings',
  `Challenges.sam`'s and each attraction's, field by field.
- **How it was checked:** the money and dates against screenshots of each
  save loaded (December 2026); `tpws-check`: 16,384 cells read to the first
  section, every tile the attribute map's; the path, queue and objects
  laid in a new park drawn beside the recording at 2:35: the robot left
  of the path beyond its cross-piece, the fountain right, the rocks where
  the recording's are.

## Open questions

- Everything else in the state: the records before the grid, the
  records' fields (the bank's other numbers, whether its fourth loan's
  taken, the park's, the staff's), the objects' other fields, the
  cells' other fields and their entries; the rides' slots; what
  `KARTFLY_` holds with a track laid.
- Why the park's clock starts at 589, and how many of its 184 a day
  make an hour.
- The monthly accounts' other lists, the visitors' other fields and
  their thoughts, the rides' other histories, the weather's and the
  advisor's fields.
- Where the mission the park is on is kept: only the research lab's
  new project, the letters and the advisor show Proceed; the `.GMS`
  keeps it ([gms.md](gms.md)).
- The coaster's track: where it's kept, and what the log's 0x44 steps
  are.
- Whether every new park of Land of Invention starts from it, and what
  the other worlds start from.
- Saving a park.
