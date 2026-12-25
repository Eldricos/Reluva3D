# Dark Forces: the list of cut scenes (`CUTSCENE.LST`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/lists.cpp` · **Checked on:** `DARK.GOB`'s, and one players add · **Confidence:** confirmed unless marked

## Overview

Which film each cut scene is, and which comes after it, as text: 39 scenes
in `DARK.GOB`'s. A list beside the program is used in its place
([game-files.md](../systems/game-files.md#the-opening-and-a-loose-cutscenelst)).

## Layout

In `DARK.EXE`: `0x18cc0`. Lines are read as a level's are
([lev.md](lev.md#layout)). `CUT 1.0`, `CUTS` n, then a scene a line:

number`:` archive film speed next skip music volume

| Part | What |
|---|---|
| number | What the program and other scenes call it by |
| archive | The `.lfd` it's in |
| film | The `FILM`'s name in it |
| speed | About how many frames a second, 4 to 20 ([how long exactly](../systems/cut-scenes.md#time)) |
| next | The scene to go on with; 0 for none |
| skip | The scene to go to when the player leaves this one; 0 for none |
| music | The sequence of `CUTMUSE.TXT` to start ([cutmuse-txt.md](cutmuse-txt.md)); 0 to go on with the last |
| volume | The music's, 100 for the usual |

## Behaviour

How a scene plays, and goes on to the next, is in
[cut-scenes.md](../systems/cut-scenes.md).

The program starts with scene 10 (`0x105c0`). Level n has scene 100 times n
before it, and 50 more than that after it, where there is one *(published)*.

## In Reluva

`parseCutScenes` (`src/engines/jedi/formats/lists.h`) reads one, and refuses
one with fewer scenes than its count. The data viewer's *Texts* page shows
`DARK.GOB`'s, and `reluva-tool jedi formats <install> lst` reads it.
`CutScenes` (`src/engines/jedi/game/cut_scenes.h`) plays its scenes.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** both lists read, and their scenes played beside the
  original's ([cut-scenes.md](../systems/cut-scenes.md#sources-and-checks));
  and `jedi.unit.texts`, on one made
  in the test, whole, without each of its lines, and damaged.
