# The Haunting of Majesty Manor: rooms

> **Status:** partial · **Code:** none yet · **Checked against:** one room, the bathroom, in the original · **Confidence:** inferred unless marked

## Overview

A room is a picture full of things, some of them on the player's list to
find and click. There are 19 rooms.

## How it works

### A room's scripts

Confirmed. Each room has two scripts in `ghost_hunter/data/rooms/`:

- **`datablocks/<room>_datablock.cs`** gives each of the room's pictures a
  name.
- **`init_<room>.cs`** makes the room: a scene (`t2dSceneGraph`), 76 to 114
  sprites (`t2dStaticSprite`), 1,687 in all, and the orbs
  ([eff.md](../formats/eff.md)).

### Sprites

What a sprite's fields say, and how many of the 1,687 have them:

| Field | Sprites | What it says |
|---|---|---|
| `imageMap`, `size` | all | Its picture, and the size it's drawn at |
| `class` | all | `clutter` (1,170): can be on the list. `prop` (461), `props` (38): scenery. `battery` (18): one for the flashlight |
| `layer` | 1,686 | 0 to 30 |
| `useMouseEvents` | 1,649 | Whether the pointer finds it |
| `position` | 1,632 | Its middle; 0, 0 without it |
| `active` | 1,171 | Set by the game's scripts, as `batteryon` is |
| `collisionPolyList` | 166 | The outline a click has to be in: pairs from -1 to 1, across half the sprite's size |
| `visible` | 59 | Whether it's drawn |
| `flipX`, `flipY` | 5, 2 | Turned over |
| `rotation` | 2 | Degrees |

### Drawing

Confirmed in the bathroom:

- **The window** is 845 x 768, from 179 across; a panel is to its left.
- **The scene** is 844 x 768 around its middle, 0, 0, in every room, so
  one unit is a pixel.
- **The order** is by layer, the highest first and 0 last, and within a
  layer as the script has them.

### Darkness

A sprite of 2620 x 2400 at layer 0 darkens the room but for a hole in its
middle, the flashlight's light. A script moves it to the pointer each time
a frame is drawn (`flashlight.cs`), so how it looks doesn't depend on the
frame rate. Another, of 1024 x 768, darkens it all.

## In Reluva

Not started: [the plan](../PLAN.md#phases) has it in phase 7.

## Sources and checks

- **Where the facts come from:** the 19 rooms' scripts, read by a script
  of ours; the original's screen.
- **How it was checked:** a script of ours drew the bathroom's 84 sprites
  by these rules. 71.7% of the pixels are within 3 levels of 255 of the
  original's, and 92.4% within 16. What's left is a battery that the game
  puts in a random place, and the edges of pictures at half pixels.

## Open questions

- **How edges are smoothed** at half pixels.
- **Which sprite a click finds** where two are on top of each other.
- **How the list, the battery's place and the room's time are chosen.**
