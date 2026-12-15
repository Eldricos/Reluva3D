# The Mystery of the Mummy: the puzzles

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/puzzles.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; the scripts · **Confidence:** confirmed unless marked

## Overview

A level's script keeps track of what the player has done for a puzzle
with the engine's puzzles: each is a list of steps, each step a
variable, and a status variable that says when all of them are done.
The scripts make 15 of them (`Create_Puzzle`), and mark their steps
done with `Set_Puzzle` (28 lines) and `Item_Puzzle` (26). Level 5's
picture-grid puzzle is a thing of its own, the griddlers
([below](#the-griddlers)).

## How it works

### Making one

`Create_Puzzle(status, mode, step, ...)` (0x42ff40) wants at least the
three words. It keeps, in a list at 0x48ee0c (0x24 bytes each, the count
at 0x48ee08):

- **the name**, the status variable's;
- **the mode**, the second word's value cut to a whole number: 0 the
  steps in any order, 1 in order;
- **the steps**, the variables' names;
- **each step's value when done**, 1 for all.

A puzzle of a name already made is made afresh, in the same place. No
variable is set: the scripts set the steps and the status to 0
themselves. `Puzzle_Solution(status, value, ...)` sets the steps' values
when done; no script has it.

A word's value, for these commands and the gauge's and the timers', is
the variable of that name if the script has one, else the number it
starts with (0x404d90); the names are matched with their case.

### Doing a step

`Set_Puzzle(step[, value])` and `Item_Puzzle(step, item)` are one
command (0x430480), told apart by its name. The step is looked for in
each puzzle in turn, and the first that has it is used.

- `Set_Puzzle`'s value is its second word's, or 1 without one.
- `Item_Puzzle` does something only if the item is in the hand (its
  state 3, [inventory.md](inventory.md)); its value is then the step's
  value when done. The item stays in the hand.

In **any order** (mode 0) the step's variable is set to the value; the
puzzle is done if every step's variable is then at its value when done
(0x4306db).

In **order** (mode 1) the steps are gone through from the first
(0x4305e7): one at its value when done is passed over; the first that
isn't has to be the step given, and the value its value when done.
If it is, it's set and the rest are gone through the same way; if not,
nothing more is done. So a step is set only once the ones before it
are done, and the puzzle is done if every step after it was done
already. Nothing is ever undone. `create_puzzle(PUZZLE_DIVAN_STATUS,
1, puzzle_divan_open, puzzle_divan_hammer, puzzle_divan_anubis)` is
level 2's divan: opened, then hit with the hammer, then Anubis put in.

**Done**, the status variable is set to 1 if it's below 1, else one is
added to it (0x430687). A step done again once all are done counts
once more. A mode not 0 or 1 does nothing.

### At a level's end

The puzzles are let go (0x42f9d0, at 0x40b6ad), with the inventory's
and the notebook's reset ([saves.md](saves.md#a-levels-end)). A saved
game keeps them, read back at once by a load
([save.md](../formats/save.md)).

### The torches

Level 3's two torches are made with the items, not the scripts: a stick
(`WINE_STICK`, `WINE_STICK2`) takes the rag, then the whisky, then the
matches, the stick named afresh each time (`WINE_TORCH1`, 3, 5; 2, 4, 6),
in the item's callbacks (0x41f6a0, 0x41fb20). Lit, it starts the gauge
([timers.md](timers.md#the-torches)). These need the inventory's
callbacks, which Reluva doesn't have yet.

### The griddlers

Level 5's `warpF_puzzle` is a picture puzzle on a grid of 29 x 31 cells,
10 pixels each from (190, 93), its pattern in the program (0x47df14).
`Griddlers_Click(5)` marks the cell under the pointer empty and
`Griddlers_Click(6)` fills it (0x41dbc0); held down, the button goes on
along the row or the column (0x41df90), and the right button takes the
last change back. It's solved when every cell of the pattern is full
and every other marked empty, which runs `Event(33)`. `Griddlers_Draw`
draws the cells, `piece0.tga` and `piece1.tga`, into a picture of its
own, `pieces.tga`, shown in screen slot 0 at (190, 93) as the sprite
`SPRITE_PIECES`; `Griddlers_Cheat` sets each cell right about two times
in five. Nothing of it is saved: the script's `GRIDDLERS` keeps that
it's solved. This is from a first reading of 0x41d560 to 0x41df90;
Reluva doesn't have it yet.

## In Reluva

`src/engines/phoenixvr/game/puzzles.cpp`: `Puzzles` keeps the list,
makes them and does the steps; `src/engines/phoenixvr/game/game.cpp`
has the four commands, lets them go at a level's end and on a new game,
and saves and loads them. The torches and the griddlers aren't there
yet ([KNOWN_DIFFERENCES](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#puzzles-the-gauge-and-the-timers));
  the scripts' 15 puzzles.
- **How it was checked:** the unit tests (`phoenixvr.unit.puzzles`,
  `phoenixvr.unit.game`): in order, a step out of order or with the
  wrong value doing nothing, a step set before a later one is done;
  in any order; the status counting on; a puzzle made afresh; one
  saved, loaded, and let go at a level's end. Not yet in a level of
  the game.

## Open questions

- Whether a puzzle made afresh keeps its old values when done: Reluva
  sets them back to 1, as a new one has.
- The griddlers' pictures for each mark, and how the click finds its
  cell.
