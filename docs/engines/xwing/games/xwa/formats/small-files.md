# X-Wing Alliance: plans, craft, best times and settings (`PAIPLAN`, `SPEC.RCI`, `XWAHS.TBL`, `config.cfg`)

> **Status:** partial · **Code:** none (not read by Reluva) · **Checked on:** English 1.0, the one of each · **Confidence:** from the code unless marked

## Overview

Files of the install that there is one of. The program reads them all
itself, and writes `PAIPLAN.PLO`, `SPEC.RCI`, `XWAHS.TBL` and
`config.cfg`.

## Layout

### The pilots' plans (`PAIPLAN.PLN`, `PAIPLAN.PLO`)

What the computer's pilots do, as text (`0x4bad00`). 119 plans, each its
name, then its target and how it flies, then what may come up and which
plan to go to then, to `NULLORDR`; `*` ends the file:

```text
followtarget3pln

NULLTARGET,EVASIVEMANR,
UPDATECOURSEORDR,followtarget1pln,
NULLORDR
```

A mission's orders start a plan by a table at `0x5a4740`
([missions.md](missions.md#an-order)). The 41 ways to fly are in one at
`0x5a4c58`, their code in one at `0x5a3ea8`.

`PAIPLAN.PLO` is what the program made of the text *(inferred)*:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How long the names are: 21760 |
| 4 | 256 × 85 | A plan: name (80 bytes), 1 where used, where it starts in the next (4 bytes) |
| 21764 | 4 | How long the rest is: 65535 |
| 21768 | 65535 | The plans, in numbers of a byte or two |

### What each craft can do (`SPEC.RCI`)

163 craft of 12 numbers, 4 bytes each, as the technical library shows
them. The program works them out of its own tables and the models
(`0x4d8aa0`), and writes the file (`0x56d736`):

| Number | Field |
|---|---|
| 0 | The craft, as in `SHIPLIST.TXT` |
| 1 | Its class, 0 for a fighter |
| 2, 3 | Top speed; how fast it gains it |
| 4 | How well it turns |
| 5, 6 | Lasers; ion cannons |
| 7 | Warheads |
| 8, 9 | Shields; hull. 16 times more for the big ships |
| 10 | Length in metres |
| 11 | Not known |

### The best times (`XWAHS.TBL`)

Of the proving grounds *(inferred)*:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `0x13de3c1f` (`0x514b85`) |
| 4 | 4 | 1 |
| 8 | 4 | How many craft: 8 |
| 12 | 8 × 1444 | A craft: a number (4 bytes), then 8 lists of 10, each a name (14 bytes) and a time in seconds (4) |

An empty place has 3600 seconds.

### The settings (`config.cfg`)

Text, a name and a value to a line (`0x51d844`). The names say what they
are. Those of graphics are there twice, ending in 1 and 2.

## In Reluva

Not read: the original program does.

## Sources and checks

- **Where the facts come from:** the files, and the program at the
  addresses above.
- **How it was checked:** the sizes given come to each file's own.

## Open questions

- The number codes of `PAIPLAN.PLO`, `SPEC.RCI`'s last number, and a
  craft's first in `XWAHS.TBL`.
- Which of the two sets of graphics settings is used when.
