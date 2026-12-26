# Knights of the Old Republic: room visibility (`.vis`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 112 VIS files: 1,250 rooms, 8,905 rooms seen · **Confidence:** confirmed unless marked

## Overview

A VIS file lists, for each room of an area, the other rooms that can be
seen from it: those to draw when the camera is there *(inferred)*. It's
text, named as the area's [layout](lyt.md), and kept in the lightmaps'
BIFs with the rooms' lightmaps: 31 in `lightmaps13.bif`, 13 in
`lightmaps6.bif`, 11 in `lightmaps5.bif`, and from 3 to 9 in each of the
other ten.

111 have a layout of their name; `m47ac` has none.

## Layout

Printable ASCII, its lines separated by CR LF; 13 have none after the
last. Two kinds of line:

| Line | Holds |
|---|---|
| Not indented | A room's name, a space, and the number of rooms it sees |
| Indented two spaces | The name of a room it sees, one to a line |

`m01aa` starts:

```text
m01aa_08c 4
  m01aa_08a
  m01aa_08b
  m01aa_07a
  m01aa_07b
```

- 1,250 rooms are listed, seeing 8,905 rooms between them.
- In 7 files no room sees another: every count is 0 and nothing is
  indented (`m12ab`, `m17af`, `m19aa`, `m23ab`, `m23ac`, `m23ad`,
  `m46aa`). `m12ab` is one line with no line ending.
- The count is wrong in 3 files: in `m38ab` two rooms say one more than
  follow, in `m39aa` `m39aa_15` says 7 and 8 follow, and in `m17aa`
  `m17aa_09w` has no number and nothing after it. A reader has to go by
  the indent.
- Names are spelt with capitals here and there, in 49 files (`M01aa_10`
  in `m01aa`); they match the layout's without case.

### Against the layouts

- The rooms listed are the layout's rooms in 85 of the 111. In the other
  26 some are missing, or extra: `m33aa` lists 14 to its layout's 9,
  `m34aa` lacks `m34aa_09`, `m41az`'s are `m41ad`'s, ten of the twelve
  `stunt_` files lack only the layout's `****` place, `stunt_ebodant`
  also names `stuntroom12aa2` for `stuntroom12aa3`, and `stunt_unkramp`
  names `stuntroom41az` for `stuntroom41ad`.
- Every room seen is in the layout, in 102 of the 111.
- A room is listed as seeing itself in 3 files only (`m02ab`, `m02ac`,
  `m04aa`).
- If a room sees another, the other sees it back, in 79 files; the other
  33 have 694 entries one way only.

## Behaviour

The program holds the strings `%s %d\n` (0x739598), `  %s\n`
(0x739590), `%s/%s.VIS` (0x7395a0) and `.vis` (0x7395bc) *(from the code)*. They have the shape of a
VIS file's two kinds of line, as if it can write one *(inferred)*.

## In Reluva

- `Visibility` (`src/engines/odyssey/formats/vis.h`) reads a VIS file by
  its indent: each room and the rooms it sees, the count not used. A
  seen room before any room is passed over. `seenFrom()` gives what a
  room sees, its name matched without case.
- `reluva-tool odyssey formats <game folder>` reads every one: 112
  files, 1,250 rooms seeing 8,905.
- The area page's V key draws only the rooms the camera's room sees, as
  the game may *(guessed)*.
- `odyssey.unit.areas` reads a file with a seen room before any room and
  names in other case.

## Sources and checks

- **Where the facts come from:** the files alone; the strings were read
  in `swkotor.exe` at the addresses given. No published description of
  VIS was used.
- **How it was checked:** a throwaway reader over all 112 files: every
  line's indent and words, each count against the lines after it, the
  rooms against the layout of the same name, and each pair of rooms both
  ways.

## Open questions

- Whether the game draws only the rooms listed, and what it does with a
  room that isn't listed, or an area whose rooms see nothing.
- Whether it reads the count or the indent.
- What the one-way entries mean: a room seen from another that can't
  see it back.
