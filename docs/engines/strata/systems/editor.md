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
finer and coarser). A vertex dropped on another joins them. What's
dragged stops whole at the map's edge, 32768 from 0 each way, keeping
its shape; Escape in the middle of a drag puts it back, and other keys
wait until it's dropped. Ctrl+A
selects everything. The right or middle button drags the view; the wheel
zooms.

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

### The panel

What's selected, to change: a vertex's place; a wall's sides and
textures, offsets, special, tag and flags, with **Flip** and **Split**; a
sector's heights, textures, light, light effect, damage, secret flag and
tag (**New tag** picks one no sector has), and **Door**, keyed doors and
**Lift** (O and J), which set the sector and its walls up as one; a
thing's type (from a list with a preview of its sprite), facing, skills,
ambush flag and tag, and a terminal's message. A change to several
selected at once changes each. Textures are chosen from a grid of them
all, which a typed filter narrows. With nothing selected, the panel shows
the map's counts, the tools for
[replacing and finding textures](#replacing-and-finding-textures), and
the settings new sectors and things are made with.

PageUp and PageDown move the selected floors by 8 (Shift: by 1; Alt: the
ceilings); `=` and `-` change their light; `,` and `.` turn things.

### Copying and pasting settings

Ctrl+C copies the settings of what's selected (the lowest numbered, if
several are); in 3D, also the texture of the surface last clicked.
There are two pastes, onto everything selected:

- **Ctrl+V, the look:** a wall's textures and offsets; a sector's floor
  and ceiling textures; a thing's kind. In 3D, on a surface clicked, the
  texture copied from a surface.
- **Ctrl+E, everything:** the look, and a wall's flags, special and tag;
  a sector's heights, light, light changes, damage, flags and tag; a
  thing's facing, skills, ambush flag and tag.

A wall's look goes on part by part, as it fits the wall it's pasted on:

| Copied from | Pasted on a solid wall | Pasted on an opening |
|---|---|---|
| A solid wall | Its texture | Its texture as each side's upper and lower; the opening's grate, if it has one, stays |
| An opening | The front's upper as its texture, or the lower if there's no upper | Each side's parts on the same side; the grate as it is, none included |

Neither paste puts none where a texture is: a part copied with no
texture leaves the one there, so a solid wall keeps its texture and an
opening its upper and lower parts. The one exception is an opening's
grate, where none is a look of its own; but a wall inside one sector,
which shows only its grate, keeps that too. A wall's offsets go with its
textures; its pegging is among its flags. An opening's front goes on the
other's front, whichever way round the two were drawn; a wall inside one
sector, drawn from both sides by its front, gives its front to both.

### Lining textures up

**Align across** lines a texture up along the walls it runs on to, so it
carries on from one to the next without a seam: on the walls panel, for
each side, from the selected wall; in 3D, L, from the wall part under
the mouse. **Across and up**, and Shift+L, also line up the heights of
the texture's rows. It's one step of undo, and the status line says how
many walls it lined up. The side started from keeps its offsets; from
it:

- **The way a texture runs.** A texel is a map unit along a wall, and a
  side's texture runs from its start, `fx` (`bx`) texels in, to its end
  ([smap.md](../formats/smap.md#walls)): a front from its wall's first
  vertex to its second, a back the other way. So a side going on from
  another starts at the vertex where the other ends, and has the
  other's offset across plus the other's length, as splitting a wall
  keeps it. As textures repeat, each offset is brought between 0 and the
  texture's width (an offset up, its height), which looks the same.
- **Which walls.** A side goes on from another if it shows the texture
  on a part the map draws (a solid wall's middle, an opening's upper,
  lower or grate). Where several go on from one vertex, the straightest
  is taken, so a room's wall runs on past where the sectors in front of
  it change; of two as straight, the one facing the same sector. The
  walk goes on from the side's end, then back from its start, and stops
  at a wall it has lined up already, so round a closed room the seam is
  where it comes back to the start. It never turns round onto the other
  side of a wall it has been along.
- **The heights.** With Across and up, each side's offset up puts the
  texture's rows at the heights they are at on the side started from,
  from where each part's texture hangs (the table in
  [smap.md](../formats/smap.md#walls)), whatever its sectors' heights
  and its pegging. The parts of a side share one offset up, so on a side
  showing the texture on two, the one of the same kind as the side
  before's is lined up, else its upper, lower or grate, in that order.
- **A selection of several walls** is lined up only across those walls,
  each run of them from its lowest numbered wall, whose settings the
  panel shows; one wall alone, as far as the texture goes.

Not done: a wall not showing the texture breaks the run, a gap such as a
doorway included, and the texture isn't carried on across it; textures
aren't scaled, so a texel is always a map unit. A part with no texture
lines nothing up, and the editor says so.

### Replacing and finding textures

- **Replace a texture** (**Replace texture** with a selection) puts one
  texture for another, chosen in turn: on the walls' upper, middle and
  lower parts and on the floors and ceilings. From the panel with
  nothing selected, and with R in 3D on the surface under the mouse,
  it's across the map; on the walls panel, only on the walls selected,
  both sides; on the sectors panel, only on the sectors selected, their
  floors and ceilings and the sides of walls facing them. It's one step
  of undo, and the status line says how many walls and sectors it
  changed.
- **Select walls**, **Select sectors** and **Select by texture** select
  every wall with a texture chosen on any part of a side, or every sector
  with it on its floor or ceiling, and say how many.

Both look at a wall's parts whether the map shows them or not, so a
texture left on a solid wall's upper part is replaced and found too.
(none) can't be replaced nor put in a texture's place, and selects
nothing: the editor says so and changes nothing.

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
its texture, U unpegs it, L (Shift+L) lines it up across the walls it
runs on to, R replaces it across the map, Ctrl+C and Ctrl+V copy and
paste a surface's texture, and Enter plays from the camera. Tab or
Escape goes back to the map.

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
`src/engines/strata/editor/editor_input.cpp` and its panel and popups in
`src/engines/strata/editor/editor_panel.cpp`); the operations on maps,
which the tests use too, in `src/engines/strata/editor/edit_ops.cpp` and,
for textures (lining up, replacing, finding and pasting the look),
`src/engines/strata/editor/texture_ops.cpp`, and the checks in
`src/engines/strata/editor/checks.cpp`.
`reluva-tool strata check` runs the checks on every map of a project,
exiting with 1 if a map doesn't read or has an error.

## Sources and checks

- **Where the facts come from:** Strata's own code; the editor is its
  own.
- **How it was checked:** `strata.unit.maps` draws, deletes and checks
  maps with the editor's operations, and lines up, replaces and pastes
  textures with them; `strata.unit.editor` pastes settings, lines up and
  replaces textures and selects by them with the keys and the panel;
  `strata.engine` draws a room in the editor with the mouse and saves
  it; `reluva-tool strata tour` pictures the editor in 2D and 3D
  ([TESTING.md](../TESTING.md#automated-checks)).
