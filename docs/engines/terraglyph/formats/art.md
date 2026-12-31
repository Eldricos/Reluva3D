# TerraGlyph: the art file (`TGIFILE.ART`)

> **Status:** partial · **Code:** `src/engines/terraglyph/formats/art.cpp`, `src/engines/terraglyph/formats/draw_order.cpp` · **Checked on:** the English GSP CD's file, every picture drawn (December 2026) · **Confidence:** the layout inferred from the data; the pixels from the code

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
which gives every animation an owner. The program never needs to: it
finds an animation's key by its name (0x4343c0, "Failed to locate
ID") and plays its number, the key's low bits, from the animations of
the object it's asked to play it on (0x431758), so the key's object
bits aren't read *(from the code)*. The directory lists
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
points to it, 993 steps in all. They're where the object can be
pointed at and clicked: a step without one can't be. The pointer is
on it when it's inside the box, its edges left out, and inside the
four-sided shape the points make, by how many of its sides a line
from it crosses (0x432080, 0x431fd0); 4 is how many points *(from the
code)*. In Reluva, with
the pointer held on a drawbridge flag whose loop has a hit area in one
step of four, the program found the flag under it in about a quarter
of the frames *(confirmed)*. `art-object` marks the steps that have
one with `*`.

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
its size, a box (x, y, width and height, 16 bits each), then rows:
how many rows alike, how many numbers follow, then gaps and lengths
in turn across the row. One of 20 bytes, a box alone, is all of it.
The outer one's box is the frame's; the inner one's is a pixel in on
each side. 5,144 frames have both, 554 only the inner, 58 only the
outer, and one neither. Reluva doesn't read them yet.

They're what the pointer is tested against on an object that's drawn
as a picture rather than played as an animation (0x432130), with its
hit areas for the animated ones (above). Within one of the picture's
frames' boxes, it's on the object where the frame's pixel there isn't
see-through, or where it's in a length of the outer outline or the
inner one. A frame whose field at 16 has a low byte other than 0 is
tested by its outlines alone (0x432208, 0x438f40) *(from the code)*:
three do, one of 257 in `OBJ_FADETEST` and two in the Guest Book's
name field. The other ten that aren't 256 are 0, in hot spots.

### A room's block

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its size |
| 8 | 4 | `0x90000000` and the room's number shifted up 20 bits |
| 12 | 2 | Width: 640, or 1,280 in two rooms that scroll |
| 14 | 2 | Height: 480 |
| 16 | 4 | 2, or 1 in 10 rooms; not worked out |
| 0x80 | 4 | Where its background's picture is: 16 bytes, as an object's, the frame's offset last |
| 0x84 to 0xa4 | 4 each | 0 in every room: the program reads ten such pictures from 0x80, a layer each ([Drawing a room](#drawing-a-room)) *(from the code)* |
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
| 136 | 4 | 1 to 437; not worked out, and not the order they're drawn in ([Drawing a room](#drawing-a-room)) *(from the code)* |
| 140 | 8 | 0 |

The background follows them. It's 640 by 480; the two that scroll,
`ROOM_Title_Screen` and `ROOM_Ghost_Spot`, are 1,920 by 480. One room's
background is plain pink.

## Behaviour

### Drawing a room

The program keeps what it shows as a tree. Each object has a parent
and a number, its key. A parent keeps its children by key, highest
first, and a new child goes after those with a key equal to its own
(0x431c70). The renderer takes the tree front first, and each picture
covers what comes after it (0x43a930). So among one parent's children
the highest key is in front, and of two with the same key the first
made. A child whose key is at least its parent's is drawn in front of
the parent, the rest behind it (0x431d30). All of this is
*(from the code)*.

Loading a room, the program makes one layer for each picture its block
names at 0x80 to 0xa4. Layer *n*'s key is −110,000 + 10,000 *n*, and
its parent is the room (0x436bcb). No room has more than the first
layer, its background. Then it makes the objects in the file's order.
The room's own code goes first and may make an object itself (0x436c93);
the rest are made by their kind in `object.ini` (0x408f90):

| Kind | Parent | Key |
|---|---|---|
| `inventoryobject` | The background | −100 |
| `requiresobject` | The background | 0 |
| `exitobject` | The background | −1,000 |
| `clickableobject` | The layer its `layer` names, the background if it has none; the room if no such layer exists | Its `priority`, 0 if it has none |
| A character, `OBJ_` and one of 20 names, with or without `_` and a letter after; and `OBJ_GHOST` | The background | Its y less 200 |
| Anything else | The room | 0 |

So the characters stand in front of the background and of each other
by where they stand. An object of the room's own, such as a table's
front, covers them all. About 20 rooms' own code places some objects
differently: on the drawbridge, the flags, the gate and its overlay are
the background's, at keys 0 and −1 (0x426a80), behind the gang. In the
dining room, the mug is the room's at 1,000, in front of the table
(0x40ff66). Traced as the drawbridge and the dining room load, the keys
are as above *(confirmed)*.

## In Reluva

`ArtFile` (`src/engines/terraglyph/formats/art.h`) reads the header and
the directory, and a room's or an object's block when asked, with their
frames. The hosted game reads the file itself.

The data viewer draws a room as the game first shows it, in the
program's order (`formats/draw_order.cpp`). Each object shows the
first step of its animation, its picture's offset from the object's
point. The objects that rooms' own code places differently are in a
table there, as the code was read. Drawn so, every one of the 35 rooms a longplay
of the original shows with the gang or the room's own objects is
layered as the original draws it *(confirmed)*. Among them are the
drawbridge, the dining room, the wizard's game, the maze's centre and
the royal gallery. Where the pictures differ, the longplay shows a room
later on: the flags as the puzzle has left them, Brad in the
arena's armour pile, Maria's trays laden.

The screens built mostly in code were compared with Reluva's hosted
game, which runs the original program, as each came up *(confirmed)*:
the title, the Guest Book, the main menu, the options, the difficulty,
the quit screen, the maze's map, Brad's armour, Ewan's board, the
knights' game, the hedge maze and the credits. All are layered alike.

Brad's armour pieces are stacked again once his room has loaded
(0x41f2f2). Each difficulty has a list of the pieces, front first
(0x41eec6): piece *n* is the one whose animation ends in *n*. The first
listed gets the count as its key and the last gets 1, all in front of
Brad himself (−10 to −8). Traced on *Spookier*, the eight pieces' keys
follow its list *(confirmed)*; the other two lists are
*(from the code)*.

| Difficulty | Pieces, front first |
|---|---|
| *Spooky* | 1, 3, 5, 6, 2, 4 |
| *Spookier* | 3, 2, 7, 5, 4, 8, 1, 6 |
| *Spooktacular* | 2, 3, 4, 9, 6, 5, 1, 10, 8, 7 |

Some screens make their own pieces in place of the file's, and the
viewer shows the file's. The knights' game makes its own mugs, and the
options screen one sword for each setting. The Guest Book doesn't draw
the file's red boxes where its names go.

`ROOM_Big_Head` is the close-up a conversation cuts to, and places
nothing of its own: its code puts up a background for the room the
gang are in, then the speaker's big body and mouth. The background
depends on who's speaking: `OBJ_BIG_HEAD_BG_P16` has one picture behind
a suspect, another behind Velma, another behind Fred and Daphne. The
longplay has four: the jester in the hall of doors, Ewan in the
kitchen, Brad in the second arena and the ending in the treasury, with
the culprit's clues as pictures of their own. In Reluva, Ewan's, from
a save in the kitchen, matches the longplay's frames at a median
difference of 4 to 5 levels, as near as the video's compression allows
*(confirmed)*. The viewer can't show the close-ups, having nothing in
the file to draw. `ROOM_Ghost_Spot` and `ROOM_Cheat` were reached in
Reluva too (see [running the game](../systems/running.md)): the chase
matches the longplay's *(confirmed)*. The viewer
plays the animations at ten steps a second, a rate of Reluva's own, as
the file gives no times.

| Command | What it does |
|---|---|
| `reluva-tool terraglyph art-list <file>` | Lists the rooms and objects, with their blocks and names |
| `reluva-tool terraglyph art-room <file> <room> <file.png>` | Writes a room's background, and lists the objects it places |
| `reluva-tool terraglyph art-object <file> <object> <folder>` | Writes an object's frames, and lists its animations, `*` marking a step with a hit area |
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
  The draw order was read from `Scooby.exe`'s code, and its keys
  traced with `reluva-tool terraglyph play -trace` as the drawbridge
  and the dining room loaded. Each room the viewer draws so was
  compared with the closest frame of it, found by its picture, in a
  longplay of the original on Windows, published on YouTube (video
  `lOh_45DBjPo`).

## Open questions

- The fields of a room's block not worked out (16, 0xa8 and 0xac).
- How long each step of an animation lasts.
- What a placed object's 136th byte is for.
