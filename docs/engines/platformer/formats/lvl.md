# Platformer: levels and world maps (`.lvl`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/level.cpp` · **Checked on:** the sample game's five levels, and the unit tests' · **Confidence:** Reluva's own

## Overview

Each level and each world map of a game is a text file in its `levels/`
folder, named in lower case with letters, digits, `-` and `_`
(`meadow.lvl`). game.ini's `start` names the first
([game-ini.md](game-ini.md)); maps' entrances and levels' `next` name the
others. The level editor writes them ([editor.md](../systems/editor.md));
they can be changed by hand as well.

## Layout

Lines of `key=value` in `[sections]`. Blank lines, and lines starting
with `#` or `;`, are left out. Spaces at a line's ends don't count.
A file is read whole or not at all: any line it can't take refuses it,
with the line's number.

### [level]

| Key | Value | If it isn't there |
|---|---|---|
| `name` | The level's name, as the game shows it | Untitled |
| `kind` | `level`, or `map` for a world map | `level` |
| `width`, `height` | In tiles, 1 to 1024 | Needed: the file is refused |
| `sky` | The colour behind every tile, `#rrggbb` | `#000000` |
| `music` | A `.mid` file in `music/` | None; a map plays game.ini's `map_music` |
| `backdrop` | A `.png` in the game's folder, scrolled at half the speed of the level | None |
| `next` | The level after it, in a game without a world map | None |
| `final` | `1`: leaving it by its exit wins the game | `0` |

Other keys are left alone, for later versions.

### [background] and [foreground]

The two planes, the back one scenery and the front one what the player
stands on ([tiles-ini.md](tiles-ini.md)): a line for each row, top first,
of tile numbers between spaces, 0 for none. `<tile>*<count>` is the tile
that many times. A row must be exactly as wide as the level, and a tile
one the game's tileset has.

```ini
[foreground]
0*40
6 0*38 6
1*40
```

### [objects]

A line for each object, in the order they were placed: its type, the
tile of its top left, its size in tiles where it has an area (a door, a
bridge), then its properties as `key=value`, a value with spaces or `=`
in "double quotes" with `\"`, `\\` and `\n` in them.

```ini
[objects]
start 2 11
sign 6 11 text="Welcome to the valley!"
door 30 9 1 3 color=red id=door1
```

An object outside the level, or an area that doesn't fit in it, refuses
the file. The types and what each property does are in
[objects.md](../systems/objects.md); a property a type doesn't take is
kept, unused. Up to 20000 objects.

## In Reluva

`parseLevel` and `writeLevel` (`src/engines/platformer/formats/level.cpp`)
read and write it; the editor saves it through `saveLevel`, which writes a
new file and then puts it in place, so a level is never left half
written. `checkLevel` (`src/engines/platformer/game/objects.cpp`) names
what a game would play around: no start, a link to no object, an object
of a map in a level, a level that isn't there. `reluva-tool platformer
check` runs it on every level of a game, and `reluva-tool platformer
render` draws one into a picture.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** the unit tests write levels and read them back
  the same, and refuse cut-short and damaged ones (`platformer.unit.formats`);
  the sample's levels are written, read and checked by the engine test.
