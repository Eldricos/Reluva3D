# Platformer: the level editor

> **Status:** done · **Code:** `src/engines/platformer/editor/editor.cpp`, `src/engines/platformer/editor/editor_draw.cpp`, `src/engines/platformer/editor/edit_history.cpp`, `src/engines/platformer/editor/reach.cpp`, `src/engines/platformer/editor/text_edit.cpp`, `src/engines/platformer/editor/level_files.cpp`, `src/engines/platformer/editor/autotile.cpp`, `src/engines/platformer/editor/pixel_edit.cpp`, `src/engines/platformer/editor/editor_pixels.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The editor makes and changes a game's levels and world maps, its
game.ini, what its tiles do and the groups they're painted in, the
pictures of its tiles and sprite frames, and tries any level at once. It opens
from the main menu's Level Editor, or from the launcher with the game's
option Start In: Level Editor (neither, for a game whose game.ini says
`editor=0`: the launcher offers no Start In, and one chosen before starts
the game at its title), in a 640 x 400 window: a toolbar along the
top, the level on the left, a panel on the right, and a status line.

A Reluva built with `-DRELUVA_PLATFORMER_EDITOR=OFF` has no editor at
all, for a game released with it: none of `editor/` is compiled, and no
game has a Level Editor or a Start In, as with `editor=0` for every game
([making-a-game.md](making-a-game.md#releasing-a-game)). Demos are
recorded only in the editor's try (F9), so such a build records none;
a game's own still play on its title screen.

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
to Draw). The brush can be a tile group instead, whose tiles are picked
by their neighbours ([below](#tile-groups)). PgUp and PgDn scroll it, or
the panel shown, Open's, Check's, Art's or Groups'.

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
| Backdrop | K | The level's backdrop layers behind its tiles, where play has them for the game's screen in the view's middle ([below](#the-backdrop)) |
| Minimap | N | The whole level, at most 150 x 110 pixels and 4 a tile, at the view's foot on the right, each tile its colour, the view a white frame. A click or a drag on it moves the view there, and edits nothing |
| Screen Frame | V | The game's screen, 320 x 200 in white and widescreen's 356 x 200 in blue, its middle at the mouse (or the view's, with the mouse elsewhere) |
| Reach | R | Where the player can get from the tile under the mouse ([below](#reach-and-the-ruler)) |
| Ruler | M | A drag measures in tiles ([below](#reach-and-the-ruler)) |
| Weather, Dark | W | The level's weather and darkness as play draws them, at the view's zoom: the weather at the editor's tick, over or behind the tiles as the level has it, and the dark lit by the player as they stand at the start, the `light` objects on at first, the moving platforms' Lamps where they start and the tiles that light ([lvl.md](../formats/lvl.md#effects)); the dark is shown whether or not a Darkness starts off, so that it can be seen. Off at first, so that the tiles are seen as they are |

#### The backdrop

The backdrop is drawn by the game's own code (`drawBackdrops`) for the
camera play would have with the game's screen, 320 x 200 or, for the
launcher's widescreen Screen Shape, 356 x 200, in the middle of the
view, kept in the level as play keeps its camera (a level smaller than
the screen in its middle). Each layer is then carried on from that
screen over the rest of the view, repeated or not as it says, at any
zoom. In the middle of the view, what's behind the level is what play
shows there, pixel for pixel, layers anchored to the foot and moving
at other speeds included; scrolling the view moves each layer against
the tiles as play's camera does. Away from the middle the layers are
where they'd be on that same screen, not where play has them for a
screen there: a layer slower or faster than the tiles comes out
further from play's the further from the middle. The Screen Frame (V),
with the mouse off the map, frames the view's middle: that screen,
but near the level's edges, where the screen is kept inside the level.

#### Reach and the ruler

Reach runs the game's own `World`, with game.ini's numbers for the
player, at Normal, from the tile under the mouse: the player put there
falls first, to stand, and then for two seconds each way (left and
right) jumps with the jump held, jumps with it tapped, and bounces high
on the pogo stick (yellow, green and pink dots at the middle of the
body, a tick apart). Each path has a box where it's highest and one
where it ends, red when it ends in a death (a hazard tile, an enemy, a
dart, a zapper's beam, or a fall off the level). Springs, water, ice
and conveyors are tiles, and act as in play. The level's objects play
along, by the game's own code, from where the level places them as at
its start, and from the moment the player is put down: a platform the
path lands on carries it (the editor still draws the platform where it
starts), a falling platform sinks, an enemy touched ends the path where
it would harm, one with Stomp on bounces the pogo stick off its top,
bridges and doors are as the level begins, and a plate stood on works
its target. The random numbers are the level's own, as play's, so the
same tile gives the same paths each time. What isn't there is what
happened before: in play the enemies and platforms will have moved by
the time the player gets to that tile, so a path is what happens if
the level had just begun with the player there, as Shift+F5 starts it
at Normal.

Each tile's paths are at most 1,920 ticks of the world (a fall of up
to 1,200 to stand, then six paths of 120), each as long as the game's
tick for the level's objects: for the sample's levels, with 30 to 40
objects, under a millisecond in a release build, and about 17 ms for a
level of 2,000 enemies. The paths are worked out again once the mouse
goes to another tile or the level changes; on a map, or where the
player put there never comes to stand or dies before standing, there
are none.

The ruler (M) measures: a drag from one tile to another draws a line
between their middles, and the status line says how far, "Ruler: 3
across, 4 up, 5.0 tiles straight". Ruling, a click edits nothing; the
right button takes the line away, and Esc or M puts the ruler away.

### Objects

On the Objects layer the panel lists the types a level (or a map) can
have, with their icons ([objects.md](objects.md)). One chosen, a click
places it; a click on an object selects it, a drag moves it, Shift and
a drag resizes an area, the right button or Delete removes it. The panel
then shows its properties, by kind, but those that do nothing where it is (a teleporter's Worked By on a map): numbers and text typed ([typing](#typing)), choices
clicked through (the right button goes back), a level chosen from the
game's, and a target picked by clicking the object it's to work, which
is given a name if it hasn't one. A placed type that is named gets a
new name of its own. A level has one Player Start: placing another moves it.

A Power-Up shows the item of the ability its Gives row chooses (Swim,
Pogo, Shoot); its Message is typed in the box, as a sign's. A
Teleporter, in a level or a map, has its Target picked as any link is,
by clicking the teleporter it goes to, and in a level its Worked By, Up
or Touch; chosen, a line joins it to its target, as a switch's to what it works.
A Gate's Ability row chooses the ability it needs, or None.
An item's Collection is picked as a target is, by clicking the
Collection (in the Mechanisms) that counts it; an Exit Door with Hidden
set is drawn dimmed, with a "?" on it, as play hides it till it's shown
([objects.md](objects.md#secrets-made-of-parts)).

On a map, a Wanderer shows the beast that sends the player back,
or with its Plays Level set, the knight who plays it; its Moving and
Speed say its way, and Platform Arrows (Pl), which a map lists as well,
turn it, so that its path is laid out as a platform's is. A Blocker
has a Gate's rows, Leaves After for Opened By, and its Message typed in
the box. In a level, a Darkness, in the Effects with the Light,
is the level's dark for a switch to target, and a Light given a Name
and At First can be switched as well; a Moving Platform's Lamp is how
far the light it carries reaches. Tried on a map, a wanderer that plays
a level says which, as an entrance does, and leaves the player there out
of its reach a moment.

An object's name changed (its Name row) is refused if another object in
the level has it; otherwise every target in the level that named it
names it anew, in the same step, and the status line says how many. On
a world map, the Exit Doors in other levels that arrive at an entrance
or a start by its name (Arrive At, with Leads To empty or this map)
are counted, and the editor asks whether to change them too (Change
Them or Leave Them); changed, those levels are written at once, and
undo takes back only the map's own change.

The game's own enemy types ([objects.md](objects.md#a-games-own-enemies))
are listed after the Enemies, each by its icon with a small yellow mark
in its corner; one placed is an `enemy` object of that type, its
properties headed by the type's name. Its Type row clicks through the
game's types; its Shots, Points, Pogo Stuns and Health Bar show the
type's value, in grey, until set, and set back to it by clearing.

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

The box and the Texts panel ([below](#the-games-texts)) are typed alike:

- A line is broken after the last space that fits, a space just past its
  end hanging on it; a word longer than a line is broken where it fills
  it. A UTF-8 character of several bytes is one column, and is moved
  over, selected and deleted whole.
- Shift with the arrows, Home, End, PgUp, PgDn, Ctrl+Home or Ctrl+End
  selects as it moves; so does a drag in the lines, or Shift and a click,
  and a double click selects the word of the character under the mouse
  (its letters, digits and `_`, or a run of spaces, or one of the rest). Ctrl+A selects the whole text. What's
  selected is drawn on blue, a line break in it as a column past its
  line's end (a space hanging past a full line, with it, too). A move without Shift drops the selection, Left and Right to
  its ends.
- What's typed takes the selection's place; Backspace and Delete take it
  away.
- Ctrl+C copies the selection, Ctrl+X cuts it and Ctrl+V pastes, on the
  system's clipboard, so that text goes to and from other programs; the
  editor keeps what was copied too, for a system without one. Pasted,
  `\r\n` and `\r` are line breaks, a tab is a space, a line break is a
  space in a text of one line, a whole UTF-8 character of several bytes is
  kept and bytes that aren't one are left out.
- Ctrl+F looks for text, typed on the status line (what's selected,
  first): Enter or F3 finds the next, Shift with either the one before,
  letters in either case, going round from the other end with the status
  line saying so; Esc puts it away. F3 and Shift+F3 go on finding it in the
  text.

These keys are the text's while it's typed, the level's Ctrl+C, Ctrl+X and
Ctrl+V among them; a field of one line on the status line has all but
finding.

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
and objects, the clipboard's, Copy, Cut, Paste and Delete, and Save as
Stamp and Stamps ([stamps](#stamps)).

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

#### Stamps

A stamp is what the clipboard holds, kept for good in the game's
`stamps/` folder as `<name>.txt` ([stamp.md](../formats/stamp.md)), so
that any level can paste it, in this session or a later one.

| Keys, or the button | What |
|---|---|
| Ctrl+Shift+C, or Save as Stamp (the Region part, the Stamps panel) or Stamp (objects chosen) | Saves the region, or the objects chosen, as Ctrl+C would take them, under a name typed; with nothing chosen, the clipboard. It leaves the clipboard as it was. A name a stamp has already, in any case, asks before saving over it, under the name it has |
| Ctrl+Shift+V, or Stamps (the Region part) | Shows the Stamps panel, and again puts it away |

The Stamps panel lists the stamps by name, each with its size ("8 x
9"), the objects of one of objects alone, or "(can't be used)". A click
on one puts it on the clipboard, in place of what was there, for Ctrl+V
to paste as it pastes anything ([pasting](#pasting)): its objects named
afresh, the links among them following the copies, each paste one step
to undo. For the one last chosen, Paste puts it on the clipboard and
pastes it at the view's top left; Rename takes a new name, refusing one
another stamp has or a stamp can't have; Delete asks first, and can't
be undone. Saving, renaming and deleting are of the files, not steps to
undo. A stamp with a tile the game's `tiles.png` hasn't isn't taken,
and the status line says which line; Check names it, and the other
stamps that would go wrong
([objects.md](objects.md#checking-a-game)).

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
| Level | The level's file, name, kind, width and height (with buttons to add or take away rows and columns at each side), music, sky colour, backdrop, next level and whether it wins the game, a level's par in seconds, its backdrop layers ([below](#backdrop-layers)); its Weather (None, Rain, Snow, Leaves, Dust), with its Density and whether it's Drawn behind the tiles or over all, and how Dark it is, with the player's Light ([lvl.md](../formats/lvl.md#effects)); and the difficulty to try it at (Try At), and, in a game with abilities to find, which it's tried with (Try Abilities, [below](#trying-a-level)) |
| Game | Game.ini: title, author, first level, lives, extra life, drops for a life, shots, goal count and name, title and map music, whether the main menu has the editor, then a page of settings chosen by its Settings row: the player's numbers (Player); the conveyors', springs' and water's (Tiles), with whether springs throw enemies and water slows them (Enemy Spring, Enemy Water: `enemy_springs`, `enemy_water`), the ladders' speed (Ladder Speed, `ladder`) and whether the player clings to walls (Wall Cling, `wall_cling`; on, with its Cling Slide and Wall Kick), each shown with its unit, speeds in 16ths of a pixel a tick, the rest in ticks; each difficulty's extra lives and shots, enemy speed, shots to stun and dart interval (Easy, Normal, Hard); the level's end's bonuses (Bonuses); and the seconds on the title screen before a demo, Demo After, whether the players' cheats work, Cheats Allowed (`cheats`, [front-end.md](front-end.md#cheats)), and the sound effects played at first, Sound Effects: Sound Card, PC Speaker, Sound Card Only or PC Speaker Only (`sound_effects`, [sound.md](sound.md#the-pc-speaker)) (Title); and how the view follows the player, `[view]`'s numbers each with its unit (Camera, a page back from Player) ([game-ini.md](../formats/game-ini.md)); and the game's own enemy types (Enemies, [below](#the-games-own-enemy-types)); and the abilities a new game starts with (Abilities: Swim, Pogo Stick and Shoot, each From the Start or Found, game.ini's `abilities`, [objects.md](objects.md#abilities)); and the episodes (Episodes, [below](#episodes)); and health, the game's weapons and its boosts (Health, Weapons and Boosts, [below](#the-games-own-weapons)); and the items to carry (Items, [below](#the-games-own-items)); and the objects beyond every game's (Objects, the last: Item Boxes, Devices and Bonus Letters, then Trigger Areas, Spawners, Screen Shakes, Rising Liquids, Crushers and Auto-Scrolls, then Crates and Ropes, each Yes or No, game.ini's `objects`, with Crate Push and Rope Swing (`push`, `rope_pump`) for a game with them, [below](#boxes-devices-and-letters)); at its foot, Story, Ending, Readme (T) opens the game's texts ([below](#the-games-texts)) |
| Open | The game's levels, to open (Ctrl+O), in a game of episodes the episode's, with an Episode row to switch to another ([below](#episodes)), and New Level, New Map, Save As; Rename, Duplicate and Delete for the level right-clicked, or the one open ([below](#renaming-duplicating-and-deleting-levels)) |
| Check | What's wrong with the game: each level, the level open as it is, game.ini as it is, the art and sounds, the files whose names the game can't use, and the stamps ([objects.md](objects.md#checking-a-game)) |
| Help | The keys (F1) |
| Art | The game's sprite frames, its sounds and its music ([below](#the-art-panel)) |
| Stamps (in the Region part, or Ctrl+Shift+V) | The game's stamps, to put on the clipboard, paste, save, rename and delete ([above](#stamps)) |

The music, backdrop and level pickers, in the panels and an object's
properties, offer only files named as the game takes them (and None
first for an object's level that can be left unset: an Exit Door's Leads
To, a Gate's Opened By)
([lvl.md](../formats/lvl.md#overview)). Open lists a level named otherwise as
(bad name), and says why when it's clicked; Check names each such file in
`levels/`, `music/` and the game's own folder.

Check lists the open level's problems first, then the game's own, then
each other level's, after its file's name; Check Again looks again. In
a game of episodes it checks every episode's levels with that episode's
settings: the episode open first, then the others', each problem after
its episode's id ("episode peaks, cliffs.lvl: It has no Exit Door"); one
every episode would have, of the game's own files, is said once, with no
episode. The
wheel over the panel scrolls it a problem at a time, and PgUp and PgDn a
panel's worth, as they do Open's list; its foot says which are shown, of
how many. A problem in another level, or about an object, is a button:
clicked, it opens its level (asking first about changes not saved, as
Open does), puts the object in the middle of the view, chosen on the
Objects layer, and says the problem on the status line. The panel stays
open for the next; closing it shows the object's properties.

#### Episodes

In a game of episodes ([game-ini.md](../formats/game-ini.md#episodes))
the editor works on one at a time: its folder's levels are those Open
lists, New Level and New Map make, and Play tries, with the episode's
lives, shots and abilities. It opens on the first, and the Open panel's
Episode row, or the Game panel's Episodes page, switches to another
(asking first about changes not saved), opening its first level. A
problem Check lists in another episode's level switches to it when
clicked.

The Episodes page has the episode's own settings: Title, Blurb,
Picture (the game's PNGs), First Level (of its folder), Needs (another
episode), Story and Ending (the game's text files), Lives, Shots, Goal
Count, Goal Name and Map Music, each shown as `[game]`'s when it has none
of its own; Id and its folder can't be changed here. New Episode asks
for an id and makes it, with a folder in `levels/` named by it and a
first level there (where another episode's `levels` has the id's name,
in any case, which the game would find as the same folder, the folder
is the id and the first number free, `peaks-2`, and the status line
says why; a folder of that name that's no episode's, there already, is
used with the levels in it, and the status line says so); in a game of one episode it first makes that game's
levels `episode1`, "Episode 1", in `levels/` itself, so nothing moves.
Delete takes the episode out of game.ini, after asking, and leaves its
levels where they are; the first taken out keeps, by its id, the saved
games and tables it had for being first ([sav.md](../formats/sav.md#episodes)). Both save game.ini at once, so ask first to save
any changes. Its abilities are game.ini's only, not on the page.

A level renamed in an episode's folder changes the names in that
folder's levels, the starts of the episodes there, and the saved games
of those episodes. A demo recorded in a game of episodes is
`demos/<episode>-<level>.txt`, saying its episode
([demo.md](../formats/demo.md)).

#### Renaming, duplicating and deleting levels

In the Open panel, a level right-clicked is the one its Rename,
Duplicate and Delete are for, said in yellow; at first it's the level
open. Each asks first, and the level open with changes not saved, or
game.ini or the tiles' settings changed, asks to save them first (Save
or Stay), as none of these can be undone.

- **Rename** takes a new name, typed (`.lvl` added), not one a level
  has, and asks again, saying how many places name the level. Renamed,
  every name of it in the game follows: game.ini's first level, each
  level's next level, entrances', gates', wanderers' and blockers'
  levels, a gate's or blocker's Also Needs, and an Exit Door's Leads To; and in each saved game, its level, map,
  the levels done and the items taken. Each level changed is written,
  and the level open is opened again, under its new name if it was the
  one.
- **Duplicate** copies the file, as saved, under a new name typed; the
  copy isn't named anywhere.
- **Delete** lists up to six of the places that name the level (and
  how many more), and asks to delete it for good. Game.ini's first
  level can't be deleted, nor the first level of any episode whose
  levels are in the folder, its `start` or `[game]`'s, the episode
  named. What named it is left as it was, for Check to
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
  engine's; a click plays it. In a game whose Sound Effects are the PC
  speaker's at first, these are the speaker's, the game's own from its
  `speaker.txt`, one at a time as the game plays them
  ([sound.md](sound.md#the-pc-speaker)).
- **Music**: the files in `music/` of every kind the game plays (MIDI,
  tracker modules, recordings: [sound.md](sound.md#music)); a click plays
  one, again stops it. The music stops when the panel closes. The Level
  and Game panels' music rows offer the same files.

### Tiles

Right-clicked in the palette, a tile's settings show: solid from each
side, its slope, its kind (pole, hazard, ice, conveyor left or right, spring, water, breakable), whether it's drawn in front,
and the tile it turns into and after how long ([tiles-ini.md](../formats/tiles-ini.md));
under the Groups and Draw Pixels buttons, how far it lights a dark level (Light, 0 to 256 pixels).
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

### Tile groups

A tile group is tiles that go together, such as a ground's grassy top,
its two ends and the dirt inside, and rules for which goes where by the
neighbours ([tiles-ini.md](../formats/tiles-ini.md#groups)). The tile
panel's Group Brush row (left-click for the next group, right-click for
the one before, each way round to Off), the Groups panel's Paint, or A
for the group the Groups panel shows, makes a group the brush; choosing
tiles in the palette, or with Pick, makes the brush tiles again. The
group's tiles are framed in the palette.

With a group as the brush, Draw puts down a tile of the group at each
place the mouse goes over, and then gives it and each of the eight
places round it that's a piece of a group the tile its group's first
fitting rule picks, by which of their neighbours are the group's (its
pieces, and the tiles it joins) and what its letters ask of them: a
tile, another group's, solid or empty
([tiles-ini.md](../formats/tiles-ini.md#groups)). Box and Fill put down the group across
the box or the tiles filled, and pick them and those round them so. A
place that's already a piece of the group keeps its place in it, picked
again. Erasing, with the right button, the Erase tool, or a box or fill
of the right button, takes the tiles away and picks those round them
again, so that a ground's new edge gets its edge tiles. A place no rule
fits keeps the tile it has. A rule's tiles are picked among by the
place, the same each time, as the sample's levels pick the dirt with
stones. A stroke of the mouse is one step to undo, however many tiles
it put down and picked.

The engine's own tiles have groups for its grounds (Grass, Cave Floor,
Base Floor, Moon), its pole and its lava and water, by the same rules
the sample game's levels are made by ([art.md](art.md#the-tiles)): a
ground's top where nothing of it, or of another ground, is above, its
ends where nothing is beside; a pole's top and base; lava's and water's
surface; and under a pole's foot, a ground's inside, its letter P
asking for the Pole group above. Painted with them, a level's ground
comes out as the sample's does, a pole put up on grass turning the
grass under it to dirt and taken away turning it back.

The Groups button, in the tile panel, opens the Groups panel: Group
chooses the group shown (left-click next, right-click before); New
makes one, its name typed (1 to 32 characters, without `[` or `]`, not
another's), with one rule giving the tile shown everywhere; Rename,
Delete (asking first; the level's tiles stay as they are) and Paint.
Joins takes the tiles, by number, that count as the group's beside it
without being its own; Level's Edge says whether past the level's edge
is the group's (so ground going on past the edge has no end there) or
open. Letters takes the group's letters typed, `;` between, each as
tiles.ini has them: `P=group Pole; S=solid; T=tile 13 14; E=empty`; a
letter twice, a condition that isn't one, or a `tile` of none the
picture has is refused, and a letter
taken away leaves the rules' neighbours that asked it either way. Below,
the group's rules, first to last, each its neighbours in small (a letter
in light blue, its not in purple) and its tiles: a click chooses one.
The rule chosen shows its neighbours as a 3 x 3 grid round its first
tile: each a click turns from either (`?`) to the group's (`G`) to not
(`x`), then to each of the group's letters (`A`) and its not (`!A`) in
turn, a right-click back. Add puts a new rule after it, giving the tile shown; Delete, Up
and Down; Tiles takes its tiles typed, by number, picked among by the
place (one listed twice comes twice as often); Brush's Tiles gives it the
tiles of the brush, a drag across the palette for several. Each change
to a group is a step of the tiles' settings, to undo and to save with
tiles.ini. The group brush stays the group it was, by its name, across
an undo or a redo that adds or takes away another; one that takes it
away makes the brush tiles again.

### The Pixels panel

Draw Pixels, in the tile panel, or I, draws the tile shown; in the Art
panel, its Draw Pixels or I draws the frame shown. The Pixels panel puts
the picture over the level, as big as fits, at most 16 times (a tile is
16 times, 256 pixels square; a frame of 32 x 32, 9 times), with a grid
between its pixels, stronger every eighth, and clear pixels as a grey
checkerboard. Beside it, a tile is shown nine times over at twice its
size, to see how it joins its copies, and as it is; a frame is shown at
twice its size where it fits, standing on its handle, with its
animation's frames in turn, six a second.

On the right: the tile or frame, `[` and `]` (or the row, left and
right) going to the one before or after, round all the tiles but 0 or all
the frames either art has; the tools, Pencil (D), Fill (F), Pick (P) and,
for a frame, Handle (H), then Line (L), Box (B), Ellipse (O) and Select
(S); Filled, which the Box and the Ellipse draw with their insides (Shift+B
and Shift+O choose them so, B and O without); Flip, which turns the
selection, or the whole picture, round left to right, and Turn (T), a
quarter round clockwise; Clear (or Delete, with a selection); Copy and
Paste; Undo and Redo; for a tile, Add Tiles ([below](#adding-tiles)). The
palette is clear first, then the engine's 16 colours and its skin tone,
then the colours the picture has, the most used first. Drawing With is the
colour, typed as `#rrggbb` (empty for clear), and Red, Green and Blue each
step it by 17, left-click up and right-click down, so that the EGA's
colours are on the steps. A frame has Size, typed as its width and height
(1 to 512 each; made bigger, the new pixels are clear, its top left where
it was) and Handle, typed or put with the Handle tool, which a click or a
drag puts on the pixel under the mouse, inside the frame or out.

A colour is drawn whole or is clear: the game draws a pixel whose alpha is
128 or more as it is and the rest not at all, in tiles and frames alike
([tiles-ini.md](../formats/tiles-ini.md#tilespng)), so the panel has no
colours half see-through; a pixel of a picture made elsewhere keeps its
alpha till it's drawn over.

The Pencil draws the colour on each pixel the mouse is dragged over,
however quickly; Fill gives the colour to the pixels of the one clicked's
colour joined to it across and down, every clear pixel counting as one
colour; Pick takes a pixel's colour. Line, Box and Ellipse are dragged
from a pixel to another: the shape is drawn as the mouse moves, from the
picture as it was when the button went down, and stays at the picture's
edge when the mouse goes past it. A line is the same pixels whichever end
it's drawn from; a box and an ellipse are drawn in the box whose corners
are the two pixels, the ellipse touching its sides, worked out in whole
numbers, so that the same drag always draws the same pixels. The right
button draws clear, with all but Pick and Select.

Select is dragged as a box over the pixels; the right button or Esc drops
it, and Ctrl+A selects them all. The selection is framed in yellow, and
kept as the panel goes to another tile or frame, cut to its size. Flip,
Turn, Clear, Ctrl+C and Ctrl+X take the selection where there is one, and
the whole picture where there isn't. Ctrl+C copies it, Ctrl+X too, leaving
it clear; Ctrl+V pastes what was copied with its top left on the pixel
under the mouse, or, with the mouse off the picture, on the selection's
top left, or the picture's, its clear pixels too, cut off at the edges;
what's pasted is then the selection. What was copied stays while the
editor is open, so a tile's picture, or a part, goes into another tile or
a frame; it's the editor's own, not the system's clipboard. A selection
turned goes round its top left, its height becoming its width; the whole
of a frame turned is as wide as it was high, its handle going round with
it, and goes where it fits in sprites.png when it's saved, as a frame
made another size does.

A click and what it's held for, a shape dragged, a flip, a turn, a paste,
a cut, a clear, tiles added, a size or a
handle typed is one step of the panel's own undo, which Ctrl+Z and
Ctrl+Y (and the toolbar's Undo and Redo) are while the panel is open: the
level's history is left as it is. Undo goes back to the tile or frame
the step was on; a frame of the engine's drawn on and undone back to
before is the engine's again. The panel keeps 200 steps, the oldest
going first.

What's drawn is in the game's art at once: the level, the palette, a
level tried and the Art panel show it, and a frame of the engine's is the
game's own as soon as it's drawn on. Save (or Ctrl+S, which saves the
level and everything else changed) writes it, after the level and
game.ini, the sprites first:

- **A tile**: `tiles.png`, the whole picture. A game without a
  `tiles.png` of its own gets the engine's tiles written out, with the
  tile drawn, and `tiles.ini` with their settings and groups, as saving
  the tiles' settings does ([below](#tiles)); a game with its own keeps
  its `tiles.ini` as it is, unless the settings changed too. Tiles added
  make it taller, and stay through the sprites' save before it.
- **A frame**: `sprites.png`, the game's own frames, and `sprites.ini`
  if it doesn't say where each is already. A frame of the engine's goes
  into the game's sheet, as it is drawn, alone: the game's other frames
  stay the engine's. A frame as big as it was is drawn where it is; one
  new to the sheet, or made another size, goes in the first place with
  room, top first, among the corners the other frames make, the sheet
  made taller (256 pixels wide, for a sheet that's new) or wider for a
  frame wider than it, and the place it had is cleared unless another
  frame shares it. A handle moved writes sprites.ini too.

Then the editor reads the game's art back as the game will, so that the
level, the palette and the Art panel show what the files hold; what
isn't saved yet (the tiles' settings, or the other picture) stays as it
was drawn. If what was saved doesn't read back the same, the status line
says so and it stays to be saved again. A `tiles.png`, `tiles.ini`,
`sprites.png` or `sprites.ini` the editor couldn't read is saved over
only once the maker says to, asked as each save comes to it (Save Over
or Don't Save); the level is saved either way. Leaving with pictures not
saved asks, as with any change. Esc (once the selection's dropped), Done, or a panel's, layer's or
tool's button on the toolbar goes back to the level.

#### Adding tiles

Add Tiles makes `tiles.png` a row of tiles taller, as many as the picture
is wide (16, for the engine's), numbered on from the last, all clear, and
opens the first to draw; the panel says how many tiles there are now. The
new tiles have no settings, the others keep theirs, and `tiles.ini` and its
groups are as they were: they're the palette's at once, to paint with and
to give settings and groups like any other. A picture whose height isn't
a multiple of 16 has the pixels below its last whole row cleared for the
new row (and given back when it's undone). A game has 4096 tiles at most,
so a picture that holds them has no room for more. Undo takes the new row
away while nothing has its tiles: not once `tiles.png` has been saved with
them, since another level may have them then, nor while the level open, a
tile's settings (one turning into a new tile among them), a group or the
level's clipboard has one of them; the status line says which, and the step
stays to be undone once that's taken away. Nor while a step of the level to
undo or redo has one, as undoing it would put a tile back that the picture
hasn't: those tiles stay till the level's opened again. Saved, the new tiles are in `tiles.png`, and the game
reads them as it reads the others.

### The game's own enemy types

The Game panel's Enemies page makes the game's own enemy types
([game-ini.md](../formats/game-ini.md#enemy-types)). Enemy Type shows
one, clicked to the next (the right button back); New asks for a name (up to 32 letters, digits, `-` and `_`, not one
the game has) and makes a walker of it, and Delete takes the one shown
away. Its Parts row chooses which of its rows are shown:

- Moving: how it moves (Moves) and the numbers that go with it, each
  with its unit; only those its move uses are shown, so a walker's hop
  timings appear once its Hop isn't 0;
- Fighting: shots to stun, the pause a shot gives, touch, in a game with
  health the health its touch takes (Damage), Pogo Stuns,
  Points and Health Bar, the last three only for one that can be
  stunned;
- Shooting: the ticks between darts and, once it shoots, its range, aim
  and dart speed, and in a game with health, Dart Damage;
- Looks: its Label in the editor, its Sprite and the engine's enemy it's
  drawn as without frames of its own (Looks), its body's size, how many
  times its frames' size it's drawn (Drawn Size), and
  Frame 0, Frame 1 and Stunned, which open its frames in the Pixels
  panel ([below](#the-pixels-panel)), begun from its look's where the
  game hasn't them;
- Boss: its Pattern, Summons Up To once it summons, its phases (Phase 2
  At and As, Phase 3 At and As) once it can be stunned, its weak spot
  (Weak Spot W, then H, X and Y once it has one), what it carries
  (Attached) and, once it carries, Guarded
  ([game-ini.md](../formats/game-ini.md#bosses)). Pattern, Attached and
  the phases' types are typed in the box, a click opening it with what's
  there; the right button clears one, and an empty one shows None.

Moves changed keeps what was set and changes what was the old move's
default to the new one's, so a walker made a flyer is the flyer. A
number is typed, Enter taking it; a value out of its range is refused,
as game.ini would. Each change is a step to undo, and Save writes
game.ini with the types. A type taken away leaves its objects in the
levels; Check names them.

### The game's own weapons

The Game panel's Weapons page makes the game's weapons
([game-ini.md](../formats/game-ini.md#weapons)), as the Enemies page
makes types: Weapon shows one, clicked round; New asks for a name and
makes one that fires as the blaster does, up to 8; Delete takes the one
shown away, its pickups left in the levels for Check to name. Its rows
are its Label, then each of its keys with its unit: Shot Speed, Shot
Ticks, Fires Every, Held Fires, At Once, Fanned By, Damage, Pierces,
Pickup Gives, Unlimited and Looks Like. Each change is a step to undo.

The Health page is game.ini's `health` (None, One Hit, for 0); once it's
over 0, its other rows are there: Max Health, Hazards Take, Knock Back,
Knock Up, Out of Reach, and each difficulty's Extra. The Boosts page has
a row for each boost, Yes or No, and Jump Boost and Speed Boost, the
percents ([objects.md](objects.md#boosts)).

The Objects layer lists Health and Health Up only in a game with health,
Weapon only in one with weapons, and Boost only in one with boosts, so
that a game in the one-hit style isn't offered them. A Weapon's Weapon
row goes round the game's weapons, the right button back, and its Shots
shows the weapon's own while it's unset.

### The game's own items

The Game panel's Items page makes the game's items to carry
([game-ini.md](../formats/game-ini.md#items)) as the Weapons page makes
weapons: Item shows one, clicked round; New asks for a name and makes a
bomb, up to 8; Delete takes the one shown away, its pickups and the
doors that ask for it left in the levels for Check to name. Its rows are
its Label, its Use, Most Carried and Pickup Gives, then only those its
use has: a bomb's Fuse, Blast Reach, Damage, Hurts Players (No for 0)
and Thrown (Put Down for 0); a card's Kept; Heals; a boost's Boost and
Seconds. Each change is a step to undo.

The Objects layer lists Item to Carry only in a game with items. Its
Item row goes round the game's items, the right button back, and its How
Many shows the item's own while it's unset. A Door's and a Gem Holder's
Needs Card row, in a game with items, goes round None and the game's
cards; in a game without, it's shown only when the level sets it.

### Boxes, devices and letters

The Game panel's Objects page turns on the objects of game.ini's
`objects` ([objects.md](objects.md#boxes-devices-and-letters)), each a
step to undo; the Objects layer lists the Item Box, the Bonus Word and
the Bonus Letter among the Items and the Device among the Mechanisms
only in a game that has them. In a game without, a level that has one
keeps it, for Check to name. The page's rows after them turn on the
scripted events ([objects.md](objects.md#scripted-events)): Trigger
Areas, Spawners, Screen Shakes, Rising Liquids, Crushers and
Auto-Scrolls, listed in the Objects layer's Events group. A trigger
area, a liquid, a crusher and an auto-scroll are areas, sized and moved
as a zapper's is, each in its own colour; a trigger area's, a
spawner's and the switches' Target picks an event as it does a door.
Tried, a level's events play as in the game, a shake moving the view
too. The rows after those turn on Crates and Ropes
([objects.md](objects.md#crates-and-ropes)), listed among the
Mechanisms; a rope is drawn in the editor hanging its Length straight
down, in its own colour, so that where it reaches can be seen. The
ladder, vine and slick tiles are the engine's 108 to 111, and a game's
own tiles are given those kinds by a tile's Kind.

An Item Box's rows are its own, then those of the pickup its Holds row
chooses (of the pickups the game offers, so Health only in a game with
health), each by the pickup's own name and defaults: a box holding
points has Points, one holding a key gem its Colour. Choosing another
pickup clears the rows of the one before, so a box never keeps a
property its pickup doesn't have. A Bonus Letter's Word is picked as a
target is, by clicking the Bonus Word, and its Letter is its place in
the word; placed, it's drawn with its letter over its icon, "?" while
it has no word or a place past the word's end. Tried, a level with a
word shows the strip of its letters as play does.

### The game's texts

T, or Story, Ending, Readme at the Game panel's foot, puts the game's
`story.txt`, `ending.txt` and `readme.txt` in place of the level, one at
a time, chosen by the buttons at the panel's top (a `*` on one changed
and not saved). The text is typed in a box 74 characters wide, its
lines broken at words, and selected, copied, pasted and searched, as the
sign's box is ([above](#typing)); the arrows, Home, End, PgUp and PgDn, and
Ctrl+Home and Ctrl+End move the cursor, as a click in the box
does, and the wheel moves it three lines. Lines of `[page]`,
`[picture ...]` and a page's motion, `[sprite ...]` and the rest, are
drawn in another colour. Under the box, the story and
the ending are drawn as the game shows them, at its own size, with the
game's own code: the title screen behind, the Story or The End window
and the page's picture ([game-ini.md](../formats/game-ini.md#story-and-ending)).
The page shown is the one the cursor is in, or one chosen with the
panel's Preview row. A page with motion plays it as the game does, from
when the page is first shown (or changed), round and round with a second
held at its end; the line over the picture says the tick. The panel's
Motion row, clicked, holds it at its end instead, as a key in the game
leaves it ([front-end.md](front-end.md#the-story-and-the-ending)), and
again plays it; an empty story says that the main menu has none,
an empty ending, or one of blank lines alone, shows the words the game
says without one. The readme
isn't drawn: the game doesn't show it, and the launcher lists it with
the game's documents as it's written.

The panel says the file, where the game shows it, its lines and bytes,
and the page shown. Insert Page puts a `[page]` line before the
cursor's; Insert Picture asks for a picture's name and puts
`[picture <name>]` there, with `left`, `right` or `full` to be typed
after it for its place. Back to as Saved takes the text back to the file as it was
last saved or read. Under them it says what Check would say of the
text's markup and pictures, line by line, and of its motion: a line it
can't follow, a sprite frame, a sound or music the game hasn't, and whether `title.png` and
`icon.png` are there, and their sizes.

Ctrl+Z and Ctrl+Y (or Ctrl+Shift+Z) undo and redo the text's own
changes, up to 200 a text, letters typed together, or deleted together,
one step; a paste, a cut and a selection deleted are a step each, and what's
typed over a selection begins one. The level's history isn't touched. Ctrl+S saves the texts
changed with the level, and leaving with one changed asks first, as for
the level. Esc goes back to the level. A file over 1 MiB, or one that
can't be read, isn't opened: the status line says so, and it's left as
it is. A file's `\r\n` are read as line ends and saved as `\n`. Check
names a problem in a text by its file and line; clicked, it opens the
text there.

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
| The tile groups | All of them, before and after |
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
Ctrl+S, or Save, writes the level, game.ini if it changed, tiles.ini
if the tiles' settings or groups did, and the pictures drawn in the
Pixels panel ([above](#the-pixels-panel)). The keys and sections of
the level and game.ini that the engine doesn't know are written back as
they were ([lvl.md](../formats/lvl.md#other-sections)), and the comments
of every file it saves are kept ([below](#comments)). Opening another level,
leaving for the game or quitting with changes not saved asks first: Save,
Don't Save or Stay. Closing the window asks whether to leave without them,
naming what's changed: the level's file, game.ini, the tiles' settings or
pictures, the sprites' pictures, or a text. A new level is 60
x 20 tiles of sky and ground with a start and an exit; a new map, 40 x 30
of grass edged with trees, with a start.

#### Comments

A comment, a line starting with `#` or `;`, in a level, game.ini,
tiles.ini or sprites.ini, is kept when the editor saves the file over
it, read from the file as it is on disk then; a level saved under a new
name keeps the comments of the one it was. A run of comments goes with
what comes after it:

- **Before a line**, it stays before that line however the file
  changes. A line the same as one before is that one; in most sections
  another is told by its key (the second `backdrop` line by being the
  second); in [objects], an object by its `id`, else as the next object
  of its type, in order, so that one moved or changed keeps its comment
  (and of two with one `id`, as a hand-made file can have, the one whose
  line is the same keeps its own); the
  rows of the two planes by their place, while the level is as tall as
  it was. Made taller or shorter, the comments among the rows go to the
  start of the plane's section.
- **Before a section's `[name]`**, it stays before it. A blank line
  between the comments and the name puts what's above the blank line at
  the end of the section before instead.
- **At the end of a section**, after its last line, it stays there.
- **At the top of the file**, before the first section, it stays at the
  top, and the editor's own first line, a comment, is left out once the
  file is there to keep comments from.

A line or a section taken out, a key set back to the default that isn't
written, a tile with nothing set, an object deleted, takes the comments
before it with it, since they were about it; an object deleted while
another of its type is moved can leave its comment to the one moved.
Blank lines are the editor's: one before each section but the first,
and none among a section's lines, but within a run of comments, which
keeps its blank lines, and after the comments at the top. A comment at a
section's end follows its last line, with no blank line between. So a
file the editor has laid out comes back the same, comments and all,
when nothing in it changed.

### Trying a level

F5, or Play, plays the level from its start (Shift+F5: from the mouse),
with game.ini's lives, shots and abilities (those it starts with: a
power-up in the level gives the rest), at the difficulty the Level panel says,
in the editor's window, in the launcher's Screen Shape: twice the size
each way at 320 x 200, and as wide as the window, black above and below,
for widescreen ([front-end.md](front-end.md#screen-shape)). Losing a life puts the player back where they
started, or at the last checkpoint touched, the level as it is then, and
a moment out of reach ([physics.md](physics.md#hazards)); the lives
aren't counted. Its sound effects are those game.ini's Sound Effects
chooses at first, the player's Options aside, `speaker.txt` read again
each time for a game of the speaker's. Esc, or reaching the exit, goes back to editing where it
was; on a map, an entrance says which level it would go into, and the
map goes on.

In a game that has abilities to find, the Level panel's Try Abilities
says which the player is tried with: From the Start, game.ini's, or All
Found, those and every one a power-up in any of the game's levels gives
(the level open as it is, saved or not). So a level played after one
that gives the pogo stick can be tried with it, and a map's gates and
blockers that need an ability found open as they would. It's the
editor's own, not saved: From the Start each time the editor opens. A
game that starts with every ability has no such row.

F9 in a level being tried records a demo for the title screen
([front-end.md](front-end.md#demos)): the level starts again from where
the trial did, nothing held, and each tick's controls are kept from
there; the foot of the screen says it's recording. F9 again, Esc, or the
exit reached saves it as `demos/<level>.txt` ([demo.md](../formats/demo.md)),
over one of that name, and says so; one of ten minutes is saved then by
itself. A message read pauses the recording as it pauses the trial. A map
isn't recorded: a demo is of a level. Nor is a level, game.ini or tile
settings with changes not saved: the title screen plays the demo on the
files as saved, so the foot says to save first; nor one tried with All
Found abilities that the game doesn't start with, as the title screen
plays it with game.ini's alone.

## In Reluva

`src/engines/platformer/platformer.cpp` opens the editor, and builds it
in only with `RELUVA_PLATFORMER_EDITOR` on (`#if`, as the rest of the
engine never uses `editor/`); the launcher's Start In and the main
menu's Level Editor are offered only with `kEditorBuilt`
(`src/engines/platformer/frontend/editor_built.h`) and game.ini's
`editor`. `Editor` (`src/engines/platformer/editor/editor.cpp`, the screen in
`src/engines/platformer/editor/editor_draw.cpp`) edits a `Level` in memory
and writes it with `saveLevel`; trying a level runs the game's own `World`,
and a demo recorded is written with `writeDemo`.
`reachPaths` (`src/engines/platformer/editor/reach.cpp`) runs a copy of
the `World` for each path, its objects in it, with each move's controls
from `trialControls` (`src/engines/platformer/game/trial.cpp`), which the
engine's own demo player plays too; the backdrop is the game's
`drawBackdrops` (`src/engines/platformer/render/view.cpp`) for
`backdropCamera`, kept in the level by the camera's own `keepIn`, and
carried on over the view; stamps are read and written by
`src/engines/platformer/formats/stamp.cpp`; `TextEdit` (`text_edit.cpp`) is the text
being typed with its cursor, its selection, its lines broken at words and
its search; the clipboard is the system's (`System::setClipboardText`
and `clipboardText`, in `src/common/system.h`, SDL's in the SDL backend,
one of its own in `HeadlessSystem`); `level_files.cpp` finds and changes the
names of a level in levels, game.ini and saved games. `autotile`
(`autotile.cpp`) works out what painting with a group changes, from the
level as it is, without changing it, so that the editor can tell the
history before it does. `pixel_edit.cpp` holds the picture operations,
the shapes (`pixels::line`, `box` and `ellipse`, the last after A. Zingl's
integer method for an ellipse in any box), `putFrame` and the Pixels
panel's history, `PixelHistory`, which keeps each step's tile or frame
whole, as they're small, and for tiles added the height `tiles.png` had; `editor_pixels.cpp`
is the panel. `editor_texts.cpp` is the game's texts, its preview drawn
by the front end's own `drawTitleScreen` and `drawTextScreen`
(`src/engines/platformer/frontend/game.cpp`).
The Episodes page is `drawEpisodes` (`editor_draw.cpp`), its changes
`openEpisode`, `newEpisode` and `deleteEpisode` (`editor.cpp`); a trial
plays a copy of game.ini as the episode has it (`episodeProject`).
The enemy types' page is `drawEnemyTypes` (`editor_draw.cpp`), its
changes `addEnemyType`, `setEnemyTypePart` and `deleteEnemyType`
(`editor.cpp`), the rows made from `enemyParts()`
(`src/engines/platformer/formats/project.cpp`); the weapons' is
`drawWeapons`, with `addWeapon`, `setWeaponPart` and `deleteWeapon`, its
rows from `weaponParts()`; the items' is `drawItems`, with `addItem`,
`setItemPart` and `deleteItem`, its rows from `itemParts()`, each shown
as `itemPartUsed` says. The objects offered are those
`objectOffered` allows (`src/engines/platformer/game/objects.cpp`).
Files are saved with `writeKeepingComments` and `keepComments`
(`src/engines/platformer/formats/text_file.cpp`), a level's sections'
lines matched as `levelLines` (`level.cpp`) says.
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
  types through it, saves and tries a level (`platformer.engine`);
  `platformer.unit.autotile` paints, boxes, fills and erases with
  groups through the calls and the mouse, a stroke one step to undo,
  makes, changes, saves and deletes a group through the Groups panel
  and the calls, and checks the engine's groups against the sample's
  levels; `platformer.unit.pixels` draws, fills, picks, flips and
  undoes on a tile and on frames through the mouse and the keys, saves
  them, reads the PNGs and sprites.ini back, and asks before saving over
  files it couldn't read; `platformer.unit.demo` records a trial with F9,
  reads the demo saved and plays it back to where the trial got to, and
  records over it, saved by Esc; `platformer.unit.editortools` (texts
  panel) types, undoes and saves the story through the keys, follows its
  pages, goes from Check to a problem's line and asks before leaving, and
  the engine test (texts preview) checks the preview is the game's own
  screen, pixel for pixel; `platformer.unit.enemies` makes, changes,
  undoes, saves and deletes an enemy type on the Enemies page, by the
  calls and the mouse, places one from the Objects list, and draws its
  frame; `platformer.unit.bosses` sets a boss's parts by the calls,
  undoes and saves them, and types a Pattern on the Boss page and clears
  it, by the mouse; `platformer.unit.health` (editor) makes, changes,
  undoes, saves and deletes a weapon, places a Weapon and sets it, goes
  to the Boosts, Weapons and Health pages by the mouse, types a health
  there, and finds Health and Weapon offered only once the game has
  them; `platformer.unit.items` (editor) makes, changes, undoes, saves
  and deletes an item, places an Item to Carry and a door that asks for
  a card and sets them, goes to the Items page by the mouse, types a
  Label there, and finds Item to Carry offered only once the game has
  an item; `platformer.unit.objectives` (editor) turns Item Boxes on
  from the Objects page by the mouse, finds the Item Box offered only
  then, places one, sets what it holds and its rows, sees another
  pickup clear the rows of the one before and its own kept, and saves
  `objects`; `platformer.unit.climbing` (editor) turns Crates on from
  the Objects page and Wall Cling from the Tiles page by the mouse,
  places a crate and saves both to game.ini; `platformer.unit.episodes` (editor) makes a game of
  one two episodes and refuses a bad id and one in another case, makes
  a level in the second's folder, renames its first level, which its
  start follows and the first's doesn't, won't delete it, switches back,
  checks with the other's problems first after their episode and opens
  one by a click, and deletes an episode, its levels left, and the
  first, a save without `episode` and `scores.txt` made its; its
  `shared folder` case won't delete the first level of another episode
  of the folder, by its own `start`, by `[game]`'s, or by a `levels`
  in another case, deletes one that's none's, and gives a new episode
  whose id is another's folder in another case a folder of its own,
  past one there already, and one that's no episode's its levels;
  `platformer.unit.formats` (comments kept) writes a level, a
  game.ini, a tiles.ini and a sprites.ini with comments back the same,
  and changed (keys and rows added and taken out, objects moved, swapped
  and given a new id, a section taken out, lines alike by id or key
  reordered) with each comment where this page says, and `platformer.unit.editor` (keeps unused) saves a level and
  game.ini with comments through the editor.
