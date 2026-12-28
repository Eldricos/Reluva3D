# Star Trek: New Worlds: animation frames (`.arf`)

> **Status:** decoded · **Code:** `src/engines/newworlds/formats/arf.cpp` · **Checked on:** the sets in all four actor archives · **Confidence:** confirmed unless marked

## Overview

Each `.arf` is one frame of an animation: where every animated part of a
model is. Chunk tag `0x25`, stored only in the actor archives
([cat.md](cat.md)): 27 in `kliactor.cat`, `geo/kln/conbee00.arf`-`conbee15.arf`
(the construction bee's arm) and `geo/fed/fcmstand.arf` and
`fcmwalk0.arf`-`fcmwalk9.arf` (a crewman standing and walking).

## Layout

```text
u32 count            the model's animated parts (conbee 3, crew 13)
count × 58 bytes, in the order of the .mdl's animated list:
    9 × f32          rotation, row by row (a proper rotation in every file)
    f32              scale (1 in every file)
    u16 0x1c, u32 12, 3 × f32 position
```

The same 58-byte record holds a `.geo`'s attachments and a `.mdl`'s
reference pose ([mdl.md](mdl.md#reference-pose-and-animation)). Positions
and rotations are in the model's own space, not relative to a parent part:
in `fcmstand` the positions are the joints (neck (0, 2, 52), hips (±6, 0,
−10), knees (±8, 0, −40), ankles (±8, 1, −71), shoulders (±20, 1, 45),
elbows (±23, 1, 18)).

### The sets in every actor archive

| Archive | Sets | Frames | Model (its `.mdl` states) |
|---|---|---|---|
| `fedactor` | `fed/fconb` | 17 | `fconbee`, the construction bee (`reference`, `manipulate`) |
| `kliactor` | `kln/conbee` | 16 | `conbee` |
| `romactor` | `rom/rcb` | 17 | `rcb` |
| all three | `fed/fcmstand`, `fed/fcmwalk` | 1, 10 | every side's `crewman` (`reference`, `stand`, `walk`) |
| `foractor` | none | | |

A set plays the state it's named after (`fcmstand`: stand, `fcmwalk`:
walk), or the model's only other state (the bees': manipulate). The
crewmen of all sides share one set, stored under `fed/` in each archive
(identical copies). The Federation's set is named `fconb` for the model
`fconbee`. The animated list's numbers are each part's position in the
frames: `conbee` lists `arm=0 boom=2 grabber=1`, `fconbee` and `rcb`
`arm=0 boom=1 grabber=2`, and both play correctly that way.

## Behaviour

A model's geometry is stored in its reference pose, which its `.mdl`
gives. A part moves with the animated part of the same name (the geometry
part's node number → the `.mdl` parts list's name → the animated list's
number), each vertex as

```text
v' = frame position + frame rotation × reference rotation^T × (v − reference position)
```

That makes the crew walk with their limbs joined, and the construction
bee swing its arm through 180° and back over its 16 frames. In the game a
bee building a piece steps its `manipulate` frames one a tick, out to frame
3 and back to 0 (STNW.exe 0x6036e0, from the code;
[construction.md](../systems/construction.md#construction)).

## In Reluva

`src/engines/newworlds/formats/arf.cpp` reads a frame;
`src/engines/newworlds/game/model_pose.cpp` poses a model by it (as
above). The models page's **K** plays the next set that fits the model (10
frames a second). No command reads `.arf` on its own; `reluva-tool newworlds
mdl-info` lists a model's animated parts.

## Sources and checks

- **Where the facts come from:** the files themselves (October 2026),
  checked on all four actor archives; the bees' frame steps from STNW.exe.
- **How it was checked:** posed by the formula above on the models page,
  every set moves its model's limbs joined, with each model's own order
  of the animated list.

## Open questions

- At what speed the crewmen's frames play, and whether `walk` loops.
