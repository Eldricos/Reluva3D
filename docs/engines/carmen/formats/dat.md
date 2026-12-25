# Carmen Sandiego: resource files (`.DAT`)

> **Status:** decoded · **Code:** `src/engines/carmen/formats/resources.cpp`, `src/engines/carmen/game_data.cpp` · **Checked on:** version 1.1, all eight files, 927 resources · **Confidence:** confirmed unless marked

## Overview

Everything the game shows, says and plays, but for what is inside its
program ([program.md](program.md)), is in eight files of one layout, in
the game's folder. The other three `.DAT` files are what the game writes
([saves.md](saves.md)).

| File | Resources | What they are |
|---|---|---|
| `CAR4.DAT` | 370 | Interface pictures and palettes, texts, sound card instruments |
| `COUNTRY.DAT` | 432 | The 48 places, nine resources each ([places.md](places.md)) |
| `DOSSIERS.DAT` | 17 | The suspects' portraits, 850 to 866: 62 x 75, but for 855, of two people, 92 x 111 |
| `BUBBLE.DAT` | 8 | One set of pictures: 7 small ones, pointers among them *(inferred)* |
| `IBM_SND.DAT` | 62 | PC speaker sounds ([sounds.md](sounds.md)) |
| `DIGISND1.DAT` | 3 | Digitised sounds |
| `DIGISND2.DAT` | 22 | Digitised sounds |
| `MIDISND.DAT` | 13 | Tunes for sound cards |

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | size of this header and the resources: where the index starts |
| 4 | 2 | size of the index |
| 6 | | the resources, one after another |
| | | the index, to the end of the file |

### A resource

A byte, the checksum, then the resource's bytes. The checksum is the sum
of the bytes, inverted, its low 8 bits.

### The index

A `u16` count, then for each resource, in order of id:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | id |
| 2 | 4 | offset in the file of its checksum byte |
| 6 | 2 | its size, without the checksum byte |

The resources needn't be in the order of the index: `COUNTRY.DAT`'s
aren't. No bytes are left between them.

### What `CAR4.DAT` holds

| Ids | What |
|---|---|
| 1 to 3 | The tunes' instruments, a table for each kind of sound card ([sounds.md](sounds.md#the-instruments)) |
| 30 to 998 | 36 sets of pictures, 282 in all: a set's own resource, then its pictures at the ids that follow ([pictures.md](pictures.md#a-set-of-pictures)) |
| 71 to 75 | In no set: Acme's staff, in the colours of 800 |
| 800, 6500 | Palettes alone, six and five of them, one after another |
| 7001 | A text: the dictionary the texts are written with ([text.md](text.md#the-dictionary)) |
| 7050 to 9020 | 41 texts ([text.md](text.md#where-the-texts-are)) |

## Behaviour

`CARMEN.EXE` opens a file at 0857:b052, finds an id by a binary search of
the index at 0857:b21d, and loads the resource to memory of its own at
0857:b00a, or into memory given at 0857:b1aa *(from the code)*. The files
are looked for by name in the current folder.

## In Reluva

`ResourceFile` reads a file whole and checks all of it as it's opened: the
sizes, the order of the ids and every checksum. `GameData` opens the eight
files and lists what each resource is, by the tables on this page. A
damaged file is refused, by name, and the player is told of *Verify Game
Files*.

`reluva-tool carmen list` lists the resources, `carmen check` reads every
one, and `carmen extract` writes them out as PNG, text, WAV and MIDI files.

## Sources and checks

- **Where the facts come from:** the files compared, and the loader in
  `CARMEN.EXE` at the addresses above.
- **How it was checked:** `reluva-tool carmen check` reads all 927
  resources, each to its exact end. Every checksum matches, each file's size is the sum of its header's two, and
  the resources fill their part of the file with nothing left over.
