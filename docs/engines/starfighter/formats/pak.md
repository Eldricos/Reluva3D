# Star Wars: Starfighter: packfiles (`.pak`, `.pmdl`)

> **Status:** decoded · **Code:** `src/engines/starfighter/formats/packfile.cpp` · **Checked on:** English (US) 1.0, 3 `.pak` and 924 `.pmdl` files · **Confidence:** confirmed on the files unless marked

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
| 16 | 2 | `1a 00` |
| 18 | 2 | The version, 4 *(inferred)* |
| 20 | 1 | 0 |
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

### Version 3

143 of the models are older, from 2000. Two things differ:

- The header has no byte 20, so the directory's place is at 20 and the header
  is 40 bytes.
- Each entry has two more bytes, `ff ff`, before its time.

### What a `.pmdl` holds

| Files | Count | What they are |
|---|---|---|
| `.msh` | 12,297 | Meshes ([msh.md](msh.md)) |
| `.mtl` | 9,418 | Materials ([mtl.md](mtl.md)) |
| `.mdl` | 1,274 | The model's parts ([mdl.md](mdl.md)) |
| `.ani` | 980 | Animations ([ani.md](ani.md)) |
| `info.txt` | 915 | Who made it, from what, and when |

### What the `.pak` files hold

| Files | Where they're described |
|---|---|
| `.tga` | Ordinary Targa pictures: 24 and 32 bits, grey, and with a palette, some run-length packed |
| `.wav` | Ordinary PCM, mostly 22,050 Hz and 16 bits |
| `.pmdl` | Here |
| `.c3po` | [c3po.md](c3po.md) |
| `.wrl`, `.ai` | [wrl.md](wrl.md) |
| `.scene`, `.flt`, `.info`, `.font`, `.catalog`, and the scripts | [text.md](text.md) |
| `sfui_pc.swf` | The menus, in Flash; no reader |
| `icon.icon` | A memory card's icon, from the PlayStation 2 version *(inferred)*; no reader |

## In Reluva

`Packfile` reads the directory, and a file of it, from the disk or from
memory; it refuses one that's damaged or names data past its end.
`reluva-tool starfighter pak` lists it. `GameData` finds a file by its name
in all three and in `Streams`.

## Sources and checks

- **Where the facts come from:** the bytes of the three `.pak` files.
- **How it was checked:** a throwaway script read every directory to its end
  and took out every file; the files that start with a known mark (pictures,
  sounds, packfiles) had it. `reluva-tool starfighter read` reads every file
  in them.

## Open questions

- Bytes 16, 17 and 20, and the eight zeros after the count.
- Which file wins when two packfiles have the same name.
