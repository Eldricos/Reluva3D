# Star Wars: Starfighter: animations (`.ani`)

> **Status:** partial · **Code:** `src/engines/starfighter/formats/animation.cpp` · **Checked on:** English (US) 1.0, 980 files · **Confidence:** confirmed on the files unless marked

## Overview

How one part of a model moves. The file of the part `bone01` of
`battledroid.mdl` is `battledroid-bone01.ani`, in the same `.pmdl`.

## Layout

All numbers little-endian; times in seconds.

| Size | Field |
|---|---|
| 10 | `ANI`, `2.0`, each with a line's end (CR LF) |
| 2 | How many ranges |
| ... | The ranges |
| 2, 16 each | Positions: time, x, y, z |
| 2, 20 each | Turns: time, axis x, y, z, angle in radians |
| 2, 16 each | Sizes: time, x, y, z |
| 2 | How many scripts |
| ... | Each script: time (4), its length (2), its text |

`r02o-cam3dummy.ani` has a line's end left over after its last.

### Range

A stretch of the movement, played by name: `walk2`, `wingclose`.

| Size | Field |
|---|---|
| ... | Its name, with a line's end |
| 4, 4 | When it starts and ends |
| 1 | It starts by itself (0x1002a413 in `LECGame.dll`) *(from the code)* |
| 1 | It goes round and round |
| 1 | `linear` in the text version |

### Version 1.1

Six files are text: the count of ranges, a line for each (name, start, end,
starts by itself, *not known*, `single` or `loop`, `linear`, *not known*),
then `POS_SMP`, `ROT_SMP`, `SCALE_SMP` and `SCRIPT_KEYS`, each with its count
and then its lines. None has a script.

## Behaviour

From `LECGame.dll` (0x10029a33 and 0x10027c25) *(from the code)*:

- A position takes the place of the one in the `.mdl`.
- Each turn is a step on from the one before, about an axis in the parent's
  space that points the other way from the one stored. All of them together
  turn the part from how the `.mdl` has it.
- Between two keys, positions and sizes go straight, and turns evenly.

A script is a line of the game's own language, for a sound or an effect at
that time.

## In Reluva

`readAnimation()`, and `Animation::at()` for a time. The viewer's Models page
plays every part's whole movement at once, over and over, and names the
ranges; it doesn't run the scripts.

## Sources and checks

- **Where the facts come from:** the files' bytes, and `LECGame.dll`'s code.
- **How it was checked:** `reluva-tool starfighter read` reads all of them to
  the end. The first position is the `.mdl`'s in 581 of the 582 files
  compared. The battle droid walks, and the Guardian folds its wings, on the
  Models page.

## Open questions

- What the words after `starts by itself` and `linear` in version 1.1 mean.
