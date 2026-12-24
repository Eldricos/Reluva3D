# Star Wars: Starfighter: packfiles (`.pak`, `.pmdl`)

> **Status:** partial · **Code:** `src/engines/starfighter/formats/packfile.cpp` · **Checked on:** English (US) 1.0, 3 `.pak` and 921 `.pmdl` files · **Confidence:** confirmed on the files unless marked

## Overview

An uncompressed archive. The game's three, in `Game/`, hold everything but
the streamed sound and movies; each model in them is a packfile too.

| File | Files in it | What they are |
|---|---|---|
| `resource.pak` | 3,366 | Pictures, models, scripts, missions, flight models, sounds, fonts |
| `common.pak` | 592 | Descriptions of the engine's object classes (`.c3po`) |
| `english.pak` | 7 | The language's text, credits, pictures and models |

## Layout

All numbers little-endian.

### Header (41 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | `Europa Packfile` and a NUL |
| 16 | 5 | `1a 00 04 00 00` in every file; a version *(inferred)* |
| 21 | 4 | Where the directory is |
| 25 | 4 | The directory's size |
| 29 | 4 | How many files |
| 33 | 8 | 0 in every file |

The files' data follows, and the directory after it.

### Directory entry

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | The name's length, with its NUL; 0 ends the directory |
| 1 | n | The name, with its folders and a NUL |
| 1 + n | 4 | Where the file is, from the packfile's start |
| 5 + n | 4 | Its size |
| 9 + n | 4 | When it was made, in seconds since 1970 |

### What a `.pmdl` holds

| Files | Count | What they are |
|---|---|---|
| `.msh` | 11,523 | Meshes, `MESH 2.0` in binary or 1.2 in text |
| `.mtl` | 8,607 | Materials, text (`MATERIAL 1.3`) |
| `.mdl` | 1,115 | The model's parts, text (`MODEL 1.6`) |
| `.ani` | 886 | Animations |
| `info.txt` | 778 | Not looked at |

Counted in `resource.pak`'s 921 models.

## In Reluva

`Packfile` reads the directory, and refuses one that's damaged or names data
past the file's end. `reluva-tool starfighter pak` lists it. The files in it
aren't read yet: phase 4 of the [plan](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the bytes of the three `.pak` files.
- **How it was checked:** a throwaway script read every directory to its end
  and took out every file; the files that start with a known mark (pictures,
  sounds, packfiles) had it.

## Open questions

- Bytes 16 to 20, and the eight zeros at 33.
- Which file wins when two packfiles have the same name.
