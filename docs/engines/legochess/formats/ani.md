# LEGO Chess: the animations (`.ani`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/animation.cpp` · **Checked on:** the English release, 436 of 443 files (December 2026) · **Confidence:** from the code

## Overview

Where a model's parts are in each frame of a movement. One is for the
model of its own name beside it. In the sets' folders and the tutorial's,
some are further movements of a piece instead: `queenbored.ani` moves
`queen.msh`.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 1 |
| 4 | 4 | how many frames |
| 8 | 4 | where the frames are |

A frame, 20 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | where its nodes are |
| 4 | 12 | the centre of the sphere round the model |
| 16 | 4 | its radius |

The nodes are the model's own ([msh.md](msh.md#a-node)), one for each
part, each frame with a whole tree. Frames in which nothing moves may
share theirs. How many nodes there are isn't said: it's the model's
number of parts.

## Behaviour

The program takes a frame whole, without anything between two
(0x44c6a0). A capture plays 30 frames a second ([cut.md](cut.md#behaviour)).

## In Reluva

`Animation` reads a file for a model of a number of parts;
`GameData::modelOf()` finds the model of one without its own. The viewer's
second page plays each model's: A goes to the next. It plays them all at
the captures' 30 frames a second, a guess for the others
([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).

- `reluva-tool legochess model <game folder> <model>` says how many frames
  a model's own has.

## Sources and checks

- **Where the facts come from:** the program's loader and player, and the
  files.
- **How it was checked:** every frame of every file read, its nodes one
  tree with all the model's parts; movements watched in the viewer;
  `legochess.unit.models`.
- **Seven files aren't read.** The six of `tutorial/KingAnim` have a node for
  each of 12 parts, and no model there or elsewhere fits them. The other is
  in `western/scene1/BGModels` ([msh.md](msh.md#sources-and-checks)). The
  program names neither folder.
