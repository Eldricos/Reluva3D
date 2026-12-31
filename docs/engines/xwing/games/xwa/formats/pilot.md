# X-Wing Alliance: a pilot (`.PLT`)

> **Status:** partial · **Code:** `src/engines/xwing/formats/pilot.cpp` · **Checked on:** pilots the game made and wrote in Reluva · **Confidence:** from the code unless marked

## Overview

A pilot's name, options, scores and place in the campaign, one file each:
the pilot's name and a number, in the save folder. The program writes it
straight from its memory, `0x2520c` bytes from `0xacdbe0` on
(`0x522247`), and reads it back the same way (`0x52215e`).

## Layout

An offset here is an address in the program less `0xacdbe0`. All are
little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | | The pilot's name, ended by a zero |
| `0xe` | 4 | The score of all flights |
| `0x2a` | 4 | The kind of flight chosen last: 3 a skirmish, 4 the campaign |
| `0x2e` | 4 × 5 | The mission chosen last, for each kind |
| `0x8e` | 4 | Points towards the next [rating](#rating-rank-and-the-crescent), below 0 where it's doing badly |
| `0x96` | 4 | 1 where the last flight raised the rating, -1 where it lowered it |
| `0x9a` | 4 | How far towards the next, -100 to 100% |
| `0x9e` | 3 × 4 | The score by kind of flight, the campaign's first |
| `0xaa`, `0xb6`, `0xc2` | 3 × 4 each | Three counts, by kind: the second is of craft shot down, the third of its own lost *(inferred)* |
| `0xce` | 3 × 512 × 4 | Craft shot down, by kind and by type of craft |
| `0x18ce`, `0x30ce` | 3 × 512 × 4 each | The same for shared ones and assists *(inferred)* |
| `0x48ce` | | More counts by kind, among them shots and hits by weapon *(inferred)* |
| `0x4f0a` | 4 | The last flight's score |
| `0x4f0e` to `0xacfd` | | The last flight's counts, by player and by group, then in the same form as those of all flights |
| `0xacfe` | 48 × 255 | [Records](#a-missions-record) of the campaign's missions, in `MISSIONS/MISSION.LST`'s order |
| `0xdcce` | 48 × 255 | The same flown in the simulator |
| `0x10c9a` | About 232 | A byte for each craft of the technical library: 1 known, 2 new (`0x415f63`) |
| `0x10e9a` | 4 | 1 where one is new |
| `0x10e9e` | 4 | Rating; a new pilot's is 2 |
| `0x10ea2` | 4 | Rank |
| `0x10ea6` | 4 | Class of the Kalidor Crescent, 0 for none |
| `0x10eaa` | 4 | How many flights |
| `0x10eae` | 25 × 4 | At which flight each rating was reached |
| `0x10f12` | | The rating's name |
| `0x10f3a`, `0x10f3e` | 4 each | 1 where the last flight brought a Crescent, or a rank |
| `0x10f66`, `0x11262` | 8 × 100, 10 × 28 | The last flight's players and teams, for its debriefing |
| `0x1137a` | 4 | Which of the next it adds to: 0 a battle's mission, 2 the simulator, 3 a family mission (`0x56daf6`) |
| `0x1137e` | 4 × 20292 | The counts of all flights once more, for each of those |
| `0x2508e` | 100 | The letters, a byte each: 0 not come, 1 come, 2 read (`0x55b87b`) |
| `0x250f3` | 1 | 1 in the campaign, 0 in the simulator (`0x56e81c`) |

One function adds a flight to all of these (`0x42c310`).

### A mission's record

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many times flown |
| 4 | 3 × 4 | How many times first, second and third |
| 16 | 4 | How many times won |
| 20 | 4 | How many times lost |
| 24 | 4 | The best score |
| 28 | 4 | The best time, in seconds |
| 32 | 4 | The best place |
| 36 | 4 | The best award: 1 the best, to 5; 6 for one lost |
| 40 | 4 | The most points from its goals *(inferred)* |

The award goes by the score (`0x42d8ae`): 1 from 50,000, 2 from 20,000,
3 below; one worse on medium and two on easy, but never past 5.

The campaign goes by these alone: a mission marked `*` in `MISSION.LST`
is open once the one before it has been won (`0x547003`), and the next to
fly is the first not won *(confirmed)*. So a pilot whose first records
say won stands further on, with the room, the letters and the movies of
that place. A battle's medal isn't kept either: it's shown where the
battle's last mission has been won (`0x5651fb`).

### Rating, rank and the Crescent

Their names are `FRONTTXT.TXT`'s.

- **Rating** (from string `0x16`): Target Drone, Ground Crew, Unrated,
  Certified, then four classes each of Marksman, Expert, Ace and Top Ace,
  and more. A flight's score fills the points to the next, 250 at first
  and 11,000 at the end (`0x59fee4`); 2,000 below nothing takes one away
  (`0x42d0b1`).
- **Rank** (from `0x378`): Recruit, Flight Cadet, Flight Officer,
  Lieutenant JG, Lieutenant, Captain, Lt Commander, Commander, General,
  at a campaign score of 100, 10,000, 17,500, 25,000, 33,000, 41,000,
  52,000 and 65,000 (`0x59ffd0`).
- **The Kalidor Crescent** (from `0x3a7`): six classes, one for each
  35,000 points earned by goals (`0x59ffb8`).

## In Reluva

`campaignMission` and `setCampaignMission`
(`src/engines/xwing/formats/pilot.h`) read and change a pilot's place, and
`pilotStanding` reads the score, rating, rank, Crescent and records.
`reluva-tool xwing pilot <pilot.plt>` says them and which mission one
stands at, and with a mission's number and another file's name makes a copy standing
there. The number is the one in `MISSION.LST`, from 0 to 52; each
battle's first are 9, 16, 22, 29, 35, 42 and 49. Medals and rank aren't
made up for the missions passed over.

## Sources and checks

- **Where the facts come from:** `XWINGALLIANCE.EXE` at the addresses
  given; pilots before and after a flight compared.
- **How it was checked:** the game run with a pilot standing at each of
  the 53 missions, each offered and flown
  ([TESTING.md](../TESTING.md#last-checked)). A pilot's first battle
  mission won, with a score of 250, was written as one flight, won, of
  that score, and a Flight Cadet. `xwing.unit.pilot` reads and changes
  one made in the test, and `xwing.gamedata.campaign` flies from one.

## Open questions

- Each of the counts between `0x48ce` and `0xacfd`, and what of them
  ratings above Top Ace are called.
