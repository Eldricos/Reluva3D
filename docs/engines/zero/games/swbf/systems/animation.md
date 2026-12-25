# Star Wars Battlefront: how soldiers are animated

> **Status:** partial · **Code:** `src/engines/zero/render/soldier_animator.cpp` · **Checked on:** English 1.0, all 60 classes of the sides' files · **Confidence:** confirmed unless marked

## Overview

Which [animations](../formats/animations.md) a soldier shows, and how they're
mixed. What a soldier does is in [soldiers.md](soldiers.md).

## How it works

### Names

A soldier's animations are named `human_<bank>_<move>`, such as
`human_rifle_stand_runforward`. The bank is the weapon's `AnimationBank`:
`rifle`, `bazooka`, `tool`, `pistol`, `grenade`, `lightsabre`, `bdroid` or
`sbdroid`. They're in the sets `human_animation_0` to `_4`,
`human_animation_alert` and `human_animation_fp`.

The rifle's are loaded first and the others over them (0x4a6000). Many of
the others move only the arms and the back, 16 of the 25 bones, and the
legs are the rifle's.

### Moving

By 0x4a5090.

- Slower than 0.3 m/s it's `stand_idle_emote`, or `stand_turnleft` and
  `stand_turnright`. The same goes for `crouch` and `prone`.
- `walkforward`, and `runforward` from 5 m/s on, or `backward`. The
  animation is played as fast as fits the ground gone over.
- Going aside, the whole body is turned that way, and the back is turned to
  the front again over three bones (0x4a3590, 0x4a3690). Only a prone
  soldier has animations for the sides.
- After a shot it's the `_alert` one for 2.25 seconds, where the bank has
  it.

### What the arms do by themselves

Shooting, reloading and being hit play over all that hangs from
`bone_a_spine`, while the legs go on. Looking up and down bends the back and
the head, a third at each of three bones.

### Droidekas

Theirs are in the set that `AnimationName` gives: `idle`, `turnl`, `turnr`,
`walk_leftfoot_rightfoot`, `walk_rightfoot_leftfoot`, `fold`, `unfold`,
`roll` and `death01`.

## In Reluva

`AnimationBook` finds animations by name, with the rifle's bones filled in.
`SoldierAnimator` picks and mixes them, by a `Soldier` that knows nothing of
it: how a soldier is drawn never changes a battle. A foot is taken to come
down when it becomes the lower of the two, which is when a footstep sounds.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the names in the files.
- **How it was checked:** the step `fight` of the game-files test animates
  each class as it moves: the head goes lower crouching and lower still
  lying, and a second's run has several steps. Many classes were looked at
  in the data viewer. Nothing has been compared with the original as it
  runs.

## Open questions

- How long each mixes into the next. Reluva takes 0.15 seconds for most,
  and 0.4 lying down *(inferred)*.
- When the original's footsteps sound.
