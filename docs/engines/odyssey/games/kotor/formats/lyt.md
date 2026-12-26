# Knights of the Old Republic: room layouts (`.lyt`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 124 LYT files in `layouts.bif`: 1,401 rooms, 173 tracks, 95 obstacles, 897 door hooks · **Confidence:** confirmed unless marked

## Overview

A layout places an area's rooms, each a [model](mdl.md) with its
[walkmesh](bwm.md), and lists its door hooks. It's text, written out
from the 3ds Max scene it names *(inferred)*. All 124 are in
`layouts.bif`: 106 are named as an area (ARE) in a module, every area
having one, and 18 aren't (`m09zz`, `m12ac` to `m12ah`, `m19aa`,
`m21aa`, `m25ab`, `m41az`, `m45mg`, `m47aa`, `mgf_ebonhawk`,
`mqatester`, `plcaa`, `stunt_ebobridge`, `stuntroom41ad`). Each
[VIS](vis.md) file but one has a layout of its name.

## Layout

### Lines

ASCII, all of it, its lines separated by CR LF; all but `m12aa` end
with one. Words are separated by spaces. In order:

| Line | Holds |
|---|---|
| 1 | `#MAXLAYOUT ASCII` |
| 2 | `filedependancy`, then a scene's name: the layout's own name with `.max`, in 111 |
| 3 | `beginlayout` |
| | `roomcount` n, then n room lines |
| | `trackcount` n, then n track lines |
| | `obstaclecount` n, then n obstacle lines |
| | `doorhookcount` n, then n door hook lines |
| | `donelayout` |

- The four counts come in that order in all 124, each even when it's 0,
  indented 3 spaces; the lines after them are indented 6, but for six
  rooms indented with a tab (`m12ac` to `m12ah`).
- Each count is the number of lines that follow it, in all.
- `m12aa` has one more line after `donelayout`, a room's name
  (`M12aa_01m`).
- The 13 whose scene isn't their own are `stunt_` layouts: seven name
  `M12aa.max`, and the others `M01aa.max`, `M45ad.max`, `m40ad.max`,
  `m41az.max`, `m44aa.max` and `m44ad.max`.

### Rooms

A room line is four words: the room's name, then x, y and z, where the
room's model is placed. Names keep the capitals they were given
(`M01aa_08c`).

- 1,401 rooms. `m17aa` has the most, 53, then `m44aa` 45 and `m27aa` 37;
  15 layouts have one room and `mgf_ebonhawk` none.
- 1,267 name a model in the install and 1,249 a WOK. The 134 with no
  model are all `****`, in 11 `stunt_` layouts, among rooms of other
  areas (`M12aa_01a`, `M45ad_02b`).

### Tracks and obstacles

Lines of four words, as a room's: a model's name and a position. Every
name is a model in the install.

| Layouts | Tracks | Obstacles |
|---|---|---|
| `m03mg` | 30 | 22 |
| `m17mg`, `m26mg`, `m45mg` | 31 each | 22 each |
| `m12ab` to `m12ah`, seven layouts | 7 each | 1 each |
| `mgf_ebonhawk` | 1 | 0 |

They're the pieces of the minigames *(guessed)*.

### Door hooks

Ten words: the room, a name, `0`, then x, y, z, and four numbers.

- The third word is `0` in all 897.
- 838 name a room of the layout. In every one of those, the name is a
  dummy node of that room's model (`Door_16` in `M01aa_01a`); the
  position is the room's plus that node's, to within 0.002, in 836 (the
  other two, in `stunt_unkhall`, are off by up to 0.15); and the four
  numbers are the node's orientation, w first, or its negative, in 837.
- The other 59 name rooms that aren't in the layout, all in `stunt_`
  layouts.
- The four numbers have length 1 in all, and turn about z alone: the
  second and third are 0 in 885, and smaller than 0.00002 in the other
  12 (`m04aa`, `m10ac`).

So a hook is where a door goes in the area: the room's door node, moved
to where the room is *(inferred)*.

## Behaviour

The program holds these strings: `beginlayout`
(0x744f7c), `donelayout` (0x744f68), `%*s%d` (0x744f74), `%[^\r\n]`
(0x744f88) and `%s%s%d%f%f%f%f%f%f%f` (0x744f50), and `roomcount`
(0x739540), `trackcount` (0x739534), `%s %f%f%f` (0x73954c) and `.lyt`
(0x739558). They look like what it reads a layout with *(inferred)*.
`obstaclecount`, `doorhookcount`, `#MAXLAYOUT` and `filedependancy` aren't
among its strings, so how it reads those sections isn't known.

## In Reluva

- `Layout` (`src/engines/odyssey/formats/lyt.h`) reads a layout's text: its
  scene's name, its rooms and tracks and obstacles with their places,
  and its door hooks with their room, name, place and turn (w first).
  Words are split at spaces and tabs; the sections are found in order.
- It rejects, saying why: a text without `#MAXLAYOUT`, or without a
  section; a line of a section that doesn't read; a number that isn't
  one.
- `reluva-tool odyssey formats <game folder>` reads every layout: 124
  layouts, 1,401 rooms, 173 tracks, 95 obstacles and 897 door hooks.
- The area page places each room's model where its layout says; a room
  named `****` has no model, as in the `stunt_` layouts.
- `odyssey.unit.areas` reads a layout of every section, and checks each
  reject.

## Sources and checks

- **Where the facts come from:** the files alone; the strings were read
  in `swkotor.exe` at the addresses given. No published description of
  LYT was used.
- **How it was checked:** a throwaway reader over all 124 files: every
  line's indent, words and order, the counts against the lines, the
  names against the install's models and walkmeshes, and each door hook
  against its room's model, its position and its orientation.

## Open questions

- How the program reads the obstacle and door hook sections without
  those keywords among its strings, and whether it reads the scene's
  name at all.
- What the door hooks' third word is.
- What the `stunt_` layouts are for, with `****` for most of their
  rooms.
