# Knights of the Old Republic: GFF structures

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 11,136 GFF files, the 84 `.gui` layouts among them · **Confidence:** confirmed unless marked

## Overview

GFF is BioWare's generic file format: a tree of structs whose fields each
have a label, a type and a value. The game keeps most of its data in it:
the areas and the objects placed in them, the blueprints of creatures,
items, doors and the rest, the conversations, the journal, the factions,
the paths and the menus' layouts. 11,136 files of 21 kinds, all version
`V3.2`, in the key's BIFs and the [RIM archives](rim.md); none lies loose
in `Override/`. The header's file type names the kind, and every file of
a kind has the same extension ([what each kind holds](#the-kinds)).

The layout is as BioWare's GFF document for its Aurora engine has it.
The files add two field types, 16 and 17, and differ from the document
as [Against BioWare's documents](#against-biowares-documents) lists.

## Layout

All numbers are little-endian u32 unless said. In every file the sections
come in the header's order, each straight after the one before, from byte
56 to the end of the file.

### The header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | File type: the kind's three capitals and a space (`UTC `) |
| 4 | 4 | Version: `V3.2` |
| 8 | 4 | Offset of the structs: 56 |
| 12 | 4 | Structs |
| 16 | 4 | Offset of the fields |
| 20 | 4 | Fields |
| 24 | 4 | Offset of the labels |
| 28 | 4 | Labels |
| 32 | 4 | Offset of the field data |
| 36 | 4 | Size of the field data, in bytes |
| 40 | 4 | Offset of the field indices |
| 44 | 4 | Size of the field indices, in bytes |
| 48 | 4 | Offset of the list indices |
| 52 | 4 | Size of the list indices, in bytes |

### The structs

12 bytes each. Struct 0 is the root, of type 0xffffffff in every file.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Type: a number the writer chose *(published)* |
| 4 | 4 | With one field, that field's index; with more, a byte offset into the field indices, where their indices are |
| 8 | 4 | Fields: 1 or more in every struct |

Other structs' types follow no one rule. In some lists each struct's type
is its place in the list (DLG's `EntryList`, `ReplyList`, `StartingList`,
and the `EntriesList` and `RepliesList` in its entries and replies; JRL's;
FAC's). In others every struct has one number (GIT's lists: 4 for
creatures, 9 for placeables, 14 for cameras). In UTC's `Equip_ItemList`
they're single bits, the slots *(inferred)*.

### The fields

12 bytes each.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Type: see [The field types](#the-field-types) |
| 4 | 4 | Index of its label |
| 8 | 4 | The value itself for types 0 to 5 and 8, in its low bytes; for type 14, the struct's index; for type 15, a byte offset into the list indices; for the others, a byte offset into the field data |

In every file each struct and each field is in the tree exactly once:
none is shared, none is left over. The deepest tree is four structs under
the root (ARE's `MiniGame/Player/Gun_Banks/Bullet`); the longest list has
790 structs. The 11,136 files hold 235,325 structs and 1,845,627 fields.

### The labels

16 bytes each: the label, then NULs. A label of 16 characters has no NUL;
20 labels are that long, some cut short to fit (`ScriptEndDialogu`,
`TransitionDestin`). Each label is in a file's array once, and each is
used.

### The field data

The data of every field of types 6 to 13, 16 and 17, end to end: in every
file each byte belongs to exactly one field.

### The field indices

For each struct of more than one field, the u32 indices of its fields. In
30 files some bytes here belong to no struct: 16 stores and
`temp_char.bic` have one gap at the start, 11 GITs several gaps from the
start on, two conversations several between runs. A reader follows the
offsets rather than reading the runs in turn.

### The list indices

For each list, a u32 count, then that many u32 struct indices. 15 files
have bytes here that belong to no list, in one gap or several: 11 GITs
and 4 palettes.

### The field types

| Type | BioWare's name | Value | Fields | Where |
|---|---|---|---|---|
| 0 | BYTE | u8 | 393,896 | All but FAC, JRL and PTH |
| 1 | CHAR | | 0 | |
| 2 | WORD | u16 | 43,969 | |
| 3 | SHORT | i16 | 22,340 | UTC, UTP, UTD, BTC, BIC |
| 4 | DWORD | u32 | 278,174 | |
| 5 | INT | i32 | 104,704 | |
| 6 | DWORD64 | 8 bytes of field data | 0 | |
| 7 | INT64 | 8 bytes of field data | 0 | |
| 8 | FLOAT | 32-bit float | 158,387 | |
| 9 | DOUBLE | 8 bytes of field data | 0 | |
| 10 | CExoString | u32 length, then the characters, no NUL | 253,279 | |
| 11 | ResRef | u8 length, then the characters, no NUL | 356,861 | |
| 12 | CExoLocString | see [The localised strings](#the-localised-strings) | 87,705 | |
| 13 | VOID | u32 size, then the bytes | 117 | IFO's `Mod_ID`, 16 bytes each |
| 14 | Struct | a struct | 9,387 | GUI 8,868, ARE 402, GIT 117 |
| 15 | List | a list | 128,532 | |
| 16 | | 4 floats, 16 bytes of field data | 1,137 | GIT's cameras' `Orientation` |
| 17 | | 3 floats, 12 bytes of field data | 7,139 | GUI's `COLOR` 5,549, GIT's cameras' `Position` 1,137, DLG's `FadeColor` 449, ARE's `TunnelInfinite` 4 |

- **Types 16 and 17** take 16 and 12 bytes: with those sizes the field
  data of every file is covered exactly. Each of the 1,137 values of type
  16 has unit length (its squares sum to 1 within a millionth): a
  rotation as a quaternion *(inferred)*. Type 17 holds positions in GIT
  files (from −223 to 438) and colours in DLG and GUI files (from 0 to 1;
  118 of the menus' are −1, −1, −1). ARE's four `TunnelInfinite` are
  0, 0, 1 once and zero three times.
- **CExoString:** up to 3,293 characters. All but seven are plain ASCII:
  six in `pazaaksetup.gui` have one byte over 127 (±), and a placeable's
  comment three (·), in Windows-1252 *(inferred)*.
- **ResRef:** 0 to 16 characters, all in lower case. 59,329 have the full
  16, mostly conversations' voice lines ([resrefs](resources.md#resrefs)).

### The localised strings

Type 12, BioWare's CExoLocString, in the field data:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Size of the rest, in bytes |
| 4 | 4 | String reference into [the string table](tlk.md), or −1 for none |
| 8 | 4 | Strings |
| 12 | | The strings, end to end |

A string:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | ID: the language times 2, plus 1 if it's the feminine form *(published)* |
| 4 | 4 | Length |
| 8 | length | The characters, no NUL |

Of the 87,705 in the install, 50,012 have a string reference only, 132
text only, 45 both and 37,516 neither. Every string reference but −1 is
less than 49,138, the string table's count. No localised string has more
than one string, and every string's ID is 0, English *(published)*.

### The kinds

| File type | Files | Where | What it holds |
|---|---|---|---|
| `ARE ` | 117 | `modules/<module>.rim` | An area: its rooms, sun, moon, fog and grass, scripts, a minigame's settings |
| `GIT ` | 117 | `modules/<module>.rim` | The objects placed in the area, in ten lists: creatures, doors, placeables, triggers, waypoints, sounds, stores, encounters, cameras, and one called `List` |
| `IFO ` | 117 | `modules/<module>.rim` | The module: its area, where the player enters, the start time, its scripts |
| `UTC ` | 1,958 | `templates.bif` 205, `modules/*_s.rim` 1,753 | Creature blueprints: 56 to 70 labels at the top, 86 between them |
| `UTD ` | 575 | 50, 525 | Doors |
| `UTE ` | 133 | 65, 68 | Encounters |
| `UTI ` | 1,055 | 557, 436; `rims/global.rim` and `rims/miniglobal.rim` 31 each | Items |
| `UTM ` | 38 | `modules/*_s.rim` | Stores |
| `UTP ` | 1,784 | 317, 1,467 | Placeables |
| `UTS ` | 635 | `modules/*_s.rim` | Sound objects |
| `UTT ` | 1,121 | 21, 1,100 | Triggers |
| `UTW ` | 2,058 | 9, 2,049 | Waypoints |
| `DLG ` | 1,167 | 32, 1,135 | Conversations: entries, replies, where they start, cameras, voices |
| `JRL ` | 4 | `_newbif.bif` 1 (`global`), `modules/*_s.rim` 3 (`module`) | The journal's quests and their entries |
| `FAC ` | 20 | `modules/*_s.rim`, all `repute` | Factions and how each regards the others |
| `PTH ` | 132 | `modules/*_s.rim` | Paths: points and the connections between them |
| `GUI ` | 84 | `gui.bif` | The menus' layouts, some in a version for each screen size (`mainmenu8x6` to `mainmenu16x12`) |
| `ITP ` | 16 | `templates.bif` | Palettes of blueprints, the toolset's *(published)* |
| `BIC ` | 1 | `templates.bif`, `temp_char` | A character |
| `BTC ` | 3 | `templates.bif` | Creatures: 55 to 60 labels at the top, 63 between them, all of them UTC's |
| `BTI ` | 1 | `templates.bif` | An item, with 11 of UTI's labels |

A pair of counts in the Where column is `templates.bif`'s, then the
modules' `_s.rim` files'; the BIFs are in `data/`. The extension is the
file type in lower case: `.are`, `.git` and so on.

### Against BioWare's documents

- **Types 16 and 17** aren't in BioWare's document, which stops at 15.
- **A label twice in a struct:** the document says a struct's fields all
  have different labels. In 29 conversations, 5,464 entries and replies
  have six fields labelled `SoundExists`, the six alike in each (0, 1 or
  3).
- **The list indices:** the document says once that a list's data is in
  the field indices (its section 4.9); it's in the list indices, as its
  section 3.4 says.
- **Unused index bytes**, in 30 and 15 files ([the field
  indices](#the-field-indices), [the list indices](#the-list-indices)):
  the document doesn't say whether they may be there.

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** BioWare's *Generic File Format (GFF)*
  (`GFF_Format.pdf`) and *Localized Strings*
  (`LocalizedStrings_Format.pdf`), written for Neverwinter Nights, for
  the layout, the types' names and the strings' IDs; the files for the
  rest. BioWare's palette document (`PaletteITP_Format.pdf`) says what
  the ITP files are for *(published)*.
- **How it was checked:** a throwaway reader found every GFF in the BIFs,
  RIMs and ERFs by its version, 11,136 in 21 resource types, every
  resource of those types among them, and walked each from its root to
  every leaf. It checked each section's place and size; every index and
  offset; every struct, field and label used once; the field data covered
  with no gap or overlap; and each localised string's size. The counts
  are its own.

## Open questions

- What the program shows for a localised string with both a string
  reference and text (45 have both). BioWare's document has the text in
  the player's language win, then the string table's *(published)*.
- Which of a repeated label the program reads. With the six
  `SoundExists` alike, either does for these files.
- Which struct types the program reads, and what UTC's
  `Equip_ItemList` types are.
