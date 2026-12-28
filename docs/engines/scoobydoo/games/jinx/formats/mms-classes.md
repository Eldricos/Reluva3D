# Scooby-Doo! Jinx at the Sphinx: the scripts' classes, field by field

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scenes.cpp` · **Checked against:** `Scooby.exe`'s code, read for each class, and the GSP CD's `Mummy.mms` · **Confidence:** from the code unless marked

## Overview

`Mummy.mms` has 104 classes ([mms.md](mms.md)). This page gives every
class's records, field by field: where each is, what it is, the code
that reads it, and a value from the data. How the game uses them, and
what Reluva plays of them, is in [the scripts](../systems/scripts.md)
and [the board, the diary and the map](../systems/screens.md); this
page is the reference for the fields themselves.

## Layout

### How the game reads a field

Each class is read where the object made from it is built, mostly in
its constructor. A field is fetched by its record and its byte offset:

- **0x419c10:** a byte.
- **0x419c30:** 16 bits.
- **0x419c50:** 32 bits.
- **0x419c80:** a float, its low half first.
- **0x419ce0:** 16 bits, tested for not being 0.
- **0x419d40:** a rectangle, four signed 16-bit numbers.
- **0x419d80:** a point, two signed 16-bit numbers.
- **0x419db0:** a reference to another entry. 0 is none; a negative
  number counts back from the table's first entry.
- **0x419e30:** given a record, an offset, a count and a value, finds
  the record whose 16 bits at the offset are the value. With a count
  of -1 it gives the record itself, which is how every list of a kind
  and a value is read in turn.

Lines are said with 0x4352f0, at the Dialog volume, variable 5, or the
Sound Effects volume, variable 6. A place's music is set with 0x43cb90:
a new sound takes the place of the one playing, the same one goes on,
and -1 stops it.

### The application and the places

Getters used below (all take row, byte offset): 0x419c10 u8, 0x419c30 u16,
0x419c50 u32, 0x419c80 float, 0x419ce0 u16 tested non-zero, 0x419d40
rectangle (4 × i16), 0x419d80 point (2 × i16), 0x419db0 reference.
`0x419e30(row, offset, n, value)` finds the row whose u16 at the offset is the
value; with n = −1 it just returns the row, which is how every "kind, value"
list is read.

0x419db0, a reference: 0 is none (−1); a positive v is entry v − 1; a negative
v is the accessor's +0x1c plus |v| − 1, split into a file (index / 32767 plus
the accessor's +0x24) and an index (index mod 32767) *(from the code)*. The
accessor's +0x1c, +0x20 and +0x24 are the 1, 1665 and 0 the table gives with
each entry (mms.md's open question), which is why −1 is entry 1 *(inferred)*.

Lists in the scene are {count, capacity, data}: the exits at +0x70 (data
+0x78), the clickables at +0xcc (data +0xd4) (0x43b4d0).

#### MummyApplication (204 bytes, 1 entry)

Entry 0: 51 references. The stage's slot 16 (0x4027c0) switches on the place
(table 0x403d30, places 0 to 51) and makes the scene from one offset, some by
a flag, an item or a variable; the place number is passed to the scene's maker
(0x44df40 takes it as its last argument). The stage's maker (0x402480)
reads 0xbc and 0xc0.

| Offset | Size | What it is |
|---|---|---|
| 0x00 | 4 | `theGameCenterScene`: place 12, the camp, made by 0x44dd50 (`SceneGameCenter`, place 12 fixed) (0x402939) *(from the code)* |
| 0x04 | 4 | `theTownScene`: place 21 (0x40299f) *(from the code)* |
| 0x08, 0x0c | 4, 4 | `theSouvenirWithJosephScene`, `theSouvenirWithoutJosephScene`: place 13, the second when flag 86 is set (0x403a67) *(from the code)* |
| 0x10 | 4 | `thePyramidCenterScene`: place 14 (0x402aed) *(from the code)* |
| 0x14 | 4 | `thePyramidEntranceScene`: place 15, made by 0x4557a0 (0x403b76) *(from the code)* |
| 0x18, 0x1c | 4, 4 | `thePyramidInteriorSceneWithDaphne`, `...WithoutDaphne`: place 16, the second when flag 78 is set (0x4029ec) *(from the code)* |
| 0x20 | 4 | `thePyramidChaseScene`: place 17 (0x402b56) *(from the code)* |
| 0x24, 0x28 | 4, 4 | `theKingsChamberSceneDaphneNotLost`, `...DaphneLost`: place 20, made by 0x44e020, the second when flag 78 is set (0x402c88) *(from the code)* |
| 0x2c, 0x30 | 4, 4 | `theServantsChamberSceneWithDaphne`, `...WithoutDaphne`: place 18, the second when flag 78 is set (0x402ba3) *(from the code)* |
| 0x34, 0x38 | 4, 4 | `theRugBoothWithJosephScene`, `...WithoutJosephScene`: place 22; the first while item 0 or item 1 is held, else the second (0x403494) *(from the code)* |
| 0x3c | 4 | `theRugBoothGameScene`: place 23, 0x4584c0 (0x4035b6) *(from the code)* |
| 0x40 | 4 | `theFoodFightScene`: place 19, 0x44bc40, after looking up its own kind 24 record (0x403984) *(from the code)* |
| 0x44, 0x48 | 4, 4 | `thePizzeriaSceneWithTurnbuckles`, `...WithoutTurnbuckles`: place 24; the first while item 0 or item 1 is held, else the second (0x402d69) *(from the code)* |
| 0x4c | 4 | `thePizzeriaFountainScene`: place 25, 0x453e90 (0x402e81) *(from the code)* |
| 0x50 | 4 | `theRedemptionGameScene`: place 26, 0x455f20 (0x403146) *(from the code)* |
| 0x54, 0x58, 0x5c | 4 × 3 | `theBoatDockNoPullyScene`, `...PullyCompletedScene`, `...EmptyScene`: place 28. Empty when neither item 0 nor 1 is held, or flag 2 is set; else PullyCompleted when variable 23 is not 0, else NoPully (0x402ecc) *(from the code)* |
| 0x60 | 4 | `theBoatTripScene`: place 27 (0x403077) *(from the code)* |
| 0x64 | 4 | `theBoatPuzzleGameScene`: place 29, 0x446020 (0x4030df) *(from the code)* |
| 0x68 | 4 | `theDigSiteScene`: place 31, 0x44ac20 (`SceneDigSite`) (0x4031b0) *(from the code)* |
| 0x6c | 4 | `theSphinxFrontScene`: place 34 (0x40336c) *(from the code)* |
| 0x70, 0x74 | 4, 4 | `theSphinxRearWithStarryScene`, `...WithoutStarryScene`: place 33, 0x45d1a0; the second when variable 22 is 2 (0x403264) *(from the code)* |
| 0x78 | 4 | `theSphinxDoorPuzzleScene`: place 32, 0x45af50 (0x403216) *(from the code)* |
| 0x7c | 4 | `theSphinxInteriorScene`: place 35 (0x403be6) *(from the code)* |
| 0x80 | 4 | `theSphinxHiddenChamberScene`: place 36 (0x4033d7) *(from the code)* |
| 0x84 | 4 | `theMiniComputerGameScene`: place 37, 0x450e40 (0x403443) *(from the code)* |
| 0x88 | 4 | `theMainMenuScene`: place 8, 0x450bb0, through 0x403e90 *(from the code)* |
| 0x8c | 4 | `theSuspectsAndCluesScene`: place 10, 0x45d520, through 0x403eb0 *(from the code)* |
| 0x90 | 4 | `theSoundScene`: place 9, 0x45a840, through 0x403ed0 *(from the code)* |
| 0x94 | 4 | `theSignInScene`: place 5, 0x44e870, through 0x403ef0 *(from the code)* |
| 0x98 | 4 | `theLevelScene`: place 3, 0x44e330, through 0x403f10 *(from the code)* |
| 0x9c | 4 | `theQuitScene`: place 4, 0x455a60, through 0x403f30 *(from the code)* |
| 0xa0 | 4 | `theDiaryScene`: place 11, 0x449e70 (0x4036ab) *(from the code)* |
| 0xa4 | 4 | `theMapScene`: place 38, 0x44a1f0 (0x403718) *(from the code)* |
| 0xa8 | 4 | `theFinaleScene`: place 6, a generic scene (0x403785) *(from the code)* |
| 0xac | 4 | `theCreditsScene`: place 7, 0x43aad0 (0x4037f3) *(from the code)* |
| 0xb0 | 4 | `theMoviesScene`: place 1, 0x439350 (0x4028c3) *(from the code)* |
| 0xb4 | 4 | `theTitleScene`: place 2, 0x439f70 (0x4028fc) *(from the code)* |
| 0xb8 | 4 | `theBrandScene`: place 51, a generic scene (0x403c7d) *(from the code)* |
| 0xbc | 4 | `theGameCursors`, the `CursorSet`, made into cursors by 0x43d240 (0x402519) *(from the code)* |
| 0xc0 | 4 | `theCommonApplicationData` (0x402497, 0x4024e7, kept at the stage's +0x1a8) *(from the code)* |
| 0xc4 | 4 | `theSuspects` (0x45d68c) *(from the code)* |
| 0xc8 | 4 | `theClues` (0x401597, 0x45d8f0) *(from the code)* |

Places 0 and 50 make scenes with no record (0x43a770, 0x43aa10); 30 and 39
to 49 make nothing *(from the code)*.

Not determined: what places 0 and 50 are.

#### GenericScene (4 bytes, 28 entries)

A place's scene; 0x44df40 (`SceneGeneric`, vtable 0x479490) reads it, with
the place from the stage.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its `CommonInteractionScene` (0x44df50); all 28 name one *(from the code)* |

#### GameCenterScene (4 bytes, 1 entry)

The camp; 0x44dd50 (`SceneGameCenter`) reads it as a generic scene with place
12 fixed, and gives it its own inventory state.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its `CommonInteractionScene`, `theGenterCommonInfo` (0x44dd60) *(from the code)* |

#### CommonInteractionScene (10 bytes, 30 entries)

A place's contents, read by 0x4355c6 to 0x43696a, a switch on the kind
(table 0x436ce0). The kinds table in scripts.md is right: kinds 0 to 23 go to
the addresses it gives; 13 has no case.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | The kind (0x4355df) *(from the code)* |
| 2 | 4 | Its value: a number, a picture or sound (number and file), or an entry; every case reads only this (each 0x401ba0 or 0x419e30 lookup is followed by a read at offset 2) *(from the code)* |
| 6 | 4 | Not read; 0 in every record *(from the code)* |

Where the cases keep it: exits +0x70, entrance and exit sequences +0x94 and
+0xac, first-time entrance and exit sets +0xa0 and +0xb8, first arrival +0xc4,
fright +0xc8, clickables +0xcc, picture objects' numbers +0xd8, animating
objects' numbers +0xe4, toolbar +0xf0, idle lines +0x100 and +0x118, idle
sequences +0x10c and +0x124, kind 18's pairs +0x200, logic +0x20c, start-up
logic +0x218, sequences +0x88 *(from the code)*.

**Correction, kind 7:** the fright is rolled when a **Clickable** is clicked,
not when an exit is taken. A clickable's click goes to the state's slot 8
(0x43c2a0, 0x43e6b0); an exit's to slot 6 (0x40de80, 0x43e3f0), which
has no roll. In 0x43e6b0, a roll of 0 to 100 below the level's chance, with a
fright set (not −1), plays it; otherwise the clickable plays its next part
(0x437d70, the clickable list, then 0x431cf0). The three scenes with a
fright, the town, the pyramid's entrance and the Sphinx's front, each have
clickables *(from the code)*.

**Correction, kind 18:** the pairs are for a **picture object or animating
object clicked** that no rule takes, keyed by its number, not an item used:
slot 14 (0x43c2d0, 0x43ecb0) tries the rules with "a click, on object n",
then `0x437c40(n)` *(from the code)*. No scene has any.

Clickables are never tried against logic statements: 0x43e6b0 doesn't call
0x437510, so a rule's target 1 only ever matches picture and animating
objects *(from the code)*.

Not determined: nothing.

#### ExitMolecule (22 bytes, 25 entries)

An exit, read by kind 2's case (0x435789 to 0x43582e), made by 0x4316f0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The place it leads to, kept at +0x10 (0x4357a5, 0x43170a) *(from the code)* |
| 4 | 8 | Its rectangle, left, top, right, bottom, i16 each (0x43afc0, 0x419d40); 180, 363, 640, 480 at the dig site's way to the boat *(from the code)* |
| 0xc | 2 | Its depth (0x43b000): it goes to the box visual's +8 (0x424f69), the slot a picture visual keeps its depth in (0x425282) *(from the code)*; 100 |
| 0xe | 4 | Its help line, a sound and its file, or 65535 for none; kept at +0x1c, and "has help" is it not being −1 (0x435789, 0x43173c) *(from the code)*; 405, 10000 |
| 0x12 | 4 | Its cursor (0x4357b2, given to 0x434240) *(from the code)*; 153 |

#### Picture (10 bytes, 39 entries)

A picture at a point and depth; the toolbar's buttons read it in 0x442f00.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The picture and its file (0x442fde) *(from the code)*; 1570, 10000 |
| 4 | 4 | Its point, x then y (0x442ffe) *(from the code)*; 12, 0 |
| 8 | 2 | Its depth (0x443017, to 0x425270) *(from the code)*; 201 |

The toolbar's kind 1 is its button 0, kind 2 its button 3 (0x444497,
0x4444e3) *(from the code)*.

#### PictureWithoutLayer (8 bytes, 1 entry)

The toolbar's diary, `diaryPicture`, read by 0x443f60. It has no depth of its
own: the diary is drawn as a slot, with `theSlots`' depths.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The diary's picture (0x44419b) *(from the code)*; 1525, 10000 |
| 4 | 4 | Its point (0x44404a, 0x4441bf) *(from the code)*; 280, 5 |

The diary also draws `InventorySlots`' empty and full slot pictures (offsets 0
and 4) at that point at the slots' depth (0x18), and its own picture over them
at the items' depth (0x1a) (0x443fbd to 0x4441ef), with cursor 159
(0x44413b) *(from the code)*.

#### RawPicture (4 bytes, 61 entries)

A picture alone; the cursors' pictures.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The picture and its file (0x43d2b3, 0x43d338) *(from the code)*; 1456, 10000 |

#### RawPictureList (10 bytes, 2 entries)

A list of pictures in the "kind, value" layout: `boxNumbers` (the Snack count's
digits) and `theCounterPictures` (the food fight's, not traced).

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | A kind, 0 in every record; the reader looks each row up by it with n = −1, so it is not used (0x444947) *(from the code)* |
| 2 | 4 | The picture and its file: row *i* is digit *i* (0x444952, into the Snack box's list at +0x8c, 0x444970) *(from the code)*; 1601, 10000 for 0 |
| 6 | 4 | Not read; 0 in every record *(from the code)* |

So "the digits' last two numbers" are this unused padding, as in the other
10-byte kind and value records.

#### Box (8 bytes, 0 entries)

No entries, and no reader found. Its 8 bytes may be a rectangle, four signed 16-bit numbers *(guessed)*.
The game never checks a record's class: its readers know the shape they
read. Of the 96 functions that call the record readers (0x419c10 to
0x419e30), each reads a class that has entries, or is a helper of one
that does (0x42f9b0, 0x43aee0 to 0x43af50, 0x43b0b0, 0x44d940). So the
program has no reader for `Box`, `Number` or
`PizzeriaFountainBottleSequence`, left from the tools that made the
file *(inferred)*.

#### PictureObject (22 bytes, 19 entries)

A picture that comes and goes, read by kind 10's case (0x4360e9 to
0x436235), made by 0x431890; clicks go to slot 14 (0x43c2d0) with its
number.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its number, given with clicks and kept in the scene's list at +0xd8 (0x4360eb, 0x43620d) *(from the code)*; 7 |
| 4 | 4 | The picture and its file (0x4361a0) *(from the code)*; 1504, 10000 |
| 8 | 2 | Its depth (0x436165) *(from the code)*; 201 |
| 0xa | 4 | Its top left corner (0x43617e) *(from the code)*; 581, 335 |
| 0xe | 4 | Its help line, a sound and its file, or 65535 (0x4361c6) *(from the code)* |
| 0x12 | 4 | Its cursor (0x4361b3) *(from the code)*; 159 |

**Correction:** seven picture objects have a help line: the dig site's five
flagstones, 23 to 27, line 431 in `HD.MMA`; the Sphinx rear's 15, line 426; the
hidden chamber's 19, line 442 *(inferred)*. scripts.md says none has one.

#### AnimationObject (14 bytes, 7 entries)

An animating object, read by kind 11's case (0x4362de to 0x4364d9); clicks go
to slot 14 (0x43c2d0) with its number, as a picture object's.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its number (0x4362eb, 0x4364bc, list at +0xe4) *(from the code)*; 34 |
| 4 | 2 | Its depth (0x4363d7, to 0x406250) *(from the code)*; 201 |
| 6 | 4 | Its animation (0x43b010, then 0x405f10) *(from the code)*; `GSmummy_TC` |
| 0xa | 4 | Its cursor, a u32 (0x436354, to 0x434240) *(from the code)*; 100 |

**The last number** the dump prints is the high half of the cursor's u32,
always 0: the record ends at 0xe *(from the code)*. The animation is started
at part 0 (0x436407); its sound channels 0 and 1, if it has them, are set to
variables 5 and 6 (0x436439, 0x436484, 0x41c440) *(from the code)*.

#### Clickable (12 bytes, 17 entries)

Something that reacts to a click, read by kind 8's case (0x435f3a to
0x435fa8), made by 0x431ae0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its number: its place in the list is what the click callback gives (0x435ef0); 0 to 3 *(inferred)* |
| 4 | 2 | Its depth (0x435f72, to 0x406250 at 0x431b63) *(from the code)*; 201 |
| 6 | 2 | **How many click parts it has**, kept at +0x14 (0x435f61, 0x431aff) *(from the code)*; 3 for the tent |
| 8 | 4 | Its animation (0x435f4a, 0x431b3e) *(from the code)*; `DSclickTent` |

**The third number:** the clickable starts at part 1 (0x431c02). A click
(0x431cf0), if its animation has stopped (0x406550), plays part 2 + a
counter, adds one to it, and sets it back to 0 at this number: the tent plays
parts 2, 3, 4, 2, ... A click while it plays does nothing *(from the code)*.
Every clickable's animation has parts 2 to that number + 1 (`SFclickFace` 4,
parts 2 to 5 of 7; `SFclickSky` and `SIclickHead` 1, part 2 only)
*(inferred)*.

Not determined: whether offset 0 is read anywhere.

#### ExitSequenceSet (8 bytes, 50 entries)

Kind 4's and 5's lists (0x435ba9, 0x435d81).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The place (0x435bb2) *(from the code)*; 27 |
| 4 | 4 | A sequence's number in the scene's sets (0x435bc5) *(from the code)*; 28 |

`theCreditsEntranceSequences` has the only place-7 one: 7, 392 *(inferred)*.

#### SceneAndGameState (8 bytes, 28 entries)

Kind 21's and 22's lists (0x435c49, 0x435ce5).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The place (0x435c52) *(from the code)* |
| 4 | 4 | Its first-time flag (0x435c68) *(from the code)*; 15 for the dig site's way to the boat |

#### Sequence (10 bytes, 358 entries)

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | The step (0x4404e3) *(from the code)* |
| 2 | 4 | Its value; steps 1 and 4 a number and its file, 5 and 28 an entry (0x440519 and the rest) *(from the code)* |
| 6 | 4 | Not read; 0 in every record *(from the code)* |

The step table in scripts.md fits. Steps 24 and 26, which no sequence uses,
read an entry of 8-byte pairs and give them to the scene (0x4408bc,
0x44098a) *(from the code)*.

#### SequenceSet (8 bytes, 35 entries)

Kind 23's lists (0x435af1), kept at +0x88.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The sequence's number (0x435afa) *(from the code)* |
| 4 | 4 | The `Sequence` (0x435b0d) *(from the code)* |

**Correction:** the numbers are the game's own, one per sequence across all
scenes (27 to 49 at the dig site, 355 to 381 the gang's), in no order within a
set (the camp's starts 50, 51 and ends 49); they are not positions
*(inferred)*.

#### SequenceIDs (4 bytes, 19 entries)

Kind 15's and 17's lists (0x4365f2, 0x43669e).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A sequence's number (0x4365ff) *(from the code)*; 355 |

#### LogicStatement (10 bytes, 105 entries)

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | The kind (0x437580) *(from the code)* |
| 2 | 4 | Its value (0x437510 to 0x437a08) *(from the code)* |
| 6 | 4 | Not read; 0 in every record *(from the code)* |

**Correction:** kind 12's value is the u16 at 2 tested non-zero (0x419ce0),
not its low byte *(from the code)*; all the data's are 0 or 1.

#### LogicStatementPool (4 bytes, 29 entries)

Kind 19's and 20's lists (0x4367d7, 0x4368b0), at +0x20c and +0x218.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A `LogicStatement` (0x4367e4); all 113 name one *(from the code)* |

#### ObjectAndSequence (8 bytes, 0 entries)

Kind 18's pairs (0x436723), at +0x200.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A picture or animating object's number, matched by 0x437c40 *(from the code)* |
| 4 | 4 | A sequence's number, one picked at random among the object's (0x436742, 0x437c84) *(from the code)* |

#### InventorySlots (28 bytes, 1 entry)

`theSlots`, read by 0x443100.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | An empty slot's picture (0x44316b) *(from the code)*; 1538 |
| 4 | 4 | A full slot's picture (0x4431a1) *(from the code)*; 1539 |
| 8, 0xc, 0x10, 0x14 | 4 each | The four slots' points (0x4431f9, 0x4432b7, 0x443383, 0x44344f) *(from the code)*; 476, 5 to 330, 5 |
| 0x18 | 2 | The slots' depth (0x443212) *(from the code)*; 201 |
| 0x1a | 2 | The items' depth (0x443639) *(from the code)*; 301 |

#### InventoryData (8 bytes, 12 entries)

An item's picture; the toolbar's kind 10 (0x4448ab) reads only row 0 of each.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The item's number, where its picture goes in a list of 12 (0x4448ea, 0x4448fb) *(from the code)*; 0 |
| 4 | 4 | Its picture (0x4448d8) *(from the code)*; 1529, 10000 |

#### ToolbarData (20 bytes, 1 entry)

`toolbarInfo`, read by 0x444ef0. scripts.md is right.

| Offset | Size | What it is |
|---|---|---|
| 0 | 8 | Its box (0x444f7a) *(from the code)*; 0, 410, 640, 480 |
| 8 | 4 | Where across it is down (0x444fa1, +0x5c) *(from the code)*; −520 |
| 0xc | 4 | A slide step's milliseconds (0x444fb0) *(from the code)*; 30 |
| 0x10 | 4 | A slide step's pixels (0x444fc0) *(from the code)*; 15 |

#### ToolbarScene (10 bytes, 1 entry)

`theToolbarInfo`: kind 0 is read by 0x444f3e, kinds 1 to 10 by 0x4443e0
(table 0x444aac). The kinds table in scripts.md is right.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | The kind (0x44446b) *(from the code)* |
| 2 | 4 | Its value: an entry, or for kind 7 a point, x then y (0x44475f) *(from the code)*; 35, 42 |
| 6 | 4 | Not read; 0 in every record *(from the code)* |

**The digits' record's last two numbers:** kind 6's are the unused 6 to 9,
and kind 7's two numbers are its point at 2 and 4 *(from the code)*. Kind 8,
Scrappy, is made with variables 6 and 5 (0x4447bc, 0x4447cb).

#### Cursor (20 bytes, 61 entries) and CursorSet (4 bytes, 1 entry)

Read by 0x43d240: the set's rows are references at 0 (0x43d267); the
cursor's number at 0 (0x43d27e), its pictures, a `RawPicture` list, at 12
(0x43d28d), its sound at 16 (0x43d2a4). The table in scripts.md fits.

### Animations and characters

Read from Scooby.exe with the scratchpad's disassembly; values from `mmsdump.txt`.
Getters used below: 0x419c30 (s16 at an offset), 0x419c50 (u32), 0x419c10 (byte),
0x419d40 (four s16), 0x419d80 (two s16), 0x419db0 (a reference; 0 is none),
0x419e30(start row, offset, skip, value) finds the next record whose u16 at the
offset is the value (skip -1 returns the start row).

#### Animation (10 bytes, 134 entries)

An animation's records: a 16-bit kind, then 8 bytes. `MM2DAnimationMolecule`'s
setup (0x406570, called from 0x405f80) reads kinds 1 and 2; the thread
`MM2DAnimationThread` (vtable 0x4746f0) runs kinds 5 to 15 by its switch
(0x406da0, table 0x4070cc, entry k-5).

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | Kind, 0 to 15 (0x406db1) *(from the code)* |
| 2 (kind 0) | 8 | Always 0; no reader found (the molecule never looks it up; a lookup of kind 15 at 0x406586 is thrown away) *(inferred)* |
| 2 (kind 3) | 2 | **Frame dropping**: non-zero sets the thread's +0x34, read as the thread starts (0x4067c0: the first kind 3 record found by 0x419e30, its word at 2 read by 0x419c30, set at 0x406806) *(from the code)*. Every one of the 134 animations has a kind 3 record, and its 8 bytes are 0 in all, so no animation drops late frames *(confirmed)* |
| 2 (kind 1) | 2 | Number of layers (0x4065ad, loop at 0x4065c2) *(from the code)*: Daphne_A 9 |
| 2 (kind 2) | 2 | **Number of sound channels** the animation has: that many `MMGenericSoundChannel`s (0x41c8a0, vtable 0x477300) are made and listed at molecule +0x54, their array at +0x5c (0x406627, loop at 0x40663c) *(from the code)*. Every kind 8 in an animation names a channel below this number: 27 animations have 0 (no sounds), 26 have 1, 74 have 2, 5 have 3, 2 have 4 *(inferred)* |
| 2 (kind 5) | 2 | Mark (0x406c5e, 0x407012) *(from the code)*; documented |
| 4 (kind 5) | 2 | Time in ms, signed; 0 or less (65535) waits: time 0x7fffffff and the "resync" byte +0x35 set (0x407108, 0x40710f) *(from the code)* |
| 6 (kind 5) | 2 | Repeat: the number of frames from this one that make a repeated run (thread +0x58, 0x40713e; counted at 0x407470) *(from the code)*. 0 in every record |
| 8 (kind 5) | 2 | Repeat: how many times; above 0 a count (0x40748c); below 0, "until channel -n-1's sound has stopped" (0x40749b); 0 is no repeat (0x40711d) *(from the code)*. 0 in every record, so unused by the game |
| 2 (kind 6) | 8 | Layer, picture slot, x, y, as four s16 (0x406dd2, to slot 0x3c, 0x407150) *(from the code)*; documented |
| 2 (kind 7) | 4 | Picture and file, u32 (0x406e2e, slot 0x40) *(from the code)*; documented |
| 2 (kind 8) | 2 | **Sound channel** the next kind 9 plays on: an index into the channel array (0x407254, thread +0x28) *(from the code)*. 0 to 3: `0 1` 91 times, `1 1` 307, `2 1` 6, `3 1` 2 |
| 4 (kind 8) | 2 | Stop rule: 0 stops the channel and drops any sound waiting to start on it; non-zero stops it only if it is playing (0x407252, 0x40725c, stop 0x41c410) *(from the code)*. 1 in all but 4 records. Either way the channel's sound playing is cut off |
| 6 (kind 8) | 2 | Loop: non-zero makes the sound never end (channel +0x11 then +5; "finished" 0x41c830 answers no while it is set) (0x406e90, 0x4072a8, 0x41c9ea) *(from the code)*. 0 in every record |
| 8 (kind 8) | 2 | Passed to slot 0x44 but not read (0x407240 never reads its 4th argument) *(from the code)*. Always 0 |
| 2 (kind 9) | 4 | Sound and file, u32, played on kind 8's channel (0x406ec3, 0x407290, 0x41c9c0); on channel 0, with frame dropping on, its start also restarts the animation's clock (0x4072b4) *(from the code)* |
| 6 (kind 9) | 4 | Unread; always 0 *(from the code)* |
| 2 (kind 10) | 2 | Cue, s16 (0x406f0a, slot 0x4c 0x4072e0, which also sets +0x35) *(from the code)*; documented |
| 2 (kind 11) | 2 | Mark to jump to (0x406f7b, slot 0x58 to 0x406c00) *(from the code)*; documented |
| 2 (kind 12) | 4 | Not in the data. Channel, mark: if that channel isn't playing, jump to the mark, else go on (0x406fb0, 0x4073b0) *(from the code)* |
| 2 (kind 13) | 2 | Not in the data. Non-zero sets +0x35, so the frame doesn't catch up on lateness (0x406f41, 0x407380) *(from the code)* |
| 2 (kind 14) | 8 | Not in the data. Four s16 to slot 0x60, which does nothing in this class (0x4073e0) *(from the code)* |
| 2 (kind 15) | 8 | Not in the data. Four s16 to slot 0x64, which does nothing (0x4043f0) *(from the code)* |

The frame's clock (0x406cb0): with the thread's +0x34 set, a frame more than half
its time late is skipped (returns 1, the loop at 0x406aea runs the next at once);
byte +0x35 makes the next frame start its time from now instead *(from the code)*.

**Who lets a waiting frame go.** A 65535 frame sets the time to 0x7fffffff; the
clock never reaches it, and the thread is stopped (as documented). Nothing on a
timer moves it. It goes on only when something asks the molecule for a part:
0x4064f0 stops the thread, goes to the mark (slot 0x20, 0x406c00, which also
clears any repeat) and starts it again (0x423d70). Its 22 callers are the
character's line, part, stand-again and fidget calls (0x44155f, 0x44172a,
0x441a2d, 0x441ae5, 0x441b0c), the toolbar (0x4428e8 to 0x444df3), the puzzles
and the fruit stall *(from the code)*. So a character's standing part, which
waits, is released only by the next line, sequence part, fidget, or a click on
them (below) *(from the code)*.

Not determined: nothing more in this class.

#### Avatar (10 bytes, 23 entries)

A character. Read in `Avatar`'s constructor (0x42e980, vtable 0x477c30) by a
switch on kind (0x42ea14, table 0x42ee3c, kinds 0 to 7 only, no bounds check).

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | Kind *(from the code)* |
| 2 (kind 0) | 4 | Person number, u32 (0x42ea24, to +0x20): 0 Scrappy, 1 Scooby, 2 Fred, 3 Daphne, 4 Shaggy, 5 Velma, 6 Helmut, 7 Starry, 8 Ishmael, 9 Joseph, 10 Bob, 11 Edna *(from the code)*; the names from the entries |
| 2 (kind 1) | 4 | Their animation, a reference (0x42ea46); daphneAAvatar's -1 is entry 1, Daphne_A *(from the code)* |
| 2 (kind 2) | 2 | Standing mark, 2 (0x42ea69) *(from the code)*; documented |
| 2 (kind 3) | 2 | Lips layer, 8 (0x42ea91) *(from the code)*; documented |
| 2 (kind 4) | 4 | Lips interval, 80 ms, u32 (0x42eab9) *(from the code)*; documented |
| 2 (kind 5) | 2 | **Extra sound channels**, 1 for every character (0x42eadc). The lips molecule (`LipsAnimationMolecule`, 0x441340) makes the animation's own kind 2 channels, then this number plus one more (loop at 0x441385) *(from the code)*. The last is the voice: the character keeps it at +0x4c (0x4415dd), gives it the dialog volume and the others the effects volume (0x4415c0, 0x4415e9), and every line is played on it (0x441772) *(from the code)*. Nothing in the data plays on the one in between: no kind 8 names a channel at or past the animation's kind 2 *(inferred)*. So these are sound channels, not threads |
| 2 (kind 6) | 4 | A mouth, a reference to a `LipsPicture` (0x42eb23) *(from the code)*; documented |
| 2 (kind 7) | 4 | Their help line, sound and file, u32 (0x42eb04, to +0x38); daphneAAvatar 464 in HD.MMA *(from the code)*; documented |
| 6 | 4 | Unread for every kind *(from the code)*; always 0 |

After the records, the constructor looks through the animation for a frame with
mark 3, the first fidget (0x42edd4, 0x42edf8) *(from the code)*; documented.

Not determined: nothing more in this class.

#### AvatarInstance (14 bytes, 28 entries)

A character placed in a scene. Read by the same constructor (0x42e980), its row given.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The `Avatar`, a reference (0x42e9e8) *(from the code)*: `@daphneAAvatar` |
| 4 | 4 | Point, x then y, two s16 (0x42ece1, to 0x406210) *(from the code)*: 375, 210 |
| 8 | 2 | Depth (0x42ecfb, to 0x406250) *(from the code)*: 401 |
| 10 | 4 | Their click lines, a reference to a `Dialog` entry, 0 for none (0x42ed14, 0x42ed19) *(from the code)*: `@daphneAvatarDialog`; Scrappy's is 0 |

Not determined: nothing.

#### Dialog (8 bytes, 65 entries)

What a character says when clicked. Each record is put on the character's list at
+0x24 as {sound, part} (0x42ed3f loop, 8-byte elements, 0x43b380).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The part they play while saying it, u32 (0x42ed49): 6 in 95 records, 7 in 16 (the credits' dialogs, and entries no `AvatarInstance` names, such as `daphneDialog`) *(from the code)* |
| 4 | 4 | The line, sound and file, u32; 65535 65535 (-1) is skipped (0x42ed5c, 0x42ed61) *(from the code)*: 121 in HD.MMA |

How it is used *(from the code)*: a click on a character that no rule takes
(normal state slot 7, 0x43e5b0; no rule found, 0x43e62f) calls 0x42fbf0:
- Busy (slot 3): nothing.
- Lines but no fidget part: the next line in turn, unless a line is being said (+0x138).
- A fidget part (3 to 5) but no lines: their next fidget (0x42f190).
- Both: while a line is being said, a fidget; else a coin (0x42b8d0, low bit): even says a line, odd fidgets.
- The lines go in turn from the first, wrapping (counter +0x30, 0x42f165), each said by slot 1 (0x42eee0) with its part, as a sequence's line is said with part 6 (0x440575).

Not determined: what the wrong-click and stand-again callbacks 0x42ff10 and 0x42ff20 do beyond ending the click.

#### CharacterWithSound (8 bytes, 19 entries)

A line and who says it, for the scene's idle and wrong-item lists. Read by 0x4349d0
(called from the scene's setup, 0x436581).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Person number, u32 (0x434a62) *(from the code)*: 2, Fred. The docs' "who, a 0" is this one 32-bit number |
| 4 | 4 | The line, sound and file, u32 (0x434a72) *(from the code)*: 6 in HD.MMA |

#### LipsPicture (6 bytes, 138 entries)

One mouth. Read in the Avatar's kind 6 case (0x42eb0e).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Picture and file, u32 (0x42eb3d) *(from the code)*: 142 in HD.MMP |
| 4 | 1 | Lips threshold, a byte (0x419c10 at 0x42eb62) *(from the code)*: 2 |
| 5 | 1 | A copy of byte 4 in all 138; not read *(from the code)* |

#### AnimationInstance (10 bytes, 21 entries)

An animation placed somewhere: the toolbar's Mystery Machine and Snack box, the
diary, the fruit stall's Scooby, fruit and crows. Read at 0x442af6 (toolbar),
0x43a0f7 and 0x43a235, and 0x44ad2f (fruit stall); the reference through 0x45d0f0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The animation, a reference (0x45d0f7) *(from the code)*: `@TOOLBAR_MM` |
| 4 | 4 | Point, x then y, two s16 (0x442b0b, 0x43a132) *(from the code)*: 530, 8 |
| 8 | 2 | Depth (0x442b23, 0x43a154) *(from the code)*: 201 |

#### PhysicsAnimationInstance (28 bytes, 9 entries)

The fruit stall's Scooby and fruit. Read by `PhysicsAnimation`'s constructor
(0x44ad10, vtable 0x4791bc); the update is 0x44aef0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its `AnimationInstance`, a reference *(from the code)*: `@fruit01AnimationInstance`. `fruit04PhysicsInstance` names `fruit03AnimationInstance`, so fruit 4 looks like fruit 3 *(inferred)* |
| 4 | 4 | Vertical speed, least, s32 (0x44ae16) *(from the code)*: -500. The dump shows it as `@theGameCenterScene`; it is a number |
| 8 | 4 | Vertical speed, most, s32 (0x44ae27): -300 (shown as `@up45LCursor`). A random value between the two (0x42b950) is the starting speed, +0x84, in pixels a second: y += v·t + g·t²/2, v += g·t, t in ms × 0.001 (0x44af17 to 0x44af55) *(from the code)*; negative is upward *(inferred)*. Scooby: 0, 0 |
| 12 | 8 | Its box: left, top, right, bottom, four s16 (0x44ad61, to +0x98) *(from the code)*: 0, 0, 15, 15 (fruit 1), 0, 0, 20, 20, Scooby 0, 0, 85, 225. It keeps x within the stage, 0 to width - right + left (0x44b1aa), and the floor is height - bottom + top (0x44b3b0) *(from the code)* |
| 20 | 4 | Sideways speed, least, u32 (0x44add1) *(from the code)*: 5, Scooby 2 |
| 24 | 4 | Sideways speed, most (0x44addd): 10, Scooby 2. A random value between them (0x42b950), +0x94, is pixels per tick times the direction, -1, 0 or 1 (0x44afa7) *(from the code)* |

A thrown fruit's direction (+0x90) is its crow's, +1 for the left crow
and −1 for the right, set as it is thrown (0x44d65e to 0x44d72e) *(from the code)*.
How it plays: [activities.md](../systems/activities.md#the-fruit-stall).

Not determined: nothing.

#### CommonApplicationData (20 bytes, 1 entry)

Read by `CommonStage`'s constructor (0x43c7d5 to 0x43c868).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | No-Snack sound pool, a reference (0x43c7d9) *(from the code)*; documented |
| 4, 8, 12 | 4 each | Fright chances 5, 10, 20 (0x43c826 to 0x43c846, to +0x4f0..+0x4f8) *(from the code)*; documented |
| 16 | 4 | **The main menu button's sound**, sound and file, u32, to stage +0x500 (0x43c863): 961 in Mummy.MMA, `SignIn_ButtonQuit.AIF` *(from the code)*; the name from `mmfw-list`. On a click on the toolbar's button 0 (0x43e9e6, table 0x43ec04), if it isn't -1 the scene sets its leaving state's scene to 8 and calls 0x435140, which plays the sound on the scene's own channel (0x4352b6) and then moves to that state, a `WaitForSoundToFinishState` (0x434c1a), which goes to scene 8 when the sound's channel says it has ended (0x41c4f0, 0x43fea0), or on Escape (0x43fe80); with -1 the stage goes to scene 8 at once (0x43eacc) *(from the code)*. Seen in the game: the menu comes 2.4 s after the click *(confirmed)* |

Not determined: what 0x435140's last argument (1) chooses; it picks dialog (5) or effects (6) volume for the sound (0x435225, 0x435246).

### The menus and the screens

Readers: 0x419c50 u32, 0x419c30 u16, 0x419c10 u8, 0x419ce0 u16 as a
bool, 0x419d80 a point (two s16), 0x419db0 a reference, 0x419d00 a
pointer into the text after the records. `0x419e30(row, offset, n, value)`
finds the n-th row from `row` whose u16 at `offset` is `value`; with n = -1
it returns `row` itself, which is how the kind/value lists below are read
row by row. Places are the scene numbers of `formats/sav.md`. "Says" is
`0x4352f0(sound, 0)`, the Dialog volume (variable 5); `0x4352f0(sound, 1)`
is the Sound Effects volume (variable 6). Going to a place is the stage's
slot 0x6c. Music is `0x43cb90(sound, flag)`: a new sound replaces the
one playing, the same one goes on, and -1 stops it (0x43cbd8, 0x41c410).

#### ThreeStateButton (26 bytes, 19 entries)

A button with three pictures. `ButtonScene`'s constructor (0x438660)
reads every row of the entry it is given; the mini computer reads its
own with the same layout (0x451470). Confirms `systems/screens.md`.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The button's id, passed to the scene state's click handler (slot 8) (0x4386bd, 0x451483) *(from the code)* |
| 4 | 2 | Its depth: 201 mostly, 301, 1201 (0x4386f5 area, 0x4514e1) *(from the code)* |
| 6 | 2, 2 | Its point (0x438756) *(from the code)* |
| 10 | 4 | Picture while the pointer is off it, 65535 for none (0x438741) *(from the code)* |
| 14 | 4 | Picture while held (0x438733) *(from the code)* |
| 18 | 4 | Picture while the pointer is over it (0x438725) *(from the code)* |
| 22 | 4 | Cursor over it: 100 arrow, 152, 154, 157, 159 paw (0x43877d) *(from the code)* |

The 19 entries: the main menu's 4, sign-in's 42, level's 3, sound's 1,
quit's 2, the board's 12, the diary's 2, the map's 1, and one jar each
for the rug game (id 21), food fight (0), bottle game (7), prize machine
(2, plus its stop button 1), boat puzzle (0), door puzzle (6), the mini
computer (`mcButtons` 12, and `mcLeftArrow` 9, `mcRightArrow` 10,
`mcTestData` 11), and the unused `theSphinxMiniComputerButtons` (0).

Not determined: nothing.

#### ThreeStateButtonList (4 bytes, 1 entry)

`mcGameButtons`, 3 rows: the mini computer's arrows and test button.
Read by the mini computer's constructor at 0x451ce6, from its record's
offset 12; each row's button is then read at 0x451470.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A `ThreeStateButton` entry; every row is read, each a button (0x451cbc to 0x451d82) *(from the code)* |

Not determined: nothing.

#### Slider (18 bytes, 3 entries)

`theMusicSlider`, `theDialogSlider`, `theEffectsSlider`. A
`SliderMolecule` (ctor 0x433150) made by the Sound screen.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | 201, not read by the ctor; a depth by its value *(inferred)* |
| 2 | 2, 2 | The track's left end, and the picture's point: 305, 281 for Music (0x433278, 0x4332ee) *(from the code)* |
| 6 | 2, 2 | The track's right end: 505, 281 (0x433308) *(from the code)* |
| 10 | 4 | The knob's picture, 1834 `SOscarabSlider` (0x433257) *(from the code)* |
| 14 | 4 | 100, given to the slider's mouse handler (0x4331fc, 0x441230); the cursor, the arrow, by the button's 22 *(inferred)* |

The scene sets every slider's range to 0 to 1024 (0x4334a0 with 0,
0x400, at 0x45aa17) and its position from variable 4, 5 or 6
(0x45aa3c). The 1 to 10 in `running.md` is not in the code read.

Not determined: whether offset 0 is read elsewhere.

#### CharacterToLetterMap (6 bytes, 1 entry)

`theLetterMap`, 37 rows, read by the Sign In constructor (0x44eb61 to
0x44ebda) into two maps: character to letter (+0x98) and letter to
character (+0xa8).

| Offset | Size | What it is |
|---|---|---|
| 0 | 1 | The character, `a` to `z`, `0` to `9` and space (0x44eb75, 0x44eb9d) *(from the code)* |
| 1 | 1 | The same character again; not read (0x44eb61 to 0x44ebda read byte 0 only) *(from the code)* |
| 2 | 4 | The letter's number, 6 to 42: the id of its button in `theSignInButtons` and its number in the fonts (0x44eb68, 0x44ebad) *(from the code)* |

Not determined: what byte 1 was for (an upper-case form, all equal here) *(guessed)*.

#### Letter (8 bytes, 2 entries)

`theSignInScrollFont` and `theSignInScrollHighlightFont`, 37 rows each:
a font, read by `TextDisplay`'s ctor (0x43216e) into a map by number.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The letter's number, 6 to 42, kept as 16 bits (0x432185) *(from the code)* |
| 4 | 4 | Its picture: 1808 `SignInScrollFont_a`, 1771 `SignInScrollFontHL_a` (0x432175) *(from the code)* |

Not determined: nothing.

#### TextDisplay (10 bytes, 1 entry)

`theSignInTextDiplay`, the name being typed. Read by the Sign In ctor
(0x44ea22 to 0x44ea58), made by 0x432100.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | Depth, 201 (0x450aa0 at 0x44ea58) *(from the code)* |
| 2 | 2, 2 | Its point, 219, 111 (0x450ab0 at 0x44ea44) *(from the code)* |
| 6 | 4 | Its font, a `Letter` entry (0x43b010 at 0x44ea27) *(from the code)* |

Not determined: nothing.

#### SelectableTextDisplay (22 bytes, 1 entry)

`theSignInScrollWindowTextDisplays`, 4 rows: the scroll's four lines of
saved players. Read by the scroll list (0x44f480), each line made by
0x432650 as two `TextDisplay`s and a picture.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | Depth, 201 (0x44f61f) *(from the code)* |
| 2 | 2, 2 | The text's point, 188, 169 to 268 (0x44f604) *(from the code)* |
| 6 | 4 | The font (0x44f5e0) *(from the code)* |
| 10 | 4 | The font when chosen, the highlight font (0x450ae0 at 0x44f5c4) *(from the code)* |
| 14 | 4 | A picture, 1632 to 1635 `SignInYellow_01` to `_04` (0x44f595); the bar behind a chosen line, by its name *(inferred)* |
| 18 | 2, 2 | That picture's point, 174, 168 (0x44f580) *(from the code)* |

Not determined: when the yellow picture shows, from the code.

#### Label (4 bytes, 7 entries)

A list of animation marks. Read as a u32 at 0 (prize machine at
0x45613f, into its +0x20; the boat puzzle's ropes).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A mark in an animation, or -1 for none. `rgDemoAnimations` 181 to 188 are marks of `RGlightsSpooky` and the others, one played at random (0x457757, 0x45776e); the ropes' `bpSpookyRopeUp`/`Down` 117 to 122 are marks of `IPropesSpooky` *(from the code)* |

Not determined: the boat puzzle's reader address; that the ropes' are played as marks is *(inferred)* from the marks matching.

#### Location (4 bytes, 3 entries)

`sdpHieroglyphLocationsSpooky` to `Spooktacular`, 3, 4 and 5 rows.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2, 2 | Where a hieroglyph is put on the door: 157, 50 and on (0x45ba07, given to 0x45b440) *(from the code)* |

Not determined: nothing.

#### Offset (4 bytes, 6 entries)

`rbgOffsetsEasy/Medium/Hard` (12, 16, 20 rows) and
`sdpRosettaStoneOffsets...` (3, 4, 5 rows). Read by 0x449720, a point.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2, 2 | A point. The rug game's are a grid, 113 to 431 by 47 to 279, read at 0x458f2e; the Rosetta stone's, 3, 88, 173 across and 0 down, each places a piece's picture at depth 301 (0x45b1e9, 0x45b21a) *(from the code)* |

The rug grid is where the rugs hang, as the Scenes page shows them
*(confirmed)*.

Not determined: whether the stone's offsets add to its point 195, 320.

#### Number (4 bytes, 0 entries)

No entries, and no reader: see [Box](#box-8-bytes-0-entries) *(inferred)*.

#### SignInScene (56 bytes, 1 entry)

`theSignInScene`, place 5. Ctor 0x44e870 (factory 0x403889); its state's
click handler 0x44f9d0 (switch 0x44fbb4) and idle handler 0x44fd10.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Background, 33 `BKGD_SignIn`, cursor 100 (0x44e964) *(from the code)* |
| 4 | 4 | Music, 1144 `GameCenter.aif`, played only when the application's flag +0x508 is set: set at start-up (0x4024d5), cleared once read (0x403894). So only the first Sign In of a run starts it (0x44e9dc) *(from the code)* |
| 8 | 4 | Buttons, `theSignInButtons` (0x44e885) *(from the code)* |
| 12 | 4 | The name's `TextDisplay` (0x44e9fa) *(from the code)* |
| 16 | 4 | The scroll's `SelectableTextDisplay`s (0x44eb0a) *(from the code)* |
| 20 | 4 | `theLetterMap` (0x44eb48) *(from the code)* |
| 24 | 4 | 1286 `SignInClick.AIF`, played on a free channel of the scene's own as a letter, 4 or 5 is clicked (0x44ec64, 0x44f0e1) *(from the code)* |
| 28 | 4 | 958 `SignIn_Intro`, said on coming in (0x44ece7), and when idle with no saved players (0x44fdc9) *(from the code)* |
| 32 | 4 | 959 `SignIn_NamePrompt`, said on Play with no name (0x44ef16), or by chance when idle (0x44fded) *(from the code)* |
| 36 | 4 | 957 `SignIn_DonePrompt`, said when idle with a name typed (0x44fd4f) *(from the code)* |
| 40 | 4 | 960 `SignIn_ShaggySavedGame`, said when idle with saved players, by chance (0x44fdb7) *(from the code)* |
| 44 | 4 | 956 `SignIn_ButtonPlay`, said on Play before going on (0x44ef9b, 0x44f024, by 0x435140) *(from the code)* |
| 48 | 4 | 961 `SignIn_ButtonQuit`, said on Quit, then place 4, the Quit screen (0x44fb95) *(from the code)* |
| 52 | 4 | 30,000 ms, the idle wait (0x44ed03, 0x433670) *(from the code)* |

Buttons: 0 Play, 1 Quit, 2 and 3 scroll the saved players up and down,
4 and 5 and 6 to 41 go to the name (0x44fa39, 0x44e6e0). Play with a new
name makes its save (0x43cc70) and goes to place 3, the level screen;
with a saved player chosen, it loads it (0x43cf80) and goes to the place
in variable 2 (0x44efe7). The idle handler draws 0 or 1 (0x44fd66): 0
says 959, 1 says 960 or 958.

Button 4 rubs out the last letter and 5 adds a space (0x44e6e0); how
the screen plays is in [menus.md](../systems/menus.md#sign-in).

Not determined: what calls the scroll's row handlers (0x44fbd0, 0x44fc60).

#### QuitScene (20 bytes, 1 entry)

`theQuitScene`, place 4. Ctor 0x455a60 (factory 0x403932), click
handler 0x455920.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Background, 29 `BKGD_Quit` (0x455b04) *(from the code)* |
| 4 | 4 | 65535, 65535: not read *(from the code)* |
| 8 | 4 | Buttons, `theQuitButtons` (0x455a72) *(from the code)* |
| 12 | 4 | Scooby, `QUITscooby`, an animation at depth 201 playing mark 2 (0x455f10, 0x455c91, 0x455cab) *(from the code)* |
| 16 | 4 | 50, `SCENE_EXIT_GAME`, gone to after Yes (0x455aa5, 0x455df6) *(from the code)* |

Button 0, Yes: Scooby plays mark 147; at its end the save is written
(0x43ced0) and the game goes to 50. Button 1, No: mark 148, then back to
the place in the stage's +0x188 (0x455e19). Over Yes, mark 146; over No,
145; off either, 2 (0x455e40 to 0x455e80), until one is clicked (+0x90).

Not determined: nothing.

#### SceneSplashScreen (10 bytes, 1 entry)

`theMoviesScene`, place 1, the logos. Ctor 0x439350 (factory 0x4028d8),
a list of kinds (u16 at 0) and values at 2 (switch 0x439864).

| Offset | Size | What it is |
|---|---|---|
| kind 0, value at 2 | 4 | Place gone to after: 2, the title (0x439406; used 0x439ab1, 0x439b42, 0x439d36) *(from the code)* |
| kind 1, value at 2 | 4 | Background picture (0x439426) *(from the code)*; none here |
| kind 2, value at 2 | 4 | Music, played with flag 1 (0x439501) *(from the code)*; none here |
| kind 3, value at 2 | 4 | Music, played with flag 0 (0x439564) *(from the code)*; none here |
| kind 4, value at 2 | 4 | A time in ms after which it goes on, if above 0 (0x439585, 0x43967d) *(from the code)*; none here |
| kind 5, value at 2 | 2 | Kept at +0x7c, never read (0x4395ad) *(from the code)*: here 0 |
| kind 6, value at 2 | 2 | Escape (command 5) or Space skips: here 1 (0x4395cc, 0x4399bc) *(from the code)* |
| kind 7, value at 2 | 4 | A film: where its name starts in the text after the records, 0, 12, 23 (0x4395e6) *(from the code)* |

A skip ends the film playing and starts the next, or goes on after the
last (0x4399e4, 0x439b1a).

Not determined: what the music flag is, whether it loops *(guessed)*.

#### SceneTitleScreen (10 bytes, 1 entry)

`theTitleScene`, place 2. Ctor 0x439f70 (factory 0x402911), kinds at 0
(switch 0x43a574).

| Offset | Size | What it is |
|---|---|---|
| kind 0, value at 2 | 4 | Place gone to: 5, Sign In (0x439ffd) *(from the code)* |
| kind 1, value at 2 | 4 | Music, flag 1 (0x43a04a) *(from the code)*; none here |
| kind 2, value at 2 | 4 | Music, flag 0: 1155 `Title_Screen_Music.AIF` (0x43a093) *(from the code)* |
| kind 3, value at 2 | 4 | Background, `theBackgroundInstance`: `TITLE_ScrollBkgd` at 0, 0, depth 201 (0x43a0b2) *(from the code)* |
| kind 4, value at 2 | 4 | Foreground, `theForegroundInstance`: `TITLE_Running` at depth 301 (0x43a1ef) *(from the code)* |
| kind 5, value at 2 | 4 | A picture, `copyrightPic`, 2039 at 65, 441, depth 501 (0x43a2c1) *(from the code)* |
| kind 6, value at 2 | 4 | A picture, `titleTextPic`, 2040 at 131, 4, depth 401 (0x43a402) *(from the code)* |

Both animations play mark 1 (0x43a546). The background's end
(0x43a720) or Escape (0x43a6b0) goes to the kind 0 place.

Not determined: nothing more.

#### SoundScene (32 bytes, 1 entry)

`theSoundScene`, place 9. Ctor 0x45a840 (factory 0x4038ec), click
handler 0x45a7e0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Background, 35 `BKGD_SoundOptions` (0x45a8cf) *(from the code)* |
| 4 | 4 | 1144, music: not read *(from the code)* |
| 8 | 4 | 1243 `RGbuttonHit.AIF`, played at the Sound Effects volume as the Effects slider moves (0x45acc5, 0x45ae99) *(from the code)* |
| 12 | 4 | 497 `Level_Spooky.AIF`, said at the Dialog volume as the Dialog slider moves (0x45acda, 0x45ae49) *(from the code)* |
| 16 | 4 | Buttons, `theSoundButtons`: the jar, id 0, which goes to place 8, the Main Menu (0x45a859, 0x45a7f2) *(from the code)* |
| 20 | 4 | Music slider, variable 4; moving it sets the music's volume at once (0x45a990, 0x45ade0, 0x43d820) *(from the code)* |
| 24 | 4 | Dialog slider, variable 5 (0x45aa9f, 0x45ae20) *(from the code)* |
| 28 | 4 | Effects slider, variable 6 (0x45abe8, 0x45ae70) *(from the code)* |

Not determined: nothing.

#### LevelScene (24 bytes, 1 entry)

`theLevelScene`, place 3. Ctor 0x44e330 (factory 0x403978), click
handler 0x44e270.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Background, 20 `BKGD_Level` (0x44e3ac) *(from the code)* |
| 4 | 4 | 1144, music: not read *(from the code)* |
| 8 | 4 | 497 `Level_Spooky`, said as the pointer comes over button 0 (0x44e3ba, 0x44e600) *(from the code)* |
| 12 | 4 | 495 `Level_Spookier`, over button 1 (0x44e3cc, 0x44e610) *(from the code)* |
| 16 | 4 | 496 `Level_Spooktacular`, over button 2 (0x44e3de, 0x44e620) *(from the code)* |
| 20 | 4 | Buttons, `theLevelButtons` (0x44e342) *(from the code)* |

A click on button 0, 1 or 2 puts it in variable 3, the level, writes
the save (0x43ced0) and goes to the place the stage's slot 0x78 gives
(0x44e2a7 to 0x44e327).

The stage's slot 0x78 gives 12, the camp (`MummyStage`, 0x403f70)
*(from the code)*.

Not determined: what the game state's slot 3, called before the save
is written, does (0x44e2f8).

#### MainMenuScene (20 bytes, 1 entry)

`theMainMenuScene`, place 8. Ctor 0x450bb0 (factory 0x40363e), click
handler 0x450af0 (switch 0x450ba0).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Background, 21 `BKGD_MainMenu` (0x450c23) *(from the code)* |
| 4 | 4 | 65535, 65535: not read *(from the code)* |
| 8 | 4 | 498 `MainMenu_NewMystery`, said as the pointer comes over button 2 (0x450c31, 0x44e600) *(from the code)* |
| 12 | 4 | 499 `MainMenu_Sound`, over button 3 (0x450c43, 0x44e610) *(from the code)* |
| 16 | 4 | Buttons, `theMainMenuButtons` (0x450bc2) *(from the code)* |

Buttons: 0 Play, back to the place in variable 2; 1 Quit, place 4; 2 New
Mystery, place 5, Sign In; 3 Sound, place 9 (0x450b03 to 0x450b5c).

Not determined: nothing.

#### CreditsScene (10 bytes, 1 entry)

`theCreditsScene`, place 7. Ctor 0x43aad0, state `CreditsSceneState`.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its `CommonInteractionScene`, `theCreditsCommonInfo`, read as a place's (0x43aae3, 0x4353c0) *(from the code)* |
| 4 | 4 | 51, `SCENE_BRAND`, kept in the state's +0x14 (0x43ab48) *(from the code)* |
| 8 | 2 | Bool, 0: whether the state's slot 5 (0x43aa90) goes to that place (0x43ab55) *(from the code)* |

Not determined: what event slot 5 of the state is. With 0 it does
nothing; the credits' own sequences must lead on *(inferred)*.

#### ActivityScene (10 bytes, 7 entries)

The base of the six puzzle scenes, ctor 0x439010, called only by their
ctors. Kinds at 0, values at 2. Kind 0's buttons go to `ButtonScene`
(0x43903c); then the loop (0x43906b) reads 1 to 3.

| Offset | Size | What it is |
|---|---|---|
| kind 0, value at 2 | 4 | Buttons (0x439023, 0x43903c) *(from the code)* |
| kind 1, value at 2 | 4 | Background, cursor 100 (0x439123) *(from the code)* |
| kind 2, value at 2 | 4 | Music, flag 1; 65535, 65535 stops the music (0x439104) *(from the code)* |
| kind 3, value at 2 | 4 | Place gone back to on leaving, at +0x74: the base state's button 0 (0x43fe26), and each puzzle's leaving (0x4487f7, 0x459797, ...) *(from the code)* |

The 7 entries:

| Entry | Read by | Background | Music | Back to |
|---|---|---|---|---|
| `rbgActivityScene` | rug game 0x4584f1 | 46 `BKGD_RugGame` | 1139 `Bizarre` | 22, rug booth |
| `pfActivityScene` | bottle game 0x453ec1 | 34 `BKGD_SodaFountain` | none: stops | 24, pizzeria |
| `rgActivityScene` | prize machine 0x455f51 | 31 `BKGD_Redemption` | 1151 `PizzaParlor` | 24, pizzeria |
| `bpActivityScene` | boat puzzle 0x446051 | 17 `BKGD_IshmaelPuzzle` | 1140 `BoatTheme` | 28, dock |
| `mcActivityScene` | mini computer 0x450e71 | 22 `BKGD_MiniComputer` | 1153 `SphinxExterior` | 33, Sphinx rear |
| `sdpActivityScene` | door puzzle 0x45af81 | 37 `BKGD_SphinxHieroglyphs` | 1153 | 33, Sphinx rear |
| `theSphinxMiniComputerScene` | nothing: no entry names it | 22 | 1153 | 33 |

Not determined: nothing.

#### PageSetList (10 bytes, 1 entry)

`theDiaryPages`, 5 rows, a kind/value list. Confirms `screens.md`.

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | 0, the kind; not compared, as the row is found with n = -1 (0x449d60) *(from the code)* |
| 2 | 2 | The spread's mark in `TDdiary`, 3 to 7 (0x449d68) *(from the code)* |
| 4 | 6 | 0: the rest of the value's room, not read *(from the code)* |

#### DiaryScene (16 bytes, 1 entry)

Confirms `screens.md`: 0, 65535 65535, not read; 4 buttons (0x449e88);
8 animation; 12 pages (0x449fca).

#### MapScene (24 bytes, 1 entry)

Confirms `screens.md`: 0 to 16 the five pictures (0x44a361 to
0x44a41d), 20 the buttons (0x44a209).

#### SuspectsAndCluesScene (32 bytes, 1 entry)

Confirms `screens.md`: reads at 0, 8, 12, 16, 20, 24, 28 (0x45d621,
0x45e431, 0x45e2ce, 0x45d538, 0x45e46b, 0x45e308, 0x45e4da); 4 is not read.

#### SuspectInformation (12 bytes, 5 entries)

Confirms `screens.md`: 0 the suspect's number (0x45d70a), 4 its poster's
button (0x45d730, 0x45e826), 8 its line (0x45e845), all u32.

#### SuspectList (10 bytes, 1 entry)

`theSuspects`, 5 rows, named at the application's +0xc4 (0x45d68c). A
kind/value list: 0 a u16 kind, 0, not compared; 2 the
`SuspectInformation` (0x43ae70 at 0x45d6b2); 6 to 9, 0, not read
*(from the code)*.

#### ClueList (10 bytes, 1 entry)

`theClues`, 29 rows, named at the application's +0xc8 (0x45d8f0). The
same layout as `SuspectList`, 2 the `ClueInformation` *(from the code)*.

#### ClueInformation (32 bytes, 29 entries)

Confirms `scripts.md` and `screens.md`: 0 number (0x45d93c), 4 suspect
(0 to 5), 8, 12, 16 pictures (0x45dab7 to 0x45dad5), 20 text, 24 line
(0x45e85b; the treasure's is 481 in `HD.MMA`), 28 level (0x4015f1).

### The fruit stall, the mini computer and the prize machine

Readers found from the RTTI vtables (`SceneFoodFight` 0x4792ec, `SceneMiniComputerGame`
0x479700, `SceneRedemptionGame` 0x479ce0). Getters: 0x419c50 u32, 0x419c30 u16,
0x419db0 reference, 0x419d80 point (two i16), 0x419d40 rectangle (four i16),
0x419c80 float (two u16, low half first). 0x401ba0 / 0x419e30 with -1 returns the
row itself, so in keyed records the row's own kind word is not checked again.
Sounds are played with 0x41add0 + 0x41c9c0; names below are from `Mummy.MMA` /
`Mummy.MMP` (file 0) and `HD.MMA` (file 10000), by entry number.

#### FruitList (10 bytes, 1 entry)

The fruit thrown in the fruit stall's game, `theThrownFruit` (8 rows); read by
`SceneFoodFight`'s constructor, kind 6 (0x44c264).

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | 0 in every row; not read (0x419e30 with -1 skips the key) *(from the code)* |
| 2 | 4 | A `PhysicsAnimationInstance`, as `fruit01PhysicsInstance`; added to the scene's fruit list (0x44c27f, 0x445360) *(from the code)* |
| 6 | 4 | 0 in every row; not read *(from the code)* |

The fruit are used in turn, round and round: each throw takes the next and builds a
`FruitPhysicsAnimation` from it (0x44d58a to 0x44d606) *(from the code)*.

Not determined: nothing.

#### TimerBirdList (10 bytes, 1 entry)

The five crows on the tents' ropes that time the game, `theTimerBirds`; read by
kind 11 (0x44c535).

| Offset | Size | What it is |
|---|---|---|
| 0 | 2 | 0; not read *(from the code)* |
| 2 | 4 | An `AnimationInstance` (`FFtimerBird` at its point, depth 201), made a `TimerBirdAnimation` (0x44b8b0) and added to the list at scene+0x88 (0x44c5eb) *(from the code)* |
| 6 | 4 | 0; not read *(from the code)* |

Not determined: nothing.

#### FoodFightScene (10 bytes, 1 entry)

`theFoodFightScene`, the fruit stall's catching game. Keyed rows: a u16 kind, then 8
bytes; the entry has 25 rows, one of each kind. Read by `SceneFoodFight`'s constructor 0x44bc40, a switch on the kind (table
0x44cebc). Kind 24 is read by the scene factory instead (0x4039c8). "Bytes 2.." below
count from the row's start; the kind is at 0, 2 bytes.

| Offset | Size | What it is |
|---|---|---|
| kind 0: 2 | 4 | The background picture: 15, `BKGD_FruitToss.PICT`, at 0,0, depth 0 (0x44be3f, 0x425270) *(from the code)* |
| kind 1: 2 | 4 | The music: 1152, `ShopsandBooths.aif`, given to the application (0x44bf27, 0x43cb90) *(from the code)* |
| kind 2: 2 | 4 | The foreground picture, `theForegroundPicture` (`Picture`: picture 100 `FFcanopyMask`, at 0,0, depth 1101), drawn over the fruit (0x44bf53) *(from the code)* |
| kind 3: 2 | 4 | The place gone back to at the end: 21 (scene+0xe0, 0x44c0ce; used 0x44d20a) *(from the code)*; already in running.md |
| kind 4: 2 | 4 | Scooby: `scoobyPhysicsInstance`, built with its animation (0x44b050) at scene+0x84; his animation's point (300,200) also seeds the pointer object at scene+0x78 (0x44c1e6) *(from the code)* |
| kind 5: 2 | 4 | Scooby's speed, a float: 39322, 16025 = 0x3e99999a = 0.3, pixels a millisecond toward the pointer's x (to Scooby's +0xbc, 0x44cbed; used 0x44b1fa) *(from the code)* |
| kind 6: 2 | 4 | The fruit, `theThrownFruit` (`FruitList`) (0x44c232) *(from the code)* |
| kind 7: 2 | 4 | The point a fruit is thrown from when the crow flies with direction +1 (the left crow, flying right): 249,152 (scene+0xc8, 0x44c2c0; used 0x44d68b) *(from the code)* |
| kind 8: 2 | 4 | The same for direction -1 (the right crow): 402,136 (scene+0xd0; used 0x44d6f2) *(from the code)* |
| kind 9: 2 | 4 | The left crow, `birdLeftAnimationInstance` (`FFbirds`, depth 401), with marks 49 and 50 and direction +1 given by the code (0x44c311, 0x44b5e0) *(from the code)* |
| kind 10: 2 | 4 | The right crow, `birdRightAnimationInstance`, marks 47 and 48, direction -1 (0x44c3e9) *(from the code)* |
| kind 11: 2 | 4 | The timer crows, `theTimerBirds` (0x44c4d2) *(from the code)* |
| kind 12: 2 | 6 | The timer's period by level: 10000, 7500, 5000 ms (0x44c62c, by variable 3) *(from the code)*; in running.md |
| kind 13: 2 | 4 | Gravity, 1000, made a float (global 0x4cd4c8, 0x44c70d) *(from the code)*; in running.md |
| kind 14: 2 | 4 | The physics thread's period, 20 ms (scene+0xd8, 0x44c736) *(from the code)*; in running.md |
| kind 15: 2 | 8 | The basket's box from Scooby's point: 5, 10, 60, 30 (Scooby's +0xa8, 0x44c7b2) *(from the code)*; in running.md |
| kind 16: 2 | 4 | The counter's digit pictures, `theCounterPictures` (`RawPictureList`, 1166 to 1175, `Number01_0001`...), a two-digit counter (0x44c815, 0x432dd0) *(from the code)* |
| kind 17: 2 | 8 | The two digits' points: tens at 64,128, units at 74,128 (0x44cc0b, 0x44cc2d); the counter's depth is 1201, from the code (0x44cc38), and it starts at variable 0, the Snacks (0x44cc61) *(from the code)* |
| kind 18: 2 | 6 | The crows' least time between flights by level: 4000, 3000, 2000 ms (scene+0xa8, 0x44c927) *(from the code)*; in running.md |
| kind 19: 2 | 4 | The catch lines, `theCatchDialogSounds`, played in turn on the voice channel, if it is free (0x44c9ab, 0x44d4a5) *(from the code)* |
| kind 20: 2 | 4 | The catch effects, `theCatchEffectSounds` (`FFfruitInBasket_01`...), in turn on the effects channel (0x44ca50, 0x44d510) *(from the code)* |
| kind 21: 2 | 4 | `theRandomSounds` (352 to 366, Shaggy's lines): read into a list at scene+0x108 (0x44caf5), and freed (0x44d03b); no code was found that plays them *(from the code)* |
| kind 22: 2 | 4 | 4300, kept at scene+0x120 (0x44cb99); nothing reads it back *(from the code)*. A time in ms between random lines *(guessed)* |
| kind 23: 2 | 4 | The opening line: sound 345, `30_1_j.aif`, played on the voice channel as the scene is made; the game starts when it ends (callback 0x44d750 starts the timer and the flights) (0x44cbb8, 0x44ccdb to 0x44cd91) *(from the code)* |
| kind 24: 2 | 4 | The buttons, `theFoodFightButtons` (the jar, depth 1201 at 587,4): found by the factory (0x4039c8) and given to the button scene's constructor (0x438660); the switch skips it (0x44cbd3) *(from the code)* |

Not determined:
- Who plays Shaggy's lines heard in the game ("Zoinks!", "Go left!"), if not this
  scene: kinds 21 and 22 are never used by `SceneFoodFight`'s code.
- What the voice and effects channels' volume settings 5 and 6 are (0x44ccc5, 0x44ce04).

#### SceneSphinxInterior (8 bytes, 0 entries)

No entries. No class of that name is in the program's RTTI, and no reader was found;
`theSphinxInteriorScene` is a `GenericScene`.

Not determined: its fields.

#### MiniComputerGameLandmark (16 bytes, 30 entries)

A landmark in Starry's mini computer game, ten for each level. Read at 0x451925
to 0x451959 into a 20-byte object, the 8 used in a game.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its large picture, shown one at a time, centred on the scene's point at offset 4: 619, `MCobjectLgLvl_1_01.pict` (0x451925; drawn 0x4522a0) *(from the code)* |
| 4 | 4 | Its small picture, put in a slot: 649, `MCobjectSmLvl_1_01.pict` (0x451934) *(from the code)*; that it is the slot's is *(inferred)* from the name |
| 8 | 4 | The cursor shown while it is carried: 108, `landmarkCursorSpooky01`'s number (0x451944; set as the application's cursor, +0x4ec, at 0x452a9b) *(from the code)* |
| 12 | 4 | Its rank: 9 for `mcLandmarkSpooky01` to 0 for `...10`, 0 to 9 for *Spookier*, and 0 to 4, 6, 5, 7 to 9 for *Spooktacular* (0x451954) *(from the code)* |

The 8 drawn are reranked 0 to 7 in their ranks' order (0x4519ce to 0x451a01), and
*Test Data* wants rank *i* in slot *i*, counted from the left (0x452ba5 to 0x452bce)
*(from the code)*. With running.md's "tallest first", rank 0 is the tallest *(inferred)*.

Not determined: which landmark each picture is.

#### MiniComputerGameLandmarkList (4 bytes, 3 entries)

A level's ten landmarks, `mcSpookyLandmarks` and the others: one reference a row.
All rows are read (0x4517e6 to 0x451818), then 8 are drawn at random without
repeats (0x42b950, 0x458320), in the order drawn; the first drawn is shown first
(scene+0xf0 = 0) *(from the code)*.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A `MiniComputerGameLandmark` *(from the code)* |

Not determined: nothing.

#### MiniComputerGameLevel (4 bytes, 1 entry)

`mcLevels`, 3 rows: the row is the level, by variable 3 (0 *Spooky* to 2) (0x4517a2
to 0x4517b6).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | That level's `MiniComputerGameLandmarkList` *(from the code)* |

Not determined: nothing.

#### MiniComputerGameSlot (8 bytes, 1 entry)

`mcSlots`, the eight boxes, row 0 at the left. Read at 0x451bf5 to 0x451c25 and given
to the `Slot` constructor 0x450fb0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The point the landmark's small picture is put at, depth 201: 73,393 (0x450feb, 0x425210) *(from the code)* |
| 4 | 4 | The top left of the slot's highlight, picture 615 `MCslotHL` from the scene's offset 20, depth 301; its box is the picture's size from there: 69,393 (0x451220) *(from the code)* |

Not determined: nothing.

#### MiniComputerGameScene (72 bytes, 1 entry)

`theMiniComputerGameScene`. The scene (0x450e40) reads offset 0; the rest is read by
`MiniComputerAttributesDescription` (0x4515e0).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | `mcActivityScene` (`ActivityScene`), given to its base (0x450e4d, 0x439010) *(from the code)* |
| 4 | 4 | The point the shown landmark's large picture is centred on: 316,220 (0x451a03; 0x4522df) *(from the code)* |
| 8 | 4 | The levels, `mcLevels` (0x45178b) *(from the code)* |
| 12 | 4 | The game's buttons, `mcGameButtons`: left arrow, right arrow, *Test Data* (0x451ca8, 0x451470) *(from the code)* |
| 16 | 4 | The slots, `mcSlots` (0x451b42) *(from the code)* |
| 20 | 4 | The slots' highlight picture: 615, `MCslotHL.PICT` (0x451b5a) *(from the code)* |
| 24 | 4 | 22, which is `BKGD_MiniComputer.PICT`'s number, as the activity scene's background; no reader found *(from the code)* |
| 28 | 4 | The first-visit instructions: sound 31, `40_9_01_st.aif` (Starry), played on entering while the save's scenes seen don't have place 37, its own, which is then set (0x451762, 0x430f50, 0x452859) *(from the code)* |
| 32 | 4 | An idle line: 32, `40_9_02_1_st.aif` (0x452957) *(from the code)* |
| 36 | 4 | The other idle line: 34, `40_9_03_2_st.aif`; one of the two is played at random after 30 s of no play (counter 0x7530 less 30 a tick, 0x4528e0) *(from the code)* |
| 40 | 4 | The wrong-order lines, `mcIncorrectSounds` (33, 35), one at random after a failed *Test Data* (0x451635, 0x452bea) *(from the code)* |
| 44 | 4 | The solved line: 36, `40_9_05_1_st.aif`; then variable 22 is set to 1 (0x452d93, 0x452dce) *(from the code)* |
| 48 | 4 | 1198, `PDAPictureAppear.aif`, effects channel (0x452cca) *(from the code)* |
| 52 | 4 | 1199, `PDAPopIntoPlace.aif`, a landmark put in a slot (0x452105) *(from the code)* |
| 56 | 4 | 1197, `PDALeftButton.aif`, left arrow, which shows the one before (0x452afa) *(from the code)* |
| 60 | 4 | 1201, `PDARightButton.aif`, right arrow (0x452b59) *(from the code)* |
| 64 | 4 | 1202, `PDATestButton.aif`, *Test Data* (0x452b76) *(from the code)* |
| 68 | 4 | 1200, `PDAQuitButton.aif`, quitting (0x452e0d) *(from the code)* |

Not determined:
- Offset 24 has no reader.
- Nothing else: the channels are told apart by their volumes, +4 at
  variable 5, the lines', and +8 at variable 6, the effects' (0x451d8a,
  0x451d9a) *(from the code)*. How it plays:
  [activities.md](../systems/activities.md#the-mini-computer).

#### RedemptionGamePrize (16 bytes, 5 entries)

A prize in the prize machine. Read by `RedemptionGameAttributesDescription`
(0x4560a0) into a `Prize` (vtable 0x479d24). Already in scripts.md; confirmed.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its kind, 0 to 3 (to +0x14, 0x456368): 0 adds six Snacks, 3 sets flag 84 and leaves, 1 and 2 do nothing more (0x457d1e, 0x457d39) *(from the code)*. Not its window: that is by the scene's offset it comes from, below |
| 4 | 4 | The picture in its window: 1189 `RGprizeScarab.PICT` (0x45630b) *(from the code)* |
| 8 | 4 | The point the picture is drawn at, depth 201: 250,118 (0x456327, 0x411a70) *(from the code)* |
| 12 | 4 | The animation played when it is won: `RGprizeScarab` (to +0x18, 0x456378) *(from the code)* |

Its window and its flag are given by the scene's offset it comes from, not by the
record: the top left and 80 for offset 4, the top right and 81 for 8, the bottom
right and 82 for 16 or 20, the bottom left and 83 for 12 (0x45638e, 0x4563e8,
0x456575, 0x4566aa, 0x45687f) *(from the code)*. How it plays:
[activities.md](../systems/activities.md#the-prize-machine).

Not determined: nothing.

#### RedemptionGameScene (104 bytes, 1 entry)

`theRedemptionGameScene`, the prize machine. The scene (0x455f20) reads offset 0;
the rest, 0x4560a0 to 0x456bc0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | `rgActivityScene` (`ActivityScene`), given to its base (0x455f2d, 0x439010) *(from the code)* |
| 4 | 4 | The scarab prize, `rgScarab`, built unless flag 80 is set (0x4562b8) *(from the code)* |
| 8 | 4 | `rgCheeseburger`, unless flag 81 (0x45642e) *(from the code)* |
| 12 | 4 | `rgScoobySnacks`, unless flag 83 (0x456738) *(from the code)* |
| 16 | 4 | `rgSandburger`, unless flag 82; this or offset 20, by a random 0 or 1 each set-up (1: this) (0x4565dd) *(from the code)* |
| 20 | 4 | `rgSandStatue`, the other (0x4565ea) *(from the code)* |
| 24 | 4 | The attract parts, `rgDemoAnimations` (`Label` 181 to 188): marks of the lights; when the lights' part ends, one at random is played (0x456100; 0x45774b, 0x45781b) *(from the code)* |
| 28 | 4 | Mark 191 of the lights, played afresh at 0x457a50 *(from the code)*; the bulbs flashing while the machine waits for *Stop* *(inferred)* |
| 32 | 4 | Mark 180: one way round (0x457abc) *(from the code)* |
| 36 | 4 | Mark 179: the other way round; each play takes 180 or 179 at random (0x457aaa to 0x457ad6) *(from the code)* |
| 40 | 4 | Mark 189, played when the light stops at a place whose prize is still there (0x457ca1); with none there, the game goes to its missed state (0x457cb4) *(from the code)* |
| 44 | 4 | Mark 190, played in the last state, all four won (0x457eca) *(from the code)*; every bulb lit, as running.md saw *(inferred)* |
| 48 | 4 | `RGlightsSpooky`, the lights at *Spooky* (0x4569a7) *(from the code)* |
| 52 | 4 | `RGlightsSpookier`, at *Spookier*, by variable 3 (0x4569a3) *(from the code)* |
| 56 | 4 | `RGlightsSpooktacular` (0x45699f) *(from the code)* |
| 60 | 8 | The coin slot's box: 128,340 to 286,402, a drop zone (0x456912, 0x433720) *(from the code)*; where the coin is dropped *(inferred)* |
| 68 | 4 | Mark 178 of the coin sign, `RGinsertCoin`: the blinking part (0x4578e6, 0x457a36) *(from the code)*; waiting for a coin *(inferred)* |
| 72 | 4 | Mark 177 of the coin sign, played as a coin goes in, before item 3 is taken and flag 89 set (0x457949 to 0x457972) *(from the code)* |
| 76 | 4 | The coin sign, `RGinsertCoin` (overlay `RGinsertCoin_Overlay.PICT` at 205,348) (0x458460) *(from the code)* |
| 80 | 4 | 14 in `HD.MMA`, `Saloon_390A2_2_SHAGGY.AIF`, on the voice channel when neither channel is busy, on event 0 (0x4579a0) *(from the code)*; Shaggy saying there's no coin *(guessed)* |
| 84 | 4 | 1256, `RGmachineIdle.AIF`; no reader found *(from the code)* |
| 88 | 4 | 28, `40_8_01_1_sc.aif` (Scooby), as the coin goes in (0x4577bf) and again after each 33 s of no play (0x457c11) *(from the code)* |
| 92 | 4 | 1254, `RGcoinDrop.AIF`, as the coin goes in (0x457921) *(from the code)* |
| 96 | 4 | 1243, `RGbuttonHit.AIF`, *Stop* pressed (0x457b0e) *(from the code)* |
| 100 | 4 | 1255, `RGloseGame.aif`, a miss (0x457c59) *(from the code)* |

The lights' cues 1 to 5 are each tied to the scene's callback 0x4299e0 with 0 to 4
(0x456a06 to 0x456aea) *(from the code)*. The save's scenes seen for place 26, its
own, is tested and set as a first visit (0x456268, kept at +0x100), but nothing in
the scene reads it after *(from the code)*.

Not determined:
- Offset 84 has no reader.
- The depth of the lights and the coin sign, which the scene doesn't set.

### The bottle game, the rug game, the Sphinx's door and the pulley puzzle

Getters used below: 0x419c50 a u32, 0x419c80 a float, 0x419d80 a point
(two s16), 0x449720 the same point by way of 0x419d80, 0x419db0 a
reference, 0x45d0f0 a reference at offset 0, 0x455790 a reference at
offset 4. "Variable 3" is the level (0 *Spooky*, 1 *Spookier*, 2
*Spooktacular*). Each game's scene record is read by its attributes
object, built by the game object that the scene's constructor makes.

**The bottle game.**

#### PizzeriaFountainBottleSequence (4 bytes, 0 entries)

No entry has this class, and the program has no reader for it: see
[Box](#box-8-bytes-0-entries) *(inferred)*. The bottle game's tune is a
`PizzeriaFountainSequence`.

Not determined:
- What it was for.

#### PizzeriaFountainBottle (12 bytes, 12 entries)

One bottle, read by its constructor 0x454010, which makes it an
animation object that takes clicks.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The bottle's number, 0 to 5 from the left: the id its click gives the game, and what the tune is compared with (0x4540cd, 0x454d30); `pfBottle01Level03` 0 *(from the code)* |
| 4 | 4 | Its animation, a reference: `PSFbottle01` to `06`. Given no depth, so at 0, an animation's first (0x4066fb, 0x4069e0); its part 1 played to start (0x454029, 0x4541cc); mark 137 is played as it is struck, by the tune or by a click (0x454c21, 0x454d50) *(from the code)* |
| 8 | 4 | Its note, a sound in `Mummy.MMA`: 1217 `Note1.AIF` to 1224 `Note8.AIF`, played with mark 137 (0x454040, 0x454c3a) *(from the code)* |

Not determined:
- Whether mark 2 of `PSFbottle01` is the pointer over it. Nothing in
  the game's code seen plays it. The cursor over a bottle is 102
  (0x454173).

#### PizzeriaFountainBottleList (4 bytes, 2 entries)

A level's six bottles, read by 0x454280.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A bottle, a reference. Only rows 0 to 5 are read: the count is fixed at 6 (0x454389, 0x45441c); `pfBottlesLevel0102` row 0 `pfBottle01Level0102` *(from the code)* |

Not determined:
- Nothing.

#### PizzeriaFountainSequence (4 bytes, 3 entries)

The tune to play back, read by 0x454280.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A bottle's number, one row a note, in order; every row is read (0x454494). `pfSequenceLevel01`: 0, 1, 2, 1, 0 *(from the code)* |

Not determined:
- Nothing.

#### PizzeriaFountainLevel (12 bytes, 1 entry)

`pfLevels`, a row for each level; the row read is variable 3 (0x454324,
0x45434e).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The bottles, a `PizzeriaFountainBottleList` (0x45434e) *(from the code)* |
| 4 | 4 | The tune, a `PizzeriaFountainSequence` (0x45442d) *(from the code)* |
| 8 | 4 | The whole tune's sound, 1225 to 1227 `BottleSong1.AIF` to `3` (0x4544e3). It plays first; when it ends the game strikes the tune's bottles in turn, then the player plays (0x454ba0, 0x454c10, 0x454c70) *(from the code)* |

Not determined:
- Nothing.

#### PizzeriaFountainScene (28 bytes, 1 entry)

`thePizzeriaFountainScene`, read by 0x454280. The sounds are in
`Mummy.MMA` (file 0).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The scene's `ActivityScene`, `pfActivityScene` (0x453e9d) *(from the code)* |
| 4 | 4 | The levels, `pfLevels` (0x454331) *(from the code)* |
| 8 | 4 | The first visit's line, 9 `40_4_01_1_b.aif`. Played only while the save's scenes seen don't have place 25, which the game then sets (0x4544bf, 0x430f50, 0x454b57) *(from the code)* |
| 12 | 4 | The line after a wrong bottle, 11 `40_4_03_1_e.aif`; the tune is then shown again (0x454e9d, state 5 goes to 2) *(from the code)* |
| 16 | 4 | The line on winning, 10 `40_4_02_1_e.aif`, after variable 21 is set to 1; the game then leaves (0x454ed0, 0x454f77) *(from the code)* |
| 20, 24 | 4, 4 | Two lines, 636 `15_31_01_1_V.aif` and 637 `15_31_02_1_e.aif`: one is picked at random when the player clicks the way out (button 7), and the game leaves when it ends (0x454fb0, 0x455070) *(from the code)* |

How it plays: [activities.md](../systems/activities.md#the-bottle-game).

The game plays these lines as sounds alone, with no character's part,
so the scripts don't say who speaks them. Their files' last letters say
it: 9 is Bob's (b), 10, 11 and 637 Edna's (e), 636 Velma's (V). In the
sequences, which name the speaker of each line, the 498 lines whose
files end in a speaker's letter all end in their speaker's: b in Bob's
3, e in Edna's 5, v in Velma's 88, and so on for the rest of the cast
*(inferred)*.

Not determined:
- Nothing.

**The rug game.**

#### RugBoothGameRug (8 bytes, 24 entries)

A rug, read by its constructor 0x458640. Each is made twice, once
from each pile (0x458e3f to 0x4590f4).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The pair's number: two rugs turned over match when theirs are equal (0x45868e, 0x45936e); `rbgRugEasy04` 3 *(from the code)* |
| 4 | 4 | Its animation, a reference: `RBrugsEasy_01`. Made at depth 301, part 2 played to start (0x4586f1, 0x458730, 0x45873c). Its states play parts 152 and 153 (0x458a80, 0x458aa0) *(from the code)* |

Part 152 turns it over, ending on its face, and 153 back, as their
pictures show on the Scenes page *(confirmed)*. How it plays:
[activities.md](../systems/activities.md#the-rug-game).

Not determined:
- Its area for clicks.

#### RugBoothGameStack (8 bytes, 1 entry)

`rbgStacks`, the two piles that matched rugs go to; row 0 for one rug
of each pair, row 1 for the other.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The part the rug plays when its pair is matched, 154 and 155, and so which pile: the cue 5 handler takes it less 154 (0x458f53, 0x459465, 0x458a17) *(from the code)* |
| 4 | 2, 2 | The step each rug on the pile is moved by from the last, subtracted: (0, 5), each 5 pixels higher and 1 deeper (0x458f0d, 0x458a35 to 0x458a74) *(from the code)* |

Not determined:
- Where the piles start: the code starts both at 0, 0 (0x458e10), so
  the place must be in parts 154 and 155 themselves *(inferred)*.

#### RugBoothGameRugList (4 bytes, 3 entries)

A level's rugs.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A rug, a reference; every row read, each making two rugs (0x458ecb). 6, 8 and 10 rows for the three levels *(from the code)* |

Not determined:
- Nothing.

#### RugBoothGameLevel (16 bytes, 1 entry)

`rbgLevels`, a row for each level; the row read is variable 3
(0x458b72).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A picture, drawn at depth 201: 1042 `RBropes_4` at *Spooky*, 1041 `RBropes_3` at the others (0x458bbe, 0x458c0d) *(from the code)*; that it is the ropes the rugs hang on is *(inferred)* from the names |
| 4 | 2, 2 | Its point, 0, 0 (0x458be7) *(from the code)* |
| 8 | 4 | The rugs, a `RugBoothGameRugList` (0x458c5d) *(from the code)* |
| 12 | 4 | The rugs' places, an `Offset` list (12, 16 and 20 points); each rug made takes one of them at random, none twice (0x458c79, 0x458e80, 0x458f2e) *(from the code)* |

Not determined:
- Nothing.

#### RugBoothGameScene (12 bytes, 1 entry)

`theRugBoothGameScene`, read by 0x458af0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The scene's `ActivityScene`, `rbgActivityScene` (0x4584cd) *(from the code)* |
| 4 | 4 | The piles, `rbgStacks` (0x458ca4) *(from the code)* |
| 8 | 4 | The levels, `rbgLevels` (0x458b88) *(from the code)* |

The game also tests the save's scenes seen for place 23, its own, and
sets it, as a first visit (0x458b52, 0x430f50) *(from the code)*.
The first visit changes only Joseph's line on coming in, 663 rather
than 664 (0x4598e0, 0x45990c) *(from the code)*.

Not determined:
- Nothing.

**The Sphinx's door.**

#### SphinxDoorPuzzleHieroglyph (20 bytes, 30 entries)

A group of symbols, read by 0x45b440 as a three-state button on the
wall, and by the Rosetta stone (0x45b0c0) for its own picture of it.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its number, 0 to 9, compared with the stone's order when clicked (0x45b4a0, 0x45c504) *(from the code)* |
| 4 | 4 | Its picture while the pointer is off it: 1419 `SDPhieroglyphBU_01` (0x45b45d) *(from the code)* |
| 8 | 4 | Its picture while held down: 1399 `SDPhieroglyphBD_01` (0x45b450) *(from the code)* |
| 12 | 4 | Its picture while the pointer is over it: 1409 `SDPhieroglyphBH_01` (0x45b46c). The order is the buttons' (0x431d30, as for `ThreeStateButton` at 0x43871e); depth 201, cursor 100 *(from the code)* |
| 16 | 4 | Its picture on the stone: 1429 `SDProsettaStoneImage_01`, at depth 301 (0x45b1b6) *(from the code)* |

Not determined:
- Nothing.

#### SphinxDoorPuzzleHieroglyphList (4 bytes, 3 entries)

A level's ten groups of symbols, ten rows each.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A hieroglyph, a reference. On the first visit, with the save's scenes seen not having place 32, its own, level + 3 of the ten are drawn at random, none twice, in the order drawn; they are kept in the game's progress (the save's hieroglyphs) and the place is set seen (0x45b684 to 0x45b7f2, 0x430f50). Later visits use the kept ones *(from the code)* |

Not determined:
- Nothing.

#### SphinxDoorPuzzleRosettaStone (16 bytes, 3 entries)

The stone, read by 0x45b0c0. It shows the kept hieroglyphs in the order
drawn, and that is the order to press them in.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | How many groups it shows: 3, 4, 5 (0x45b0f0) *(from the code)* |
| 4 | 4 | Where each goes from its point, an `Offset` list: `sdpRosettaStoneOffsetsSpooky` 3, 88, 173 across (0x45b164, 0x45b1e9) *(from the code)* |
| 8 | 4 | A picture at depth 201: 65535, 65535, none (0x45b2f5) *(from the code)* |
| 12 | 2, 2 | Its point: 195, 320 at *Spooky*, 150, 320 and 120, 320 (0x45b14c) *(from the code)* |

Not determined:
- Nothing.

#### SphinxDoorPuzzleLevel (12 bytes, 1 entry)

`sdpLevels`, a row for each level; the row read is variable 3
(0x45b6a1).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The ten hieroglyphs, a `SphinxDoorPuzzleHieroglyphList` (0x45b6bc) *(from the code)* |
| 4 | 4 | The wall's places, a `Location` list, 3 to 5 points at 50 down. The kept hieroglyphs are put at them in a new random order each time the scene is set up; a click gives the place's number (0x45b8f7, 0x45b9a8, 0x45b9ff) *(from the code)* |
| 8 | 4 | The stone, a `SphinxDoorPuzzleRosettaStone` (0x45b862) *(from the code)* |

Not determined:
- Nothing.

#### SphinxDoorPuzzleScene (36 bytes, 1 entry)

`theSphinxDoorPuzzleScene`, read by 0x45b5b0. The sounds are in
`Mummy.MMA`.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The scene's `ActivityScene`, `sdpActivityScene` *(from the code)* |
| 4 | 4 | The levels, `sdpLevels` (0x45b671) *(from the code)* |
| 8 | 4 | The sound of a right press, 1272 `SDPhieroglyphClick.aif` (0x45b615, 0x45c524) *(from the code)* |
| 12 | 4 | The sound of a wrong press, 1271 `SDPhieroglyphButtonPush.aif` (0x45b625, 0x45c559) *(from the code)* |
| 16 | 4 | The sound of the pointer coming over a group, 1273 `SDPhieroglyphRollover.aif` (0x45b635, 0x45beae) *(from the code)* |
| 20 | 4 | The first line on coming in, 988 `18_22_01_1_f.aif`; played each time, before the next (0x45b5f4, 0x45c0fa, 0x45c420) *(from the code)* |
| 24 | 4 | The second line, 989 `18_22_01_2_v.aif`; then the player plays (0x45b5e7, 0x45c14a) *(from the code)* |
| 28, 32 | 4, 4 | Two lines, 1005 `18_24_01_1_v.aif` and 1006 `18_24_02_1_f.aif`: after a wrong press one is picked at random, and every pressed group is let go (0x45baf1, 0x45bb16, 0x45c591 to 0x45c5b4) *(from the code)* |

When every group is pressed the game goes to its next state (0x45c5d8),
which sets flag 63, takes item 11, the Poinsettia Stone, and goes back
to place 33 (0x45c680); buttons 5 and 6 leave as it is (0x45c5e1,
0x45c660) *(from the code)*. How it plays:
[activities.md](../systems/activities.md#the-sphinxs-door). The speakers, f
Fred and v Velma by the files' names, are *(guessed)*.

As it is set up the scene gives item 11 back, which the sequence that
came in took (0x45b69c, 0x430e60) *(from the code)*.

**The pulley puzzle.**

#### BoatPuzzleFish (20 bytes, 4 entries)

A kind of fish, read by the fish's constructor 0x446260 for each fish
in a basket.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its picture, 441 `IPfishPurple_14lb` (0x446270) *(from the code)* |
| 4 | 4 | The cursor while it is held, 104 to 107 (0x4462b6, 0x448fed) *(from the code)* |
| 8 | 4 | Its weight, a float: 0.25, 0.5, 1, 2 (0x4462a9) *(from the code)* |
| 12 | 4 | The sound as it is taken, 1190 `IPgrabFish.aif` (0x4462d0, 0x448fa4) *(from the code)* |
| 16 | 4 | The sound as it is put down, in a barrel or back in its basket, 1191 `IPplaceFish.aif` (0x4462c3, 0x44736f, 0x4469ef) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzleCounterweight (8 bytes, 17 entries)

A counterweight, read by the barrel's constructor 0x446a60 with the
barrel it hangs against.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its label, a picture, 456 `IPnum_2`, drawn at the barrel animation's layer 83, one deeper (0x446f62 to 0x446f93) *(from the code)* |
| 4 | 4 | Its weight, a float: 0x40000000, 2 (0x446adf). The barrel's fish are added on each fish in or out; more than it is state 1, equal state 2 (0x4473f3 to 0x447440, 0x447620) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzlePileOfFish (40 bytes, 4 entries)

A basket, read by 0x4463d0.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its fish's weight, a float, 0.25 (0x446436) *(from the code)* |
| 4 | 2, 2 | Where its first fish is drawn: 86, 395 (0x446405) *(from the code)* |
| 8 | 2, 2 | The step from one fish to the next: 2, −7 (0x446420); the fish are made from that point by it, each one less deep, from count + 401 (0x44648c to 0x446513) *(from the code)* |
| 12 | 4 | The fish, a `BoatPuzzleFish` (0x44646d) *(from the code)* |
| 16 | 4 | The basket's picture, 408 `IPfloorBasket_01`, at depth 400 (0x446558) *(from the code)* |
| 20 | 2, 2 | Its point, 55, 358 (0x44657d) *(from the code)* |
| 24 | 4 | A picture in front of the fish, at count + 402: 434 `IPtrayMask_01` (0x446605) *(from the code)* |
| 28 | 2, 2 | Its point, 60, 407 (0x446628) *(from the code)* |
| 32 | 4 | The weight's label, at count + 403: 455 `IPnum_1_4` (0x4466b3) *(from the code)* |
| 36 | 2, 2 | Its point, 89, 415 (0x4466d6) *(from the code)* |

A click is taken only on a fish that is also on the basket's picture
(0x4468d0) *(from the code)*.

Not determined:
- Nothing.

#### BoatPuzzleFishCount (4 bytes, 9 entries)

How many fish each basket has in a set, a row a basket, in the order of
`bpPilesOfFish`.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The count (0x448302); `bpFishCountSpooky02`: 0, 0, 3, 4 *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzlePileOfFishList (4 bytes, 1 entry)

`bpPilesOfFish`, the four baskets.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A basket, a reference; every row read (0x4482dc) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzleCounterweightList (4 bytes, 9 entries)

A set's counterweights, a row a barrel; how many rows is how many
barrels hang (0x44814f to 0x448265).

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A counterweight, a reference; row *i* goes with `bpBuckets` row *i* (0x448174, 0x448197) *(from the code)* |

Row 0's barrel, `bpBucket01`, is `IPpulley_05`, whose barrel is at the
right (its layer 4 at 473 across), so the counterweights show from the
right *(inferred)*: that is why play showed them reversed.

Not determined:
- Nothing.

#### BoatPuzzleRope (16 bytes, 3 entries)

The rope that lifts Ishmael, read by 0x447a70.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its animation, `IPropesSpooky`, at depth 301, part 2 played to start (0x447b51, 0x447b7c, 0x447b8e) *(from the code)* |
| 4 | 4 | The parts going up, a `Label` list read by the stage the rope is at: 117, 118, 119, then 65535 (0x447ac0, 0x447e77) *(from the code)* |
| 8 | 4 | The parts going down, the same: 65535, 122, 121, 120 (0x447ad4, 0x447e27) *(from the code)* |
| 12 | 2, 2 | Ishmael's place below the rope: he is drawn at its layer 5's point less this, 35, 137 (0x447af7, 0x447c90, 0x447ea0) *(from the code)* |

The rope goes up a stage for each barrel more that balances, and down
for each fewer (0x448790) *(from the code)*.

Not determined:
- Nothing.

#### BoatPuzzleLevel (12 bytes, 3 entries)

A level's three sets. One row is drawn at random, 0 to 2, each time
the puzzle is set up (0x44808b to 0x4480a7) *(from the code)*.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The fish counts, a `BoatPuzzleFishCount` (0x44828d) *(from the code)* |
| 4 | 4 | The counterweights, a `BoatPuzzleCounterweightList` (0x448128) *(from the code)* |
| 8 | 4 | The rope. Only row 0's is read, whichever set is drawn; the three rows name the same (0x4483c5) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzleLevelList (4 bytes, 1 entry)

`bpLevels`, a row for each level.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A `BoatPuzzleLevel`; the row read is variable 3 (0x448044, 0x448071) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzleBucket (12 bytes, 5 entries)

A barrel, read by 0x446a60.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its animation, `IPpulley_05` for row 0 down to `IPpulley_01` (0x446ab6) *(from the code)* |
| 4 | 2, 2 | Where the first fish goes, from its layer 4's point: 46, 105, with the fish centred across and standing on it (0x446af4, 0x447280 to 0x447312) *(from the code)* |
| 8 | 2, 2 | The step for each fish after: 0, −5 (0x446b20, 0x447324) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzleBucketList (4 bytes, 1 entry)

`bpBuckets`, five barrels; only as many as the set's counterweights are
made.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | A barrel, a reference (0x44818d) *(from the code)* |

Not determined:
- Nothing.

#### BoatPuzzleScene (40 bytes, 1 entry)

`theBoatPuzzleGameScene`, read by 0x447f80.

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | The scene's `ActivityScene`, `bpActivityScene` (0x44602d) *(from the code)* |
| 4 | 4 | The levels, `bpLevels` (0x44805e) *(from the code)* |
| 8 | 4 | The baskets, `bpPilesOfFish` (0x448275) *(from the code)* |
| 12 | 4 | The barrels, `bpBuckets` (0x448110) *(from the code)* |
| 16 | 4 | Ishmael's animation, `IPIshmaelDialog`, for his object (0x4480d5, 0x4479c0) *(from the code)* |
| 20 | 4 | A picture at depth 1101, 432 `IPropePulleyMask_03` (0x44848e) *(from the code)* |
| 24 | 2, 2 | Its point, 57, 0 (0x4484af) *(from the code)* |
| 28 | 4 | A picture at depth 1102, 413 `IPmastCloth` (0x44852f) *(from the code)* |
| 32 | 2, 2 | Its point, 26, 0 (0x448550) *(from the code)* |
| 36 | 4 | The line as the puzzle starts, 22 `40_7_01_1_i.aif` in `Mummy.MMA`, played each time by the first state, with the wait cursor (0x447fae, 0x448cf0) *(from the code)*; Ishmael's, by the i, is *(guessed)* |

The game also tests the save's scenes seen for place 29, its own, and
sets it, as a first visit (0x447ffc, 0x44800f), but nothing in the
puzzle reads it after *(from the code)*. How it plays:
[activities.md](../systems/activities.md#the-pulley-puzzle).

Not determined:
- Nothing.

## In Reluva

`readSceneLayout()` and the other readers in `formats/scenes.cpp` read
the fields the scene player and the screens use. From this page:

- **What can be clicked** starts on its part 1. A click plays its next
  part, 2 and on, as many as its third number says, then 2 again. It
  does nothing while that part plays, and isn't tried against the
  scene's logic statements.
- **The fright** is rolled when what can be clicked is clicked, not
  when an exit is taken.
- **A character clicked** with no logic statement for them says their
  next click line, from their `Dialog`, playing its part. If they have
  idle parts as well, a coin is tossed between a line and an idle part,
  and while a line is said they fidget.
- **Logic statement kind 12** is whether its number isn't 0.
- **The main menu's button** plays its sound, and once it ends goes to
  place 8, which the viewer notes but doesn't play.
- **`MummyApplication`'s scenes:** `game/places.cpp` picks the scene for
  a place, as the stage's maker does, and the viewer opens it when an
  exit or a sequence goes there.

The menus and the activity games are played by the game's own program,
in the interpreter ([running.md](../systems/running.md)), so their
fields are not read by Reluva's own code.

## Sources and checks

- **The code:** each class's reader in `Scooby.exe`, found by its
  constructor or by the class's name, and the code that uses what it
  keeps.
- **The data:** every entry of each class in `Mummy.mms`, read with
  `mms-dump` and `mms-classes`, and the sounds' and pictures' names with
  `mmfw-list`.
- **Unit tests:** `scoobydoo.unit.scripts`, case *clickables*, on
  scripts built in the test; every clickable's animation in the game has
  its part 1.

## Open questions

The fields no code was found to read, and what each class's
"Not determined" says above. Among them:

- What `Box`, `Number` and `PizzeriaFountainBottleSequence` were for:
  no entry has them and the program has no reader for them.
  `ObjectAndSequence` has none either; its reader is kind 18's.
