# Tile Puzzle: levels (`levels/*.txt`)

> **Status:** decoded · **Code:** `src/engines/tilepuzzle/formats/level.h` · **Confidence:** Reluva's own

## Overview

A file for each level, drawn in text so that it can be read, changed by hand
and compared. The editor writes it. [game.pack](pack.md) lists the levels in
order.

## Layout

Text, in UTF-8. Empty lines and lines that start with `//` are skipped, but
not inside the two grids. The editor doesn't keep those lines when it saves.

```text
tilepuzzle level 1
title: A Small Room
hint: Mind the spider.
gems: all
time: 0
size: 8 4
ground:
########
#...?.X#
#......#
########
things:
........
.@..*...
........
........
spider 5 2 left
solution: R50
```

| Line | What |
|---|---|
| `tilepuzzle level 1` | Has to be the first line |
| `title:` | Shown as the level starts, and in the list |
| `hint:` | What the level's signs say |
| `gems:` | How many gems open the exit, or `all` |
| `time:` | The time limit in seconds; 0 for none |
| `size:` | The width and height in cells, 3 to 128 each; before the grids |
| `ground:` | The next lines, one for each row, are the ground |
| `things:` | The next lines are what lies on it |
| `spider 5 2 left` | A creature: its kind, column, row (from 0), and the way it faces |
| `solution:` | The recorded moves; long ones go on in more such lines |

### The ground's codes

| Code | Ground | Code | Ground |
|---|---|---|---|
| `.` | Floor | `^` `>` `v` `<` | Rollers |
| `:` | Flagstones | `r` `b` `g` `y` | Doors: red, blue, green, yellow |
| `#` | Stone wall | `\|` | Gate, shut at the start |
| `%` | Brick wall | `/` | Gate, open at the start |
| `&` | Idol | `s` | Switch |
| `!` | Torch | `p` | Pressure plate |
| `~` | Water | `?` | Sign |
| `o` | Stepping stone | `X` | Exit |
| `,` | Sand | `=` | Ice |

### The things' codes

| Code | Thing |
|---|---|
| `.` | Nothing |
| `@` | The player |
| `*` | A gem |
| `r` `b` `g` `y` | Keys: red, blue, green, yellow |
| `O` | A boulder |

Creatures face a way, so each has a line of its own after the grids:
`spider`, `scorpion`, `beetle`, `snake` or `mummy`, then its column and row,
then `up`, `right`, `down` or `left`. A snake faces only left or right.

### The solution

What the player holds, and for how many [ticks](../systems/rules.md#time):
`R50U10W30` is right for 50 ticks, up for 10, then nothing for 30. The
letters are `U`, `R`, `D`, `L` and `W` (wait).

## Behaviour

- Any change to the rules or to a level can break its solution. The editor
  and `reluva-tool tilepuzzle check` play it again each time to see.
- A level doesn't need a solution to be played.

## In Reluva

`parseLevel` and `writeLevel` read and write it. What it says of a mistake
gives the line it's on. `reluva-tool tilepuzzle render <game folder> <output
folder>` draws each level as a picture.

## Sources and checks

- **Where the facts come from:** the format is this engine's own.
- **How it was checked:** `tilepuzzle.unit.formats` writes a level with every
  tile and reads it back, reads levels with each kind of mistake, and reads
  2,000 damaged ones.
