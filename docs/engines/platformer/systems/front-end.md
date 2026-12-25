# Platformer: the title, menus and screens

> **Status:** done · **Code:** `src/engines/platformer/frontend/game.cpp`, `src/engines/platformer/frontend/controls.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

A game starts at its title screen. Any key brings up the main menu; a
new game goes to the world map, or straight into the first level for a
game without one. The screen is 320 x 200, scaled to the window.

## How it works

### The title screen

Bands of sky over a strip of ground, or the game's `title.png` where it
has one; over it the game's title, large, "by" its author, the hero and
a walker, and "Press a Key", blinking once a second. Game.ini's
`title_music` plays.

### The main menu

| Item | What |
|---|---|
| Return to Game | Back to the game, while one is going |
| New Game | Easy, Normal or Hard ([objects.md](objects.md#every-object)) |
| Load Game | The six saved games, by name |
| Save Game | While a game is going: a slot, then a name |
| Options | Sound, Music and Score Box, each on or off, kept between games |
| Story | The game's `story.txt` |
| High Scores | The table |
| Level Editor | The editor ([editor.md](editor.md)), unless game.ini's `editor=0` |
| End Game | Back to the title, after asking |
| Quit | After asking |

Up and down move through it, repeating while held; Enter picks, Esc goes
back. Esc in play opens it. The item chosen has a drop beside it.

### Playing

Each level starts with a card, "Entering" its name, for a second and a
half. The score box at the top left shows the score, lives and shots,
unless Options turns it off. Enter shows the status window: the level, the
score and the next extra life, lives, shots, drops, key gems and the goal
items with game.ini's `goal_name`, and the difficulty. A sign's message
waits for a key.

### Losing a life

Lives are counted as the level (or its last checkpoint) began with them;
one is taken. With some left, the menu is Try Again (from the checkpoint,
or the level's start) or Back to the Map; Esc doesn't leave it. With none
left the game is over. Back at a checkpoint, the player blinks a moment,
out of reach of enemies, darts and beams ([physics.md](physics.md#hazards)).

The score goes back as well: a level's points are kept once it's
finished. Try Again from a checkpoint has the score as it was touched;
from the level's start, Back to the Map and a game over have the score
the level began with.

A level that can't be read any more for Try Again goes back to the map,
named in a message ("The level caves.lvl can't be read."), or without a
map to the title; a map that can't be read for Back to the Map goes to
the title as well. That's the game's fault, not the player's: no game
over, and no high score. So is New Game whose first level can't be read,
which leaves any game being played.

### Finishing

An exit goes back to the map, the level marked done; in a game without a
map, to the level's `next`. A level with `final=1`, or collecting
game.ini's `goal_count` goal items, wins: the game's `ending.txt` (or "Well
done"), then the high scores. So does an exit with no map and no `next`.
A map or `next` level that can't be read is no win: a message names it
("The level caves.lvl can't be read."), and the game goes back to the
title.

### High scores

A game ending with a score in the table's eight best, above 0, asks for a
name, then shows the table: the score, the goal items, the name. Enter
takes the name once one is typed; Esc puts "Player".

### Saved games

Six slots, each with a name typed as it's saved (the slot's own name
offered, or for an empty slot the level's or map's, replaced by the first
key typed; Enter on no name does nothing). Saved on the map, a game goes
on from there, unless the map has changed since so that the spot is
outside it or in a wall: then from the map's start. Saved in a level, it
goes on from the level's start, as the player came into it
([sav.md](../formats/sav.md)). The launcher's Continue Game lists the
same saves.

### Controls

The keys are the launcher's to change, in two sets: playing (left,
right, up, down, jump, pogo, shoot, status, menu) and menus (up, down,
left, right, accept, back). Their defaults are in the engine's README
([Using it](../README.md#using-it)).

## In Reluva

`Game` (`src/engines/platformer/frontend/game.cpp`) is every screen;
`ControlInput` (`src/engines/platformer/frontend/controls.cpp`) turns the
launcher's bindings into what the game reads each tick. A key, a mouse
button, or a joystick's button or hat pressed and let go between two
ticks, even within one frame, is held for the next tick, so the shortest
tap still jumps. A gamepad is read once a frame: a button of it seen down
then is held for the next tick the same way, but one pressed and let go
between two frames isn't seen. A joystick's axes count only as they're
held at the tick. The status window's and the menu's keys are kept the
same way for the next frame. The game runs
at any frame rate from 30 to 240, its ticks always 60 a second; what
blinks on its screens (Press a Key, the menu's drop, the name's cursor)
goes by the clock, the same at any frame rate.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** the engine test plays from the title through a
  new game, a level, the status window and a saved game, and goes on
  with it as the launcher does (`platformer.engine`). Its other cases
  load a map spot that's no longer there, finish a level whose map or
  next level can't be read, step the screens at 30 and at 240 frames a
  second, press keys for less than a tick, lose every life after a
  checkpoint with Try Again, and press Enter on an empty name.
