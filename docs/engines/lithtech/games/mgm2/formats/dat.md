# Mini Golf Master 2: the worlds (`.DAT`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English release, all 163 · **Confidence:** confirmed unless marked

## Overview

Each hole is a world of its own: its ground and walls, its lights, and the
objects in it. They're in `WORLDS/` in the archive, a folder per course,
numbered 01 to 09 (`WORLDS/WOODRIDGE-A/WOODRIDGE-A-01.DAT`). They run from
90,789 to 1,376,844 bytes.

The 18 courses are Wood Ridge, Holly Hill, AlphaVille and Lakeside, three
of each (A, B and C), and one each of Jurassic Gardens, Mushy Fields,
Pirate Island, Counting Downs, Medieville and Neptune Station. `MEDIEVILLE`
has a tenth world.

## Layout

All numbers are little-endian. A text is a 16-bit length, then its letters.

### The header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Version: 127 |
| 4 | 4 | Position of the objects |
| 8 | 4 | Position of what follows them: the geometry, up to the file's end |
| 12 | 4 | Length of the text after it |
| 16 | that | A text from the editor, such as `Ambientlight 75 75 75` |
| after it | 36 | A float, 20, then zeros, the same in every world; not known |

### The objects

A 32-bit count, then the objects end to end. In every world they finish
exactly where the header says the geometry starts.

| Size | Field |
|---|---|
| 2 | Size of the rest of the object |
| text | Class |
| 4 | How many properties follow |
| | The properties |

A property:

| Size | Field |
|---|---|
| text | Name |
| 1 | Type, below |
| 4 | Flags; not known |
| 2 | Size of the value |
| that | The value |

| Type | Size | Value |
|---|---|---|
| 0 | varies | Text |
| 1 | 12 | Vector, 3 floats |
| 2 | 12 | Colour, 3 floats |
| 3 | 4 | Float |
| 5 | 1 | Yes or no |
| 6 | 4 | Flags *(inferred)* |
| 7 | 16 | Rotation, 4 floats |

### The classes

Between 19 and 63 objects a world, of 16 classes. What each does is taken
from its name and properties *(inferred)*:

| Class | Objects | What |
|---|---|---|
| `Light` | 1,288 | A light, baked into the world |
| `ballStart_t` | 815 | A place on the tee mat, 5 a hole; in 157 holes one is marked the default |
| `CModelDeco` | 370 | A model standing in the world, with its skin and animation |
| `SkyPointer` | 328 | What the sky is drawn from |
| `invalidArea_t` | 179 | Out of bounds, with its penalty |
| `CSoundAmbient` | 174 | A sound in a place |
| `WorldProperties` | 173 | The hole's music, fog and sky |
| `MidTexture` | 165 | A see-through surface |
| `WorldModel` | 164 | A part of the world that's a thing of its own |
| `courseCamera_t` | 163 | Where the course is seen from; one a hole |
| `inHole_t` | 163 | The cup the ball drops in; one a hole |
| `PlayerStart` | 145 | The engine's own starting place |
| `ballTeleport_t` | 86 | Moves the ball to another object, at a speed |
| `OutsideDef` | 53 | Not known |
| `CWater` | 27 | Water |
| `CRotatingCeilingFan` | 1 | A fan |

### The geometry

Not worked out.

## In Reluva

Nothing reads them yet. The original's own code does, once the game is
hosted.

## Sources and checks

- **Where the facts come from:** the files, compared with each other.
- **How it was checked:** the objects of all 163 worlds read to the last
  byte, each object's and each property's size agreeing with what it holds.

## Open questions

- The geometry, and the header's last 36 bytes.
- The properties' flags.
- What `MEDIEVILLE-10.DAT` is: one of the Lost Holes *(guessed)*.
