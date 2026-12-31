# Knights of the Old Republic: resources and their types

> **Status:** partial · **Code:** `src/engines/odyssey/formats/resource_type.cpp`, `src/engines/odyssey/kotor/resources.cpp` · **Checked on:** US 1.0, the 78,004 resources in the BIF, ERF, MOD and RIM archives, the 15,026 files in `Override/`, the stream folders and `movies/`, and the order of search after start-up and with each of the 117 modules · **Confidence:** layout confirmed; behaviour from the code unless marked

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
archives are of 38 types. One resource can be in several places; which
the game reads is [the order of search](#the-order-of-search).

## Layout

### Type numbers

The program's own table pairs 86 type numbers with extensions, from 0
(`res`) to 9999 (`key`), and 0xffff with none (0x5e3900) *(from the code)*.
[The program's table](#the-programs-table) lists them all; these 38 are
used:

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
| 2029 | `dlg` | Conversations | 1,167 | `templates.bif` 32; modules 1,135 | [Conversations](dlg.md) |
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
| 2056 | `jrl` | Journals | 4 | `_newbif.bif` 1 (`global`); modules 3 | [The journal](jrl.md) |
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

### The program's table

The code at 0x5e3900 makes room for 87 numbers and 87 strings, and stores
each pair in turn: the number into its slot, then the extension's string,
from the program's data, into its own. In that order, with the
instruction that stores the number and the string's place in the data:

| Order | Number | Extension | Stored at | String at |
|---|---|---|---|---|
| 0 | 0 | `res` | 0x5e3972 | 0x7459a0 |
| 1 | 1 | `bmp` | 0x5e398f | 0x74599c |
| 2 | 2 | `mve` | 0x5e39a8 | 0x745998 |
| 3 | 3 | `tga` | 0x5e39c1 | 0x745994 |
| 4 | 4 | `wav` | 0x5e39da | 0x744f24 |
| 5 | 7 | `ini` | 0x5e39f3 | 0x745990 |
| 6 | 10 | `txt` | 0x5e3a0c | 0x74598c |
| 7 | 2022 | `txi` | 0x5e3a25 | 0x745988 |
| 8 | 9999 | `key` | 0x5e3a3e | 0x745984 |
| 9 | 9998 | `bif` | 0x5e3a57 | 0x745980 |
| 10 | 9997 | `erf` | 0x5e3a70 | 0x74597c |
| 11 | 2000 | `plh` | 0x5e3a89 | 0x745978 |
| 12 | 2001 | `tex` | 0x5e3aa2 | 0x745974 |
| 13 | 2002 | `mdl` | 0x5e3abb | 0x745970 |
| 14 | 2007 | `lua` | 0x5e3ad4 | 0x74596c |
| 15 | 2003 | `thg` | 0x5e3aed | 0x745968 |
| 16 | 2008 | `slt` | 0x5e3b06 | 0x745964 |
| 17 | 2009 | `nss` | 0x5e3b22 | 0x745960 |
| 18 | 2010 | `ncs` | 0x5e3b3e | 0x74595c |
| 19 | 2011 | `mod` | 0x5e3b5a | 0x745958 |
| 20 | 2012 | `are` | 0x5e3b76 | 0x745954 |
| 21 | 2013 | `set` | 0x5e3b92 | 0x745950 |
| 22 | 2014 | `ifo` | 0x5e3bae | 0x74594c |
| 23 | 2015 | `bic` | 0x5e3bca | 0x745948 |
| 24 | 2016 | `wok` | 0x5e3be6 | 0x745944 |
| 25 | 6 | `plt` | 0x5e3c02 | 0x745940 |
| 26 | 2005 | `fnt` | 0x5e3c1e | 0x74593c |
| 27 | 2017 | `2da` | 0x5e3c3a | 0x745938 |
| 28 | 2018 | `tlk` | 0x5e3c56 | 0x745934 |
| 29 | 8 | `mp3` | 0x5e3c72 | 0x745930 |
| 30 | 9 | `mpg` | 0x5e3c8e | 0x74592c |
| 31 | 2024 | `bti` | 0x5e3caa | 0x745928 |
| 32 | 2025 | `uti` | 0x5e3cc6 | 0x745924 |
| 33 | 2026 | `btc` | 0x5e3ce2 | 0x745920 |
| 34 | 2027 | `utc` | 0x5e3cfe | 0x74591c |
| 35 | 2031 | `btt` | 0x5e3d1a | 0x745918 |
| 36 | 2032 | `utt` | 0x5e3d36 | 0x745914 |
| 37 | 2023 | `git` | 0x5e3d52 | 0x745910 |
| 38 | 2029 | `dlg` | 0x5e3d6e | 0x74590c |
| 39 | 2030 | `itp` | 0x5e3d8a | 0x745908 |
| 40 | 2033 | `dds` | 0x5e3da6 | 0x745904 |
| 41 | 2034 | `bts` | 0x5e3dc2 | 0x745900 |
| 42 | 2035 | `uts` | 0x5e3dde | 0x7458fc |
| 43 | 2036 | `ltr` | 0x5e3dfa | 0x7458f8 |
| 44 | 2037 | `gff` | 0x5e3e16 | 0x7458f4 |
| 45 | 2038 | `fac` | 0x5e3e32 | 0x7458f0 |
| 46 | 2039 | `bte` | 0x5e3e4e | 0x7458ec |
| 47 | 2040 | `ute` | 0x5e3e6a | 0x7458e8 |
| 48 | 2041 | `btd` | 0x5e3e86 | 0x7458e4 |
| 49 | 2042 | `utd` | 0x5e3ea2 | 0x7458e0 |
| 50 | 2043 | `btp` | 0x5e3ebe | 0x7458dc |
| 51 | 2044 | `utp` | 0x5e3eda | 0x7458d8 |
| 52 | 2045 | `dft` | 0x5e3ef6 | 0x7458d4 |
| 53 | 2046 | `gic` | 0x5e3f12 | 0x7458d0 |
| 54 | 2047 | `gui` | 0x5e3f2e | 0x7458cc |
| 55 | 2048 | `css` | 0x5e3f4a | 0x7458c8 |
| 56 | 2049 | `ccs` | 0x5e3f66 | 0x7458c4 |
| 57 | 2050 | `btm` | 0x5e3f82 | 0x7458c0 |
| 58 | 2051 | `utm` | 0x5e3f9e | 0x7458bc |
| 59 | 2052 | `dwk` | 0x5e3fba | 0x7458b8 |
| 60 | 2053 | `pwk` | 0x5e3fd6 | 0x7458b4 |
| 61 | 2054 | `btg` | 0x5e3ff2 | 0x7458b0 |
| 62 | 2055 | `utg` | 0x5e400e | 0x7458ac |
| 63 | 2056 | `jrl` | 0x5e402a | 0x7458a8 |
| 64 | 2057 | `sav` | 0x5e4046 | 0x7458a4 |
| 65 | 2058 | `utw` | 0x5e4065 | 0x7458a0 |
| 66 | 2059 | `4pc` | 0x5e4084 | 0x74589c |
| 67 | 2060 | `ssf` | 0x5e40a3 | 0x745898 |
| 68 | 2061 | `hak` | 0x5e40c2 | 0x745894 |
| 69 | 3000 | `lyt` | 0x5e40e1 | 0x745890 |
| 70 | 3001 | `vis` | 0x5e4100 | 0x74588c |
| 71 | 3002 | `rim` | 0x5e411f | 0x745888 |
| 72 | 11 | `wma` | 0x5e413e | 0x745884 |
| 73 | 3003 | `pth` | 0x5e415d | 0x745880 |
| 74 | 3005 | `BWM` | 0x5e417c | 0x74587c |
| 75 | 12 | `wmv` | 0x5e419b | 0x745878 |
| 76 | 3004 | `lip` | 0x5e41ba | 0x745874 |
| 77 | 2062 | `nwm` | 0x5e41d9 | 0x745870 |
| 78 | 2063 | `bik` | 0x5e41f8 | 0x74586c |
| 79 | 3006 | `txb` | 0x5e4217 | 0x745868 |
| 80 | 3007 | `tpc` | 0x5e4236 | 0x745864 |
| 81 | 3008 | `mdx` | 0x5e4255 | 0x745860 |
| 82 | 3009 | `rsv` | 0x5e4274 | 0x74585c |
| 83 | 3010 | `sig` | 0x5e4293 | 0x745858 |
| 84 | 13 | `xmv` | 0x5e42b2 | 0x745854 |
| 85 | 3011 | `XBX` | 0x5e42d1 | 0x745850 |
| 86 | 0xffff | none (`""`) | 0x5e42f0 | 0x7356e4 |

- Two are in capitals: 3005 `BWM`, the walkmeshes' signature, which no
  archive uses as a type, and 3011 `XBX`.
- No number and no extension is there twice, even with case ignored.
- A number's extension is found by going through the numbers in this
  order; one that isn't there gets the last string, the empty one
  (0x5e45c0). An extension's number is found the same way, comparing with
  A to Z taken as a to z and nothing else folded (0x5e4600, 0x5e3020); one
  that isn't there gets 0xffff *(from the code)*.
- The 48 not in [the list of those used](#type-numbers) aren't in the
  install's archives.
- BioWare's key document lists 39 of the 86, with the same numbers and
  extensions: the 30 it has of those used, and `bmp`, `plt`, `ini`,
  `txt`, `set`, `dds`, `gff`, `dft` and `gic`. It also lists three the
  program hasn't: 2064 `ndb`, 2065 `ptm` and 2066 `ptt` *(published)*.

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
  the key, in other case (`FX_droid01`, `fx_droid01`). The program
  matches them with case ignored ([matching](#matching)).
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
  resref alone. The program finds the folders from the name
  ([opened by path](#opened-by-path)).
- Every loose file's name is 16 characters at most, but for
  `streammusic/al_nt_dunwindlite.wav`, 17, which is beside a
  16-character `al_nt_dunwinlite.wav`.
- `swkotor.ini`'s `[Alias]` section names 14 folders, `OVERRIDE=.\Override`
  and `STREAMWAVES=.\StreamWaves` among them, as Neverwinter Nights'
  `nwn.ini` does in Torlack's notes *(published)*. The program's data
  holds these names and others, each with a folder, `LIPS` with `.\lips`
  and `RIMS` with `.\rims` among them (0x7459bc to 0x745d90)
  *(from the code)*. They're its defaults ([aliases](#aliases)).
- `chitin.key` and `dialog.tlk` are in the install's folder.

## Behaviour

How the game finds a resource was read in `swkotor.exe`'s code, as
[the working note](../research/search-order.md) sets out; nothing was
run.

### The order of search

The game asks for a resource by its resref and type. It takes the
resource from the first container that has it (0x4070d0). The containers
are asked by kind, in this order:

1. Folders.
2. ERF-kind archives (ERF, MOD, SAV, NWM, HAK) added with flag 1.
3. RIMs.
4. ERF-kind archives added with flag 2.
5. Keys, with their BIFs.

Within a kind, the container added last is asked first (0x406e42). An
ERF-kind archive with another flag would never be asked, but every add
gives 1 or 2 (0x408640). This isn't Aurora's order: BioWare's key
document gives ERFs, then folders, then keys *(published)*.

With a module loaded from `modules/`, the order is this:

| # | Containers, the first asked first |
|---|---|
| 1 | Folders: `streammusic/`, `streamwaves/`, `movies/`, `portraits/`, `servervault/`, `rims/`, `errortex/`, `Override/`, `tempclient/` |
| 2 | `Override/textures.erf`, with flag 1; none in the install |
| 3 | RIMs: the module's own (`currentgame/<module>.rim`), `modules/<module>_s.rim`, `rims/<module>_adx.rim`, `rims/<module>_a.rim` (none in the install), the menus' `mainmenu.rim` and `chargen.rim` while they're added, then `rims/global.rim` |
| 4 | ERF-kind, with flag 2: the module's MOD or a save's SAV, `lips/localization.mod`, `lips/<module>_loc.mod`, `players.erf` (none in the install), `swpc_tex_gui.erf`, then the world's texture pack |
| 5 | `chitin.key` |

- `Override/` isn't the first folder asked: seven folders added after it
  come before it (0x5f4cc1 to 0x5f4f78). In the install they share no
  resref and type with `Override/` *(confirmed)*.
- So `Override/`'s textures win over the packs, `global.rim` wins over
  the key, and a module's RIMs win over `global.rim`. In the install the
  75 textures in `Override/` are also in `swpc_tex_tpa.erf`, the 949
  resources of `global.rim` are all in the key, and 14 modules' `_s`
  RIMs share 8 scripts and 8 items with `global.rim` *(confirmed)*.
- A container added again under the same name isn't added twice: it's
  loaded again in place, keeping its place in the order and its first
  flag (0x4100c0). The name is compared exactly, case kept (0x406d4c).
- If a container holds two entries of one resref and type, the first
  stays and the second is dropped without a message (0x40e7f0). No
  container in the install has two *(confirmed)*.
- A new container that doesn't load is taken out again and not asked
  (0x406e42). One added again stays in its place, and holds nothing if
  its file doesn't load again (0x410144 to 0x41014a).

### Matching

- A resref matches with case ignored: every table keeps its names
  folded, and the hash folds them too (0x40e7f0, 0x40d360). The fold is
  to lower case *(inferred)*.
- A name longer than 16 characters is cut to 16 (0x406060), and every
  container is asked with the cut name.
- The type's number must be equal (0x40eab0).

### Folders

- A folder is listed once, when it's added (0x40f060). A file put there
  later isn't seen until the folder is added again.
- Only a folder's top is listed, not its subfolders: entries with
  attribute 0x10, folders, are passed over (0x5e5b4d), the listing call
  taken for a find-first call by its use *(inferred)*.
- A folder that isn't there is still added, holding nothing (0x40f0db).
- A file's resref is its name up to its first `.`, cut to 16 characters
  (0x406430).
- A file's type is the three characters after that `.`, with case
  ignored (0x4064e0): `pic.tga.bak` is `pic.tga`.
- A file is left out if it has no `.`, starts with a `.`, or has an
  extension the game doesn't know.

### Archives

- A key is `<name>.key` (0x40f9e0). An ERF-kind archive is the first of
  `<name>.nwm`, `.mod`, `.sav`, `.erf` and `.hak` that opens, which must
  then have its kind's signature: one with another fails, and the next
  isn't tried (0x40f220, 0x40f5c9 to 0x40f60c). A RIM is `<name>.rsv`,
  else `<name>.rim` (0x40e659).
- An ERF-kind archive or a RIM of no resources doesn't load (0x40f621,
  0x40f8c6), nor does a key of no BIF and no resource (0x40fb02 to
  0x40fb0e). Nine modules' `<module>_loc.mod`, `danm14ae_loc.mod` among
  them, hold no resource (14 of `lips/` in all) *(confirmed)*. So those
  modules add no lip-sync archive of their own.

### Aliases

- A path starts with an alias, such as `OVERRIDE:` or `HD0:`, that names
  a folder (0x5e82d0).
- Each alias comes from `swkotor.ini`'s `[Alias]` section; one that isn't
  there takes the program's default (0x5e4320).
- The program reads the ini with its own reader, not Windows'
  ([the ini files](files.md#the-ini-files)): section and key names match
  with their case kept (0x5e72e0).
- An alias set to nothing (`OVERRIDE=`) isn't stored, and doesn't take
  the default either (0x5e8800).
- A value without a `\` at its end gets one, and the name is stored in
  upper case (0x5e8800).
- An alias matches with case ignored. The first stored whose name starts
  with the one asked wins, so `TEMP:` is `TEMPCLIENT` when no `TEMP` is
  stored (0x5e8270).
- A path with no alias, or one not stored, resolves to nothing
  (0x5e82d0).
- The install's ini sets 14 aliases. `RIMS`, `LIPS`, `MOVIES`,
  `ERRORTEX` and `PORTRAITS` take their defaults, `.\rims`, `.\lips`,
  `.\movies`, `.\errortex` and `.\portraits` (0x5e4650).

### Texture packs

- `swkotor.ini`'s `[Graphics Options]` `Texture Quality` picks a row of
  `texpacks.2da`. The row's `Texture` names the world's pack and its
  `Gui` the interface's, both in `TexturePacks/` (0x5edaf0). The
  install's 2 takes `swpc_tex_tpa` *(confirmed)*.
- The value is made a number by 0x5e2200, which hands it to the C
  runtime in its encrypted pages (0x6f5827). So it's read as C's `atoi`
  reads one *(inferred)*, and a number too big wraps round *(guessed)*.
- With no `Texture Quality`, or one of 4 or more, the game takes row 0,
  `swpc_tex_tpc` (0x5f5165).
- A value under 4, negative ones too, gives its low byte as the row
  (0x5f5151, 0x5edaf0). A row past the table's end, such as 3, adds no
  pack at all (0x5edc0f). -1 is row 255, the row it starts from, so it
  does nothing (0x5edb4e), and -254 is row 2. This wasn't tried.
- The interface's pack is added after the world's, so it's asked first
  (0x5edd10, 0x5edd5f).
- A change in the options swaps the world pack: an unchanged name stays
  where it is, and a new one is asked before every other archive with
  flag 2 until the next module loads (0x706100). This wasn't tried.

### A module's resources

- Before a module loads, `modules/<module>.rim` is copied into
  `currentgame/`, and the game reads it from there (0x4b0f70)
  *(inferred)*. A MOD is copied in its place when there's one, and a
  saved game's SAV the same way (0x4b9200) *(inferred)*.
- The game then adds these, in order (0x4c3bc0, 0x409340):
  1. `players.erf`.
  2. `lips/<module>_loc.mod`.
  3. `lips/localization.mod`.
  4. `rims/<module>_a.rim` and `rims/<module>_adx.rim`, if they exist.
  5. `modules/<module>.mod` if it exists, else `modules/<module>_s.rim`.
  6. The module's own RIM, or a save's SAV.
- `modules/` is a folder only while step 5 looks, and `currentgame/`
  while step 6 does (0x4095ec, 0x40979f, 0x4097b1 to 0x4098ca).
- An add that fails skips the rest, and the program then looks for the
  module as an ERF in `currentgame/` (0x409933).
- Loading a module first deletes the loaded module's object, the same
  module's too (0x4b9088, 0x4b8e98). Its destructor takes its archives
  out (0x4c62e0, 0x4c63f4). The new module's object is made after, and
  its constructor adds the new archives (0x4c7ee0, 0x4c822e).
- So a module loaded again has its archives at the heads of their kinds
  again: before a world pack changed since, for one.
- 0x4c8a90, called next with the same name, would take out another
  module's archives and add the new ones, but for that name does nothing
  (0x4c8b62).
- The load is asked for by a message (0x4b8fa0, 0x56c570), and its
  handler, 0x4ba9b8, makes the new object. The way between the two
  wasn't traced: it's read from the message's fields *(inferred)*.
- `rims/` holds 12 RIMs, and the program names only `global`, `mainmenu`
  and `chargen`. So `miniglobal`, `subglobal`, `legal` and the `dx` twins
  aren't read *(inferred)*.

### Opened by path

- Music, voices and sounds are opened by their paths in `streammusic/`,
  `streamwaves/` and `streamsounds/`, not through the containers
  (0x5d95e0).
- A voice named `n` and 15 more characters, the second not `_`, lies two
  folders down: the folders are its characters 2 to 6 and 7 to 12
  (0x5d96c6 to 0x5d9717).
- A film's name with a `.` is a path, opened as it is: no alias and no
  extension are added (0x405409 to 0x40542f). The path is from the
  program's working folder, the game's *(inferred)*. The `.` is looked
  for through the runtime's encrypted pages (0x6f5e20), as `strchr` does
  *(inferred)*.
- Any other film is opened as `MOVIES:<name>.bik`, or as `<name>.bik`
  resolved if the name has a `:` (0x405436 to 0x40547e).
- The string table is opened as `dialog.tlk` by its path (0x5f502f)
  *(inferred)*.

## In Reluva

- `src/engines/odyssey/formats/resource_type.h` has the program's table,
  in its order: `resourceExtension()` gives a number's extension, and
  `resourceTypeOf()` an extension's number, case ignored as the program
  ignores it, with `kResourceTypeNone` (0xffff) for one it hasn't.
- Every archive's resources are named `<resref>.<extension>`
  (`resourceName()`), and found by that name with case ignored, so the
  archives can be a `SearchSet`'s. A type the table has no extension for
  is named by its number, `<resref>.4000`, and an extension of digits
  alone is read as the number it spells: so `resref.3` finds
  `resref.tga` too. No resource in the install needs it.
- The archives are read by `KeyArchive` ([the key](key.md#in-reluva)),
  `ERFArchive` ([ERF](erf.md#in-reluva)) and `RIMArchive`
  ([RIM](rim.md#in-reluva)).
- `reluva-tool odyssey archives <game folder>` reads every resource of
  every archive and counts them by type: the 38 types and their counts
  in [the list of those used](#type-numbers) are its. The table, the
  lookups and the names are tested by `odyssey.unit.archives`.
- The order of search is `Resources`
  (`src/engines/odyssey/kotor/resources.h`). It opens an install as the
  game starts, from `swkotor.ini`'s text: the aliases, the folders, the
  key, `global.rim` and the two texture packs. Its containers are asked
  in the game's order: `find()` gives the one a resource is read from,
  by resref and type or by `<resref>.<extension>`, and
  `containersWith()` every one that has it. A `Container` cuts the resref
  it's asked for as `find()` does. `loadModule()` and `unloadModule()`
  add and take out a module's archives; `loadModule()` takes the loaded
  module's out first, the same module's too. `setTextureQuality()` swaps
  the packs. `streamFile()`, `movieFile()` and `talkTableFile()` give the
  files opened by path.
- The aliases are `Aliases` (`src/engines/odyssey/kotor/aliases.h`), set
  from the ini by `GameIni`, the program's reader
  (`src/engines/odyssey/kotor/game_ini.h`). A resolved path is found in
  the game's folder with case ignored; one on a drive (`d:\`) or out of
  the folder isn't there.
- A folder is a `GameFolder` (`src/engines/odyssey/kotor/game_folder.h`),
  listed as the program lists one. It lists in Windows' order on every
  system, so of two files of one resref and type the same one stays.
- Done differently: the module's own RIM is read from `modules/`, where
  the game's copy in `currentgame/` comes from, at the copy's place in
  the order. A RIM's signature is checked, which the program doesn't do.
  A file that's there but doesn't read is listed in `problems()`. A
  module whose archive doesn't read isn't loaded, where the program
  goes on to look in `currentgame/`. An install without `chitin.key`
  isn't opened, where the program goes on without it (0x5f4dfb).
- Not yet: saved games (`GAMEINPROGRESS:`, a SAV) and the menus' RIMs
  (`mainmenu.rim`, `chargen.rim`).
- `reluva-tool odyssey resources <game folder> [-ini <file>|none]
  [-module <name>... | -modules] [-hash]` opens an install and prints the
  ini it read and its aliases, then each container in the order of
  search with its kind, flag, file, resources and how many of them it
  supplies, and reads every resource supplied.
  Then each module given, or with `-modules` every one in `modules/`, is
  loaded on its own, with what it adds. Over US 1.0 it loads all 117
  modules and reads 367,165 resources, with no problem.
- Both commands read the install's `swkotor.ini`, or the file `-ini`
  gives, or none with `-ini none`, which takes the program's defaults.
  The install's is the player's: the options screen rewrites it.
- `reluva-tool odyssey find <game folder> [-ini <file>|none]
  [-module <name>] <resref.ext>...` gives where a resource is read from,
  then every other container that has it.
- `odyssey.unit.resources` (`tests/engines/odyssey/unit/resources.cpp`)
  builds an install of each kind of container, and checks the order, the
  folders' names, the ini and the aliases, the texture packs, the
  modules and the streams' paths.

## Sources and checks

- **Where the facts come from:** the archives and folders; the program's
  table of types, read in `swkotor.exe` from the code that fills it
  (each store of a number and of a string's address, in a disassembly of
  0x5e3900 to 0x5e4306), its strings, and the two lookups, at the
  addresses given; BioWare's *Key and BIF File
  Formats* (`KeyBIF_Format.pdf`), section 1.2 for Aurora's order of search
  and 1.3 for the types it lists, and Torlack's *NWN Data File Basics*, as
  leads *(published)*.
- **Where the behaviour comes from:** a disassembly of US 1.0's
  `swkotor.exe` as it lies in its file, and its strings, at the
  addresses given, as [the working note](../research/search-order.md)
  sets out. Nothing was run.
- **How it was checked:** a throwaway reader listed every resource in
  every archive, with its type, place and first bytes; every resref's
  length, characters and case were counted; each loose folder was walked.
  The counts are the reader's. Reluva's readers list the same 78,004
  resources, each with the survey's archive, resref, type, offset and
  size, and `reluva-tool odyssey archives` gives the same counts.
- **How the order was checked:** the note's addresses were each read
  twice. `reluva-tool odyssey resources -modules` loads every module of
  the install and reads each resource each state supplies, and `find`
  gives the overlaps in [the order of search](#the-order-of-search). The
  game-files test records the `resources -modules` run
  (`tests/engines/odyssey/gamedata.cmake`), with an ini of its own that
  holds only `Texture Quality=2`, as the shipped one has. Its aliases
  then take the program's defaults, which name the same folders as the
  shipped ini's, in other case.

## Open questions

- When the menus add `mainmenu.rim` and `chargen.rim`, and take them out
  again.
- Whether `miniglobal.rim`, `subglobal.rim`, `legal.rim` and the `dx`
  twins are ever read: the program names none of them.
- What a change of Texture Quality, or a row past `texpacks.2da`'s end,
  does in the running game.
- Why one music file's name is longer than a resref can be. The game
  would list it as `al_nt_dunwindlit` *(inferred)*.
