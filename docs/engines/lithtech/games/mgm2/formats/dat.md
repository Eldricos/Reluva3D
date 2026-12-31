# Mini Golf Master 2: the worlds (`.DAT`)

> **Status:** partial · **Code:** `src/engines/lithtech/formats/world.cpp` · **Checked on:** the English release, all 163 · **Confidence:** confirmed unless marked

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
| after it | 36 | A float, 20: how many units a lightmap's pixel covers. Then zeros |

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
| 7 | 16 | Rotation, 4 floats ([below](#behaviour)) |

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

First, where the next part starts, 32 bits, then the world's own part. A
32-bit count of the other parts follows, and each of those: where the next
starts, then the part. The file ends in 6 floats, a box round all of them.

The other parts have names, and an object refers to each by its own `Name`:
the sky's box and its clouds, water, and the places the ball is checked
against, such as the cup.

### A part

| Size | Field |
|---|---|
| 32 | 0 |
| 4 | Flags; not known |
| text | Name; none for the world's own |
| 4 | Position of its light |
| 44 | Eleven counts: points, planes, surfaces, portals (0 in all), polygons, leaves, corners, seen bytes, seen lists, nodes, polygons in leaves |
| 24 | Its box, low then high, with the middle, next, added |
| 12 | Its middle; 0 for the world's own |
| 4, 4 | The textures' names: size in bytes, and count |
| that | The names, each ended by a NUL |
| 2 per polygon | Two bytes: how many corners its plain and its joined outline have |
| | The leaves, planes, surfaces, polygons, nodes, portals, points and grid, below |
| 4 | The tree's first node |

The count of corners is of the plain outlines alone.

**A leaf** is a space in the tree. It has a 16-bit count, then for each: a
16-bit number, a 16-bit size, and that many bytes, which say what's seen
from it *(inferred)*. A count of 65,535 means the lists of another leaf,
whose number follows, 16 bits. After either: a 16-bit count of polygons,
32 bits each, and a float.

**A plane** is a normal and a distance, 4 floats.

**A surface:**

| Size | Field |
|---|---|
| 12 | Where the texture starts |
| 24 | The texture's two axes |
| 24 | The lightmap's two axes |
| 12 | 255, 255, 255 in most; not known |
| 2 | Texture |
| 4 | Plane |
| 4 | Flags, below |
| 4 | Not known |
| 1 | 1 if two texts follow: `pan`, with `8 0` or `10 0` |
| 4 | Not known |

A point's place in the texture is its distance from the start along each
axis, in the texture's own pixels.

| Flag | What |
|---|---|
| 1 | Solid *(inferred)* |
| 4 | Never drawn: walls that only stop the ball |
| 8 | See-through: clouds, water *(inferred)* |
| 0x10 | The sky shows here *(inferred)* |
| 0x20 | At its own brightness, with no light on it: the sky's box *(inferred)* |
| 0x80 | It has a lightmap |
| 0x40, 0x100, 0x1000 | Not known. 0x40 is on places the ball sets off, 0x1000 on all that have a lightmap |

**A polygon** starts with its lightmap's size in units, two 16-bit
numbers, 8 bytes the editor left, and its surface, 32 bits. The corners
follow, of the plain outline and then of the joined one, 5 bytes each: a
16-bit point, and red, green and blue light. The joined outline is the
same with the corners of its neighbours that lie on its edges, so no gaps
show between them *(inferred)*. The corners go round the way the plane's
normal faces.

**A node** is 34 bytes: its plane, 32 bits; two 16-bit numbers; its two
sides, 32 bits each, a node, or -1 or -2 for an end; and 4 floats, a ball
round it *(inferred)*.

**A point** is 3 floats, in the world's own coordinates.

**The grid** is how many boxes there are along each axis, 32 bits each;
their size and the lowest corner, 3 floats each; then for each box a 16-bit
count, a 16-bit number, and 6 bytes for each in the count. It's for finding
what something hits *(guessed)*.

### A part's light

| Size | Field |
|---|---|
| 4 | Not known |
| 12 per polygon | Where the middle of its lightmap's first pixel is |
| 4 | Size of the rest |
| | For each polygon whose surface has a lightmap: width and height, a byte each, then the pixels, 16 bits each: 5 of red, 6 of green, 5 of blue |

A lightmap is at most 16 pixels a side, and a few have none. A pixel covers
20 units, the header's float. A point's place in it is its distance from
the first pixel, along the lightmap's axes, over 20.

## Behaviour

- **The sky** is drawn from the place of the `SkyPointer` whose `Index` is
  0, and not from the player's, so it never comes nearer. That one names
  the sky's box and another the clouds. In Neptune Station the clouds
  aren't there.
- **The axes** are left-handed: x to the right, y up, z ahead.
- **A rotation's** first three floats are angles in radians about x, y and
  z, and the fourth is always 1 *(inferred)*.

## In Reluva

- `readWorld` (`formats/world.cpp`) reads all of it, and keeps what's
  needed to draw. The leaves, the nodes and the grid are gone through but
  not kept. `makeHole` (`pages/hole_scene.cpp`) makes it ready to draw.
- **Data viewer:** the Holes page shows each hole with its sky, lightmaps
  and models, from behind the tee. H shows what's never drawn, L turns the
  lightmaps off, T the textures.
- `reluva-tool lithtech worlds <archive>` reads every one.

In play the original's own code reads them.

## Sources and checks

- **Where the facts come from:** the files, compared with each other, and
  in `client.exe` the reader of the light (0x1cc2330).
- **How it was checked:** all 163 read to the last byte, every count the
  same as what it counts. Every lit polygon's points fall inside its
  lightmap. All 163 were drawn in the viewer from the tee and looked at:
  ground, walls, sky and models whole, with nothing turned round or out of
  place. Wood Ridge A's first hole was put beside the game's own picture of
  it, and is the same but for the clouds, which weren't in the same place,
  and the ball and its arrow.

114 of the 3,589 textures the worlds name aren't in the archive. Most are
`textures\cleaner\mat01.dtx`, in 43 worlds.

## Open questions

- The fields and flags marked not known.
- The objects' properties' flags, and the header's zeros.
- What `MEDIEVILLE-10.DAT` is: one of the Lost Holes *(guessed)*.
