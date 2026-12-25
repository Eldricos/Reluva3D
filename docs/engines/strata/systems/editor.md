# Strata: the level editor

> **Status:** done · **Code:** `src/engines/strata/editor/` · **Checked against:** the unit tests, the engine test, and pictures from `reluva-tool strata tour` · **Confidence:** from the code unless marked

## Overview

The editor is part of the engine: **Level Editor** on the title screen,
or *Start In: Level Editor* in the launcher's Game Options, opens the
project's first map in it. It draws maps from above, shows them in 3D as
the game will, checks them for mistakes and plays them at once, coming
back to the same place.

The window has a toolbar along the top, the map in the middle, a panel
of what's selected on the right, and a status line along the bottom.

## How it works

### Modes and selecting

Four modes choose what's worked on: **Vertices** (1 or V), **Walls** (2
or L), **Sectors** (3 or S) and **Things** (4 or T). A click selects
what's under the mouse, Shift+click adds to the selection, a drag on
nothing selects what's in its box, and a drag on what's selected moves
it, snapped to the grid (G turns snapping off, `[` and `]` make the grid
finer and coarser). Dropped, it joins what it touches
([Joining what's dropped](#joining-whats-dropped)). What's
dragged stops whole at the map's edge, 32768 from 0 each way, keeping
its shape; Escape in the middle of a drag puts it back, and other keys
wait until it's dropped. Ctrl+A
selects everything. The right or middle button drags the view; the wheel
zooms.

### Joining what's dropped

Whatever is dragged, in any mode, is joined to what it touches where
it's dropped, in the same undo step as the drag:

- A corner dropped within half a unit of another becomes that one.
- A wall is split where a dropped corner lies on it, and a dropped wall
  where any corner lies on it, so walls that overlap in part meet end
  to end.
- Two solid walls back to back, of two sectors, become one opening
  between them: a room dragged against another opens onto it. Where the
  sector beyond has a higher floor or a lower ceiling, a side keeps its
  wall texture below or above the opening.
- A sector squashed flat, a corner dropped on its neighbour, goes; what
  was either side of it is left with one wall between, solid, in the
  squashed sector's wall texture, where there's nothing on one side.
- Of two walls made one, the lower numbered is kept, with its flags,
  special and tag, or the other's special and tag where it has none.

Walls that cross aren't joined, nor two sectors dropped one over the
other: their walls, facing the same way, stay two. The status line says
what was joined.

### Drawing

- **Draw** (D): a sector corner by corner, each click a corner, closed by
  clicking the first again or with Enter. Backspace takes back a corner.
- **Rectangle** (R): a sector dragged out as a rectangle.

A new sector drawn beside another shares their wall as an opening; one
drawn inside another is a platform, pit or pillar in it, its walls
openings from the outer sector. It takes its heights and textures from
the sector it's drawn in, or from the *new sector* settings on the
panel when drawn on nothing. A sector can't be drawn crossing walls.

Insert (or a double-click) adds a thing at the mouse in Things mode, or
splits the wall under it in the others. Delete deletes what's selected:
a vertex between two walls joins them; a sector inside another becomes a
solid pillar of the outer one's wall texture.

### Copying and pasting sectors

Ctrl+Shift+C, in Sectors mode, copies the selected sectors with their
walls, their corners and the things standing in them; Ctrl+Shift+V
pastes them at the mouse (at the middle of the view when the mouse is
off the map), and selects them. They're moved by whole grid steps, so
what was on the grid stays on it. This is apart from Ctrl+C and Ctrl+V,
which copy settings ([The panel](#the-panel)).

A paste is joined to what it touches as a drop is
([Joining what's dropped](#joining-whats-dropped)), and its walls that
lie over a sector open onto it, as a sector drawn there would: a crate
pasted in a room is a platform in it. One that would cross a wall, or
cover a wall or a whole sector, is refused, saying why.

- **What's copied:** an opening onto a sector not copied becomes a solid
  wall, keeping the side facing the copy, with the *new sector* walls'
  texture where that side has none. Its other side's textures (a door's
  face, seen from the room it opens onto) aren't kept: a door pasted on
  its own keeps its special, but needs **Door** again for its face.
- **Tags:** a tag a copied sector has gets a number no tag in the map
  has, and the copied walls naming it follow, so a copied lift or door
  with its switch works by itself, not with the one it was copied from;
  so does a copied teleport destination's tag, with the teleporters
  naming it. A tag naming a sector that wasn't copied is kept: a copied
  switch works what it worked.
- **Messages:** a copied terminal or message wall shows the same text:
  the map's message with that text, or a message added at the end. One
  naming no message shows none.

### Prefabs

Ctrl+Shift+P opens the project's prefabs: sectors saved to insert in any
of its maps, each a map file in its `prefabs/` folder
([smap.md](../formats/smap.md#prefabs)). Its first row saves what's
copied (Ctrl+Shift+C) as a prefab, by a name of letters, digits, `_` and
`-`, asking before it replaces one. Clicking a prefab inserts it at the
middle of the view as a paste is, selected to be dragged where it goes;
where it can't go, the status line says why, and Ctrl+Shift+V pastes it
at the mouse instead. A prefab that doesn't read, or has nothing to
insert, is refused with the reason, the map left as it was. A prefab
isn't changed by inserting it: to change one, insert it, change it, copy
it and save it again by its name.

### The panel

What's selected, to change: a vertex's place; a wall's sides and
textures, offsets, special, tag and flags, with **Flip** and **Split**; a
sector's heights, textures, light, light effect, damage, secret flag and
tag (**New tag** picks one no sector has), and **Door**, keyed doors and
**Lift** (O and J), which set the sector and its walls up as one; a
thing's type (from a list with a preview of its sprite), facing, skills,
ambush flag and tag, and a terminal's message. A change to several
selected at once changes each. Textures are chosen from a grid of them
all, which a typed filter narrows.

PageUp and PageDown move the selected floors by 8 (Shift: by 1; Alt: the
ceilings); `=` and `-` change their light; `,` and `.` turn things.
Ctrl+C and Ctrl+V copy one sector's, wall's or thing's settings to
others.

### The map's and the project's settings

**Map** (H): the map's title, music, sky, next map, secret next map, par
time and its messages. **Project** (Ctrl+O): the game's title, author,
version, description and episodes, the maps, and a new map.

### The 3D view

Tab shows the map from a camera as the game draws it, things included.
W, A, S and D move it, Space and C up and down, the right button looks
around; a click picks the wall part, floor, ceiling or thing under the
mouse, and the panel shows it. In 3D, PageUp and PageDown move the floor
or ceiling under the mouse, the arrows shift a wall's texture, T chooses
its texture, U unpegs it, Ctrl+C and Ctrl+V copy textures, and Enter
plays from the camera. Tab or Escape goes back to the map.

### Checks

F5 lists the map's problems, errors first; choosing one selects what's
at fault and goes to it.

| Error: the map can't be played right | Warning: likely a mistake |
|---|---|
| No player start, or more than one | A thing on no skill |
| A thing of no kind Strata has, or outside the map | A thing stuck in a wall or too big for its sector |
| A sector with no walls, or whose floor is above its ceiling | A terminal's message missing |
| A sector not closed (a vertex with an odd number of its walls) | A missing lower or upper texture on a step |
| A wall of no length, with no front, or solid without a texture | A key door with no keycard on the map |
| An unknown special; a teleporter with no destination; a special's tag no sector has | No exit |

### Undo, saving and testing

Ctrl+Z and Ctrl+Y undo and redo, 200 steps. Ctrl+S saves the map,
whatever its problems, saying how many errors it has. F9 plays the map
from its player start at the skill chosen on the panel, Shift+F9 from
the 3D camera; in play, Escape and **Back to the Editor** return to the
editor as it was. Quitting with the map unsaved asks first.

## In Reluva

`Editor` (`src/engines/strata/editor/editor.cpp`, with its drawing in
`src/engines/strata/editor/editor_draw.cpp`, its input in
`src/engines/strata/editor/editor_input.cpp`, its panel and popups in
`src/engines/strata/editor/editor_panel.cpp`, and joining what's dropped,
copying and pasting sectors and prefabs in
`src/engines/strata/editor/editor_geometry.cpp`); the operations on maps,
which the tests use too, in `src/engines/strata/editor/edit_ops.cpp`, and
the checks in `src/engines/strata/editor/checks.cpp`.
`reluva-tool strata check` runs the checks on every map of a project,
exiting with 1 if a map doesn't read or has an error.

## Sources and checks

- **Where the facts come from:** Strata's own code; the editor is its
  own.
- **How it was checked:** `strata.unit.maps` draws, deletes and checks
  maps with the editor's operations; `strata.engine` draws a room in the
  editor with the mouse and saves it; `reluva-tool strata tour` pictures
  the editor in 2D and 3D ([TESTING.md](../TESTING.md#automated-checks)).
