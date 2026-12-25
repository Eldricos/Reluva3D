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
| Draw | D | Draws the brush where the mouse is dragged |
| Box | B | A rectangle of the brush, dragged corner to corner |
| Fill | F | Fills the tiles alike and touching the one clicked |
| Pick | P | Takes the tile clicked as the brush |
| Erase | E | As Draw, with no tile |

The right button erases with any tool. The palette on the right is the
tileset: a click takes a tile, a drag a rectangle of them as the brush,
which Draw, Box and Fill repeat. PgUp and PgDn scroll it.

The back plane can be edited with the front one dimmed over it. Grid (G)
shows the tiles' edges; + and - zoom from 1 to 4 times; the arrows, or the
middle button dragged, move the view.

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
| Open | The game's levels, to open, and New Level, New Map, Save As |
| Check | What's wrong with the level ([objects.md](objects.md#checking-a-level)) and the art |
| Help | The keys (F1) |

### Tiles

Right-clicked in the palette, a tile's settings show: solid from each
side, its slope, its kind (pole, hazard, ice), whether it's drawn in front,
and the tile it turns into and after how long ([tiles-ini.md](../formats/tiles-ini.md)).
Saving writes the game's tiles.ini; a game that hasn't its own
`tiles.png` gets the engine's written out first, so that the settings
have their pictures.

### Undo, saving and leaving

Ctrl+Z undoes and Ctrl+Y redoes, up to 64 steps; a drag is one step.
Ctrl+S, or Save, writes the level, game.ini if it changed and tiles.ini if
it did. Opening another level, leaving for the game or quitting with
changes not saved asks first: Save, Don't Save or Stay. A new level is 60
x 20 tiles of sky and ground with a start and an exit; a new map, 40 x 30
of grass edged with trees, with a start.

### Trying a level

F5, or Play, plays the level from its start (Shift+F5: from the mouse),
with game.ini's lives and shots, at the difficulty the Level panel says,
in the editor's window. Losing a life starts it again; Esc, or reaching
the exit or an entrance, goes back to editing where it was.

## In Reluva

`Editor` (`src/engines/platformer/editor/editor.cpp`, the screen in
`src/engines/platformer/editor/editor_draw.cpp`) edits a `Level` in memory
and writes it with `saveLevel`; trying a level runs the game's own `World`.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.editor` drives each tool and
  panel through the editor's own calls; the engine test clicks and types
  through it, saves and tries a level (`platformer.engine`).
