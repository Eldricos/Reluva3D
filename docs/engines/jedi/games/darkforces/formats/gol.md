# Dark Forces: a level's goals (`.gol`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/objects.cpp` · **Checked on:** all 14 in the copy at hand · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

What has to be done in a level, as text: each goal's place in the list the
player sees, and what meets it.

## Layout

In `DARK.EXE`: `0x14933`. Lines are read as a level's are
([lev.md](lev.md#layout)). After `GOL 1.0`, a goal a line, passing over any
other:

| Line | What |
|---|---|
| `GOAL:` n `ITEM:` i | Goal n, 0 to 9, is met by picking up goal item i |
| `GOAL:` n `TRIG:` i | Goal n is met by a script's message `COMPLETE` i ([inf.md](inf.md)) |

## Behaviour

The items' numbers: 0 the Death Star's plans, 1 the phrik
metal, 2 the Nava card, 4 the data tapes, 5 the broken Dark Trooper weapon,
6 Kyle's own gear.

How an item and a message meet one is in
[fighting.md](../systems/fighting.md#items) and
[machinery.md](../systems/machinery.md#messages).

The list's words are pictures, in `DFBRIEF.LFD`'s `ANIM` with the level's
name: the list, then one for each goal, from 0, drawn over it once it's met
([menus.md](../systems/menus.md#the-data-pad)).

## In Reluva

`parseGoals` (`src/engines/jedi/formats/objects.h`) reads one. The data
viewer's *Texts* page shows the file, and
`reluva-tool jedi formats <install> gol` reads them all. A file cut short
between two lines can't be told: it has no count and no end.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the address given; the files;
  and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all 14 read; and `jedi.unit.texts`.
