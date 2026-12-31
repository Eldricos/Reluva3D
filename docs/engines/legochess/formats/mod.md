# LEGO Chess: the faces' changes (`.mod`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/animation.cpp` · **Checked on:** the English release, 148 of 153 files (December 2026) · **Confidence:** from the code

## Overview

Beside an `.ani` ([ani.md](ani.md)), with its name: the faces that change
their look as it plays. It's how the figures blink and talk.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 2 |
| 4 | 4 | how many frames |
| 8 | 4 each | where each frame's changes are, 0 for none |

A frame's changes are their number and then the changes, 40 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the part |
| 4 | 4 | the face, from the part's first |
| 8 | 32 | its new surface, as in an `.fmp` ([fmp.md](fmp.md#a-surface)) |

Twelve files have some bytes of `0xcd` after their end, which nothing
points to.

## Behaviour

A change is written over the face's surface (0x44ed70), so it stays until
another. The captures' player makes the changes of every frame since the
last one shown, in order (0x4109d8): none is lost when it's behind.

## In Reluva

`SurfaceChanges` reads a file, checking its parts and faces against the
model. The viewer makes the changes as the program does, and starts again
from the model's own looks when it goes back.

## Sources and checks

- **Where the facts come from:** the program, at the addresses above, and
  the files.
- **How it was checked:** every change is of a face its model has, and
  every texture it names is in the folder; faces seen to change in the
  viewer; `legochess.unit.models`.
- **The five of `tutorial/KingAnim`** can't be checked: their model isn't
  in the game ([ani.md](ani.md#sources-and-checks)).
