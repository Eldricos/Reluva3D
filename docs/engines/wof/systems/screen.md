# Wheel of Fortune: the screen

> **Status:** done · **Checked against:** the running original's screen memory, pixel by pixel, and the code · **Confidence:** confirmed unless marked

## Overview

One screen of 320x200 in four colours. The puzzle board and the hostess are
in its top half; the wheel, the scores and what's asked are below.

## How it works

Places are in pixels from the top left. Times are in ticks, 64 to a second.

### Colours

The CGA's mode 4, with its palette 0 in the bright colours (`0x13c9`):

| Number | Colour |
|---|---|
| 0 | Black |
| 1 | Light green |
| 2 | Light red |
| 3 | Yellow |

The mode's pixels aren't square: on a monitor of the time the 320x200 filled
a 4:3 screen, so each is a fifth taller than it's wide *(published, for
text at the same 320x200)*.

### Letters

- They're drawn dot by dot from the PC's own 8x8 letters, at `F000:FA6E` in
  its BIOS (`0x843c`). They aren't in the game's files: none show without
  them.
- The place given for a letter is its left column and the row its capitals
  stand on, the seventh of its eight.
- Each letter is 8 pixels from the last. After a space it's 6 in most
  texts, and 8 in the rest (`0x4ec2`).

### The board

`0x1003`:

- 4 rows of 13 squares, 16 pixels apart across and 15 down, the first at
  (56, 28), each 13x13 with its edge.
- An empty square is a green edge with 14 green dots inside. Their places
  are random, the column then the row, each 2 to 10; the same in every
  square. It's laid over the ovals by OR, so the ones that reach them are
  mixed with yellow.
- One with a letter still hidden is light red with a yellow edge; once shown
  it's yellow with a black letter, 3 in and 9 down. `-` and `'` are shown
  from the start.
- Two rings frame it, about (99, 56) and (217, 56): a yellow oval 68 pixels
  to each side, and in it a black one of 48. Black joins them inside, 93x62
  at (106, 26). Under them are a yellow band, from row 97 to 101, and black
  to the foot.
- `ROUND` and its number are at the top left, in the three rounds alone.
- The letters not yet called are in a line under it, from A at (1, 110), 8
  apart, with the category at (220, 110). A letter called is blacked out.

### Ovals

The graphics library's (`0x7e73`), round on a 4:3 screen. In whole
numbers, in thousandths of a pixel:

1. From the widest row out, a row at a time. After each, the row's number
   times 1,500 is divided by its half width, as a whole number, and taken off
   the width. The next row's half width is that, rounded to a pixel.
2. Once the part taken off would be 1,500 or more, a column at a time
   inwards. After each, the column's number less one, times 666, is divided
   by the row it's on, and added to the height.
3. Each pair of rows is filled as far as the first of the columns on it.

1,500 and 666 are the screen's shape, 6 to 4 and 4 to 6 (`0x5b03`).

### The hostess

Her [pictures](../formats/pictures.md) are placed in steps of 4 pixels, with
their top at row 34 (`0x283d`). At the board's left she stands at step 2; at
its right at step 72, or 66 with an arm out to the board, as that picture
starts further left. What's behind her is kept from the screen's top 100
rows.

**Showing letters** (`0x1500` for one called, `0x1cda` for the rest):

1. She goes along the columns away from the side she's on, each from the top
   row down.
2. At each place the letter is, the square turns yellow with a ding, and 16
   ticks later she walks there, 8 ticks for each step. Walking to the right
   she stops at step 8 and 4 more for each column, to the left at 17 and
   the same.
3. She turns to it: 16 ticks from the left, 32 from the right. Then the letter
   shows, and 64 ticks after she turned she goes on.
4. She leaves by the nearer side: left from a step below 37, right from
   any other (`0x274d`), walking a step on the spot if she's there already.
   There she faces the front for 8 ticks, then holds an arm out to the board.
5. After a called letter, there or not, 32 ticks more.

In the bonus round, for the player's six letters, the ding comes first and
the square lights 16 ticks later. The letters left at a round's end
come without a ding or that wait.

**As the wheel spins** she claps: two pictures of her arms, 21 rows down, in
turn. They change with the first picture of the wheel after 16 ticks.

### The wheel

- The wheel is 72x72 at (0, 124), and the wedge at the pointer 20x75 at
  (72, 122). Behind them is a pattern of red and green dots in turn, 94
  wide, from row 120.
- **Before a round** it's shown with what's on it in words (`0x3539`):
  always the first picture, wherever the last spin ended.
- **A spin** (`0x0bd4`) goes through 72 steps from one of the first 25, at
  random. Each turns the wheel by one of its 48 pictures, with a tick of
  sound. The wedge changes with every second one.
- Step *n* stands for 24^((*n* + 50) / 143) ticks, rounded down
  (`0x2432`): 3 at first, 14 at the end.

### The scores

`0x1722`. Each player has a row, 9 high and 10 apart, the first at 147:

| What | Where | Colours |
|---|---|---|
| Name, and `*` if the computer's | 99 wide, at 96 | Green on red; red on green in their turn |
| This round | 49 wide, at 196 | Black on yellow |
| Total | 49 wide, at 246 | Black on green |
| Free spins | 9 wide, at 297 | Yellow on red; black if none |

Amounts end 4 pixels before their box does, and none is shown for 0. The
winner's total has its colours turned over.

### Messages and time

- **Messages** are in a yellow box of 211x20 at (96, 177), in one line or
  two (`0x1a3d`, `0x1a78`). A choice taken there, as `F1` or `Y`, has its
  colours turned over (`0x2ac4`).
- **The seconds left** are above the scores, at (115, 120) (`0x2d34`).

### Solving

`0x2e59`: the puzzle as text, over the scores, on green of 199x56 at
(96, 120). Its letters are 9 apart across and 10 down from (137, 135), with
`_` for each one hidden. A `*` marks the one to type next; Backspace goes
back to the one before and empties it (`0x3034`).

### The title

`0x1f28`: the board with the game's name, and under it any key asked for in
red, then who made it, in yellow, red and green lines. The hostess turns
every letter, without a ding. If a key is pressed, she stops after the letter
she's at, and leaves.

### The players' questions

- They're in black on a green box, 35 high, at the foot (`0x36a7`,
  `0x373c`).
- **A name** (`0x3bdd`) is typed on ten green lines, 11 apart from
  (106, 140): yellow letters, and a red `*` at the next.

### The champions

`0x4561`: a screen of its own. `CHAMPS.DAT`'s heading is at row 20, the
columns' names in green, then a yellow line for each, 10 apart from 72:
the name at 32, visits at 148, winnings at 236. The one chosen has its
colours turned over, 90 wide from 28 (`0x3802`).

### The bonus round's parts

- **The prizes** (`0x4001`) are green lines under the board, 10 apart from
  160. The one chosen is turned over.
- **The letters** (`0x41f6`, `0x4101`) are in boxes of 13x13, 16 apart from
  (1, 160): five yellow ones, then a red one for the vowel.
- **How it came out** (`0x2079`), or why the computer won't play
  (`0x3e22`), is in lines of the four colours under the board.
- **What can be done next** is in a yellow box across the foot, from row 179
  (`0x3f1a`).

### Leaving

`0x2f7e`: a yellow box of 206x59 at (56, 28), over the board. When the game
goes on, the top 100 rows are put back as they're kept, without the hostess:
she's gone until she next moves.

## In Reluva

- `src/engines/wof/game/screen.cpp` draws a round's parts and `panels.cpp`
  what's around the rounds. They know none of the rules. `shapes.cpp` has the
  ovals and the letters, `hostess.cpp` the hostess and what's behind her.
- What takes time is made as a list of steps, each a picture, its ticks and a
  sound; `steps.cpp` plays one by the clock. So the same drawing serves the
  game, the data viewer and the tests.
- The game is played on it ([playing.md](playing.md#in-reluva)), and the data
  viewer's Round page has a round.
- "Please stand by" isn't shown: the original has it up while it reads its
  files, which takes Reluva no time.
- The letters are [Reluva's own](../../../common/graphics/pc-font.md), and so
  differ from the PC's. The colours are
  [cga.md](../../../common/graphics/cga.md)'s, shown in
  [the 4:3 shape](../../../common/graphics/screen-shape.md).

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
  The shape of the pixels is from Wikipedia's
  [Color Graphics Adapter](https://en.wikipedia.org/wiki/Color_Graphics_Adapter),
  read December 2026, which gives 1:1.2 for the 40-column text mode's
  320x200.
- **How it was checked:** `tools/wof-re/screens.py` recorded ten runs of the
  original, with Reluva's letters in the PC's ROM's place: a whole game by
  three people, and nine parts of games. For each of its drawing functions
  it kept what it was given, and every screen until it ended.
  `reluva-tool wof screens` had Reluva draw the same: of 11,125 screens, in
  1,820 drawings, none has a pixel that differs.
- **The times** are the same, for each screen and for each whole
  walk or spin.
- **In DOSBox** the original's screens were the same as those recorded, and as
  long there, over four games; and a spin's steps were the formula's
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-stand-in-against-dosbox)).
- **Whole games** were compared after that, by the keys alone
  ([playing.md](playing.md#sources-and-checks)): everything on this page came
  up.

## Open questions

None.
