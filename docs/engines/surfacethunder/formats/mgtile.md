# Battleship: Surface Thunder: terrain (`.mgTile`)

> **Status:** unknown · **Code:** none · **Checked on:** the English 1.0 release's two `.mgTile` files in `Maps.mgf` · **Confidence:** from the code and the files unless marked

## Overview

`Maps.mgf` ([mgf.md](mgf.md)) holds two files of 1,218,844 bytes each,
`Equator.mgTile` and `Equator3.mgTile`, which differ in 20 bytes of
their headers. Their names say terrain tiles, beside `Equator3.m2d` and
`Equator45.m2d` ([mgp.md](mgp.md#the-m2d-files)). The game appears
never to read them *(inferred)*:

- The program ties each file ending to an archive (0x451690). For
  `Maps.mgf` it lists `.geo`, `.gmb`, `.pmb`, `.m2d`, `.mgTileS` and
  `.mgTileH` (0x439776); nothing in the program names `.mgTile` itself.
- Its Classic boards are all named `equator45` (the table at 0x480cb0),
  and 0x43f900 makes `.geo` and `.mgTileS` names from a board's name.
  No archive holds a `.mgTileS`, a `.mgTileH` or a `.pmb`, and an
  archive's entries are found by their whole names ([mgf.md](mgf.md)).
- No code checks the files' mark, 0xff4321dd, in any form, as the
  `.geo` loader checks its own (0x440001).

In the game-files test's `classic`, `software` and `arcade` steps,
run with the run command's `-lookups`, which prints each name the
program asks its archives for, the program never asked for a `.mgTile`,
`.mgTileS` or `.mgTileH` file: the boards it loaded were `ClassicHW.geo`,
`ClassicSW.geo` and the missions' own grids ([geo.md](geo.md)).

They look like files left over from the game's making, in a form the
released program no longer reads, as the `.m2d` files are
([mgp.md](mgp.md#the-m2d-files)).

## Layout

All numbers little-endian.

| Offset | Size | What |
|---|---|---|
| 0x000 | 4 | 0x670: where the data starts *(guessed)* |
| 0x004 | 4 | 0xff4321dd, one digit off the `.geo` files' 0xff5432dd: a mark *(inferred)* |
| 0x008 | 8 | 0 |
| 0x010 | 0x660 | Numbers not worked out, with runs of 0xcc among them: what a debug build's stack fills memory with *(inferred)*, so the header was written by a tool rather than laid out by hand |
| 0x670 | the rest | 1,217,196 bytes, every byte value among them, 4 to 7 the commonest |

The data repeats at no row length from 16 to 2100 bytes, so it isn't a
picture stored row by row; what it is isn't known.

## In Reluva

Nothing reads the format. `reluva-tool surfacethunder mgf-extract`
takes the files out of the archive ([mgf.md](mgf.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the program's list of `Maps.mgf`'s
  file endings (0x439776) and how it finds a file (0x451690, 0x451790),
  its Classic boards' names (0x480cb0, 0x43c830, 0x43f900), a search of
  the program for the files' mark and ending; the two files compared.
- **How it was checked:** not by watching the game run: the run
  command logs the files the program opens, which are the archives,
  not what's read from inside them.

## Open questions

- What the header's numbers and the data hold.
