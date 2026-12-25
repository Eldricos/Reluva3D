# Knights of the Old Republic: RIM archives (`.rim`)

> **Status:** decoded · **Code:** `src/engines/odyssey/formats/rim_archive.cpp` · **Checked on:** US 1.0, all 246 RIM files (22,509 resources) · **Confidence:** confirmed unless marked

## Overview

A RIM archive holds [resources](resources.md) with their names and types,
as an [ERF](erf.md) does, but with a layout of its own. No BioWare
document covers it: the layout here was worked out from all 246 files.
They lie in two folders:

- **`modules/`**: 234, two for each of the 117 modules. `<module>.rim`
  holds the area (ARE), its objects (GIT) and the module's details (IFO);
  `<module>_s.rim` holds the rest: scripts, blueprints, conversations,
  paths.
- **`rims/`**: 12. `global.rim` holds tables, scripts, sounds, models,
  sound sets and items for the whole game *(inferred)*. `miniglobal.rim`
  holds a part of them. `chargen.rim` and `mainmenu.rim` hold models, for
  character creation and the main menu *(inferred)*. `legal.rim` and
  `subglobal.rim` are empty. Each has a "dx" twin that
  holds its models' MDX; the empty ones' twins are empty too.

## Layout

### The header

120 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `RIM ` |
| 4 | 4 | `V1.0` |
| 8 | 4 | 0 in all |
| 12 | 4 | Resources |
| 16 | 4 | Offset of the resource table: 120 |
| 20 | 4 | 1 in the six dx twins, 0 in the others |
| 24 | 96 | NULs |

### The resource table

At 120, 32 bytes for each resource:

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | Resref, NULs filling what the name doesn't ([resrefs](resources.md#resrefs)) |
| 16 | 4 | Type ([type numbers](resources.md#type-numbers)); its top two bytes are 0 in all |
| 20 | 4 | Id: the entry's index, from 0 |
| 24 | 4 | Offset of its bytes |
| 28 | 4 | Size |

No two entries in a file have the same resref and type, even with case
ignored.

### The resources' bytes

They follow the table in its order, with NULs between them:

- **In a plain RIM** the first starts 8 bytes after the table, and each
  next one on the first multiple of 4 that's at least 16 bytes after the
  end of the one before.
- **In a dx twin** the first starts on the first multiple of 128 after
  the table, and each next one on the first multiple of 128 that's at
  least 16 bytes after the end of the one before. An empty resource still
  takes 128 bytes.
- 10 NULs follow the last resource, in every file that has one.
- The sizes are exact: each of the 9,774 GFF resources' is its GFF's own.

A reader can go by the offsets and sizes alone; the rule matters only to
write a RIM as the game's are. 153 resources are empty, all MDX in dx
twins: 118 in `globaldx.rim`, 34 in `miniglobaldx.rim`, one in
`mainmenudx.rim`. The four empty RIMs are their header alone, 120 bytes.

### What the modules' RIMs hold

`<module>.rim` holds three resources, always the ARE, the GIT and the IFO,
in that order in 114 and as IFO, ARE, GIT in three. The ARE and GIT share
a name, which is the module's in one alone (`M12ab.rim`, `m12ab`):
`danm13.rim` holds `m13aa`. The 117 have 106 names: six are in two to four
modules each (`stunt_levbridge` in `STUNT_03a.rim` and `STUNT_06.rim`).
The IFO is always `module`.

`<module>_s.rim` holds 5 to 513, 20,222 in all:

| Type | Resources | Modules with any |
|---|---|---|
| NCS | 10,861 | 117 |
| UTW | 2,049 | 97 |
| UTC | 1,753 | 113 |
| UTP | 1,467 | 108 |
| DLG | 1,135 | 113 |
| UTT | 1,100 | 89 |
| UTS | 635 | 97 |
| UTD | 525 | 84 |
| UTI | 436 | 83 |
| PTH | 132 | 117 |
| UTE | 68 | 34 |
| UTM | 38 | 20 |
| FAC | 20 | 20 |
| JRL | 3 | 3 |

The 234 files are 72,465,113 bytes, with 20,573 resources.

### What `rims/` holds

| RIM | Bytes | Resources |
|---|---|---|
| `global.rim` | 20,718,578 | 949: WAV 246, NCS 246, MDL 168, 2DA 153, SSF 105, UTI 31 |
| `globaldx.rim` | 630,666 | MDX 180: the 168 models' in `global.rim`, and 12 whose models are in the key's BIFs |
| `miniglobal.rim` | 12,282,394 | 704: WAV 129, NCS 246, MDL 40, 2DA 153, SSF 105, UTI 31 |
| `miniglobaldx.rim` | 224,266 | MDX 40, its twin's models' |
| `chargen.rim` | 2,555,540 | MDL 30 |
| `chargendx.rim` | 1,969,674 | MDX 30, its twin's models' |
| `mainmenu.rim` | 387,869 | MDL 1 |
| `mainmenudx.rim` | 265,082 | MDX 2: its twin's model's, and an empty one |
| `legal.rim`, `legaldx.rim`, `subglobal.rim`, `subglobaldx.rim` | 120 each | None |

- Everything in `miniglobal.rim` is in `global.rim` too, byte for byte,
  and everything in `miniglobaldx.rim` is in `globaldx.rim`.
- Every one of the folder's 1,936 resources has a namesake of its type in
  the key, with case ignored.
- 153 of them have capitals in their resrefs, in `chargen.rim`,
  `chargendx.rim`, `global.rim`, `globaldx.rim` and `miniglobal.rim`,
  where the key's namesakes are in lower case.

### How the program reads one

The program's RIM loader starts at 0x40f7f0.

- It opens `<name>.rsv` (type 3009) if there is one, else `<name>.rim`
  (0x40e659, 0x40e70c), and reads the whole file into memory (0x40e79e)
  *(from the code)*.
- It compares no signature or version: its code holds no `RIM ` and its
  data no `RIM V1.0` *(from the code)*.
- A RIM of no resources isn't taken (0x40f8c6) *(from the code)*.
- It reads the table's 32-byte entries in turn from the offset at 16,
  folds each resref to one case (0x405fe0), and adds each resource by its
  name and type (0x40f9a4) *(from the code)*.

## In Reluva

- `RIMArchive` (`src/engines/odyssey/formats/rim_archive.h`) reads the header and
  the resource table, and is an `Archive` of the resources, named
  `<resref>.<extension>` ([resources](resources.md#in-reluva)). Only the
  table is kept in memory: each read opens the file and seeks to the
  resource, by the table's offset and size alone.
- It keeps the word at 20 and each entry's id, and takes a type from its
  word's low 16 bits, as a type is 16 bits in the other archives; the top
  two bytes are 0 in every file.
- It refuses, with a message naming the file and why: a file shorter
  than the 120-byte header; a signature other than `RIM ` or a version
  other than `V1.0`, which [the program doesn't
  check](#how-the-program-reads-one); a table or a resource that runs
  past the end of the file. It takes a RIM with no resources, which the
  program's loader doesn't. Where each resource starts, and the NULs between them, aren't
  checked: [the rule](#the-resources-bytes) matters only for writing one.
- `reluva-tool odyssey archives <game folder>` reads every resource of
  `modules/` and `rims/`. `reluva-tool odyssey list <archive file>` prints
  each resource's id, offset, size and type, and `reluva-tool odyssey
  extract <archive file> <resref.ext> <out file>` writes one out.
- `odyssey.unit.archives` builds a module's RIM, a dx twin and one whose
  table isn't at 120, reads them back, and checks each refusal, with
  counts and offsets that would wrap past 2^32 and a file cut short.

## Sources and checks

- **Where the facts come from:** the files alone. No published document
  was used for the layout.
- **How it was checked:** a throwaway reader over all 246 files: every
  header byte, every entry, the bytes between the resources and after the
  last, each GFF resource's size against its own header; the rule of where
  each resource starts tested on all 22,267 that follow another; the
  modules' pairs compared by type, `rims/`' twins by name and MD5, and
  `rims/`' resources with the key's by name and type. The counts are the
  reader's. Reluva's reader lists the same 22,509 resources, each with
  the throwaway reader's resref, type, offset and size, and reads each
  with its size.

## Open questions

- What the word at 20 means. It's 1 only in the dx twins, whose
  resources start on multiples of 128.
- When the game reads `miniglobal.rim` rather than `global.rim`.
