# Star Trek: Starfleet Command II: the interface's pictures (`sprites.q3`)

> **Status:** partial · **Code:** `src/engines/sfc/formats/sprite_archive.cpp` · **Checked on:** English retail 1.0, its one file (19,353 images) · **Confidence:** confirmed unless marked

## Overview

`Assets/Sprites/sprites.q3` (78,253,026 bytes in 1.0) holds every
picture of the interface: screens' backgrounds at 640x480, 800x600 and
1600x1200, buttons in each of their states, icons, the map's symbols,
ships' outlines for the systems display. The images lie back to back
from the start of the file; after them, a section of the interface's
objects (buttons, groups, animations) refers to each image by its size
and its offset. The images are read, and every object's fields, as the
program reads them: enough to draw any screen as it stands before the
program fills it in, and to know what each piece of text shows and what
the program connects each object to.

## Layout

All numbers are little-endian.

### The file's header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MDM!` |
| 4 | 2 | 0x99 (153), the same number that tags each object record, so perhaps a version *(inferred)* |
| 6 | 2 | 0x100 |
| 8 | 2 | 0x10 |
| 10 | 4 | where the objects' section starts (75,464,798 in 1.0) |

The first image's header follows at 14.

### An image

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | width |
| 2 | 2 | height |
| 4 | 2 | x of its hot spot, from its left: the point placed where an object puts the image (half the width in 18,580 of the 19,353) |
| 6 | 2 | y of that point, from its top |
| 8 | 2 | 0 in every image |
| 10 | 2 | bits a pixel: 16 (18,935 images) or 8 (418) |
| 12 | 2 | 255 in every image |
| 14 | 2 | 2 in every image |
| 16 | 4 | the size of the rest, after these 20 bytes |
| 20 | 512 | 8-bit images only: their palette, 256 colours in RGB555 |
| then | 4 x height | where each row's codes start, from the end of this table, in the codes' units (16-bit words, or bytes for an 8-bit image) |
| then | | the rows' codes, to the image's end |

The next image starts straight after: header, size field and the 20
bytes add up to the end of the last image, which is where the objects'
section starts.

### A row's codes

Each row is a run of codes, which cover its width exactly. In a 16-bit
image a code is 16 bits, its top two bits the kind and the other 14 a
count; in an 8-bit image a code is a byte, two bits and a 6-bit count.

| Kind (top bits) | What follows | Meaning |
|---|---|---|
| 0 | count pixels | the pixels, as they are |
| 1 | one pixel | the pixel, count times |
| 3 | nothing | count pixels left transparent |

Kind 2 isn't used. A pixel is RGB555 (bit 15 unused, then 5 bits each
of red, green and blue), or, in an 8-bit image, a byte indexing its
palette.

### The objects

From the header's offset to the end: the section's size (to the file's
end: 2,788,228 bytes in 1.0) and its count of records (32,789), then the
records. Each starts the same way:

| Offset | Size | What |
|---|---|---|
| 0 | 2 | its kind |
| 2 | 4 | its number: 1, 2, 3... in the file's order |
| 6 | 2 | 0x99 |
| 8 | 4 | its name's length (0 for none) |
| 12 | n | the name |

The 0x99 is the version the record was written by: the program reads
the class that follows the name only from 0x99 on (at 0x678ec0)
*(from the code)*. Each kind has its own reader, which the program
picks from a table by the kind (at 0x679c20) *(from the code)*; each was followed
through, and every record of both 1.0 (32,789) and 2.0.3.6 (33,056)
reads by them to exactly its end *(confirmed)*. Strings and lists below
are a 32-bit length or count, then their contents.

| Kind | Records | Named | Class (for example) | What, by the names and classes *(inferred)* |
|---|---|---|---|---|
| 1 | 19,353 | 6,205 | none | an image, one each |
| 3 | 1,693 | all | none | a screen, a panel or a set of icons (`campaign640x480`, `MapIcons`) |
| 8 | 2,143 | 1,378 | `SFCPushBtn`, `Gauge`, `FireButton` | a button or gauge |
| 9 | 53 | 45 | `PasswordTextEdit` | a box that's typed in (`MetaChat`) |
| 10 | 4,649 | 3,093 | `PushToggle`, `MultiStateSel` | a picture, toggle or multi-state indicator |
| 11 | 176 | 122 | `scrollbar`, `DragBar`, `ShipSpeedBar` | a scroll bar or slider |
| 15 | 87 | 70 | none | a list box (`C_metalistbox`) |
| 17 | 1,989 | all | `VBtnGrp`, `SFCRadio` | a set of buttons that act together |
| 21 | 2,102 | 497 | `SFCStatic`, `SFCText`, `HKEntry` | text: a label, or a field the program fills in |
| 25 | 544 | all | `QTRect` | a place kept for something drawn there (`t%Banner_AREA_0`, 468x60: a web banner's size) |

The program's table has readers for kinds 4, 5, 12, 13, 16, 18, 22, 23,
24 and 26 too; no file uses them. 2.0.3.6's file has the same ten kinds.

#### An image's record (kind 1)

An empty class, the image's size (counted from its header's start) and
offset, then 0xFF and 0 (bytes) in every one.

#### The common fields

Every kind but an image, text (21) and a rectangle (25) has these, read
by one routine (0x682a30) *(from the code)*:

| Field | What |
|---|---|
| named values | a count, then each a string and a 32-bit value: only in four buttons, `player` = 1 |
| two 16-bit words | 0 in every record |
| a script | a string of bytes, big-endian inside: a 32-byte header (14, 1, then zeros but for one 0x20) and, in 153 screens and 12 buttons, code after it, ending with 0x0F *(seen, not traced)* |
| more named values | read when the script's header has more than 8 then more than 0 in its first two 16-bit words, as every one in the files has; always none |

The code in the scripts names other objects: `Spacedock`'s is 0x15,
`MetaSpacedockRadio`, 0, 0x3C, 0x2E, then 0x0F, and each screen's
names the panel or set of buttons that goes with it. So a screen's is
run as it opens, perhaps, to show that panel *(guessed)*; the
interpreter isn't traced.

#### A text

Buttons, pictures, edit boxes and text fields carry one (read at
0x68d9c0) *(from the code)*:

| Field | What |
|---|---|
| a string | a button's label, by its key in the game's text tables (`com_SDirefit`); a text field's, the connection that fills it (`Starfleet.TurnNumber`); empty for none |
| 4 bytes | each a setting, 0 to take the default (0x68d790) *(from the code)*: the font's height in pixels (7 to 14), 0, 0, then 1, 2 or 3 |
| 32 bits | its colour, RGB555, in the low 16; 0x8000 above it (0x8003 in six) |
| 32, 32, 16 bits | 0 in every record |

The last setting is 2 in nearly every button, 1 in ships' and classes'
names, 3 in numbers (the turn, a bid, a trade-in value): the text's
alignment, left, centred or right *(guessed)*.

#### Groups (kinds 3 and 17)

After the class: two 16-bit words (0 and 0 in every kind 3, 16 and 0 in
every kind 17; what they're for isn't known), the count of children,
then for each its record's number, x, y and depth (32 bits each), then
the common fields; a button group (17) ends with a string, empty in
every one. A child is placed from the group's origin, its top left: an
image with its hot spot there, a group with its own origin there; the
furthest (the highest depth) is drawn first. A screen comes in sizes
from 640x480 up to 1600x1200 (`fleet640x480` to `fleet1600x1200`); the
game at 800x600 shows the 640x480 one centred.

#### Buttons and pictures (kinds 8 and 10)

After the class:

| Field | What |
|---|---|
| the common fields | |
| 16 bits | flags: in buttons 0, 8, 0x28, 0x48 or 0x68 (0x68 in every scroll bar's button, 0 in every gauge), in pictures 0, 0x20, 0x40, 0x60 or 0x8000; what each bit does isn't known |
| 16 bits | 0 |
| a text | its label |
| a string | what the program connects it to, where it has one: `Starfleet.mapup`, `PlayerShip...`; the program's "App could not find 'StarFleet.VersionString' to do connection" names one it lacks |
| 32 bits | 0 |
| 16 bits | pictures only: the last state's index, one less than the states listed, in every one |
| three lists | of image records, each a count then the records |

| List | What, by the images | For example |
|---|---|---|
| 1 | its states: a button's normal look then its selected one, a toggle's off and on, a gauge's or indicator's steps | the menu buttons: teal, then copper |
| 2 | its look while it's pressed *(inferred)* | the bid buttons: dark |
| 3 | its look when it can't be used *(inferred)* | grey, as SUPPLY and SHIPYARD are out of a base |

In 1.0 the lists hold 15,659 images as states, 597 pressed and 1,367
disabled.

#### The other kinds

| Kind | After the class |
|---|---|
| 9, edit box | the common fields, width and height (16 bits each), the connection (`Starfleet.MetaChatText`), a text (its font), 48 bytes (0x20000000 twelve times in every one), 16 bits (0) |
| 11, scroll bar | the common fields, width and height, the number of an image's record (in every one the next record: its handle's image, perhaps *(guessed)*), the connection (`MetaSideBarList.scrollbar`) |
| 15, list box | the common fields, width and height, two 32-bit words (0 but in one), the connection |
| 21, text | width and height, then a text, whose string is the connection that fills it, or a label's key |
| 25, rectangle | width and height, then a string, empty in every one |

## In Reluva

- **Reading it:** `SpriteArchive` (`src/engines/sfc/formats/sprite_archive.h`)
  lists the images, finds the objects' records, names the images from
  their own, reads every record's fields by its kind (a record that
  doesn't read to its end is left with its kind, number and name only),
  and decodes an image as RGBA32, its skipped pixels transparent. `compose` draws an
  object as it stands at rest: each group's children at their places,
  each button by its first state.
- **The data viewer:** the Images page shows every image, with its header
  and name; the Screens page draws each group.
- **Commands:** `reluva-tool sfc sprites <game folder>` lists the images
  and decodes each, counts the objects by kind and their fields, and
  fails if any record doesn't read to its end;
  `reluva-tool sfc sprite-png <game folder> <index> <out.png>` writes
  one as a PNG, and `reluva-tool sfc sprite-screen <game folder> <name
  or number> <out.png>` an object drawn.

## Sources and checks

- **Where the facts come from:** the 1.0 file itself. The header's last
  field matched the end of the last image; the row codes were worked out
  on a 116x29 button whose border is a grey ramp (0x2108, 0x294A, 0x318B:
  equal components only as RGB555), and the 8-bit images' palettes from
  their first 512 bytes, all greys and colours in the same encoding.
- **How it was checked:** every one of the 19,353 images decoded, each
  row ending exactly where the next begins and covering the image's
  width; a 640x480 screen and an 8-bit ship's outline written as PNGs
  and seen to be right (brushed metal and copper; a white outline on
  black).
- **The objects' fields** were first found in the 1.0 file by their
  values (the children's numbers name records, the lists' numbers
  images), then by following the program's reader for each kind, from
  the table at 0x679c20; every record of both versions reads by them to
  its end. Drawn from them, the
  Film Room's 640x480 screen matches the game's own, as it showed it
  hosted at 800x600, in 96.3% of its pixels; the rest is the program's
  text, its pointer and the button it selects.
- **Unit test:** `sfc.unit.formats` (sprites, sprite overrun, sprite
  objects), on files built in the test.

## Open questions

- The header's 0x100 and 0x10, and the image header's 0, 255 and 2.
- The scripts' code and when it runs; what the flags' bits, the groups'
  first words and a text's last setting do, as the program uses them.
- Which of a button's states the program shows when, beyond the first
  two (a multi-state indicator's), and how an animation's frames are
  timed.
- What the 2.0.3.6 patch's copy changes in the objects (267 more
  records, 215 of them images).
