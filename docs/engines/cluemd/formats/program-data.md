# Clue: Master Detective: the text, the board and the small pictures (`EGACLUE.EXE`)

> **Status:** decoded · **Code:** `src/engines/cluemd/formats/program_data.h` · **Checked on:** the English release's three programs · **Confidence:** confirmed unless marked

## Overview

The game has no files for its text, its board, or the small pictures on it
and the mouse pointers: they're in the program.
Reluva reads them from the player's own `EGACLUE.EXE` each time, or
`CGACLUE.EXE` for the CGA look. That one and `TDYCLUE.EXE` hold the same at
other addresses, but CGA's [small pictures](#in-cgaclueexe) are its own.

The addresses are in `EGACLUE.EXE` once unpacked
([dos-programs.md](../../../common/dos-programs.md)). `ds:` is its data
segment, 17f4: the first thing the program does is to load that number,
with `cli` and `mov ax`.

## Layout

### The text

Strings of ASCII, each ended by a 0. A `|` starts a new line in most.
Nine tables of far pointers say where the strings are. Each pointer's segment
is relocated, so the program's relocations show every table and its length:

| Address | Strings | What |
|---|---|---|
| ds:02a3 | 19 | The lines of *About CLUE* |
| ds:03ce | 5 | Who plays a suspect: nobody, a person, or a computer player of three levels |
| ds:0576 | 4 | The screens' files |
| ds:0643 | 7 | What to choose, when snooping, suggesting and accusing |
| ds:09e0 | 10 | The suspects' introductions |
| ds:15fa | 10 | The suspects |
| ds:16ad | 13 | The rooms, by name, then the Cloak Room, which has no card |
| ds:1723 | 8 | The weapons |
| ds:3310 | 8 | [What the computer players say](../systems/computers.md#comments) |

The suspects, the rooms and the weapons are in the order of their
[cards](pictures.md#the-cards).

Another 45 strings are in no table: the alerts, the windows' titles, parts of
sentences, and the names of files.

**The menus** are with the data of the code that shows them, at 0f01:0c2b: a
byte, how many (4); their four titles; then for each, a byte with how many
items, and those. There are 1, 5, 6 and 4. An item of dashes is a line across.

### The pointers

The mouse pointer's two shapes, 16 by 16 pixels, are just before the menus:
the magnifying glass at 0f01:0aeb, and the arrow at 0f01:0b8b. Each is 160
bytes (drawn at 0ca8:06ef):

| Offset | Size | Field |
|---|---|---|
| 0 | 16 × 4 words | For each row, a word for each bit of its pixels' colours, the highest first. The leftmost pixel is the word's highest bit |
| 128 | 16 words | For each row, which pixels are drawn. The leftmost is the highest bit of the word's **low** byte |

### The board's small pictures

Drawn by 0152:213a, which numbers them as here. Each is held as
[a card](pictures.md) is, a bit of its colours at a time, the lowest
first, but for the marks:

| Numbers | Address | Size | What |
|---|---|---|---|
| 0 to 9 | ds:0a42 | 8 × 8 | Each suspect's token |
| 10 to 19 | | 8 × 8 | The same, for whose turn it is |
| 20 | | 8 × 8 | In a room, a step of the way to come |
| 21 | | 8 × 8 | What a token flashes with. The board is right after it |
| 22 to 28 | ds:336c | 16 × 10 | What a die shows: 0 to 6 |
| 29, 30 | ds:187a | 64 × 34 | The panel under the dice; the one to suggest |
| 31 to 35 | ds:20fa | 48 × 26 | The dice rolling; the last is two dice with nothing on them |
| 36 | | 48 × 26 | *NEXT PLAYER* |
| 37, 38 | ds:334c | 8 × 8 | Marks over a square: a step to come, and one taken. One bit a pixel: 0 is black, 1 is left as it was |

### In `CGACLUE.EXE`

The same pictures, drawn again in CGA's four colours, and each held as
[CGA's others](pictures.md) are: two bits a pixel, line by line. `ds:` is 1399
here.

| Numbers | Address | Size | Different from EGA's |
|---|---|---|---|
| 0 to 21 | ds:09c2 | 8 × 8 | Right before the board, at ds:0b22 |
| 22 to 28 | ds:24f8 | 16 × 10 | |
| 29, 30 | ds:169a | 64 × 34 | |
| 31 to 35 | ds:1ada | 40 × 26 | 8 pixels narrower |
| 36 | ds:1fee | 48 × 26 | |
| 37, 38 | ds:24d8 | 8 × 8 | Two bits a pixel: 0 is black, 3 is left as it was |

They're drawn by 0156:1c64, some of them elsewhere on the panel under the dice.
From its top left corner:

| What | EGA | CGA |
|---|---|---|
| The dice rolling | (8, 5) | (16, 5) |
| The first number | (16, 7) | (20, 6) |
| The second | (32, 16) | (36, 16) |
| *NEXT PLAYER* | (8, 4) | (8, 4) |

**The pointers** are at 0e85:09df and 0e85:0a7f, 160 bytes each, and drawn at
0c25:06f5: 16 lines of 20 pixels, then as many for what stays of the screen
under them, 3 where it does and 0 where it's covered. The glass's handle ends in
the 17th column.

### The board

At ds:0d02, 192 places, then four tables for the rooms. A **position** is a
square of 8 pixels on [`BOARD`'s screen](pictures.md#the-screens), counted
from the top left, 40 to a row.

Each place is 9 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Its position |
| 2 | 1 | How many places are one step away, up to 6 |
| 3 | 6 | Their numbers; the rest are 0 |

| Places | What |
|---|---|
| 0 to 165 | Squares of the floor |
| 166 to 174 | Snoop squares |
| 175 to 186 | The rooms, in their order |
| 187 | The Cloak Room, where everyone starts |
| 188 | The gate by the courtyard, a step from square 81 at the foot of the Cloak Room's stairs |
| 189 | Those stairs. Nothing leads to it: a click there counts as 81 |
| 190, 191 | No places to be, but parts of the screen to click: the dice, and suggesting |

Every way goes both ways, but the two from the stairs, to 81 and 188.

The tables that follow:

| Address | Size | What |
|---|---|---|
| ds:13c2 | 13 × 10 bytes | For each room, and the Cloak Room, where up to ten people stand: signed steps from its position |
| ds:1444 | 17 × 2 words | For places 175 to 191, the first and last positions of the rectangle to click (0498:00e9) |
| ds:1488 | 12 words | For each room, the position at the top left of its enlarged view |
| ds:14a0 | 36 × 2 words | A place with a way into a room, and the position in the room where someone coming from it appears (0ad1:0066). The last four are the secret passages, so their places are rooms |

The secret passages join the Conservatory with the Drawing Room, and the
Kitchen with the Library.

## In Reluva

- **Read** by `readProgramData`, for either display, into a `GameText`, a `Board`, the small
  pictures and the pointers. It uses no address: the tables are found by the
  relocations and known by their lengths, the menus and the board by their
  shape, the pointers by the menus, the tokens by the board, and the rest of
  the small pictures by the code that draws them, which has each kind's size
  just before its address. So another release may have them elsewhere. If one
  isn't found, *Verify Game Files* says which.
- **The strings in no table** are kept in the program's order: each with
  three letters in a row, outside the board. The game finds the ones it needs
  by their place among them (`Message` in `game/game_data.h`), and won't start
  unless there are 45.
- **Viewer:** *Text*, and *Board*: every place drawn on `BOARD`, with the
  ways from the one chosen, and where people stand and come in if it's a
  room.
- **Commands:** `reluva-tool cluemd text` and `reluva-tool cluemd board`
  print them; `reluva-tool cluemd pictures` draws the pointers and the small
  pictures, EGA's and CGA's.

## Sources and checks

- **Where the facts come from:** the program, and the code at the addresses
  given; the board drawn over the game's own screen.
- **How it was checked:** the three programs give the same board, and the
  same text but for the names of the picture files. (`TDYCLUE.EXE` also has
  96 runs of bytes in its pictures that pass for strings.) Drawn on `BOARD`,
  each floor and snoop square lies on one of the picture's, and each room's
  rectangle on that room. Both pointers are the same as the running game's on
  every pixel ([interface.md](../systems/interface.md#sources-and-checks)),
  and so are the small pictures ([playing.md](../systems/playing.md#sources-and-checks)),
  and CGA's ([interface.md](../systems/interface.md#sources-and-checks)). The test `cluemd.unit.program_data` reads a program
  made in the test, and changes its bytes. `cluemd.gamedata.data` reads the
  game's own.
