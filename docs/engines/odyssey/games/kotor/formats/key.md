# Knights of the Old Republic: the key and its archives (`.key`, `.bif`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, `chitin.key` and its 26 BIFs (25,836 resources) · **Confidence:** confirmed unless marked

## Overview

`chitin.key`, in the install's folder, lists 25,836
[resources](resources.md) by name and type, and says which of 26 BIF
archives in `data/` holds each. A BIF holds its resources' bytes and types
but not their names, so it's read through the key. The BIFs hold the
models and walkmeshes, the lightmaps, the tables, the scripts and the
blueprints; the areas' own files are in [RIM archives](rim.md), the
textures and lip-sync in [ERF archives](erf.md).

Both files are as BioWare's document for its Aurora engine has them, but
for what [Against BioWare's document](#against-biowares-document) lists.

## Layout

### The key's header

64 bytes. The program reads the first 24 and checks the signature and
version (0x40fae7, 0x40faf8) *(from the code)*.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `KEY ` |
| 4 | 4 | `V1  `, with two spaces |
| 8 | 4 | BIFs: 26 |
| 12 | 4 | Resources: 25,836 |
| 16 | 4 | Offset of the BIF table: 64 |
| 20 | 4 | Offset of the resource table: 847 |
| 24 | 4 | Build year: 103, in years since 1900 *(published)* |
| 28 | 4 | Build day: 309, in days from 1 January, so 6 November 2003 *(published)* |
| 32 | 32 | NULs |

### The BIF table

At 64, 12 bytes for each BIF:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The BIF's size: each matches its file |
| 4 | 4 | Offset of its name |
| 8 | 2 | The name's length, its closing NUL counted: 13 for `data\2da.bif` |
| 10 | 2 | Drives: 1 in all 26, bit 0 being the install's folder *(published)* |

The names follow the table, from 376 to 847, end to end, each ending in a
NUL. They're relative to the install's folder, with a backslash:
`data\2da.bif`.

### The resource table

At 847, 22 bytes for each resource, to the end of the file:

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | Resref, NULs filling what the name doesn't ([resrefs](resources.md#resrefs)) |
| 16 | 2 | Type ([type numbers](resources.md#type-numbers)) |
| 18 | 4 | Id: the BIF's index in the BIF table in the top 12 bits, the resource's index in that BIF in the low 20 |

- The entries are in the order of their ids: BIF by BIF, and in each in
  the BIF's own order. The highest index in a BIF is 6,443, in
  `models.bif`.
- Every entry's id names a resource that's there, of the type the BIF
  gives it, and every resource in the BIFs has one entry.
- No two entries have the same resref and type, even with case ignored.
  10,308 resrefs have more than one type: a model and its MDX, a picture
  and its TXI, a script and its source.

### A BIF's header

20 bytes. The program reads them and checks the signature and version
(0x40d785, 0x40d7a7) *(from the code)*.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `BIFF` |
| 4 | 4 | `V1  `, with two spaces |
| 8 | 4 | Resources |
| 12 | 4 | Fixed resources: 0 in all 26, and BioWare's document says they aren't implemented *(published)* |
| 16 | 4 | Offset of the resource table: 20 |

### A BIF's resource table

At 20, 16 bytes for each resource:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Id: the same as the key's for it |
| 4 | 4 | Offset of its bytes |
| 8 | 4 | Size |
| 12 | 4 | Type: the same as the key's |

- The bytes follow the table, in the table's order, end to end with no
  padding, and the last ends at the end of the file. Their offsets aren't
  aligned.
- Each resource is stored as it is, not compressed: those whose format has
  a signature start with it.
- 387 resources are empty, all of them MDX: 368 in `models.bif` and 19 in
  `items.bif`.

### What each BIF holds

The index is the BIF's in the key. The key lists the first 24 BIFs by
name, so `lightmaps10.bif` to `lightmaps13.bif` come between
`lightmaps.bif` and `lightmaps2.bif`; `_newbif.bif` and `textures.bif`
come last.

| Index | BIF | Bytes | Resources | Types |
|---|---|---|---|---|
| 0 | `2da.bif` | 431,840 | 209 | 2DA 209: the rules' tables |
| 1 | `gui.bif` | 1,621,224 | 84 | GUI 84: the menus' layouts |
| 2 | `items.bif` | 16,362,316 | 610 | MDL 305, MDX 305: items' and weapons' models |
| 3 | `layouts.bif` | 141,915 | 124 | LYT 124: the rooms' layouts |
| 4 | `legacy.bif` | 196,688 | 1 | TGA 1 (`chrome1`) |
| 5 to 17 | `lightmaps.bif`, `lightmaps2.bif` to `lightmaps13.bif` | 113,991,102 | 11,284 | TGA 5,586, each with a TXI of its name: the areas' lightmaps; VIS 112 |
| 18 | `models.bif` | 954,052,730 | 6,444 | MDL 2,445, MDX 2,445, WOK 1,202, PWK 196, DWK 156 |
| 19 | `party.bif` | 6,862,196 | 38 | MDL 19, MDX 19: the party members' models |
| 20 | `player.bif` | 15,791,965 | 126 | MDL 63, MDX 63: the player character's models |
| 21 | `scripts.bif` | 4,723,499 | 3,558 | NCS 1,784, NSS 1,774 |
| 22 | `sounds.bif` | 194,679,056 | 1,928 | WAV 1,928 |
| 23 | `templates.bif` | 6,259,440 | 1,387 | UTI 557, UTP 317, UTC 205, SSF 106, UTE 65, UTD 50, DLG 32, UTT 21, ITP 16, UTW 9, LTR 3, BTC 3, TXI 1, BTI 1, BIC 1 |
| 24 | `_newbif.bif` | 77,337 | 1 | JRL 1 (`global`) |
| 25 | `textures.bif` | 920,772 | 42 | TXI 28, TGA 14 |
| | All 26 | 1,316,112,080 | 25,836 | |

### Against BioWare's document

- A BIF's name length counts its closing NUL. BioWare's document says the
  names aren't terminated, and Torlack's notes that the length leaves the
  NUL out *(published)*.
- In a BIF's resource table, the id's top 12 bits are the BIF's index in
  the key, in all 25,836 resources. BioWare's document says that in the
  BIFs on Neverwinter Nights' CDs they equal the resource's index, and that
  the game ignores them *(published)*.
- Nothing else differs.

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the key and the BIFs, with BioWare's
  *Key and BIF File Formats* (`KeyBIF_Format.pdf`) and Torlack's
  notes on the KEY and BIF files as leads *(published)*. The program's
  checks of the signatures were read in `swkotor.exe` at the addresses
  given.
- **How it was checked:** a throwaway reader over the key and all 26
  BIFs: every header field and reserved byte, the names' table, every key
  entry and BIF entry, each resource's id, type, offset and size, the
  bytes between resources, and each BIF's size against its file. The
  counts are the reader's.

## Open questions

- Which copy the game takes of a resource that's in the key and somewhere
  else too: see [resources](resources.md#open-questions).
