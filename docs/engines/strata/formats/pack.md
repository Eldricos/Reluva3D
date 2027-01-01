# Strata: a packed game (`.spak`)

> **Status:** decoded · **Code:** `src/engines/strata/pack.cpp` · **Checked on:** the demo project, packed by `reluva-tool strata pack` and read by Python's `zipfile` · **Confidence:** from the code unless marked

## Overview

A packed game is a project ([project.md](project.md)) in one file, to
play and to hand out: Reluva is still the engine that runs it, as a Doom
WAD needs Doom. The format is our own design; the idea of a game's data
in one file beside the engine is Doom's, whose data comes as one WAD
file, but nothing of the WAD's layout is used. A pack is a zip archive, so any zip
tool can list and open it.

```sh
reluva-tool strata pack ~/Games/outpost-strata ~/Games/Outpost/outpost.spak
```

`pack` runs the checks first ([editor.md](../systems/editor.md#checks))
and packs nothing if they find an error; warnings are packed with. To
play it, put the pack in a folder of its own and add that folder to the
library: the launcher finds it as it finds a project's folder.
`reluva-tool strata unpack <pack> <new folder>` puts its files back in a
project folder, to edit them.

## Layout

A zip archive (PKWARE's APPNOTE, version 2.0), every file stored as it
is, not compressed, with its CRC-32. Names are the files' paths in the
project, `/` between folders, in UTF-8, and the files are in the order
of their names. Every file is dated 1 January 1980, so the same project
makes the same pack, byte for byte.

| In the pack | What |
|---|---|
| `strata.ini` | Must be there, at the top: a pack without it isn't a game |
| `maps/`, `textures/`, `sprites/`, `sounds/`, `music/`, `demos/`, `things.ini`, `textures.ini`, `captions.txt` | As the project's folder has them |
| Anything else in the project's folder (`icon.png`, `readme.txt`) | Kept, though the game doesn't read it |
| Not packed | `prefabs/`, `backups/` and `tracing/`, which only the editor uses; anything whose name starts with `.` (`.git/`); other packs; folders linked from elsewhere |

A pack holds at most 20,000 files and 1 GiB, well under what a zip
archive without Zip64 can.

## Behaviour

### Reading it

- **Finding it:** a game's folder with no `strata.ini` and one file
  ending `.spak`, in any case, is that pack's game. A folder holding two
  packs is no game: the error names both, as each needs a folder of its
  own.
- **The launcher's list, Verify, Continue Game:** the pack is read where
  it is. Its `strata.ini` gives the title and episodes, its `maps/` its
  maps, and Verify reads every map from it, each file's CRC-32 checked.
- **Playing:** the pack is unpacked into a folder made new in the
  system's temporary folder, readable by its owner only, and the game
  reads it there as it reads a project's folder. The folder is taken
  away when the game ends. Saves, options and recorded demos go to the
  save folder, as any project's do ([saves.md](saves.md)).
- **What's refused:** a name that would put a file outside the folder it's
  unpacked in (an absolute one, `..`, a drive or a backslash), a pack
  over the limits above, one with no `strata.ini`, and a file whose
  CRC-32 doesn't match. What was unpacked of it is taken away again, and
  `unpack` won't write into a folder that's there already.

### Not supported

- **Editing:** a packed game's title has no **Level Editor**, and *Start
  In: Level Editor* opens its title, as what the editor saved would go
  with the copy it plays from. Unpack it, edit the folder, pack it again.
- **The launcher's icon and readme:** the launcher reads `icon.png` and
  `readme.txt` from the game's folder, not from inside the pack. Put
  copies beside the pack for the launcher to show them.
- **Compressed files:** `pack` stores every file as it is. A pack another
  zip tool wrote with deflate is read all the same.

## In Reluva

`writePack`, `packFiles` and `writeZip` (`src/engines/strata/pack.cpp`)
make a pack, and `unpack` and `UnpackedPack` open one; `loadProject`
reads a project to play or check, unpacking it first if it's packed.
`Project::load` (`src/engines/strata/project.cpp`) reads a pack's
`strata.ini` and its maps' names where it is, for the launcher, with
`ZipArchive` (`src/common/zip.h`). The `pack` and `unpack` commands are
in `src/engines/strata/tools/commands.cpp`.

## Sources and checks

- **Where the facts come from:** Strata's own code. The zip layout is
  PKWARE's published APPNOTE, which Reluva's zip reader already follows.
- **How it was checked:** `strata.unit.detection` packs the demo project
  and checks what's left out, the order and that the same project makes
  the same pack; finds the pack, verifies it and plays it from an
  unpacked copy that's gone after; and refuses broken, damaged, doubled,
  bare and escaping packs, leaving nothing behind.
  `strata.unit.frontend` checks a packed game's title has no Level
  Editor ([TESTING.md](../TESTING.md#automated-checks)). By hand, a pack
  of the demo was read by Python's `zipfile`, every CRC-32 good, and
  `reluva-tool strata tour` played it through its title and a map.
