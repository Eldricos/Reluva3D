# Dark Forces: archives of cut scenes and menus (`.lfd`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/archives.cpp` · **Checked on:** the release's 44 archives and two added ones · **Confidence:** confirmed unless marked

## Overview

Each cut scene, menu or set of briefings has an archive of its own in the
`LFD` folder, with its film, pictures, palettes and sounds. A file in one
has a type of four letters and a name of up to eight:

| Type | What | Page |
|---|---|---|
| `DELT` | A picture | [delt.md](delt.md) |
| `ANIM` | Several pictures | [anim.md](anim.md) |
| `PLTT` | A palette, or part of one | [pltt.md](pltt.md) |
| `FONT` | The menus' characters | [font.md](font.md) |
| `VOIC` | A sound or speech | [voc.md](voc.md) |
| `FILM` | A cut scene's script | Phase 3 of [PLAN.md](../PLAN.md#phases) |

## Layout

The archive is one file after another, each with a header; the first is
the index.

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The type |
| 4 | 8 | The name, with zeros after it if it's shorter |
| 12 | 4 | The size of what follows, without this header |

### Index

The first file has the type `RMAP` and the name `resource`, and holds a
copy of every later file's header, in order. The archive ends with the
last of them.

In the added `DFBRIEF.LFD` ([game-files.md](../systems/game-files.md#a-copy-with-changed-levels))
some names have other bytes after the 0 that ends them, which mean nothing.

## In Reluva

- `LfdArchive` (`src/engines/jedi/formats/archives.h`) walks the files from
  first to last, and refuses an archive whose index disagrees with them, or
  that goes on after the last. A file is known by its name and type,
  `logo.FILM`.
- Verify Game Files opens each archive of a release it doesn't know.
- `reluva-tool jedi list <archive>` and
  `reluva-tool jedi extract <archive> <name> <out>` take these too.

## Sources and checks

- **Where the facts come from:** the archives, read byte by byte, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all of them walked to their ends, and every file
  but the films read by its kind's reader (`reluva-tool jedi formats`); and
  `jedi.unit.archives`, on archives made in the test: whole, cut short at
  each byte, and damaged.
