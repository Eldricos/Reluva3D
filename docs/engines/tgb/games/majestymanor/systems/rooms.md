# The Haunting of Majesty Manor: rooms

> **Status:** done · **Code:** `src/engines/tgb/scene/`; `src/engines/tgb/formats/room.cpp` and `pages/room_viewer.cpp` for the data viewer · **Checked against:** all 19 rooms in the original · **Confidence:** confirmed unless marked

## Overview

A room is a picture full of things, some of them on the player's list to
find and click. There are 19 rooms.

## How it works

### A room's scripts

Each room has two scripts in `ghost_hunter/data/rooms/`:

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
| `position` | 1,632 | Its middle; 0, 0 without it. Down is up in number |
| `active` | 1,171 | Set by the game's scripts, as `batteryon` is |
| `collisionPolyList` | 166 | The outline a click has to be in: pairs from -1 to 1, across half the sprite's size |
| `visible` | 59 | Whether it's drawn |
| `flipX`, `flipY` | 5, 2 | Turned over, before it's rotated; its outline too |
| `rotation` | 2 | Degrees, clockwise |

A picture (`t2dImageMapDatablock`) is one sprite's whole, or with
`imageMode` CELL a sheet of parts of one size, numbered along its rows.
Only the orbs' two are sheets.

A picture's file name is one of the program's names from when its
datablock is made. So an item that its room calls `key` is `Key` on the
player's list, as its picture is.

### Drawing

- **The window** is 845 x 768, from 179 across; a panel is to its left. It
  draws the scene and nothing behind it, and nothing at all without one.
- **The scene** is 844 x 768 around its middle, 0, 0, in every room. It's
  stretched over the window, so a unit is 845/844 of a pixel across, and a
  pixel down.
- **A pixel** is a sprite's if its middle is in it. One right on a side
  goes to the sprite that it's the left or the bottom side of. Corners are
  first put on a grid of 1/256 of a pixel, which is the graphics card's
  doing.
- **A pixel's colour** is taken at its middle, between the four of the
  picture around it. It's multiplied by the sprite's `blendColor`, whose
  parts count as 0 to 1 whatever they're set to.
- **The order** is by layer, the highest first and 0 last, and within a
  layer as they came into the scene.

### Names used twice

The rooms of a day are all loaded at once, and many have a thing of the
same name, each with its own picture: `BellImageMap` is one bell in the
parlor and another in the library. A name finds the newest, but a sprite
keeps the picture it was given, even once there's a newer one *(seen, not traced)*.

### Clicks

Where the pointer is, is given in the scene's units, `"-300.144379
-300.000000"`. An outline holds a place if an odd number of its lines are
to the right of it: so its top line is in it, and its bottom one isn't.
All 166 outlines are without hollows.

What's told of the mouse, each with the keys held (0), the place and how
many clicks:

1. **The window,** if `useWindowMouseEvents` is on.
2. **Every sprite there,** the one in front first, if the window's
   `useObjectMouseEvents` is on. A sprite counts if it's visible, enabled
   and has `useMouseEvents` on; one that's see-through counts too.

| Method | When |
|---|---|
| `onMouseDown`, `onMouseUp` | The button; after `onMouseUp`, `onMouseMove` comes too |
| `onMouseEnter`, `onMouseLeave` | As it moves on to one and off it: those it left first |
| `onMouseMove`, `onMouseDragged` | As it moves, by whether the button is down |

Sprites aren't told when the pointer leaves the window.

### Time

Time passes in every scene, shown or not. Each frame, its objects go on,
and then its script's `onUpdateScene` is called.

An object that's mounted on another goes to its middle at once, and
follows it from frame to frame. It stays where it is once the other is
gone.

### The scene's list

`getSceneObject(n)` numbers a scene's objects as they came. Number 0 is a
map of tiles that the program puts in each scene and that shows nothing.
The game's scripts choose the player's list by these numbers
([days.md](days.md)).

An object found on the list goes to layer 0, has the orbs mounted on it,
grows and shrinks, and fades by its `blendColor` over 2 seconds; all of it
is the game's script `clutter.cs`.

### Darkness

Both sprites are hidden at the start, until the game's scripts show one.
One of 2620 x 2400 at layer 0 darkens the room but for a hole in its
middle, the flashlight's light. A script moves it to the pointer each time
a frame is drawn (`flashlight.cs`), so how it looks doesn't depend on the
frame rate. Another, of 1024 x 768, darkens it all.

## In Reluva

- **`Scene`, `SceneWindow`** and **`SceneObject`** are the scripts'
  classes, with the methods that the game uses. `Scenes` lets time pass in
  all of them.
- **`Placement`** is where a picture lies in a room, and `Camera` where
  that is on the screen. `Painter::quad` draws it.
- **`ImageMap`** is a picture, and `ParticleEffect` the orbs
  ([eff.md](../formats/eff.md#in-reluva)).

A room takes about 10 ms a frame to draw.

The data viewer shows each room as its scripts lay it out, without running
them: `Room` finds the objects a script writes, with their plain values.
There, **D** shows the flashlight's darkness, and **O** the outlines of
what can be on the list.

## Sources and checks

- **Where the facts come from:** the 19 rooms' scripts; scenes of our own
  and the game's shown in the original, with its screen and its log.
- **How it was checked,** each time in both:
  - All 19 rooms, without the orbs, and four in the flashlight's darkness:
    every pixel is within 3 levels of 255, and all but a few within 2.
  - Sprites at fractions of a pixel, turned over, rotated, tinted, in
    cells and by another camera: within 2 levels but for one pixel.
  - 1,948 clicks over the 19 rooms: one in the middle of each of the 1,619
    sprites up to 800 wide, and more at random in the boxes of the 166
    with an outline. No click was aimed at the 68 wider ones, mostly
    backgrounds and the hidden darkness. The same sprites are told, 8,602
    times in all, in the same order.
  - What scenes and sprites answer, and what they're told of the mouse:
    `tests/engines/tgb/data/scripts/scenes.cs`.
- All 1,687 sprites of the 19 rooms have a picture.

## Open questions

None.
