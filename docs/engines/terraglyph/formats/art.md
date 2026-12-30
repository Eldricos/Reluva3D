# TerraGlyph: the art file (`TGIFILE.ART`)

> **Status:** partial · **Code:** `src/engines/terraglyph/formats/art.cpp` · **Checked on:** the English GSP CD's file, every picture drawn (December 2026) · **Confidence:** the layout inferred from the data; the pixels from the code

## Overview

All the game's pictures are in one file of 109 MB, `TGIFILE.ART`, in the
CD's `scooby` folder: 53 rooms, each a background and the objects it
places, and 433 objects, each its frames and animations. The directory
names each room, object and animation, as `ROOM_P31_KST`,
`OBJ_KST_KNIGHT1` and `ANIM_KST_KNIGHT1WALKS`. `object.ini`
calls them by those names.

The file is laid out in blocks of 2 KB. Numbers are little-endian, but
for the pixels.

## Layout

| Blocks | What |
|---|---|
| 0 to 63 | The header: where each room and object is, and the directory |
| 64 to 42,017 | The objects, one after another |
| 42,018 to the end, 55,852 | The rooms |

### The header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many rooms: 53 |
| 4 | 4 a room | Where its block is: its first block in the top 18 bits, how many it is in the low 14 |
| then | 4 | How many objects: 433 |
| then | 4 an object | The same |
| then, 1,952 | 4 | How many names: 1,634 |
| then | 0x44 a name | A key, 4 bytes, then the name in 64, ended by a zero |

The directory ends at 113,068. Then come zeros, then some leftover
bytes of the tool that made the file, which are not read.

Each room or object starts where the one before it ends. A key's top
four bits say what it names:

| Kind | How many | The rest of the key |
|---|---|---|
| 1, a room | 53 | Its number |
| 2, an object | 433 | Its number |
| 3, an animation | 1,148 | Its object's number shifted up 20 bits, then its own number in that object |

An animation's key ORs its object's number into the kind's bits, so it
doesn't hold the number's ninth bit. Objects 75 (`OBJ_KST_KNIGHT1`) and
331 (`OBJ_SUSPECT_CLUE_INFO`) both give `0x34b00000`. 177 objects share
their animations' keys that way. But every animation's name begins with
its object's, less `OBJ_`: `ANIM_KST_KNIGHT1WALKS`,
`ANIM_SUSPECT_CLUE_INFOBRAD_COUPON`. Reluva settles the owner by that,
which gives every animation an owner *(inferred)*. The directory lists
the rooms, then the objects, then the animations.

### An object's block

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its size: where its last part ends |
| 4, 8 | 4 each | How many animations, and where the list of where each is |
| 12, 16 | 4 each | The same for its pictures |
| 20, 24 | 4 each | The same for its hit areas |
| 28, 32 | 4 each | The same for its frames |

Each list holds offsets in the block.

**An animation** is 4 bytes of its size, 2 of how many steps, 2 of
flags (2 in two animations, else 0), then 12 bytes a step:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 0, in all but two steps |
| 4 | 4 | Its picture: 8 in the top four bits, the object's number in the next nine, then the picture's number in the object |
| 8 | 4 | Its hit area's offset, or 0 |

**A picture** is a frame placed. It's 16 bytes: 16, 1, then where the
frame's top left goes from the object's point, as two signed 16-bit
numbers, then the frame's offset. 110 pictures are 8 bytes, 8 and 0:
nothing is shown at that step.

**A hit area** is 32 bytes: 32, 4, a box (x, y, width and height, 16
bits each), then four points of its outline. Each step that has one
points to it, 993 steps in all; perhaps they're where the object can be
clicked *(guessed)*.

### The frames

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its size |
| 4 | 2 | Width |
| 6 | 2 | Height |
| 8 | 4 | Where its inner outline is, from the frame's start, or 0 |
| 12 | 4 | Where its outer outline is, or 0 |
| 16 | 4 | 256, in all but 13 |
| 20 | 4 | 0 |
| 24 | | The pixels |

The pixels are 16-bit, 5-6-5, high byte first, rows top to bottom. A
pixel whose high byte is 0xF0 starts a run: the next byte is how many,
and the two after are the pixel to repeat. The program draws frames that
way (0x43a72d), and writes them so (0x43a790): runs of three or more,
and any pixel whose high byte is 0xF0 as a run of one. Pixel 0 is
see-through. The colours were checked by eye on the rooms and the
characters. In two frames the last run goes past the frame's end; the
reader stops at the last pixel.

The two outlines follow the pixels, each padded to 4 bytes. Each is
its size, a box, then a row at a time a repeat count and a list of
gaps and lengths. The outer one's box is the frame's; the inner one's
is a pixel in on each side. They are the frame's shape, for working out
what the mouse is over *(guessed)*. 5,144 frames have both, 554 only the
inner, 58 only the outer, and one neither. Reluva doesn't read them yet.

### A room's block

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its size |
| 8 | 4 | `0x90000000` and the room's number shifted up 20 bits |
| 12 | 2 | Width: 640, or 1,280 in two rooms that scroll |
| 14 | 2 | Height: 480 |
| 16 | 4 | 2, or 1 in 10 rooms; not worked out |
| 0x80 | 4 | Where its background's picture is: 16 bytes, as an object's, the frame's offset last |
| 0xa8, 0xac | 4 each | 1, and the offset of a record near the block's end; not worked out |
| 0xc0 | 4 | How many objects it places |
| 0xc4 | 4 | Where they are: 0xd8 |

Each placed object is 0x94 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 64 | The object's name |
| 64 | 64 | The animation it shows at first |
| 128 | 4 | 0 |
| 132 | 2 | x |
| 134 | 2 | y |
| 136 | 4 | 1 to 437: in most rooms the order they're drawn in, lower behind, but not in all ([In Reluva](#in-reluva)) *(inferred)* |
| 140 | 8 | 0 |

The background follows them. It's 640 by 480; the two that scroll,
`ROOM_Title_Screen` and `ROOM_Ghost_Spot`, are 1,920 by 480. One room's
background is plain pink.

## Behaviour

How the program draws a room and its objects, and in what order, is not
yet traced.

## In Reluva

`ArtFile` (`src/engines/terraglyph/formats/art.h`) reads the header and
the directory, and a room's or an object's block when asked, with their
frames. The hosted game reads the file itself.

The data viewer draws a room as the game first shows it: its background,
then each object it places, lower 136th bytes first. Each shows the
first step of its animation, its picture's offset from the object's
point. Drawn so, the drawbridge has the gang in front of the gate and
the flags, standing where the game's own screen has them, and the town,
the souvenir shop, the royal gallery and the wizard's bedroom are
layered as the original draws them in a longplay of it *(confirmed)*.
Two rooms aren't: in the dining room the original draws the table
(`OBJ_P12_DINING_ROOM_OVERLAY`, 21) over the gang (297 to 330) and
Maria (167), and in the wizard's game the bottles (`OBJ_WFR_BOTTLES`,
202) over the table (`OBJ_WFR_TABLE`, 208), and the viewer draws each
pair the other way round. Reluva's hosted game draws both as the
original does. The flags
differ: the game shows them as the puzzle has left them. The viewer
plays the animations at ten steps a second, a rate of Reluva's own, as
the file gives no times.

| Command | What it does |
|---|---|
| `reluva-tool terraglyph art-list <file>` | Lists the rooms and objects, with their blocks and names |
| `reluva-tool terraglyph art-room <file> <room> <file.png>` | Writes a room's background, and lists the objects it places |
| `reluva-tool terraglyph art-object <file> <object> <folder>` | Writes an object's frames, and lists its animations |
| `reluva-tool terraglyph art-check <file>` | Draws every background and frame, and says which it can't |

## Sources and checks

- **Where the facts come from:** the English GSP CD's file, and
  `Scooby.exe`'s code for the pixels.
- **How it was checked:** `art-check` draws all 53 backgrounds and all
  5,757 frames of the 433 objects. Each frame's pixels end where its
  inner outline starts. The 59 with none end at the outer one or at the
  frame's end, and two runs go past their frame's last pixel. Each
  room's 8th byte holds its own number; the backgrounds, and the
  knight's frames in the Knights of the Snack Table, looked right.
  `terraglyph.unit.art` checks the reader on a file built in the test.
  Six rooms, drawn from the file by their 136th bytes, were compared
  with the same rooms in a longplay of the original on Windows,
  published on YouTube (video `lOh_45DBjPo`).

## Open questions

- The fields of a room's block not worked out (16, 0xa8 and 0xac).
- How long each step of an animation lasts.
- The outlines' layout in full, and what the program does with them.
- Whether the hit areas are where an object can be clicked.
- What else decides the order a room's objects are drawn in, where the
  136th byte's order isn't the original's: the dining room's table and
  the wizard's bottles.
