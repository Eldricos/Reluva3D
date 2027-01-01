# Tile Puzzle: levels (`levels/*.txt`)

> **Status:** decoded · **Code:** `src/engines/tilepuzzle/formats/level.h` · **Confidence:** Reluva's own

## Overview

A file for each level, drawn in text so that it can be read, changed by hand
and compared. The editor writes it. [game.pack](pack.md) lists the levels in
order.

## Layout

Text, in UTF-8. Empty lines and lines that start with `//` are skipped, but
not inside the grids. The editor doesn't keep those lines when it saves.

```text
tilepuzzle level 2
title: A Small Room
hint: Mind the spider.
gems: all
time: 0
size: 8 5
ground:
########
#...?.X#
########
#.s..|.#
########
colors:
........
........
........
..b..b..
........
things:
........
.@..*...
........
........
........
spider 1 3 right
sign 4 1 Hurry, before it gets out!
solution: R50
```

| Line | What |
|---|---|
| `tilepuzzle level 2` | Has to be the first line |
| `title:` | Shown as the level starts, and in the list |
| `hint:` | What the level's signs say, but for those with a message of their own |
| `gems:` | How many gems open the exit, or `all` |
| `time:` | The time limit in seconds; 0 for none |
| `medals:` | The most moves for gold, silver and bronze, as `30 36 45`; may be left out ([play.md](../systems/play.md#medals)) |
| `dark:` | `yes` for a [dark level](../systems/rules.md#the-dark), `no` or left out for any other |
| `size:` | The width and height in cells, 3 to 128 each; before the grids |
| `ground:` | The next lines, one for each row, are the ground |
| `colors:` | The next lines are the link colours, after the ground; may be left out |
| `edges:` | The next lines are the [thin walls](#thin-walls) between cells; may be left out |
| `things:` | The next lines are what lies on it |
| `spider 1 3 right` | A creature: its kind, column, row (from 0), and the way it faces |
| `sign 4 1 Hurry...` | What the sign in that column and row says, to the end of the line |
| `gate 9 4 12` | How many gems the gem gate in that column and row takes, 1 to 999; without such a line, as many as the exit |
| `lever 3 0 2` | The turn, 1 to 9, of the lever in that column and row; without such a line, 1 |
| `door 6 2 levels/...` | The file of the level behind the level door in that column and row, as [game.pack](pack.md#the-hub) has it, to the end of the line |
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
| `7` `9` `3` `1` | Ice corner, its walls towards that corner of a number pad: up left, up right, down right, down left | | |
| `+` | Cracked wall | `n` `)` `u` `(` | One-way doors: up, right, down, left |
| `-` | Crumbling floor | `t` | Teleporter |
| `_` | Pit | `w` `m` | Burrow, shut or open at the start |
| `f` | Fire | `j` `J` | Fire jets, off or lit at the start |
| `T` `l` | Trap, set or open at the start | `x` | Mine |
| `d` | Dirt | `W` | Fake wall |
| `D` | Secret door | `i` | Invisible wall |
| `z` | Brazier | `0` | Goal square |
| `q` | Thief | `e` | Lever |
| `8` `6` `2` `4` | Pipes, by the way their water goes on a number pad: up, right, down, left | `5` | Broken pipe |
| `'` `]` `;` `[` | Lamps: up, right, down, left | `c` | Crystal |
| `A` `}` `V` `{` | Boulder makers: up, right, down, left | `$` | Gem gate |
| `a` `k` `h` `"` | Spears: up, right, down, left | `L` | Level door, in a hub |

### The link colours

Gates, burrows, boulder makers, spears, jets, traps, switches, plates, levers, crystals
and teleporters have a [link colour](../systems/rules.md#link-colours). The `colors:` grid has
its first letter in their cells: `r` red, `b` blue, `g` green, `y` yellow, `p`
purple or `c` cyan. Every other cell has a `.`; so may a linked one, which is
then red. A level with nothing linked has no such grid.

### Thin walls

The `edges:` grid has the sides of each cell that have a
[thin wall](../systems/rules.md#thin-walls), added up: 1 for the one above,
2 on the right, 4 below and 8 on the left, as a digit from `1` to `9` or a letter
from `a` (10) to `f` (15). A cell without any has a `.`. Two cells share each
wall, and it's enough if one of them has it; the editor writes it in both. A
level without thin walls has no such grid.

### The things' codes

| Code | Thing |
|---|---|
| `.` | Nothing |
| `@` | The player |
| `*` | A gem |
| `$` | A treasure |
| `r` `b` `g` `y` | Keys: red, blue, green, yellow |
| `i` `f` `h` `a` | To wear: spiked boots, flippers, heavy boots, fireproof boots |
| `l` | A lantern |
| `O` | A boulder |
| `K` | A powder keg |
| `/` `\` | Mirrors, leaning that way |

Creatures face a way, so each has a line of its own after the grids: `spider`,
`scorpion`, `beetle`, `snake`, `statue`, `mummy` or `golem`, then its column
and row, then `up`, `right`, `down` or `left`. A golem's line ends with its
link colour, as a word: `golem 4 5 up purple`; without one, it's red. A
creature in a burrow's cell is what comes out of it.

### The solution

What the player holds, and for how many [ticks](../systems/rules.md#time):
`R50U10W30` is right for 50 ticks, up for 10, then nothing for 30. The
letters are `U`, `R`, `D`, `L` and `W` (wait).

### Version 1

Files that start with `tilepuzzle level 1` have no `colors:` grid and no
`sign` lines. They are read all the same: everything linked is red, so that
one switch works every gate, and every sign says the hint, as they did. The
editor saves them as version 2.

### Pieces

A piece the editor keeps (`pieces/<name>.txt`,
[editor.md](../systems/editor.md#pieces)) is written the same way, with only
the lines about its cells: `size:`, the grids, creatures, signs, level doors,
gem gates and levers. It can be as small as one cell, and its first line is
`tilepuzzle piece 1`. The game itself doesn't read them.

```text
tilepuzzle piece 1
size: 3 2
ground:
|.s
###
colors:
b.b
...
things:
...
...
spider 1 0 right
```

## Behaviour

- Any change to the rules or to a level can break its solution. The editor
  and `reluva-tool tilepuzzle check` play it again each time to see.
- A level doesn't need a solution to be played.
- In a game's [hub](pack.md#the-hub), `time:`, `medals:` and `solution:` do
  nothing.

## In Reluva

`parseLevel` and `writeLevel` read and write it, `parsePiece` and `writePiece` a
piece. What it says of a mistake
gives the line it's on. `reluva-tool tilepuzzle render <game folder> <output
folder>` draws each level as a picture.

## Sources and checks

- **Where the facts come from:** the format is this engine's own.
- **How it was checked:** `tilepuzzle.unit.formats` writes a level with every
  tile and reads it back, reads levels with each kind of mistake, and reads
  2,000 damaged ones.
