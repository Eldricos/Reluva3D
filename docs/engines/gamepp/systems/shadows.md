# Game++: shadows

> **Status:** done · **Code:** `src/engines/gamepp/world/shadows.cpp`, `src/engines/gamepp/commands/shadows.cpp` · **Checked against:** Force Commander 1.0 (US) hosted, its first tutorial · **Confidence:** from the code

A shadow is a soft dark picture laid on the ground under a unit, as wide
and as long as the unit's box. It says nothing of the light or of the
unit's own outline.

## Overview

The scripts set them up through the Spatial List (`0x3b1`), along with the
radar ([radar.md](radar.md)): the landscape's heights and the stage
(`0x96`), then three pictures by number (`0xa0`). The first is the soft
round one; the others are the two sides' emblems, which no script of a unit
asks for. In each frame every unit that's drawn adds its own (`0xa5`): the
picture's number, where it is, a colour, its yaw, whether it's shown, and
two opposite corners of its box.

## How it works

**How long they last.** There are eight frames a second and more pictures.
The first shadow added after a picture was drawn starts the list again
(0x6a2b10), so the same are drawn until the next frame's.

**Its height.** One that's less than 50 over the ground has all of its
shadow; from there it fades evenly, and from 200 there is none (0x6a4920).

**Its corners.** The shadow is a fan of four triangles: a middle, under the
unit, and the corners of the box in x and z at twice their size, turned by
the yaw. Each of the five is put on the ground where it is, and then moved
a fiftieth of the way to the camera, so that the ground doesn't cover it.
On ground that bends within a triangle it can still do so.

**The box.** A model's box is asked for once, when the unit's template is
loaded (`0x30c/34`), with how much larger it's to be: 1.05 each way. The
program takes that as the share of its size that each side goes across
(0x5db25e), so the box comes out turned inside out and a tenth larger,
which a shadow doesn't show.

**The picture.** A picture whose name starts with `sb_` is black, as solid
as it's dark (0x725006): the shadow's is white at its edge and a grey of 137
at its darkest, which hides 46% of the ground. It's blended by its alpha,
with the fog, tested against the depths there are but adding none, as all
that's seen through is ([scene.md](scene.md)).

## In Reluva

`Shadows` keeps the list and puts its triangles on the stage, one batch for
each picture; `ShadowCommands` gives the scripts the commands. The heights
that come with them are the radar's too, for what the camera sees.

## Sources and checks

- The program's own code, at the addresses above.
- The hosted game's drawing calls in the first tutorial: fans of five
  points and twelve indices, their places on the ground, colours and places
  in the picture as above; the blending (5 and 6, Direct3D's source alpha
  and its opposite), no depths written; and the texture's pixels, black with
  an alpha of 118 at most.
- The landing craft's shadow in the same tutorial, side by side with the
  hosted game's.
- `gamepp.unit.shadows` has the corners, the fading and how long they last;
  `gamepp.unit.models` the box; `gamepp.unit.scene` the picture.
