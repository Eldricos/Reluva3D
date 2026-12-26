# Carmen Sandiego: the screen, its windows and the controls

> **Status:** partial · **Code:** `src/engines/carmen/game/screen.cpp`, `src/engines/carmen/ui/`, `src/engines/carmen/render/` · **Checked against:** the original, version 1.1, in DOSBox · **Confidence:** from the code unless marked

## Overview

What every part of the game is made on: a 320 × 200 picture in 256
colours, a pointer to choose things with, windows that ask and tell, and
the speech bubbles Acme's staff talk in.

## How it works

### Time

The game sets the PC's timer to 72 ticks a second (0857:8fab, a divisor of
16,571) and counts four timers down with it (0857:908a). It draws as fast
as it can and then waits for a timer (0857:2f27, 0857:2f5d), so each time
given in these pages is a least one.

While it waits it does one thing over and over: it takes the player's
input, and has whatever moves by itself move. That's always done once,
even in a wait of no ticks. Esc ends a wait early; other keys don't.

### Changing the picture

From one screen to the next, the new picture comes in five passes, four
ticks each (0560:20b1): rows 0, 5, 10 and on, then rows 1, 6, 11 and on,
and so to the fifth *(confirmed)*.

### The pointer

A 16 × 16 arrow, yellow with a black edge, over whatever is on the screen
*(confirmed)*. Its picture is in the program
([formats/program.md](../formats/program.md#the-mouse-pointer)). It starts
in the middle (1771:0000), and is there only while there's something to
choose.

### Choosing something

A screen gives a list of buttons: each a rectangle, and which button the
arrow keys go to from it on each side (0857:0930).

- **Enter, or the left mouse button,** takes the button the pointer is on.
  If it's on none, there's a [beep](sound.md#the-programs-own-beep).
- **Esc, or the right mouse button,** goes back.
- **An arrow key** brings the pointer to the button on that side; **Space**
  to the next in the list. If the pointer has been moved off the button
  it was at, the first press only brings it back.
- **Where the pointer goes** on a button (0857:0d6d): the middle, if the
  button is over 30 pixels wide or high; else three tenths in from its
  right and foot, so that the button can still be seen.

Keys that work wherever there's something to choose (0349:0006):

| Key | What it does |
|---|---|
| Tab | Goes between the mouse, the keyboard and a joystick, and says which |
| Ctrl-S | Turns the [sound](sound.md#turning-it-off) on or off, and says which |
| Ctrl-V | Shows the game's title and version |

With the keyboard, the pointer goes to the first button by itself, and
back to where it was after a question. Ctrl-Q leaves the game from
anywhere, without asking (0857:2e98).

### Windows

All are one frame: black inside, a white edge three pixels wide with a
black line round it, and a grey shadow below and to the right (0857:100d,
its sizes at DS:42de) *(confirmed)*. The inside is at (56, 68) to (264,
119). What was behind comes back when it goes.

- **A message** (0857:0e10) is in white, in the middle, and stays for 216
  ticks (three seconds) or until a key or a click. Nothing moves by itself
  behind it.
- **A question** (0857:334f) has *Yes* and *No* below it, No chosen to
  start with; Esc is No. What moves by itself goes on. The button chosen
  is shown pressed, its label red, for 12 ticks, then let go for 12
  (0857:3440). The button's shape is a character of the font, 0x86.
- **"Press any key to continue"** (0857:0b57) is a small white box with a
  yellow and red edge, where each screen wants it *(confirmed)*.

### Speech bubbles

White, with rounded corners and a grey shadow at the right and below, and
a tail toward whoever speaks (0857:2b4f, 0857:285c). Its corners and its
three tails are the seven pictures of `BUBBLE.DAT`: the corners top left,
top right, bottom left and bottom right, then the tails for the left, the
right and the bottom.

- **Its width** is the screen's choice, and its height what the words
  need: 10 rows a line. With its tail at the side it's at least 30 rows.
- **It grows** up from its bottom or down from its top, as the screen has
  it.
- **The tail** is five eighths of the way along its side.

One was compared with the original's, whole: the bubble at Personnel, with
its tail at the bottom *(confirmed)*. The game never asks for a tail at a
side. Those were compared by changing what it asks for in its memory, and
are the same too *(confirmed)*.

Words appear all at once. No text that types itself has been found: what
looked like it is the player's own [typing](#typing).

### Typing

One line, in black on white, with a `_` after it that blinks every 6 ticks
(0857:0627) *(confirmed)*:

- **Letters,** figures, spaces and punctuation are added, until there are as
  many as there may be, or one more wouldn't fit with the `_` after it.
- **Backspace or Delete** takes the last one back.
- **Enter, or the left mouse button,** ends it. **Esc, or the right one,**
  gives it up.
- **Any other key,** one there's no room for, or nothing left to take back
  [beeps](sound.md#the-programs-own-beep).

A letter is drawn by turning the pixels under it over, and taken off the
same way. So its tail, which may go below the line, leaves what was there as
it was.

### Text in its area

[Lines](../formats/program.md#behaviour) are set to the left, the right or
the middle of their area, and to its top, bottom or middle (0857:562d);
halves are rounded so that a line in the middle is, if anything, a pixel
to the right. A line set to the left drops the space the one before it
broke at, and a second one after a full stop.

### Animations

Sprites that go through a set's pictures are played by a script in the
program ([formats/program.md](../formats/program.md#animations)). Each
frame is drawn out of sight, and only the part of it that changed is
brought to the screen (0857:1aae), so the title's stars go on around its
letters.

### Chance

Microsoft C's `rand()`, seeded once with the 16 bits the PC's timer has
counted to as the game starts (DS:4169). A number from 0 to n is
`rand()` divided by 0x7fff / (n + 1), drawn again if that's over n
(0857:0370) *(confirmed)*: one seed gives every star in the photographs of
the title.

## In Reluva

- `Screen` has the picture, the 256 colours and their banks, the pointer,
  and every wait. `PictureBank` holds a set of pictures and its bank.
- `Canvas` and `write` draw pictures and text; `Windows` has the windows,
  the bubbles and the choosing; `animate` plays the animations.
- `Controls` turns the player's keys, mouse and controllers into what the
  game takes, through Game Controls, so any of it can be on any input.
- **The mouse and controllers** move the pointer at any time, whichever of
  the two ways Tab is at, so there's no joystick mode.
- **A held arrow key** repeats after half a second, then 11 times a second,
  as the PC's keyboard does by itself.
- **A pause,** by Pause/Break or by leaving the window, stops the game's
  clock and its sounds, as every wait goes by the system's time. It lets go
  of what's held.
- **While a name is typed** the keys only type, whatever they're bound to
  otherwise. A controller can choose and go back, but has no letters.
- **Left out:** the animations' steps for functions of the program, which
  none has, and for other ways of combining pixels. The animations that have
  the second look the same without it.

`reluva-tool carmen play` plays the game without a window, with keys and
clicks at the times given, or each once the screen has been still for 8
seconds, and writes the screen as PNGs.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** photographs of the original in DOSBox, taken as
  the 256 colours' own numbers with their palette, were looked for among
  every screen Reluva showed: see [title.md](title.md#sources-and-checks)
  and [lift.md](lift.md#sources-and-checks). The version's window, the two
  messages of Tab, the question with each button pressed, and the bubble
  and the box at Personnel are equal to the original's, pixel for pixel
  and colour for colour, and so is a name at each step of its typing
  ([building.md](building.md#sources-and-checks)).

## Open questions

- Where a sprite is if its script doesn't say how high.
- What the bubbles' tails at the sides look like in the original.
