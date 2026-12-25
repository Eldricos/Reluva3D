# Platformer: the level editor

> **Status:** done · **Code:** `src/engines/platformer/editor/editor.cpp`, `src/engines/platformer/editor/editor_draw.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The editor makes and changes a game's levels and world maps, its
game.ini and what its tiles do, and tries any level at once. It opens
from the main menu's Level Editor, or from the launcher with the game's
option Start In: Level Editor, in a 640 x 400 window: a toolbar along the
top, the level on the left, a panel on the right, and a status line.

## How it works

### Layers and tools

The toolbar's Back, Front and Objects (Tab, or 1, 2, 3) choose what is
edited. On a plane of tiles:

| Tool | Key | What |
|---|---|---|
| Draw | D | Draws the brush on every tile the mouse is dragged over, however quickly |
| Box | B | A rectangle of the brush, dragged corner to corner |
| Fill | F | Fills the tiles alike and touching the one clicked |
| Pick | P | Takes the tile clicked, or the tiles of a rectangle dragged over, as the brush |
| Erase | E | As Draw, with no tile |

The right button erases with any tool. The palette on the right is the
tileset: a click takes a tile, a drag a rectangle of them as the brush,
which Draw, Box and Fill repeat. PgUp and PgDn scroll it.

The back plane can be edited with the front one dimmed over it. Grid (G)
shows the tiles' edges, zoomed in; O hides or shows the objects on the
planes of tiles; + and -, or Ctrl and the wheel, zoom from 1 to 4 times;
the arrows (with Shift, further), the wheel (with Shift, across) or the
middle button dragged move the view. Esc puts down what's under way (a
target being picked, an object chosen, a panel), and with nothing left,
asks to leave.

### Objects

On the Objects layer the panel lists the types a level (or a map) can
have, with their icons ([objects.md](objects.md)). One chosen, a click
places it; a click on an object selects it, a drag moves it, Shift and
a drag resizes an area, the right button or Delete removes it. The panel
then shows its properties, by kind: numbers and text typed, choices
clicked through (the right button goes back), a level chosen from the
game's, and a target picked by clicking the object it's to work, which
is given a name if it hasn't one. A placed type that is named gets a
new name of its own. A level has one Player Start: placing another moves it.

### The panels

| Button | Panel |
|---|---|
| Level | The level's file, name, kind, width and height (with buttons to add or take away rows and columns at each side), music, sky colour, backdrop, next level and whether it wins the game, and the difficulty to try it at |
| Game | Game.ini: title, author, first level, lives, extra life, drops for a life, shots, goal count and name, title and map music, whether the main menu has the editor, and the player's numbers ([game-ini.md](../formats/game-ini.md)) |
| Open | The game's levels, to open (Ctrl+O), and New Level, New Map, Save As |
| Check | What's wrong with the level ([objects.md](objects.md#checking-a-level)) and the art, and the files whose names the game can't use |
| Help | The keys (F1) |

The music, backdrop and level pickers, in the panels and an object's
properties, offer only files named as the game takes them
([lvl.md](../formats/lvl.md#overview)). Open lists a level named otherwise as
(bad name), and says why when it's clicked; Check names each such file in
`levels/`, `music/` and the game's own folder.

### Tiles

Right-clicked in the palette, a tile's settings show: solid from each
side, its slope, its kind (pole, hazard, ice), whether it's drawn in front,
and the tile it turns into and after how long ([tiles-ini.md](../formats/tiles-ini.md)).
Turns Into gives a tile with no time 10 ticks; After Ticks takes 1 to 6000
(60 a second), once Turns Into is set, and emptying Turns Into takes the
time away too. Saving writes the game's tiles.ini; a game that hasn't its
own `tiles.png` gets the engine's written out first, so that the settings
have their pictures. The editor then reads the files back as the game
will; if they don't read back as set, the status line says why, and the
settings stay to be saved again. A picture made smaller by another
program keeps the settings of the tiles it still has. A game whose
`tiles.png` or `tiles.ini` the editor couldn't read when it opened the
game, or last read them back, has settings in its files that aren't in
the editor: saving asks before writing over them (Save Over or Don't
Save), and the level is saved either way.

### Undo, saving and leaving

Ctrl+Z undoes and Ctrl+Y (or Ctrl+Shift+Z) redoes, up to 64 steps; a
drag is one step.
Undone or redone in a drag, the rest of the drag is a step of its own, and
an object being dragged is let go. Ctrl+S, or Save, writes the level,
game.ini if it changed and tiles.ini if it did. The keys and sections of
the level and game.ini that the engine doesn't know are written back as
they were; their comments are not
([lvl.md](../formats/lvl.md#other-sections)). Opening another level,
leaving for the game or quitting with changes not saved asks first: Save,
Don't Save or Stay. A new level is 60
x 20 tiles of sky and ground with a start and an exit; a new map, 40 x 30
of grass edged with trees, with a start.

### Trying a level

F5, or Play, plays the level from its start (Shift+F5: from the mouse),
with game.ini's lives and shots, at the difficulty the Level panel says,
in the editor's window. Losing a life puts the player back where they
started, or at the last checkpoint touched, the level as it is then, and
a moment out of reach ([physics.md](physics.md#hazards)); the lives
aren't counted. Esc, or reaching the exit, goes back to editing where it
was; on a map, an entrance says which level it would go into, and the
map goes on.

## In Reluva

`Editor` (`src/engines/platformer/editor/editor.cpp`, the screen in
`src/engines/platformer/editor/editor_draw.cpp`) edits a `Level` in memory
and writes it with `saveLevel`; trying a level runs the game's own `World`.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.editor` drives each tool and
  panel through the editor's own calls; the engine test clicks and types
  through it, saves and tries a level (`platformer.engine`).
