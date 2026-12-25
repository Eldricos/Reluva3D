# Knights of the Old Republic: resources and their types

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, the 78,004 resources in the BIF, ERF, MOD and RIM archives, and the 15,026 files in `Override/`, the stream folders and `movies/` · **Confidence:** confirmed unless marked

## Overview

A resource is a file the game asks for by its name, the resref, and its
type, a number. 78,004 are in archives:

| Archives | Resources | Page |
|---|---|---|
| The key's 26 BIFs | 25,836 | [The key and its archives](key.md) |
| The 4 texture packs and 123 lip-sync MODs | 29,659 | [ERF archives](erf.md) |
| The 234 modules' RIMs and the 12 in `rims/` | 22,509 | [RIM archives](rim.md) |

15,026 more lie loose in folders, named by file name and extension
([where loose resources lie](#where-loose-resources-lie)). Those in the
archives are of 38 types.

## Layout

### Type numbers

The program's own table pairs 86 type numbers with extensions, from 0
(`res`) to 9999 (`key`), and 0xffff with none (0x5e3900) *(from the code)*.
These 38 are used:

| Number | Extension | What | Resources | Where | Page |
|---|---|---|---|---|---|
| 3 | `tga` | Pictures: 5,586 in the lightmaps' BIFs, 15 others | 5,601 | BIFs | |
| 4 | `wav` | Sounds | 2,303 | `sounds.bif` 1,928; `rims/` 375 | [Sounds](sounds.md) |
| 2002 | `mdl` | Models | 3,071 | BIFs 2,832; `rims/` 239 | [Models](mdl.md) |
| 2009 | `nss` | Scripts' sources, as text | 1,774 | `scripts.bif` | |
| 2010 | `ncs` | Compiled scripts | 13,137 | `scripts.bif` 1,784; modules 10,861; `rims/` 492 | [Scripts](ncs.md) |
| 2012 | `are` | An area | 117 | Modules | [GFF](gff.md) |
| 2014 | `ifo` | A module's details | 117 | Modules | [GFF](gff.md) |
| 2015 | `bic` | A player character (`temp_char`) | 1 | `templates.bif` | [GFF](gff.md) |
| 2016 | `wok` | An area's walkmesh | 1,202 | `models.bif` | [Walkmeshes](bwm.md) |
| 2017 | `2da` | Tables | 515 | `2da.bif` 209; `rims/` 306 | [Tables](2da.md) |
| 2022 | `txi` | How a texture is drawn, as text | 5,616 | BIFs 5,615; `swpc_tex_gui.erf` 1 | [TXI](txi.md) |
| 2023 | `git` | An area's objects | 117 | Modules | [GFF](gff.md) |
| 2024 | `bti` | An item, in a UTI's fields | 1 | `templates.bif` | [GFF](gff.md) |
| 2025 | `uti` | Items' blueprints | 1,055 | `templates.bif` 557; modules 436; `rims/` 62 | [GFF](gff.md) |
| 2026 | `btc` | Creatures, in a UTC's fields | 3 | `templates.bif` | [GFF](gff.md) |
| 2027 | `utc` | Creatures' blueprints | 1,958 | `templates.bif` 205; modules 1,753 | [GFF](gff.md) |
| 2029 | `dlg` | Conversations | 1,167 | `templates.bif` 32; modules 1,135 | [GFF](gff.md) |
| 2030 | `itp` | Palettes: the toolset's lists of blueprints *(published)* | 16 | `templates.bif` | [GFF](gff.md) |
| 2032 | `utt` | Triggers' blueprints | 1,121 | `templates.bif` 21; modules 1,100 | [GFF](gff.md) |
| 2035 | `uts` | Sound objects' blueprints | 635 | Modules | [GFF](gff.md) |
| 2036 | `ltr` | Letters' odds, for making up names | 3 | `templates.bif` | [LTR](ltr.md) |
| 2038 | `fac` | Factions | 20 | Modules | [GFF](gff.md) |
| 2040 | `ute` | Encounters' blueprints | 133 | `templates.bif` 65; modules 68 | [GFF](gff.md) |
| 2042 | `utd` | Doors' blueprints | 575 | `templates.bif` 50; modules 525 | [GFF](gff.md) |
| 2044 | `utp` | Placeables' blueprints | 1,784 | `templates.bif` 317; modules 1,467 | [GFF](gff.md) |
| 2047 | `gui` | The menus' layouts | 84 | `gui.bif` | [GFF](gff.md) |
| 2051 | `utm` | Stores' blueprints | 38 | Modules | [GFF](gff.md) |
| 2052 | `dwk` | Doors' walkmeshes | 156 | `models.bif` | [Walkmeshes](bwm.md) |
| 2053 | `pwk` | Placeables' walkmeshes | 196 | `models.bif` | [Walkmeshes](bwm.md) |
| 2056 | `jrl` | Journals | 4 | `_newbif.bif` 1 (`global`); modules 3 | [GFF](gff.md) |
| 2058 | `utw` | Waypoints' blueprints | 2,058 | `templates.bif` 9; modules 2,049 | [GFF](gff.md) |
| 2060 | `ssf` | Sound sets | 316 | `templates.bif` 106; `rims/` 210 | [Sound sets](ssf.md) |
| 3000 | `lyt` | Rooms' layouts, as text | 124 | `layouts.bif` | [LYT](lyt.md) |
| 3001 | `vis` | What each room sees, as text | 112 | The lightmaps' BIFs | [VIS](vis.md) |
| 3003 | `pth` | An area's paths | 132 | Modules | [GFF](gff.md) |
| 3004 | `lip` | Lip-sync | 18,206 | `lips/` | [Lip-sync](lip.md) |
| 3007 | `tpc` | Textures | 11,452 | `TexturePacks/` | [Textures](tpc.md) |
| 3008 | `mdx` | Models' vertices | 3,084 | BIFs 2,832; `rims/` 252 | [Models](mdl.md) |

- Each type's resources were read to check they're of that kind. The GFF
  types' signatures name their extension (`ARE V3.2`); the others start
  with their format's signature (`NCS V1.0`, `BWM V1.0`, `2DA V2.b`,
  `LIP V1.0`, `#MAXLAYOUT`), or have none: a TGA's header gives an image
  of type 2 or 3, an MDL starts with a 0 word, each of the 2,832 models'
  names has both an MDL and an MDX, TPC is the type of the names
  `Override/` has as `.tpc` files, and NSS, TXI and VIS are text.
- BioWare's key document lists 30 of these numbers, with the same
  extensions; not 2024, 2026, 3000, 3001, 3003, 3004, 3007 or 3008
  *(published)*. What a GFF type is, in the table, is that document's
  description where it has one *(published)*. Else it's what the files
  hold: BTI's fields are those of an item's blueprint, and BTC's those of
  a creature's.
- The program's table also names 2063 `bik`, the loose
  [films](movies.md), and the install's other files, which aren't
  resources here: 2018 `tlk` ([the string table](tlk.md)), 2011 `mod`,
  3002 `rim`, 9997 `erf`, 9998 `bif` and 9999 `key` *(from the code)*.

### Resrefs

- **Length:** 1 to 16 characters, in 16 bytes, with NULs after a shorter
  name. 26,299 of the 78,004 use all 16, with no NUL. The shortest are
  waypoints in `unk_m44aa_s.rim`, `3` and `r`.
- **Characters:** lower-case letters, digits and underscores, but for
  capitals, 84 hyphens (`p_hk-47_atk1`), 57 plus signs and 7 exclamation
  marks (scripts' names), and 3 spaces (`LMA_tech01 copy`, in each world
  texture pack).
- **Case:** the key's, the modules' and `lips/`' resrefs are all in lower
  case. 9,170 of the texture packs' 11,453 and 153 of `rims/`' 1,936 have
  capitals, and all 153 in `rims/` are the same name and type as one in
  the key, in other case (`FX_droid01`, `fx_droid01`). That suggests the
  game matches names with case ignored *(inferred)*.
- **Uniqueness:** no archive holds two resources with the same name and
  type, even with case ignored. Across the archives there are 58,118
  names and types; 8,281 are in more than one archive, `module` (IFO) in
  117. A name may have several types: a model and its MDX, a picture and
  its TXI.

### Where loose resources lie

| Folder | Files | What |
|---|---|---|
| `Override/` | 75 | TPC textures, all named as in the world texture packs |
| `streamwaves/` | 13,799 | [Voices](sounds.md), as `.wav`: 489 at its top, 13,310 two folders down |
| `streammusic/` | 119 | Music and ambient loops, as `.wav` |
| `streamsounds/` | 970 | Sounds, as `.wav` |
| `movies/` | 63 | [Films](movies.md), as `.bik` |

- A nested voice's folders are its name's characters 2 to 6 and 7 to 12:
  `<5>/<6>/n<the same 11><4 more>.wav`, 16 characters, in all 13,310,
  with case ignored: the folders' names are in lower case, and 13,162 of
  the files' have capitals (13,159 are all capitals). 13,179 of the
  [string table](tlk.md#the-sounds)'s sounds are nested voices, named by
  resref alone. The program's data holds `HD0:STREAMWAVES\%s\%s\%s`
  (0x7427e0) *(from the code)*. So the game finds the folders from the
  name *(inferred)*.
- Every loose file's name is 16 characters at most, but for
  `streammusic/al_nt_dunwindlite.wav`, 17, which is beside a
  16-character `al_nt_dunwinlite.wav`.
- `swkotor.ini`'s `[Alias]` section names 14 folders, `OVERRIDE=.\Override`
  and `STREAMWAVES=.\StreamWaves` among them, as Neverwinter Nights'
  `nwn.ini` does in Torlack's notes *(published)*. The program's data
  holds these names and others, each with a folder, `LIPS` with `.\lips`
  and `RIMS` with `.\rims` among them (0x7459bc to 0x745d90)
  *(from the code)*. They're its defaults *(inferred)*.
- `chitin.key` and `dialog.tlk` are in the install's folder.

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the archives and folders; the program's
  table of types, read in `swkotor.exe` from the code that fills it,
  and its strings, at the addresses given; BioWare's *Key and BIF File
  Formats* (`KeyBIF_Format.pdf`), section 1.2 for Aurora's order of search
  and 1.3 for the types it lists, and Torlack's *NWN Data File Basics*, as
  leads *(published)*.
- **How it was checked:** a throwaway reader listed every resource in
  every archive, with its type, place and first bytes; every resref's
  length, characters and case were counted; each loose folder was walked.
  The counts are the reader's.

## Open questions

- The order the game searches in. A resource can be in more than one of
  `Override/`, a module's RIMs, `rims/`, the texture packs and the key's
  BIFs (`global.rim` and `2da.bif` both hold 153 tables, and everything
  in `rims/` is in the key too), and the program will say which wins
  ([phase 2](../PLAN.md#phases)). For Aurora, BioWare's key document puts
  ERF archives first, then folders, then keys, the last added of each kind
  first *(published)*. Whether Odyssey keeps that isn't known.
- Which of `global.rim` and `miniglobal.rim` the game reads, and when.
- Why one music file's name is longer than a resref can be.
