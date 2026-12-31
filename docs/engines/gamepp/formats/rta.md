# Game++: animations (`.rta`, `.3da`)

> **Status:** decoded · **Code:** `src/engines/gamepp/formats/model.cpp` · **Checked on:** US retail 1.0, all 395 animations · **Confidence:** confirmed unless marked

## Overview

An animation moves a model's joints ([rto.md](rto.md)). Files are named
like the models, in `Subsystems/RE3D/Animations/`, and a `.3da` in a
script's folder has the id of the one it means.

## Layout

All numbers are little-endian. A flag is a byte, 0 or 1.

| Size | Field |
|---|---|
| 4 | Id |
| 4 | Version, 1 |
| 4 | Number of frames |
| 1 | Flag, 1; not worked out |
| | The frames |

A frame:

| Size | Field |
|---|---|
| 4 | J, the number of joints |
| 3 | Flags: whether scales, turns and offsets follow |
| 4 × J | Each joint's scale |
| 16 × J | Each joint's turn, a quaternion: x, y, z, w |
| 12 × J | Each joint's offset |

## Behaviour

- **A joint's place** is where it's at rest from its parent, plus the
  offset, turned by the parent and added to the parent's place. Its turn
  is applied before its parent's (0x71e880).
- **The turns go the other way** from most programs' quaternions.
- **A second root** moves with the first one's offset, in models with
  weights: their legs, which hang on it (0x71eb82).

## In Reluva

`readAnimation` reads one and `poseOf` applies a frame. The data viewer
plays each on any model with as many joints, 30 frames a second
*(guessed)*.

## Sources and checks

- **Where the facts come from:** the files, and `focom.exe`: its reader
  (0x72d9d0) and posing (0x71e880).
- **How it was checked:** all 395 are read to their last byte, 25,885
  frames. How a joint's turn and offset follow its parent's: over 64
  animations of standing, firing and dying, the feet move least this way
  (a median of 0.038 between the frames compared, against 0.047 to 0.12
  for the others), though offsets not turned by the parent do as well;
  the code settles that. A walker and briefing-room characters were looked at in
  their poses. `gamepp.gamedata.contents` keeps the counts.
- **Confidence:** confirmed for the layout; the rest from the code, or
  marked.

## Open questions

- How many frames a second the game shows, and which animations go with
  which model: neither is in the file.
