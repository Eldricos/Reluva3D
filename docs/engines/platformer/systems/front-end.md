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
a walker, and "Press a Key". Game.ini's `title_music` plays.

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
back. Esc in play opens it.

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
or the level's start) or Back to the Map. With none left the game is over.

### Finishing

An exit goes back to the map, the level marked done; in a game without a
map, to the level's `next`. A level with `final=1`, or collecting
game.ini's `goal_count` goal items, wins: the game's `ending.txt` (or "Well
done"), then the high scores.

### High scores

A game ending with a score in the table's eight best, above 0, asks for a
name, then shows the table: the score, the goal items, the name.

### Saved games

Six slots, each with a name typed as it's saved (the game's title
offered, replaced by the first key typed). Saved on the map, a game goes
on from there; in a level, from the level's start, as the player came
into it ([sav.md](../formats/sav.md)). The launcher's Continue Game lists
the same saves.

### Controls

The keys are the launcher's to change, in two sets: playing (left,
right, up, down, jump, pogo, shoot, status, menu) and menus (up, down,
left, right, accept, back). Their defaults are in the engine's README
([Using it](../README.md#using-it)).

## In Reluva

`Game` (`src/engines/platformer/frontend/game.cpp`) is every screen;
`ControlInput` (`src/engines/platformer/frontend/controls.cpp`) turns the
launcher's bindings into what the game reads each tick. The game runs at
any frame rate from 30 to 240, its ticks always 60 a second.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** the engine test plays from the title through a
  new game, a level, the status window and a saved game, and goes on
  with it as the launcher does (`platformer.engine`).
