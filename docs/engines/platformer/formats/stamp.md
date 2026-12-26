# Platformer: stamps (`stamps/*.txt`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/stamp.cpp` · **Checked on:** the unit tests' stamps · **Confidence:** Reluva's own

## Overview

A stamp is a piece of a level kept to paste again, in any level of the
game: a region's tiles, both planes, with the objects whose tiles are in
it, or a few objects alone. Each is a text file in the game's `stamps/`
folder, `<name>.txt`, its name up to 32 letters, digits, `-` and `_`.
The editor saves, lists, renames and deletes them
([editor.md](../systems/editor.md#stamps)); the game never reads them.
A game needn't have any, and the sample game has none.

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)), read whole or not at
all: any line it can't take refuses the file, with the line's number.

### [stamp]

| Key | Value | If it isn't there |
|---|---|---|
| `width`, `height` | Its size in tiles, 1 to 1024 | Needed: the file is refused |
| `tiles` | `1`: both planes' tiles are pasted with its objects; `0`: its objects alone | `1` |

A key other than these refuses the file.

### [background], [foreground] and [objects]

As a level's ([lvl.md](lvl.md#background-and-foreground)), the stamp's
width and height for the level's: a row for each of its rows, top first,
and its objects at their tiles in it. A stamp with `tiles=0` has no
planes: `[background]` or `[foreground]` in it refuses the file. With
`tiles=1` both are needed. `[objects]` may be left out, for none. An
object's names and links are kept as they were in the level it was
taken from; pasting gives the copies new ones. Another section, or one
of these given twice, refuses the file.

```ini
# A stamp of a Reluva platformer game (docs/engines/platformer/formats/stamp.md).
[stamp]
width=3
height=2
tiles=1

[background]
0*3
0*3

[foreground]
0 0 0
6*3

[objects]
switch 0 0 target=door1
door 2 0 id=door1
```

## Behaviour

The file is read with any tile number up to the engine's most, 4095, so
that one made with a larger tileset is still read; taken in the editor,
one with a tile the game's `tiles.png` hasn't is refused, as pasting it
would be a level the game can't read. Check names that, an object of a
type the engine doesn't know (pasted, it's kept as a level keeps one),
a stamp that can't be read, and a `.txt` in `stamps/` whose name a stamp
can't have, which isn't listed
([objects.md](../systems/objects.md#checking-a-game)).

## In Reluva

`parseStamp` and `writeStamp`, with `loadStamp`, `saveStamp`,
`renameStamp`, `deleteStamp` and `stampNames`
(`src/engines/platformer/formats/stamp.cpp`); the planes' rows and the
objects' lines are a level's own, read and written by `parseLevelParts`
and `writeLevelParts` (`level.cpp`). `stampProblems`
(`src/engines/platformer/game/objects.cpp`) is what Check says of one.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.editor`'s `stamp files` reads
  a stamp of tiles and one of objects alone and writes them back the
  same, and refuses a file with no `[stamp]`, no height, a key it
  doesn't know, a plane missing, a row too long, planes in a stamp of
  objects alone, an object outside it, a level's section and a section
  given twice; its `stamps` saves a region and reads the file back the
  same, and checks the rest in the editor.
