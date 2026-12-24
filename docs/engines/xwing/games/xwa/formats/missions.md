# X-Wing Alliance: missions and skirmishes (`.TIE`, `.SKM`)

> **Status:** partial · **Code:** `src/engines/xwing/formats/mission.cpp` · **Checked on:** English 1.0, all 61 missions and 24 skirmishes · **Confidence:** from the code and confirmed on the files unless marked

## Overview

A `.TIE` is a mission: its craft in groups, their orders and goals, what's
said in it, its briefing and its texts. Every part's place and size is
known, and in them the fields below. `MISSIONS/` has the campaign's
53, `MELEE/` seven, and `SKIRMISH/TEMP.TIE` is the last skirmish flown
*(inferred)*. An `.SKM` is a skirmish's setup, from which the front end
makes a mission.

The program reads missions in two places, the front end's (`0x525580`)
and flight's (`0x4208e0`), and writes them in one (`0x5721e0`).

## Layout

A mission is its parts one after the other, to the file's last byte:

| Part | Size |
|---|---|
| Version: 18. The game takes 17 too, without the notes; no file has it | 2 |
| How many groups, and how many messages | 2 each |
| [Header](#header) | 9194 |
| [Groups](#a-group) | 3646 each |
| [Messages](#messages-goals-and-teams) | 162 each |
| Goals of each of 10 teams | 2, and 122 a goal |
| The 10 teams | 2, and 485 where the first aren't 0 |
| [Two briefings](#briefings) | |
| The designers' notes, which the game passes over (`0x420e5f`) | 32768 |
| [Short texts](#texts) | |
| Three long texts | 4096 each |

### Header

Offsets in the file:

| Offset | Size | Field |
|---|---|---|
| 20 | 4 × 20 | The names of the sides from 2 on |
| 100 | 4 × 132 | The four regions, each starting with its name |
| `0x23b3` | 1 | `0x62` where the briefings have room for more events |

### A group

Craft that come and act together. Offsets in the group:

| Offset | Size | Field |
|---|---|---|
| 0 | 20 | Name |
| `0x28` | 20 | Cargo |
| `0x3c` | 20 | Cargo of the special craft *(inferred)* |
| `0x50` | 20 | Role *(inferred)* |
| `0x6b` | 1 | The craft: its number in `SHIPLIST.TXT` ([text.md](text.md)). 183 is a backdrop |
| `0x6c` | 1 | How many |
| `0x70` | 1 | Side |
| `0x71` | 1 | Team |
| `0x7d` | 1 | The player who flies it, from 1; 0 for none |
| `0xca` | 16 × 148 | Orders: four for each region |
| `0xb0a` | 8 × 80 | Goals |
| `0xd8a` | 4 × 8 | Where it can start: x, y, z, and 1 where used, 2 bytes each |
| `0xdaa` | 4 | The region of each start |

An order starts with what to do (1 byte, 0 for none), and has eight
points at `0x14`, as a start's.

### Messages, goals and teams

A message is its number (2 bytes) and 160 bytes, the first 64 its words.
A team starts with its name, and has six messages of 64 characters from
`0x22` *(inferred)*.

A team has up to three goals: what must be done, what must not happen, and
what earns a bonus. Offsets in one:

| Offset | Size | Field |
|---|---|---|
| 0, 6, 16, 22 | 6 each | Four triggers: what has to be so (0 or 10 for none), of which kind of thing, which one, how much of it |
| 14 | 1 | 1 where either of the first two is enough |
| 30 | 1 | The same for the last two |
| 49 | 1 | The same for the two pairs |

A group's goal starts with which of the three it's part of, and what has
to be so; the byte at 4 + team is 1 where it counts for that team. A
mission is won once all of what must be done is (`0x4d0b24`).

### Briefings

| Part | Size |
|---|---|
| Events | 12810, or 3210 where the header's `0x23b3` isn't `0x62` |
| Icons | 192 × 24 |
| Which teams see it | 10 |
| 128 labels on the map, then 128 texts | 2, and that many characters, each |

### Texts

Each short text is a zero byte for none, or 64 bytes: three for each of a
group's eight goals, 840 for the teams' goals, and 3072 for the orders of
192 groups, however many there are. The long texts are the debriefing,
the hints and the description. In all of them `$` is a new line.

### A skirmish

5192 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 64 | Name |
| `0x48` | 16 × 20 | Groups: number, craft (0 for none), 2 bytes each, and more |
| `0x188` | 16 × 276 | More of each group |
| `0x12c8` | 60 | Options *(inferred)* |
| `0x1304` | 16 × 20 | The groups' names |

## In Reluva

`parseMission` and `parseSkirmish` (`src/engines/xwing/formats/mission.h`)
read the fields above, and refuse a file that doesn't end where its parts
do; version 17 isn't read. The data viewer's Missions page maps where the
groups of a region start, and shows the words, craft by their names in
`SHIPLIST.TXT`. `reluva-tool xwing formats <install> -only .tie` reads
them all.

## Sources and checks

- **Where the facts come from:** the program's readers and its writer, at
  the addresses above, and the files.
- **How it was checked:** all 61 missions end at their last byte with
  these sizes. Every group's craft is one of `SHIPLIST.TXT`'s, and names
  agree with it: the *PES Enkidu* of the prologue's fourth mission, a
  Pursuer, has the Pursuer's number. The points' last number is 0 or 1 in
  every order and start. `xwing.unit.missions` reads one of each made in
  the test.

## Open questions

- The groups' other fields: how and when they come and go, how they
  fight; what each order and goal means; the briefing's events.
- How long a unit of the points is.
- Most of a skirmish.
