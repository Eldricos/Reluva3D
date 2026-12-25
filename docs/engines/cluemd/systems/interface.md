# Clue: Master Detective: the opening, the menus and the choice of players

> **Status:** done · **Code:** `src/engines/cluemd/ui/`, `src/engines/cluemd/render/` · **Checked against:** the original running, and its code · **Confidence:** confirmed unless marked

## Overview

The game opens with its title and two scenes in the study: Mr. Boddy by the
fire, then dead. After them come ten suspects to give players to. A bar of
four menus is along the top of this screen and every later one. The mouse
does everything, but for typing names.

## How it works

The screen is EGA's 320 by 200 in 16 colours. A monitor of the time stretched
it over all of its screen, 4 by 3, so each pixel was a fifth taller than wide
*(inferred)*. The artists seem to have drawn for square ones: the board's
fountain is round only then, 31 pixels each way *(inferred)*.

All but the pictures is in cells of 8 by 8 pixels, 40 to a row and 25 rows,
written in `CHARSET`'s letters, with black behind each. Columns and rows are
counted from 0. What's different on CGA is [below](#cga).

### The opening

From 013a:000d. Each picture has the whole screen, and nothing the player does
cuts it short *(from the code)*:

| Shown | For |
|---|---|
| `TITLE` | 5 seconds |
| `ALIVE` | 5 seconds |
| Black | 69 frames of the display, at 60 a second: 1.15 seconds |
| `DEAD` | 5 seconds |

The seconds are whole ones of the clock, so each picture may have up to a
second less. In DOSBox `ALIVE` had 4.95 seconds, the dark 1.18, and `DEAD`
4.82.

### The pointer

A magnifying glass, or an arrow: *Pointer* in the Options menu changes one
for the other (0112:0048). Each is 16 by 16
([program-data.md](../formats/program-data.md#the-pointers)). The glass is
drawn 6 pixels left of and above where it points, the arrow from there.

It starts at (152, 92) and stays within 6 to 310 across and 4 to 188 down
*(from the code)* (0ca8:0525).

### The menus

Drawn by 0ca8:0939. The titles are in colour 15 on row 0, two empty cells
apart. Each starts with a space, and what can be clicked starts after it: as
many cells as the title has, and the top 7 pixels of them.

- **Opened** by letting the button go on a title. Its items are from row 2
  down, under the title's first letter, in colour 4 on black in a frame.
- **Under the pointer,** an item has each of its colours turned into the
  opposite (15 less it).
- **Chosen** by the next time the button is let go: on an item, that one;
  anywhere else, none.
- **What can't be chosen** is in colour 6, and isn't lit: the line across, and
  all of Play before the game starts.
- **A tick** is `CHARSET`'s `/`, in the last column. *Comments* and *Sounds*
  start with one.

What each does, from 00a4:0162:

| Menu | Item | What it does |
|---|---|---|
| CLUE | About CLUE | Shows the credits until *[ Exit ]* is pressed. The menus still work there |
| File | New Game | Asks, then goes back to the choice of players, who keep their kinds and names |
| | Save Game, Load Game | [saves.md](../formats/saves.md) |
| | Quit | Asks, then ends the game |
| Options | Print Note, Print Game | Print a sheet for notes, or the game's history: [printing.md](printing.md) |
| | Comments, Sounds, Fast Game | Change their tick. *Comments* is for [what the computer players say](computers.md#comments). *Fast Game* leaves out the walks into rooms, and most of the flashing |
| | Pointer | Changes the pointer's shape |
| Play | Accuse, Show Notes, Show Cards, Auto Reply | For a player's turn ([playing.md](playing.md#accusing)) |

### The bell

The only sound the game makes (0119:0032): the computer's bell, by DOS (int 21h
with AH 2 and DL 7), when something on the board that can't be chosen is
clicked in a game. That's while the way is chosen, and while it's offered to
suggest (04b9:0c72, 04b9:0cd0, 04b9:0e1d, 04b9:114f). The program asks for
other sounds too, by number, but this version has none of them. *Sounds*
turns it off.

It's the computer's own program that makes the tone, so it can differ from one
to another. The game waits for it to end.

### The alerts

Written as `[icon][line|line][button|button]`, as in GEM, though the icon
isn't used. Laid out and answered by 0b90:016e, in colour 7:

- **The box** is a column wider than its widest line, and two rows higher
  than its lines are many. Half its width goes left of column 20, and half its
  height above row 11. The box, as it's counted here, is one cell more each
  way, and its frame is outside that.
- **The buttons** are on the last row but one, each in a frame of its own: a
  single one in the middle, two a quarter and three quarters across.
- **Answered** by letting the mouse's button go on one of them. Enter is the
  first one, and Escape is none.

So pressing the top of Miss Scarlet's card shows her introduction for only as
long as the button is held: *[Ok]* comes up under the pointer.

### Saving and loading

A box over the screen (0152:067e), of 14 columns and 7 rows inside its
frame. From the top: *Save Game* or *Load Game*; the drive; an empty row or
three of what's in the folder, with a `<` beside the middle one; the name; and
*[OK]  [Cancel]*.

When the button goes down on:

| Where | What happens |
|---|---|
| The first or the third of the three rows | The list goes back or on by one |
| The middle one | It's the name, or the folder to look in |
| The name | It's typed: up to 12 characters, after what's there. Enter ends it, and Escape has it as it was *(from the code)* |
| The drive | It's typed *(from the code)* |

A name of 12 characters that's shortened keeps the `_` where its last was.

### The frames

`CHARSET` has them in eights: the top left corner, then round to the left
side (0ca8:1082). Letters 0 to 7 frame a menu or an alert, 16 to 23 an
alert's button. A piece that would be off the screen isn't drawn.

### The choice of players

Drawn by 0452:0005, and acted on by 0452:00a0. Two rows of five suspects, each
in 8 columns. In each: the card, at x 16 and y 16 or 112; who plays them, on row 9
or 21; and the name, on row 10 or 22, from the second column. All in colour 2.

When the button goes down on:

| Where | What happens |
|---|---|
| A card | An alert with the suspect's introduction |
| Who plays them, the 8 columns across | The next: neutral, human, the computer's three, and round again |
| The name, the 8 columns across | It's typed: up to 7 characters, after what's there |
| *[ Start ]*, columns 16 to 23 of row 12 | [The game](playing.md), if at least 3 suspects aren't neutral. Else an alert |

While a name is typed (0152:127b) the pointer is away and only the keyboard
is heard: Backspace takes the last character off, and Enter ends it. A `_` shows
where the next goes, and dots fill the rest.

### CGA

`CGACLUE.EXE` is the same game with four colours: black, green, red and brown.
Its pictures are its own ([pictures.md](../formats/pictures.md)), and its small
ones too, some in other places
([program-data.md](../formats/program-data.md#in-cgaclueexe)). What is written
and framed on EGA in colours 1, 2 and 3 is in the same here. The rest:

| What | EGA | CGA |
|---|---|---|
| The menus' titles and items | 15, 4 | 2 |
| What can't be chosen | 6 | 3 |
| The alerts | 7 | 3 |
| An item under the pointer | 15 less each colour | 3 less it |

Everything else is alike: the cells, the clicks, the times and the random
numbers.

## In Reluva

- **The canvas,** `Canvas` in `render/canvas.h`: letters, frames and
  pictures.
- **Input and the pointer,** `Stage` in `ui/stage.h`. The mouse and a
  controller come by the shared `AdventurePointer`, so each of its actions can
  be bound in Game Controls.
- **Menu commands of their own there,** `ui/shortcuts.h`: *Show Notes*, *Show
  Cards*, *Accuse*, *Save Game* and *Load Game*. Each does what its menu's item
  does, where a menu can be opened and while the item can be chosen. Two have a
  controller's button to start with, none a key: the original's keys do
  nothing.
- **When the window loses the focus** with the button held, it's let go of
  nowhere: a card shown is hidden again, and no menu opens.
- **Waits** one after another, a walk's steps for instance, each count from
  when the last should have ended (`Stage::in`). So they take as long at any
  frame rate.
- **The menus and what they do,** `MenuBar` and `Desk`; **the alerts,**
  `ask` in `ui/alert.h`; **the screens,** `ui/opening.h` and
  `ui/setup_screen.h`; **the box to save and load,** `ui/save_dialog.h`.
- **The picture's shape** is 4 by 3, as players saw it, or with square pixels:
  *Picture Shape*, one of the game's options.
- **CGA's look** is an option of the game's, *Graphics*. `Canvas` turns EGA's colour
  numbers into CGA's, so the screens needn't know which it is.
- **By command:** `reluva-tool cluemd play` plays it without a window, a
  step at a time, and keeps pictures of its screens.
- **Different here:**
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice).

## Sources and checks

- **Where the facts come from:** the code at the addresses given, and the
  game running in DOSBox.
- **How it was checked:** the same moves and clicks were sent to the original
  in DOSBox and to `reluva-tool cluemd play`. 70 screens were kept of
  each, with every menu open, items lit, both pointers, five alerts, About,
  names being typed and players chosen. Every pixel of all 70 is the same.
  The opening was timed in DOSBox, 40 looks a second.
- **CGA:** 35 screens of `CGACLUE.EXE` the same way: two of the opening, players
  chosen, three menus, four kinds of alert, About, moving, a walk into a room,
  suggesting, the notes, the cards, and a right accusation to its end. Every
  pixel is the same, but for three things. DOSBox put the pointer up to 3 pixels
  from where it was sent. The box to save in is different here
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)). Two walks were
  caught at another moment; frames a little before or after are the same.
- **By tests:** `cluemd.unit.canvas` and `cluemd.unit.screens`, on data made
  in the tests; `cluemd.gamedata.play`, on the game's own.
