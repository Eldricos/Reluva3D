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

A puzzle of a name already made is made afresh, in the same place: its
steps and their values when done are let go and made again (0x430093 to
0x4300b9), so every value is 1 again, whatever `Puzzle_Solution` set. No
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
level 3's divan: opened, then hit with the hammer, then Anubis put in.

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
([items.md](items.md#the-torches)).

### The griddlers

Level 5's `warpF_puzzle` is a picture puzzle, a griddlers: a grid of
29 x 31 cells, 10 pixels each from (190, 93) on the screen (0x41dc4c),
to fill by the clues printed round it in the warp's picture. The
picture to make is in the program, a table of 31 pointers to rows of 29
characters, `#` for a cell filled (0x47df14).

- **Each cell** is empty (0), marked empty (1) or filled (2), and keeps
  its value before its last change (0x48c538).
- **`Griddlers_Open`** clears the cells, those values and the drag, and
  reads `piece0.tga` (chalk, a mark) and `piece1.tga` (pencil, a fill),
  9 x 9 each, from the level's folder (0x41d560). The script runs it
  each time the warp is entered.
- **`Griddlers_Click(mode)`** (0x41dbc0): mode 5 marks, 6 fills, any
  other empties; the right button held without the left makes it the
  undo, mode 10 (0x41dee0). The cell is the pointer's place less the
  grid's corner, divided by 10 towards 0, so the 9 pixels before the
  grid count as its first row and column. With no button held the drag
  ends and nothing changes.
- **The drag**: each frame after the hot spots, while a drag goes on,
  the same click is made again (0x41df90). Moved along the same column,
  every cell from the last one towards the pointer's is set too; along
  the same row the same; on a slant only the one under the pointer.
- **A cell set** (0x41db20) takes the new value, keeping the old one, if
  it isn't that already; the undo puts the old one back. Nothing is
  toggled: filling a filled cell does nothing.
- **Solved** when every `#` cell is filled and every other marked empty
  (0x41dd4e), checked after any change; then `Event(33)`, from inside
  the click *(inferred)*: test 33 closes the grid, sets `GRIDDLERS` to
  1.5 and goes back to `warpF1.vr`.
- **`Griddlers_Draw`** makes a 290 x 310 picture of the cells (0x41d8f0):
  an empty cell clear, a marked one the first piece's pixels, a filled
  one the second's. It steps through a piece ten pixels to a cell but
  its own nine to a row, so a cell's tenth column is the piece's next
  row's first pixel, and its last row runs past the piece into what
  follows it. In the emulator that is, past the first piece, 12 bytes
  clear and then the second piece's first pixels, the second made just
  after the first and 16 bytes aligned; past the second, clear. Reluva
  draws it so; on Windows the bytes between depend on its heap
  *(guessed)*. The picture is written to the temporary folder as
  `pieces.tga` and shown as the sprite `SPRITE_PIECES`, its hot point
  its top left, in screen slot 0 at (190, 93) (0x41daa0).
- **`Griddlers_Cheat`** sets right each cell for which `rand() % 100`
  is over 60, about two in five, without drawing or checking
  (0x41de70); the script draws after it. `game.exe` imports `rand` from
  MSVCRT but no `srand`, so the numbers start from the library's seed,
  1; this is its only call of it (0x41de7c), so each cheat goes on
  from the last for as long as the game runs.
- **`Griddlers_Close`** lets the picture's file go; the sprite stays
  until the panel is taken away (0x41d870).

Nothing of it is saved: the script's `GRIDDLERS` keeps how far it went
(1 the pieces given, 1.5 solved). The two bowls set `DRAW_MODE` to 6
and 5 once `GRIDDLERS` is 1, and the grid's hot spot passes it to
`Griddlers_Click`; pointers 5 and 6 are the chalk and the pencil.

### The letters' board

Level 4's `enigma4CDD.vr` is a board of 96 boxes, six rows of 16, to
spell a sentence in with the 26 letters on its edge. The boxes are in
the program, 96 rectangles of four whole numbers, left, top, right and
bottom on the 640 x 480 screen (0x48004c); the sentence is too, 96
letters, 0 for `A` to 25, −1 for a box left empty, one for each
language by the table at 0x480038 (0x48c150 the language; English
0x47f8b8, then French, German, Italian and Spanish). In English:

    YOU WILL FIND
    IF YOU CUT

    UNDER
    THE RELIGION
    THE PLACE SHINES

A letter's hot spot sets `LETTER_NUMBER` to it and puts its sprite on
the pointer; the board's hot spot runs **`Mouse_Clip`** (0x4139e0,
0x4340a0), which finds the box under the pointer:

- **With a letter** (`LETTER_NUMBER` 0 or over), the sprite named by
  its number (`itoa`) is shown in screen slot *box* at the box's middle,
  frames 0 to 0 at 25 a second; the box takes the letter,
  `LETTER_NUMBER` becomes −1 and the pointer's sprite goes.
- **With none**, the box's slot and the box are emptied.
- **Then the boxes are checked** against the sentence (0x434310): all 96
  the same sets `LETTER_VICTORY` to 1, which the script waits for.

A point in no box does nothing. **`Exit_Mouse_Clip`** (0x4342c0)
empties every box (−1, the table at 0x47f738, 0x4342e0); the script
runs it on leaving the board. Nothing of it is saved.

## In Reluva

`src/engines/phoenixvr/game/puzzles.cpp`: `Puzzles` keeps the list,
makes them and does the steps; `src/engines/phoenixvr/game/game.cpp`
has the four commands, lets them go at a level's end and on a new game,
and saves and loads them.

`src/engines/phoenixvr/game/griddlers.cpp`: `Griddlers` keeps the cells,
does the click, the drag, the check and the cheat, and draws the grid's
picture; `game.cpp` has the five commands and makes the drag's click in
each step, after the timers. Where it isn't as the game:

- **The picture to make is read from the player's `game.exe`**, at
  0x47df14, the first time the grid is opened; without it the grid
  can't be solved, and that's reported. Reluva holds no copy of it.
- **Past the piece, a cell's last row is drawn as the emulator's heap
  has it**: past the first piece, 12 bytes clear and then the second
  piece; past the second, clear. Run under emulation, the original's
  grid is the same at every pixel; on Windows the bytes between the
  pieces depend on its heap *(guessed)*.
- **The picture isn't written to a file**: it's made in memory.
- **`rand()` is Reluva's own**, made as MSVCRT's, from 1, and counts
  only the cheat's calls, as `game.exe` makes no others; the libraries
  it loads may share MSVCRT's numbers, which isn't known *(inferred)*.
- **The right button clicks as the left does**, in the whole game, as
  the game's window takes both (0x437dc0); a button pressed and let go
  within one step counts as held for it.

`src/engines/phoenixvr/game/letterboard.cpp`: `LetterBoard` keeps the
boxes, finds the one under a point and checks the sentence; `game.cpp`
has `Mouse_Clip` and `Exit_Mouse_Clip`. The boxes and the sentence are
read from the player's `game.exe`, the first time a letter is put, in
English; without it nothing is put, and that's reported. Reluva holds
no copy of them.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#puzzles-the-gauge-and-the-timers));
  the scripts' 15 puzzles.
- **How it was checked:** the unit tests (`phoenixvr.unit.puzzles`,
  `phoenixvr.unit.game`, `phoenixvr.unit.griddlers`): in order, a step out of order or with the
  wrong value doing nothing, a step set before a later one is done;
  in any order; the status counting on; a puzzle made afresh; one
  saved, loaded, and let go at a level's end. The griddlers: a cell
  filled, marked, emptied and undone; the drag along a row, a column
  and on a slant; the cells before and past the grid; solved, and the
  cheat; the picture drawn, a cell's tenth column from the piece's next
  row; the pattern read from a `game.exe` made by the test, and refused
  when it isn't one; and a grid played through a script, the right
  button undoing and a drag over every row solving it. In level 5,
  played through without a window: every row marked empty with the
  chalk, each run filled with the pencil, solved, and the lever taken.
  The grid's hot spot doesn't reach the top of its middle columns, as a
  hot spot's edges curve on the screen, so the first row's run there was
  filled from the second row up. In the window, the same drags made
  with the mouse solved it too. Against recordings of the original:
  the grid's clues the same, the bowls empty before the squares and
  filled after, as in Reluva; level 1's safe, level 2's slider and
  cabinet, level 3's sliding stones, riddles, chessboard and bowl, and
  level 4's letters' board and mirror drawn the same; the solved grid's
  cells, averaged over its 447 filled and 452 marked ones, the pencil's
  and the chalk's pixels as the game steps through them, and the pixels
  past the piece 5 to 12 (filled) and 5 to 33 (marked), the picture's
  lines under them 6 to 13. The letters' board
  (`phoenixvr.unit.letterboard`): the boxes and the sentence read from a
  `game.exe` made by the test, a letter put, taken out and the sentence
  made, the board emptied; and in level 4, played through, the sentence
  spelt to `LETTER_VICTORY`, and in the window spelt in full by the
  mouse.

## Open questions

- What the game reads past a piece on Windows: on Windows NT's heap a
  324-byte piece takes 336 bytes, the next one's pixels starting 12
  bytes after its end, as under emulation; between them its 4 unused
  bytes and the next block's 8-byte header, whose bytes falling on the
  alpha are 0, so clear *(inferred)*. Whether the two are made one
  after the other with nothing between isn't known.
