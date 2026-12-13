# Evil Under the Sun: footprints

> **Status:** done · **Code:** `src/engines/awe/game/scene_outdoors.cpp` (shared with Orient Express; nothing of this game's own) · **Checked against:** the code (`euts.exe`); every scene of the install read with `awe ac2-dump`; Smuggler's End in act 3 drawn with `awe page-shot` · **Confidence:** from the code and the data

## Overview

Orient Express leaves footprints in the snow behind a character whose
model has `footprints` set
([../../motoe/systems/characters.md](../../motoe/systems/characters.md#footprints)).
`euts.exe` still has that code, unchanged. Evil Under the Sun never uses
it: no character in any scene has `footprints` set, and the install has
no footprint models. Nothing in this game leaves prints in the sand.

The footprints the player does see are pictures drawn into four of
Smuggler's End's scenes in act 3: the "ghost's" tracks.

## How it works

### The code left over from Orient Express

A character's update (`0x440f30`) calls the prints' code (`0x440c90`)
only when two things hold:
- the character's `footprints` (`+0x1038`) is set;
- the scene is marked outdoors (`OUTD`, `[0x499de8] + 0x151a`).

The prints' code (`0x440c90`, `0x440d30`) is Orient Express's, with the
same numbers:
- A stride of 1.16666 seconds (`[0x48424c]`). The right foot comes down
  at 0.45 seconds (`[0x484254]`), the left at 0.9 (`[0x484250]`).
- Each print is a `FOOT` model at the foot's bone, `Bip01 R Foot` or
  `Bip01 L Foot`.
  - `models\footprint\snowprint_model.gr2` once the tag `snowshoeson`
    exists.
  - Otherwise `models\footprint\footprint_model.gr2`.
- Each lasts 5 seconds (`0x40a00000`). It fades in at twice its age over
  the first half second (`[0x483670]`). Then it fades out as
  (4.5 − (age − 0.5)) × 2/9 (`[0x483d6c]`, `[0x484248]`).

A player character's constructor (`0x42e0a4`) sets `footprints` and
`breath` to 1, but loading the scene reads both from the file
(`0x42fb8a`). A non-player character's (`0x427d0e`) sets them to 0.

**Why none are left.**
- Every scene in the install (355) was read with `awe ac2-dump`. None
  has `footprints` or `breath` set on any character.
- The install's `Models` folder has no `Footprint` folder, so the models
  the code would load don't exist.
- No act's weather in `Text/acts.txt` is snow, so the `snow` condition
  and the `%s_snow` pictures (`0x43f8c0`, `0x43fa87`) never apply either.

### Smuggler's End's tracks

In act 3, the "ghost" of Tom Cutter leaves tracks at Smuggler's End.
They are scene pictures (`2DOB`), shown with the condition
`act 3, !tag 3cuttersghostdone`. Clicking them runs a comment.

| Scene | Picture | Script |
|---|---|---|
| `Ext.SmugglersEnd_Entrance_03` | `exteriorpub_footprints.png` at (488, 496) | `talk com_pub f` |
| `int.smugglersend_interior01_03` | `pub01_footprints.jpg` | `talk com_pub h` |
| `int.smugglersend_interior02` | `pub02_footprints.jpg` | `talk com_pub h` |
| `int.smugglersend_basement01_03` | `basement_footprints.png` | `talk com_pub k` |

## In Reluva

- Orient Express's footprints (`scene_outdoors.cpp`) read the same
  `footprints` field, so they stay off for this game as they do in the
  original. Nothing was added for it.
- Smuggler's End's tracks are ordinary pictures with a condition, drawn
  and clicked like any other.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above, against
  `motoe.exe`'s `0x43fda0` and `0x43fd00`.
- **Data:** all 355 scenes dumped with `awe ac2-dump` and searched for
  `footprints`, `breath` and the footprint pictures; the install's
  `Models` folder; `Text/acts.txt`'s Weather column.
- **Pictures:** `Ext.SmugglersEnd_Entrance_03` in act 3, drawn with
  `awe page-shot`: the tracks lie on the path below the pub's door.

## Open questions

None.
