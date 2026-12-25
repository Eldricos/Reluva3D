# Knights of the Old Republic: ERF archives (`.erf`, `.mod`)

> **Status:** decoded · **Code:** `src/engines/odyssey/formats/erf_archive.cpp` · **Checked on:** US 1.0, the 4 texture packs and 123 lip-sync MODs (29,659 resources) · **Confidence:** confirmed unless marked

## Overview

An ERF archive holds [resources](resources.md) with their names and
types. A MOD is the same with another signature. The install has 127, in
two folders:

- **`TexturePacks/`**: four ERF files of TPC textures.
  `swpc_tex_gui.erf` holds the interface's; `swpc_tex_tpa.erf`,
  `swpc_tex_tpb.erf` and `swpc_tex_tpc.erf` hold the world's, at up to
  three sizes: of their 3,294 textures, 2,712 halve in width from `tpa` to
  `tpb` and again to `tpc`, 12 halve once, and 570 are the same size in
  all three. `texpacks.2da` has a row for each: `32MB_32BIT` with
  `swpc_tex_tpc`, `64MB_32BIT` with `swpc_tex_tpb` and `128MB_32BIT` with
  `swpc_tex_tpa`, each with `swpc_tex_gui` for the interface.
- **`lips/`**: 123 MOD files of [lip-sync](lip.md): `<module>_loc.mod`
  for each of the 117 modules, and six more.

Both are as BioWare's ERF document for its Aurora engine has them, but
for what [Against BioWare's document](#against-biowares-document) lists.

BioWare's document lists `SAV ` among the format's signatures, and
Torlack's notes say Neverwinter Nights' saved games are ERF files
*(published)*. The install has no save, so none has been checked; and no
`SAV ` is in the program, whose two readers of ERF headers accept `ERF `,
`HAK ` and `MOD ` (0x40e2a4, 0x40f5c9) *(from the code)*. Its table of
[types](resources.md#type-numbers) does name `sav`, 2057 *(from the code)*.

Each reader wants one signature for each kind of file. The second is
given a name and tries it as a file of type `nwm`, `mod`, `sav`, `erf` and
`hak` in turn, taking the first there (0x40f2a5, 0x40f34b, 0x40f3ef,
0x40f493, 0x40f537); it wants `MOD ` in the first three (0x40f60c), `ERF `
in an `erf` and `HAK ` in a `hak` *(from the code)*. So a save would be a
MOD archive *(inferred)*. That reader also gives up on an archive with no
resources (0x40f621), as 14 of `lips/` are *(from the code)*.

## Layout

### The header

160 bytes. The program reads them and checks the signature against the
kind of archive it's opening, and the version (0x40e2a4, 0x40e2cf)
*(from the code)*.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Signature: `ERF ` in the texture packs, `MOD ` in `lips/` |
| 4 | 4 | `V1.0` |
| 8 | 4 | Localised strings: 0 in all |
| 12 | 4 | Their size in bytes: 0 in all |
| 16 | 4 | Resources |
| 20 | 4 | Offset of the localised strings: 160 |
| 24 | 4 | Offset of the key list: 160 |
| 28 | 4 | Offset of the resource list: the key list's end |
| 32 | 4 | Build year: 103 in all, in years since 1900 *(published)* |
| 36 | 4 | Build day: 309 in 114 files, 145 in 13 of `lips/` (12 of them empty), in days from 1 January *(published)* |
| 40 | 4 | The description's string reference: see [The description](#the-description) |
| 44 | 116 | NULs |

### The localised strings

BioWare's document has each as a language, 4 bytes, the text's length, 4
bytes, and the text *(published)*. The program reads them so, from the
offset and size the header gives (0x40e2dc, 0x40e334) *(from the code)*.
No file here has any, so the key list starts at 160, straight after the
header.

### The key list

24 bytes for each resource:

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | Resref, NULs filling what the name doesn't ([resrefs](resources.md#resrefs)) |
| 16 | 4 | Resource id: the entry's index, from 0 |
| 20 | 2 | Type: 3007 (TPC) and 2022 (TXI) in the texture packs, 3004 (LIP) in `lips/` |
| 22 | 2 | NULs |

The program finds a resource's offset and size by its id's low 14 bits,
as an index in the resource list, not by the entry's place (0x40e49e)
*(from the code)*.

### The resource list

8 bytes for each resource, in the key list's order:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Offset of its bytes |
| 4 | 4 | Size |

The bytes follow the list in the same order, end to end with no padding,
and the last ends at the end of the file. 14 MOD files are empty: a header
and nothing else, 160 bytes.

### The description

The texture packs have 0. `lips/` has 0 in 26 files, 0xffffffff in one
(`sta_m45ab_loc.mod`), and in the other 96 values that look like
leftovers: four characters of text in 30 (`stri`, `LANE`, `a.vi`), 0xcdcdcdcd in
`localization.mod`, and other numbers, small and large. They're what was
left in memory when the tool that made them wrote the header
*(inferred)*.

### What each holds

| File | Bytes | Resources |
|---|---|---|
| `TexturePacks/swpc_tex_gui.erf` | 111,598,685 | TPC 1,570, TXI 1 (`lbl_menudarr`) |
| `TexturePacks/swpc_tex_tpa.erf` | 399,642,722 | TPC 3,294 |
| `TexturePacks/swpc_tex_tpb.erf` | 116,034,130 | TPC 3,294 |
| `TexturePacks/swpc_tex_tpc.erf` | 45,132,050 | TPC 3,294 |
| `lips/<module>_loc.mod`, 117 files | 4,800,760 | LIP 15,610; 9 files are empty |
| `lips/localization.mod` | 824,308 | LIP 2,596 |
| `lips/global.mod`, `legal.mod`, `mainmenu.mod`, `miniglobal.mod`, `subglobal.mod` | 160 each | None |

- The three world packs hold the same 3,294 names, spelt alike. None of
  them is in the interface's pack.
- The 75 textures in `Override/` all have names the world packs have too,
  spelt alike, and none the interface's has.

### Against BioWare's document

- The texture packs' resrefs keep their capitals (9,170 of 11,453 have
  some), and three names in each world pack have a hyphen or a space
  (`LMA_sand04-2`, `LMA_sand04-3`, `LMA_tech01 copy`). BioWare's document
  says a resref is in lower case, of letters, digits and underscores
  *(published)*. `lips/`' are all in lower case.
- The description's string reference holds leftovers in the MOD files,
  where Torlack's notes give −1 for a module *(published)*.
- Torlack's notes find, in Neverwinter Nights' MOD files, a block of 8
  bytes for each resource between the key list and the resource list,
  which no offset in the header gives *(published)*. These MOD files have
  none: the resource list starts where the key list ends.
- Nothing else differs.

## In Reluva

- `ERFArchive` (`src/engines/odyssey/formats/erf_archive.h`) reads the header,
  the descriptions, the key list and the resource list, and is an
  `Archive` of the resources, named `<resref>.<extension>`
  ([resources](resources.md#in-reluva)). Only the lists are kept in
  memory: each read opens the file and seeks to the resource.
- It takes `ERF `, `MOD ` and `HAK `, whatever the file's extension, each
  with `V1.0`, and keeps the signature, the build year and day, the
  description's string reference as it is, and the descriptions. It
  finds a resource's offset and size by its id, as the program does, but
  by the whole id where the program keeps its low 14 bits: the same in
  every file, whose ids are their entries' places. It keeps the key
  list's order.
- It refuses, with a message naming the file and why: a file shorter
  than the 160-byte header; another signature, `SAV ` among them, or
  another version; descriptions, a list or a resource that runs past the
  end of the file, or a description past the descriptions' size; a
  resource whose id is past the resource list. It takes an archive with
  no resources, which the program's second reader doesn't.
- `reluva-tool odyssey archives <game folder>` reads every resource of
  `TexturePacks/` and `lips/`. `reluva-tool odyssey list <archive file>`
  prints the header's fields and each resource's id, offset, size and
  type, and `reluva-tool odyssey extract <archive file> <resref.ext> <out
  file>` writes one out.
- `odyssey.unit.archives` builds an ERF, a MOD and a HAK, with
  descriptions (an empty one among them) and a key list out of the
  resources' order, one with its lists in the other order, and an empty
  MOD, reads them back, and checks each refusal, with counts and offsets
  that would wrap past 2^32 and a file cut short.

## Sources and checks

- **Where the facts come from:** the files and `texpacks.2da` (in
  `2da.bif`), with BioWare's *Encapsulated Resource File Format*
  (`ERF_Format.pdf`) and Torlack's notes on module files as leads
  *(published)*. The program's checks, how it reads the descriptions and
  finds a resource, and its data, were read in `swkotor.exe` at the
  addresses given.
- **How it was checked:** a throwaway reader over all 127 files: every
  header field and reserved byte, every key and resource entry, the bytes
  between the resources and after the last; the packs' names compared
  with each other and with `Override/`, and the world packs' textures by
  the width in their [TPC](tpc.md) headers. The counts are the reader's.
  Reluva's reader lists the same 29,659 resources, each with the
  throwaway reader's resref, type, offset and size, and reads each with
  its size.

## Open questions

- What a save holds: there's none in the install. The program reads a
  `sav` file as a MOD archive ([the overview](#overview)), and its data
  holds `MOD V1.0` beside `TEMP:temp_char` (0x73d354) *(from the code)*.
  What uses that string isn't found.
- Whether the program reads the description's string reference, which
  holds leftovers in the MOD files.
