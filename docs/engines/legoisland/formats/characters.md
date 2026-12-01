# LEGO Island: the characters' looks (in `LEGO1.DLL`)

> **Status:** decoded · **Code:** `src/engines/legoisland/formats/characters.cpp` · **Checked on:** the English 1.0 release's `LEGO1.DLL`, all 66 characters and 22 colours read (December 2026) · **Confidence:** from the code

## Overview

How each character is dressed isn't in the game's data files but in its
program: tables in `LEGO1.DLL` give every character (Pepper, Mama,
Papa, Nick, Laura, the Infomaniac, the Brickster, the islanders, the
ghosts) a body and a hat from the shared part's pieces
([wdb.md](wdb.md#a-part)), a picture on its chest and on its face, and a
colour for each other piece; another gives each of the game's Lego
colours its red, green and blue. An animation's character actor
([obj.md](obj.md#behaviour)) is drawn with its pieces so. The player
can change a character's hat and colours by clicking on it in the
game, from the same tables; what's here is how each starts.

## Layout

Addresses are those of the English 1.0 release; Reluva finds the tables
by what they point to, not where they are.

The characters (0x100f80a0), each 0x108 bytes, until one doesn't name a
character:

| Size | Field |
|---|---|
| 4 | its name's address, in lower case: `pepper`, `brickstr`, `infoman` |
| 20 | 0: what the game fills in as it runs |
| 10 × 24 | a record for each piece: `body`, `infohat`, `infogron`, `head`, `arm-lft`, `arm-rt`, `claw-lft`, `claw-rt`, `leg-lft`, `leg-rt` (the pieces' table at 0x100da410 lists them in this order) |

A piece's record is two choices, each three words: the address of the
values it may take (bytes, ending in `ff`), the address of the list
they index (of names' addresses), and which of the values it has. Its
choice is the list's entry at that value; a choice whose first word is
0 isn't made.

| Piece | First choice, from | Second choice, from |
|---|---|---|
| `body` | the body drawn: `body`, `bodyred`, `bodyblck`, `bodywhte`, `bodyyllw`, `bodyblue`, `bodygren`, `bodybrwn` (0x100f7fb8) | its chest's picture (31, `peprchst.gif` to `unkchst.gif`, 0x100f7fd8), or a colour for the plain `body` |
| `infohat` | the hat or hair drawn, a shared part's ROI (22: `baseball`, `chef`, `cap`, `cophat`, `helmet`, `ponytail`, `pageboy`, `shrthair`, `bald`, `flower`, `cboyhat`, `cuphat`, `cathat`, `backbcap`, `pizhat`, `caprc`, `capch`, `capdb`, `capjs`, `capmd`, `sheet`, `phat`, `icap`, 0x100f7f58) | its colour |
| `head` | none | its face's picture (14: `peprface.gif` to `black.gif`, 0x100f8048) |
| the others | none | its colour |

A colour is one of eight names (0x100f8080): `lego white`, `lego black`,
`lego yellow`, `lego red`, `lego blue`, `lego brown`, `lego lt grey`,
`lego green`.

The colours (0x10101190), each 20 bytes, 22 of them:

| Size | Field |
|---|---|
| 4 | its name's address: `lego black`, and each other spelling the worlds' materials use (`lego black f`, `lego black flat`) |
| 4 × 4 | red, green, blue and alpha, each 0 to 255 (alpha 0 in all, opaque as a mesh's is, [wdb.md](wdb.md)) |

`lego black` is 33, 33, 33; `lego white` 250, 250, 250; `lego red` 203,
18, 32; `lego yellow` 255, 185, 0; `lego blue` 0, 84, 140; `lego green`
0, 120, 45; `lego brown` 74, 35, 26; `lego lt grey` 130, 130, 130; `lego
drk grey` 64, 64, 64.

The pieces (0x100da410), each 0x58 bytes, 10 of them in the order above:

| Size | Field |
|---|---|
| 4 | its name's address (`body`, `arm-rt`) |
| 4 | the address of the name of the part whose LODs it takes (`claw-lft` for `claw-rt`, `leg` for both legs) |
| 4 | flags: 1 for `body` and `head` (they take pictures), 2 for the others (a click colours them) |
| 16 | a bounding sphere: centre x, y, z, radius |
| 24 | a bounding box: least x, y, z, then most |
| 12 | where it starts in the character: x, y, z |
| 12 | the way it faces (its z) |
| 12 | its up (its y): the arms and claws lean out 10° or 11° |

The paints (0x100f3e58), 43 pairs of addresses until 0x100f3fb4: a
variable's name (`c_rcwhl2y0`, the race car's wheel) and the colour it
starts with (`lego white`). The game makes each variable from them as it
starts (0x1003b81e); a mesh or ROI named `INDIR-F-rcwhl2y0` takes that
variable's colour ([wdb.md](wdb.md#a-mesh)), and the player's painting in
a build room changes it.

## Behaviour

From the code:

- **A piece's colour** goes to the meshes whose material's name starts
  with `inh`, in any case (0x100aa8b0): `INH LEGO RED`, `INH BODY
  TEXTURE`; the others keep their own. The game finds the colour by name
  in its table (0x100a96e0), and gives it to each of the piece's LODs
  (0x100a8c00, 0x100aa740).
- **A picture** (a chest, a face) replaces the placeholder (`DUMMY.GIF`)
  on the piece's `inh` meshes that have one.
- **The body and the hat** are drawn with the shared part's ROI of the
  chosen name in place of `body` and `infohat`, at their nodes.
- **Each piece starts** where the pieces' table puts it in the
  character, by its position, direction and up (0x10083dce); an
  animation's nodes then place it.
- **A click on a piece** (0x10084830) steps a colour on to the next of
  its allowed values, back to the first after the last: the arm's for a
  hand, the hat's for the head, the hips' (`infogron`) for the body, the
  piece's own for the others; a piece whose table entry doesn't allow it
  (its flag 2) doesn't change.
- **Changing a hat** (0x100849a0) steps the hat's first choice on the
  same way, through its allowed hats, and puts the new hat part's LODs
  in the character's `infohat` piece, in the hat's colour as it was.

Pepper, so: `bodyred` with `peprchst.gif`, the hat `phat` in white,
`peprface.gif`, red arms, yellow hands, blue hips and legs. The
Brickster: `bodywhte` with `shftchst.gif` (his prison stripes), the cap
`backbcap` in black, `shftface.gif`, white arms and hands but his right
claw blue, black hips and legs.

## In Reluva

`readCharacterLooks` (`src/engines/legoisland/formats/characters.cpp`)
reads the tables from `LEGO1.DLL`, finding them by the addresses of
the first character's name (`pepper`), the first colour's (`lego
black`) and the first piece's (`body`, twice), and the paints as the
longest run of pairs of a `c_` name and a colour's, reading on while
the entries fit. `colorByName` gives the colour a mesh coloured by name
takes. The data viewer's 3D pages colour such meshes so. The data viewer reads
them from the game's folder, and its SI 3D page
(`src/engines/legoisland/pages/si_scene_viewer.cpp`) dresses an
animation's characters so ([obj.md](obj.md#in-reluva)).

- `reluva-tool legoisland characters <LEGO1.DLL>`: each character's
  pieces, and the colours.

## Sources and checks

- **Where the facts come from:** the game's own code, from Reluva's own
  disassembly of `LEGO1.DLL` (`reluva-tool pe-disasm`): the hats' and
  pictures' names found among its strings, the tables that point to
  them, then the code that reads the colours' table (0x100a96e0) and
  dresses an ROI (0x100a8e40, 0x100a8c00, 0x100aa740), and the test of a
  material's name (0x100aa8b0).
- **How it was checked:** all 66 characters and 22 colours read, each
  character's pieces naming the shared part's ROIs and the CD's
  pictures. In the data viewer (by eye, December 2026), the Infomaniac
  (`iic001in`) in his red cap and jacket with its badge, black arms and
  white legs, as the game shows him; the Brickster on his motorbike
  (`cns011br`) in his stripes. `legoisland.unit.characters` reads a DLL
  built in the test, and fails on ones without the tables.

## Open questions

- What the game fills in, in the 20 bytes after a character's name.
