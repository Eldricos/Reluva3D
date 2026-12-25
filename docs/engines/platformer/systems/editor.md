# Platformer: the level editor

> **Status:** done · **Code:** `src/engines/platformer/editor/editor.cpp`, `src/engines/platformer/editor/editor_draw.cpp`, `src/engines/platformer/editor/edit_history.cpp`, `src/engines/platformer/editor/reach.cpp`, `src/engines/platformer/editor/text_edit.cpp`, `src/engines/platformer/editor/level_files.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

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
| Select | S | Marks a region, dragged corner to corner, to copy, cut, delete or move ([below](#selecting-copying-and-moving)) |

The right button erases with any tool but Select, where it drops the
region. A tool's button on the Objects layer, and S there, go to the front
plane. The palette on the right is the
tileset: a click takes a tile, a drag a rectangle of them as the brush,
which Draw, Box and Fill repeat (with Select, Pick or Erase, it goes back
to Draw). PgUp and PgDn scroll it, or the panel
shown, Open's or Check's.

The back plane can be edited with the front one dimmed over it. The
arrows (with Shift, further), the wheel (with Shift, across) or the
middle button dragged move the view. Esc puts down what's under way (the
ruler, a target being picked, the region or the objects chosen, a
panel), and with nothing left, asks to leave.

### Seeing the level

The toolbar's View opens a panel of what the view shows, each also a key:

| Row | Key | What |
|---|---|---|
| Zoom | + and -, or Ctrl and the wheel | 25%, 50%, 100%, 200% (the editor's start), 300% or 400%. Zoomed out, the tiles are drawn a pixel in two or four, the objects' names and the grid left out; a click or a drag still works the tile under the mouse |
| Grid | G | The tiles' edges, at 100% and over |
| Back Plane, Front Plane | Shift+1, Shift+2 | Each plane hidden or shown; the layer edited stays as it was |
| Objects | O | The objects, on the planes of tiles |
| Backdrop | K | The level's backdrop layers behind its tiles, as play draws them for a screen the size of the view, at the view's place ([lvl.md](../formats/lvl.md#backdrops)) |
| Minimap | N | The whole level, at most 150 x 110 pixels and 4 a tile, at the view's foot on the right, each tile its colour, the view a white frame. A click or a drag on it moves the view there, and edits nothing |
| Screen Frame | V | The game's screen, 320 x 200 in white and widescreen's 356 x 200 in blue, its middle at the mouse (or the view's, with the mouse elsewhere) |
| Reach | R | Where the player can get from the tile under the mouse ([below](#reach-and-the-ruler)) |
| Ruler | M | A drag measures in tiles ([below](#reach-and-the-ruler)) |

#### Reach and the ruler

Reach runs the game's own `World`, with game.ini's numbers for the
player, at Normal, from the tile under the mouse: the player put there
falls first, to stand, and then for two seconds each way (left and
right) jumps with the jump held, jumps with it tapped, and bounces high
on the pogo stick (yellow, green and pink dots at the middle of the
body, a tick apart). Each path has a box where it's highest and one
where it ends, red when it ends in a death (a hazard, or a fall off the
level). The level's objects are left out, so that a
path is the tiles alone: a spring, a platform or an enemy isn't in it.
The paths are worked out again once the mouse goes to another tile or
the level changes; on a map, or where the player put there never comes
to stand, there are none.

The ruler (M) measures: a drag from one tile to another draws a line
between their middles, and the status line says how far, "Ruler: 3
across, 4 up, 5.0 tiles straight". Ruling, a click edits nothing; the
right button takes the line away, and Esc or M puts the ruler away.

### Objects

On the Objects layer the panel lists the types a level (or a map) can
have, with their icons ([objects.md](objects.md)). One chosen, a click
places it; a click on an object selects it, a drag moves it, Shift and
a drag resizes an area, the right button or Delete removes it. The panel
then shows its properties, by kind: numbers and text typed ([typing](#typing)), choices
clicked through (the right button goes back), a level chosen from the
game's, and a target picked by clicking the object it's to work, which
is given a name if it hasn't one. A placed type that is named gets a
new name of its own. A level has one Player Start: placing another moves it.

An object's name changed (its Name row) is refused if another object in
the level has it; otherwise every target in the level that named it
names it anew, in the same step, and the status line says how many. On
a world map, the Exit Doors in other levels that arrive at an entrance
or a start by its name (Arrive At, with Leads To empty or this map)
are counted, and the editor asks whether to change them too (Change
Them or Leave Them); changed, those levels are written at once, and
undo takes back only the map's own change.

#### Typing

A number or a line of text is typed on the status line: the arrows,
Home and End move the cursor, Backspace and Delete take a character
before or after it, Enter takes it and Esc leaves it as it was. Text
longer than the line scrolls with the cursor, and a line break shows as
`~`.

A Sign's message is typed in a box over the level and the panel: 48
characters a line, scrolled to keep the cursor in sight. Enter starts a
new line; Ctrl+Enter takes the text; Esc leaves it. Up and Down move a
line, Home and End to its ends, Ctrl+Home and Ctrl+End to the text's.
Under it, the box shows the message as the game's message window does,
wrapped at 40 characters, page by page of 14 lines
([front-end.md](front-end.md#playing)). A text has up to 4096
characters; spaces at its ends are trimmed.

Shift and a click on an object adds it to those chosen, or takes it out
(Shift and a drag still sizes an area); Shift and a drag from where
there's no object draws a box, and adds every object whose tile, its top
left, is in it. With several chosen, each has a yellow frame and the
panel shows the properties they all take alike, but their names: a
value they share, or Mixed. Set there, a property is set on all of them
at once: Mixed, a click gives them the first choice, the right button
the last; a target picked links them all to it. Dragging one of them
moves them all, kept in the level together; clicking one without a drag
chooses it alone. Delete, or the panel's Delete, deletes them all; the
right button still deletes only the object under it.

### Selecting, copying and moving

Select (S) marks a region of the level: drag it from corner to corner,
on either plane. It holds both planes' tiles, whichever is being edited,
and the objects whose tile, their top left, is in it; it's shaded yellow
with a yellow edge, and its objects framed. With it:

| Keys | What |
|---|---|
| Ctrl+C | Copies it to the clipboard |
| Ctrl+X | Copies it, then clears it |
| Delete | Clears it: both planes' tiles emptied, its objects deleted |
| A drag inside it | Moves it: its tiles as a block, the empty ones too, over what's there, with its objects; where it was first marked is left empty, and each place it's moved on from gets back the tiles it lay over. It, and its objects, stay in the level |
| Ctrl+V | Pastes the clipboard ([pasting](#pasting)) |
| Esc, or the right button | Drops it |

On the Objects layer, Ctrl+C and Ctrl+X take the chosen objects alone,
without tiles. The panel's Region part shows the region's size, place
and objects, the clipboard's, and Copy, Cut, Paste and Delete.

#### Pasting

Ctrl+V pastes with the clipboard's top left at the tile under the mouse;
when the mouse isn't over the view of the level (as for the panel's
Paste), at the first whole tile at the view's top left. Tiles go over what's there, empty
ones too; objects are added. Each pasted object that had a name is given
a new one of this level's; a target among the pasted objects is changed
to the pasted copy, and one to an object that wasn't pasted is kept as it
was, and no copy is given that name, so that in another level the link
doesn't work a copy instead. Left out, and said on the status line, are what would be past the
level's edge (tiles, and any object not wholly inside), a second Player
Start, objects of a map in a level or of a level on a map, and objects
past the most a level holds. If nothing at all would go in, nothing is
pasted. What was pasted is then the region (a clipboard with tiles, with
Select on a plane) or the objects chosen (objects alone, on the Objects
layer), to be dragged into place: dragged, a pasted region gives the
tiles it was pasted over back, and takes only the pasted objects with
it, not those that were there before. Copied, cut or deleted, a region
pasted or moved takes the objects that go with it, as its panel counts
and frames them.

The clipboard is kept when another level is opened or made, so a room
can be carried from one level to another; it lasts until the editor is
left.

### Backdrop layers

The Level panel's Backdrop row is the picture of the layer it shows
([lvl.md](../formats/lvl.md#backdrops)): with none, choosing a picture
adds the first layer; None takes the layer shown away. With a layer,
the panel shows under Par which it is ("Layer 2 of 3", the farthest and
nearest said), a click or a right-click for the next or the one before,
and the buttons Add (a copy of it, in front of it, up to 8), Remove,
Farther and Nearer (moving it among the others), then its settings:
Across and Up and Down, its speeds in percent of the tiles', typed, 0 to
200; Anchored At, the level's top or foot; Moved Down, pixels from
there, typed; and Repeats, Both Ways, Across Only or No. Each change is
a step of its own to undo.

### The panels

| Button | Panel |
|---|---|
| Level | The level's file, name, kind, width and height (with buttons to add or take away rows and columns at each side), music, sky colour, backdrop, next level and whether it wins the game, a level's par in seconds, its backdrop layers ([below](#backdrop-layers)), and the difficulty to try it at |
| Game | Game.ini: title, author, first level, lives, extra life, drops for a life, shots, goal count and name, title and map music, whether the main menu has the editor, then a page of settings chosen by its Settings row: the player's numbers (Player); the conveyors', springs' and water's (Tiles), each shown with its unit, speeds in 16ths of a pixel a tick, the rest in ticks; each difficulty's extra lives and shots, enemy speed, shots to stun and dart interval (Easy, Normal, Hard); and the level's end's bonuses (Bonuses) ([game-ini.md](../formats/game-ini.md)) |
| Open | The game's levels, to open (Ctrl+O), and New Level, New Map, Save As; Rename, Duplicate and Delete for the level right-clicked, or the one open ([below](#renaming-duplicating-and-deleting-levels)) |
| Check | What's wrong with the game: each level, the level open as it is, game.ini as it is, the art and sounds, and the files whose names the game can't use ([objects.md](objects.md#checking-a-game)) |
| Help | The keys (F1) |
| Art | The game's sprite frames, its sounds and its music ([below](#the-art-panel)) |

The music, backdrop and level pickers, in the panels and an object's
properties, offer only files named as the game takes them (and None
first for an object's level that can be left unset: an Exit Door's Leads
To, a Gate's Opened By)
([lvl.md](../formats/lvl.md#overview)). Open lists a level named otherwise as
(bad name), and says why when it's clicked; Check names each such file in
`levels/`, `music/` and the game's own folder.

Check lists the open level's problems first, then the game's own, then
each other level's, after its file's name; Check Again looks again. The
wheel over the panel scrolls it a problem at a time, and PgUp and PgDn a
panel's worth, as they do Open's list; its foot says which are shown, of
how many. A problem in another level, or about an object, is a button:
clicked, it opens its level (asking first about changes not saved, as
Open does), puts the object in the middle of the view, chosen on the
Objects layer, and says the problem on the status line. The panel stays
open for the next; closing it shows the object's properties.

#### Renaming, duplicating and deleting levels

In the Open panel, a level right-clicked is the one its Rename,
Duplicate and Delete are for, said in yellow; at first it's the level
open. Each asks first, and the level open with changes not saved, or
game.ini or the tiles' settings changed, asks to save them first (Save
or Stay), as none of these can be undone.

- **Rename** takes a new name, typed (`.lvl` added), not one a level
  has, and asks again, saying how many places name the level. Renamed,
  every name of it in the game follows: game.ini's first level, each
  level's next level, entrances' and gates' levels, a gate's Also Needs,
  and an Exit Door's Leads To; and in each saved game, its level, map,
  the levels done and the items taken. Each level changed is written,
  and the level open is opened again, under its new name if it was the
  one.
- **Duplicate** copies the file, as saved, under a new name typed; the
  copy isn't named anywhere.
- **Delete** lists up to six of the places that name the level (and
  how many more), and asks to delete it for good. Game.ini's first
  level can't be deleted. What named it is left as it was, for Check to
  find. The level open deleted, the first level is opened.

### The Art panel

The Art panel has three pages, chosen by its Show row:

- **Sprite Frames**: each frame the engine draws and each the game's
  sprites.ini names, an animation's frames (named alike, numbered from
  0) together. The one clicked is shown at twice its size where it
  fits, an animation moving through its frames six times a second,
  with its handle as a red cross, its size and whose it is: the game's
  own, the engine's, or the game's and never drawn
  ([sprites-ini.md](../formats/sprites-ini.md)).
- **Sounds**: each of the engine's sounds, the game's own or the
  engine's; a click plays it.
- **Music**: the files in `music/`; a click plays one, again stops it.
  The music stops when the panel closes.

### Tiles

Right-clicked in the palette, a tile's settings show: solid from each
side, its slope, its kind (pole, hazard, ice, conveyor left or right, spring, water, breakable), whether it's drawn in front,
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

Ctrl+Z undoes and Ctrl+Y (or Ctrl+Shift+Z) redoes. A step is a click, a
key, a value set in a panel, or a drag, however much it changes: each
cut, paste, delete, move, fill, resize or property set on several
objects is one. A tile's settings (Solid, Slope, Kind, In Front, Turns
Into, After Ticks) and each of the Game panel's values are steps too, so
Ctrl+Z after one takes it back, not the change to the level before it.
Undone or redone, the region and the objects chosen are dropped.
Undone or redone in a drag, the rest of the drag is a step of its own, and
what's being dragged is let go; a cut, paste or delete in a drag is a step
of its own too.

A step keeps only what it changed, as it was and as it became:

| What changed | What the step keeps |
|---|---|
| Tiles | Each plane's runs of tiles, read along each row and on into the next, that were all one tile and became all one tile: a fill or a box with a brush of one tile is a run a row, or one for a plane filled from edge to edge |
| Tiles, many unlike their neighbours, or the level's size | Both planes in full, before and after, when that takes less room than the runs, and always for a resize |
| Objects | Those from the first that changed to the last, before and after; none when none changed |
| The level's settings | Its name, kind, size, music, sky, backdrop layers, next level, Wins Game, par and the keys it doesn't know, before and after |
| A tile's settings | That tile's, before and after |
| game.ini | Its values, before and after |

The history keeps up to 1000 steps and 32 MiB, counting the steps' tiles,
objects and text; past either, the oldest steps go, and the newest is
always kept. A step's own record is about 1.5 KiB, so a fill of a whole
1024 x 1024 plane keeps under 2 KiB, where the plane is 2 MiB; a resize of
that level keeps its planes in full, 4 MiB each way. The history is the
open level's: opening or making a level starts it afresh, and changes to
game.ini and the tiles' settings not yet saved stay, to be saved with
the next level saved.

Undone or redone, the level, the tiles' settings and game.ini are each
marked as changed, to be saved, unless the step brings it back to where
it was last saved (or opened), with no step between that changed it.
Ctrl+S, or Save, writes the level, game.ini if it changed and tiles.ini
if it did. The keys and sections of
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
in the editor's window, in the launcher's Screen Shape: twice the size
each way at 320 x 200, and as wide as the window, black above and below,
for widescreen ([front-end.md](front-end.md#screen-shape)). Losing a life puts the player back where they
started, or at the last checkpoint touched, the level as it is then, and
a moment out of reach ([physics.md](physics.md#hazards)); the lives
aren't counted. Esc, or reaching the exit, goes back to editing where it
was; on a map, an entrance says which level it would go into, and the
map goes on.

## In Reluva

`Editor` (`src/engines/platformer/editor/editor.cpp`, the screen in
`src/engines/platformer/editor/editor_draw.cpp`) edits a `Level` in memory
and writes it with `saveLevel`; trying a level runs the game's own `World`.
`reachPaths` (`src/engines/platformer/editor/reach.cpp`) runs a copy of
the `World` for each path; `TextEdit` (`text_edit.cpp`) is the text
being typed with its cursor; `level_files.cpp` finds and changes the
names of a level in levels, game.ini and saved games.
`EditHistory` (`src/engines/platformer/editor/edit_history.cpp`) is undo
and redo. The editor tells it before each change; it keeps a copy of the
level, the tiles' settings and game.ini as the last step left them, and
when the change is taken (at the next change, undo, redo or save, or at
the end of the frame once no button is held on the level) compares them
to make the step. A change made without telling it is still found, in
the next step.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.editor` drives each tool and
  panel through the editor's own calls, a tile's new kinds, the par and
  the Game panel's pages among them; `platformer.unit.levelfiles`
  renames, duplicates and deletes levels and renames objects, through
  the calls and the Open panel; `platformer.unit.editortools` the zoom,
  the planes hidden, the backdrop, the minimap, the screen frame, Reach
  (its heights the physics tests' jumps), the ruler, typing in the box
  and on the status line, and the Art panel; the engine test clicks and
  types through it, saves and tries a level (`platformer.engine`).
