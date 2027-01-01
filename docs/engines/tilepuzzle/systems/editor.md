# Tile Puzzle: the level editor

> **Status:** done · **Code:** `src/engines/tilepuzzle/editor/editor_screen.h` · **Confidence:** Reluva's own

## Overview

*Level Editor* on a game's title screen. The level is on the left; the tiles,
the tools and a small map of the whole level are on the right. The line at
the bottom says what's wrong with the level, or that it can be beaten.

## How it works

### Drawing

Pick a tile on the right, and paint with the left button. What cells are made
of is under three tabs, *Ground*, *Doors* and *Machines*; what stands in them is
below. Pointing at a tile says what it does. The right button clears a cell: first what's in it, then
its ground.

| Key | Tool |
|---|---|
| B | Draw freely |
| L | A line |
| R, O | A filled rectangle; its outline |
| F | Fill an area |
| I | Pick up the tile under the mouse |
| C, V | Copy a piece of the level; paste it |
| T, X | Turn the piece being pasted; mirror it. T also turns the creature being painted |
| P | The [pieces](#pieces) kept in the game |
| 1 to 6 | The [link colour](rules.md#link-colours) to paint with, beside its [symbol](rules.md#symbols) |
| Tab | The next of the tiles' tabs |
| G | Show the grid |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+arrows | Move the whole level by a cell; what leaves one side comes in at the other |

- Painting a creature on the same kind of creature turns it.
- Pointing at something with a link colour frames everything of its colour.
- A creature painted on a burrow is what comes out of it, the way it faces.
- A click with the sign tile, on floor or on a sign, asks what the sign says;
  with the level door, which level it leads to; with the gem gate, how many
  gems it takes; with a lever, when its turn is.
- Running water and beams of light are shown as they are when the level starts.
- A level has one player: painting another moves it.
- A [thin wall](rules.md#thin-walls) goes on the side of the cell that's nearest to
  the mouse. Dragged, it goes on in a straight line; with the rectangle or its
  outline, it goes around them. While its tile is picked, the right button
  takes thin walls down. Filling stops at them.
- A wall clears what was in its cell, and a thing put on a wall clears the
  wall.

### Pieces

A piece that's been copied (C) follows the mouse until it's put down, as often
as wanted, in this level or another of the game. Until then:

- T turns it clockwise, and X mirrors it, left to right.
- 1 to 6 give it another [link colour](rules.md#link-colours), so that a room put
  down twice doesn't work the first one's gates. A piece with several colours
  keeps them apart: the first one becomes the colour picked, and the others move
  on by as many.
- Rollers, one-way doors and creatures turn with it. Mirrored, a spider becomes a
  scorpion and the other way round, since each keeps to the wall on one side.
- Teleporters lead to the next of their colour, line by line, so turning three
  or more of one colour can change which leads where.

P lists the pieces kept in the game's folder, and shows the one picked:

| Key | What it does |
|---|---|
| Enter, or a double click | Take the piece, to put it down |
| K | Keep the piece that's been copied, turned and coloured as it is now, under a name |
| Del, or Backspace | Delete the piece, once it's been asked |
| Escape | Back to the level |

They're written and deleted at once, without Ctrl+S. Each is
[a file](../formats/level.md#pieces) in `pieces/`; copy it into another game's
folder to use it there.

### Drawing the game's pictures

F9, or *Draw them* above the tiles, opens the game's own
[pictures](../formats/tiles.md) with the tile picked. All of them are on the
right, those the game has its own of in a green frame; below are the 16
colours, see-through, and the tile as the game shows it: moving, on the
floor, in each link colour.

| Key | What it does |
|---|---|
| Left button, right button | Draw with the colour picked; make see-through |
| B, L | Draw freely; a line |
| F | Fill an area of one colour |
| I | Pick up a colour |
| T, X | Turn the picture clockwise; mirror it |
| Ctrl+arrows | Move it by a pixel; what leaves one side comes in at the other |
| C, V | Copy it; paste it into another tile |
| Del, or Backspace | Clear it: an empty picture leaves the engine's own |
| E | The engine's own again |
| M | Make the same thing's other ways from this one: rollers, one-way doors, beetles, scorpions and darts all four, the player, the snake, the mummy, golems and statues the one that mirrors it |
| Arrows, or a click | Another tile |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+S | Save the pictures |
| Escape | Back to the level; it asks first if they aren't saved |

They're saved by themselves, into `tiles.png`, not with the levels. Only the
tiles changed are written, so the file can be worked on in a paint program as
well: what's saved there is seen here as soon as the window is gone back to,
unless something here isn't saved yet.

### Getting around

The wheel, the arrows, the middle button and a click on the small map move
the view. Page Up and Page Down go to the level before and after; the hub
comes before the first.

### The whole game

F3 lists the game as its [file](../formats/pack.md) has it: its title, its
[hub](#the-hub), its chapters, their levels and its ending.

| Key | What it does |
|---|---|
| Enter, or a double click | Go to the level or the hub, or to the ending's story; for the game or a chapter, its title, music and what else it has, such as the game's [lives](play.md#lives) |
| B, A | [Write the story](#writing-a-story) before the level, or after it |
| N | A new level after the one picked; on the game's line, at the end |
| D | A copy of the level, without its stories |
| C | A chapter from the level picked on, up to the end of the one it's in |
| Ctrl+Up, Ctrl+Down | Move a level, over a heading into the next chapter; or a chapter with all its levels. Shift does the same |
| Del, or Backspace | Take a level, the hub or the ending off the list, which leaves its files as they were last saved; or a chapter's heading, which leaves its levels |
| S | Write the engine's sounds into the game's folder, to start [its own](../formats/sounds.md#sounds) |
| P | [Pack the game into one file](#sending-a-game-to-someone) |
| O | Open the game's folder |
| Ctrl+S | Save |
| Escape | Back to the level that was open |

A line marked `!` has something wrong with it, which is said when it's picked:

- its music, or its story's music or picture, isn't in the game's folder;
- its story can't be read. The editor offers to start it afresh, and leaves its
  file as it is until then. Put right in another program, it's read again as
  soon as the window is gone back to;
- a chapter has no levels, so players don't see it;
- it needs more than can be won in the chapters that can be open before it;
- it's the first, so what it needs does nothing;
- the hub has something [wrong with it](#whats-checked).

### The hub

Enter on *The hub* in the list makes one for a game without, after asking. It
starts with a room for each chapter, one below the other: a door to each of its
levels, a sign with its title and what it needs, and a gate of its
[colour](play.md#the-hub) if it needs something. If they don't all fit into a
level's size, the last ones are left out. From then on it's drawn as any level is.

- Levels added to the game later get no door by themselves: the line at the
  bottom and F3 say which has none. A new door is for the first of those, unless
  another is picked.
- F2 has its title, hint, size and music, and whether it's dark.
- F5 and F6 walk around in it as a player would, with every chapter open. The
  levels can be gone into, but nothing won there is kept.
- It isn't won, so F7 and F8 have nothing to do in it.

### Writing a story

A [story](../formats/story.md) is typed straight onto its page, which looks as
it does to a player, twice as large.

| Key | What it does |
|---|---|
| Letters, Enter, Backspace, Del | Write |
| Arrows, Home, End, or a click | Go to another place in the text |
| Ctrl+N, Ctrl+D | A new page after this one; take this page away |
| Page Up, Page Down, or the wheel | The page before, the page after |
| F2 | The page's picture, from the game's folder, and the story's music |
| F5 | See it told, from this page on |
| Ctrl+Z, Ctrl+Y | Undo, redo: a word at a time |
| Ctrl+S | Save the game |
| Escape | Back to the whole game, which keeps the story |

A story with nothing on any page is taken off the list, so emptying it takes it
away.

### Setting a level up

F2 holds its title, hint, gems, time limit, [medals](play.md#medals), size,
whether it's [dark](rules.md#the-dark), which the editor itself never is, and
music. When the size changes, cells come or go at the right and the bottom,
and a wall along those edges stays at the edge.

*Music* picks among the [tunes](../formats/sounds.md#tunes) in the game's
folder, with Left and Right; each is heard while it's picked. A tune put in the
folder since is there as soon as the window is gone back to, and one changed
since is heard as it is now.

### Playing it

F5 plays the level from its start. Winning keeps the moves as the level's
[solution](../formats/level.md#the-solution). F6 plays it from the cell under
the mouse, to try one part of it; that keeps nothing.

### Watching the solution

F7 plays the level's solution, without playing it oneself:

| Key | What it does |
|---|---|
| Space | Stop, and go on |
| Left, Right | A move back, a move on |
| Up, Down | Faster, slower: from a quarter of the speed to eight times |
| Home, End | To the start, to the end |
| B | To where it goes wrong |
| P, or F5 | [Play on from here](#playing-on-from-a-place) |
| Escape | Back to the editor |

A click on the line at the bottom goes to that place in it.

When a change to the level breaks its solution, the editor says so, and at
which move. F7 then opens there, with the cell framed. It's one of these:

- the player can't go into a cell that could be entered before;
- the exit is shut, with gems still to be found or goal squares without a
  boulder;
- the player comes to another cell than before: over ice, a roller or a
  teleporter;
- the player dies;
- every move is made, but the exit isn't reached.

The first three need the level as it was when the solution last worked. The
editor remembers that until it's left, so a solution that was broken already
when the editor was opened only shows how it ends.

### Playing on from a place

P in the solution's view hands the level over as it stands there, so that a
broken solution can be mended from the move where it fails, and a good one
finished another way, without playing the whole level again.

- Time stands still until the player moves.
- *Rewind* goes back a move at a time, past that place too, to the level's start.
  *Start again* comes back to the place.
- If the level is over there, lost or won, it starts before the last move.
- Winning keeps all the moves, those before the place among them, as the level's
  solution, and leads back to the level. Leaving without a win changes nothing.

A solution found with F8 has to be kept before it can be played on from.

### Looking for a solution

F8 searches for a way to beat the level. It suits small levels: of the starter
game's twenty-seven, it solves twenty-two, most in a few seconds, and gives up the
largest. It ends in one of these ways:

- It finds a solution, and says in how many moves, and how many the level's
  own takes. The one found can be watched, kept as the level's, or left. It's
  seldom the shortest there is.
- It has tried every way it knows. It waits only in steps of a twelfth of a
  second, so a level that hangs on exact timing may be possible all the same.
- It gives up, having used 512 MB of memory: the level has too many ways to
  be played.
- Escape stops it.

### What's checked

After each change the level is looked over, and its solution is played again:

- no player, or several, or no exit;
- a solution that [doesn't work any more](#watching-the-solution);
- the exit, or gems it needs, walled off from the player;
- more goal squares than boulders, with no boulder maker, or one walled off from the player;
- treasures walled off from the player, and a lantern where it isn't dark;
- a gem gate that takes more gems than can be found before it;
- doors without a key, keys without a door;
- gates, jets, traps, shut burrows and golems without a switch, plate, lever or
  crystal of their colour, and the other way round;
- the player, or a creature, that starts in a fire;
- a teleporter that's the only one of its colour;
- a thief in a level with nothing to wear;
- a boulder maker or a spear with a wall in front of it;
- a crystal without a lamp, a lamp without a crystal, and a lever that the
  player can't get to;
- a cracked wall in a level without a powder keg;
- a sign with nothing to say, and a hint without a sign;
- things inside a wall;
- a level door that isn't in the hub.

A hub needs no exit. It has these instead:

- a level that no door leads to;
- a door without a level, or whose level isn't in the game;
- a door walled off from the player.

Gates, jets and traps of a chapter's colour need no switch there.

The line at the bottom has the first of them. F4, or a click on that line,
lists them all over the level, and shows where the first one is; F4 again, or
a click on a problem, goes on to the next place. The list stays while they're
put right, and Escape closes it.

Those in red make the level impossible: no player or several, no exit, or the
exit or its gems walled off. The rest may be meant. That none is found doesn't
prove a level can be beaten: only its solution does.

### Saving

Ctrl+S writes every level and story changed, and the
[list](../formats/pack.md), here and on F3. Both Escape and closing the window
ask first if something isn't saved.

### Sending a game to someone

P on F3 puts the whole game into [one file](../formats/pack.md#a-game-in-one-file),
in the game's folder and with its name: `my-game.tilepuzzle`. It takes the game
as it's saved, and asks for it to be saved first if it isn't. An earlier one is
written over. O opens the folder, to get it.

Whoever gets it uses *Open Game File...* in the launcher, which puts the game in
their library, ready to play and to be changed in the editor. Opening it again
adds the game once more, in another folder: what was done to the first, and the
progress made in it, stay as they are.

## In Reluva

`LevelEdit` holds a level with its undo steps, apart from the screen;
`src/engines/tilepuzzle/editor/pieces.h` turns, mirrors and keeps pieces;
`TileEdit` holds the pictures being drawn;
`src/engines/tilepuzzle/editor/game_list.h` has the changes to the whole game,
and `StoryEdit` those to a story.
`Solver` (`src/engines/tilepuzzle/game/solver.h`) is a search in steps, a few
of which run between two pictures; the search is the same as `reluva-tool`'s.
`Reel` (`src/engines/tilepuzzle/game/playthrough.h`) goes to any place in a
recording, from copies of the level kept along it, and `playedTo` gives a game
played up to there, to go on with. `findBreakage`
(`src/engines/tilepuzzle/game/breakage.h`) plays the solution on the level
and on the last one it worked on side by side, up to the first tick they
differ. The
same checks, and more for making games outside the editor, are in
`reluva-tool`:

| Command | What it does |
|---|---|
| `reluva-tool tilepuzzle new <folder> [title]` | Makes a new game with one empty level |
| `reluva-tool tilepuzzle pack <game folder> <file>` | Packs a game into one file |
| `reluva-tool tilepuzzle unpack <file> <new folder>` | Makes a game's folder of such a file |
| `reluva-tool tilepuzzle check <game folder>` | Looks for mistakes in every level, plays its solution, looks for chapters that can't be opened and levels the hub has no door to, and reads the game's pieces, stories, pictures, tunes and sounds |
| `reluva-tool tilepuzzle solve <level file> [most positions] [--write]` | Searches for a solution, and keeps it with `--write`. For small levels: a large one has too many positions |
| `reluva-tool tilepuzzle render <game folder> <output folder>` | Draws each level, and the hub, as a PNG |
| `reluva-tool tilepuzzle tiles <out.png>` | Writes the engine's pictures, to start [a game's own](../formats/tiles.md) |
| `reluva-tool tilepuzzle sounds <game folder>` | Writes the engine's sounds, to start [a game's own](../formats/sounds.md#sounds) |

## Sources and checks

- **Where the facts come from:** the editor is this engine's own.
- **How it was checked:** `tilepuzzle.unit.editing` tries each change to a
  level, and turns, mirrors and keeps pieces with every tile in them, `tilepuzzle.unit.chapters` those to the game's list, thousands of them,
  `tilepuzzle.unit.solutions` breaks a solution in each of those ways, and
  `tilepuzzle.engine` draws, solves, beats, watches, breaks, mends and saves a level
  by mouse and keys, makes a game's chapters, puts a piece of one level into another, draws a tile, makes a hub, and writes stories, whose changes
  `tilepuzzle.unit.stories` tries by themselves. `tilepuzzle.unit.screens` has
  the cases that lose work if they go wrong: stories read again, questions a key
  still held mustn't answer.
