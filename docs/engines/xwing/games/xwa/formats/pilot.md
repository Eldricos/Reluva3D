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
| `0x2a` | 4 | The kind of flight chosen last: 3 a skirmish, 4 the campaign |
| `0x2e` | 4 × 5 | The mission chosen last, for each kind |
| `0xacfe` | 48 × 53 | [Records](#a-missions-record) of the campaign's missions, in `MISSIONS/MISSION.LST`'s order |

### A mission's record

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many times flown |
| 16 | 4 | How many times won |
| 24 | 4 | The best score |

The campaign goes by these alone: a mission marked `*` in `MISSION.LST`
is open once the one before it has been won (`0x547003`), and the next to
fly is the first not won *(confirmed)*. So a pilot whose first records
say won stands further on, with the room, the letters and the movies of
that place.

## In Reluva

`campaignMission` and `setCampaignMission`
(`src/engines/xwing/formats/pilot.h`) read and change a pilot's place.
`reluva-tool xwing pilot <pilot.plt>` says which mission one stands at,
and with a mission's number and another file's name makes a copy standing
there. The number is the one in `MISSION.LST`, from 0 to 52; each
battle's first are 9, 16, 22, 29, 35, 42 and 49. Medals and rank aren't
made up for the missions passed over.

## Sources and checks

- **Where the facts come from:** `XWINGALLIANCE.EXE` at the addresses
  given; pilots before and after a flight compared.
- **How it was checked:** the game run with a pilot standing at each of
  the 53 missions, each offered and flown
  ([TESTING.md](../TESTING.md#last-checked)). `xwing.unit.pilot` changes
  one made in the test, and `xwing.gamedata.campaign` flies from one.

## Open questions

- The rest: medals, rank, totals, the other kinds' records.
