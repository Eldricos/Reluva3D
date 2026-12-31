# Rogue Squadron 3D: a level's objects (`dat`)

> **Status:** partial · **Code:** `src/engines/factor5/formats/level.cpp` · **Checked on:** English 1.3, all 23 files · **Confidence:** confirmed unless marked

## Overview

The lists and what all records share are read; each kind's own fields aren't.

What's on each level and where, in `data/level/lv_N/`: objects, places,
paths that craft and cameras follow, boxes and spheres the mission watches
*(inferred)*.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | The objects: how many, and where their list is |
| 16 | 8 | The places |
| 24 | 8 | The paths |
| 48 | 8 | The boxes |
| 56 | 8 | The spheres |
| 64 | 8 | The table of names: its size, and where it is |

The other words are lists that no file has anything in *(inferred)*. The
lists follow the header in that order, then the table of names, with
nothing between or after. A list is a 4-byte place for each record,
counted from the list's start, then the records.

### A record

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its kind. The third byte is its list's: 0 objects, 2 places, 3 paths, 6 boxes, 7 spheres |
| 4 | 4 | Its number in the list |
| 8 | 4 | Its size |
| 12 | 4 | Where its name is, from the record's start; 0 for none |
| 16 | 12 | Its position: three floats |

Then, by list:

| List | From 28 on |
|---|---|
| Objects, boxes | Three floats of rotation, in degrees; three of scale, for a box half its size. At 76, flags |
| Spheres | The radius |
| Paths | How many points, where they are, and the path's length *(inferred)*. The points are floats from the path's position; after them, for each but two, how far along it is, from 0 to 1 |

What follows depends on the kind, and isn't worked out. Paths of kind
`0x30008` are cameras' *(guessed)*; those of `0x30003` have more tables.

### The table of names

256 places, then chains of a list's number and a record's, ended by two
-1s: a hash table for finding a record by name. How a name gives its place
isn't known.

## In Reluva

`factor5::parseLevel`. The data viewer's *Landscapes* page marks the
objects and the paths' points on the ground (*O* shows and hides them).

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** the lists fill every file exactly; on three
  landscapes the objects stand where the ground has a place for them: the
  buildings in their towns, the turrets along the trench.
  `factor5.unit.formats` reads a level built in the test.

## Open questions

- Each kind's own fields, and which [model](hob.md) an object has.
- The names' hash.
