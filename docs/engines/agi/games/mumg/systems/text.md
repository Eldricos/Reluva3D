# Mixed-Up Mother Goose: text

> **Status:** done · **Code:** `src/engines/agi/graphics/text.cpp`, `src/engines/agi/graphics/screen.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

Letters are drawn on the screen, over the picture and not in it: the screen
has 25 rows of 40 cells, 8 by 8 pixels each. A script writes in a row with
`display`, or shows a message in a window with `print` and `print.at`. The
letters are the computer's own, from its BIOS (`0x29f4`).

## How it works

### Laying out a message

Before it's shown, a message has its codes replaced and is broken into
lines (`0x1f52`). A window's lines are at most 30 wide, or what `print.at`
says; `display`'s are 40.

#### Codes

| Code | What it stands for |
|---|---|
| `%v`*n* | Variable *n*'s value |
| `%v`*n*`\|`*m* | The same, with zeros before it to make *m* digits |
| `%s`*n* | String *n* |
| `%m`*n* | Message *n* of the script that's running |
| `%g`*n* | Message *n* of logic 0 |
| `%w`*n* | Word *n* that the player typed, from 1 |
| `%o`*n* | The name of the item whose number is in variable *n* |
| `%` and any other character | Nothing: both are left out (`0x2120`) |
| `\` and a character | That character, whatever it is |

What a code stands for is laid out like the rest, codes and all. This game
uses `%v` and `%s`.

#### Breaking lines

- A line is broken as soon as it's as wide as allowed, even if the message
  ends there. So lines are really shorter than the width: at most 29 in a
  window by default.
- It's broken at its last space, which goes. Any more spaces after it go
  too, but not those before.
- A line without a space is cut after its last character (`0x218f`).
  When that is the message's last, an empty line follows it.
- A line break in the message is kept.

### Windows

`print` shows a message in a white window with a red line around it
(`0x1d94`). Only one is shown at a time: another takes its place.

- **Its size:** the longest line's width and the number of lines, with 10
  pixels more at each side and 5 above and below. The red line is a pixel
  of the picture's in from the edge: 2 wide at the sides, 1 high above and
  below.
- **Its place:** *column* = (40 - *width*) / 2, and *row* =
  (19 - *lines*) / 2 + 1, counted from the picture's first row. `print.at`
  gives them itself. Its width is then the widest a line may be, or 30 if
  it's 0 (`0x1c94`).
- **Its letters** are black on white, whatever `set.text.attribute` says.

Closing it draws the picture there again from the canvas (`0x1f29`). A
window in the picture's first row is partly above the picture. The original
copies that part from the memory before its canvas, and it comes out black
*(seen, not traced)*.

A message of more than 19 lines isn't shown: the original has one of its
own in its place, that it is too long (`0x1e10`). None in this game is.

#### How long a window stays

- **With flag 15 set**, `print` clears the flag and goes on, and the window
  stays until `close.window`, `show.pic` or another message takes it away.
- **Otherwise** `print` waits (`0x1ce6`). What the player pressed before is
  forgotten, and *Enter* or *Esc* closes it. Other keys do nothing.
- **With a number in variable 21**, it also closes by itself after so many
  half seconds *(from the code)*.

### The status line

The top row, black on white, with "Score:" and "Sound:on" or "Sound:off" at
column 30 (`0x34bb`). It's written again when either changes, after a menu
and in each new room, if `status.line.on` is in force. `status.line.off`
makes the row black.

### The text screen

`text.screen` puts a screen for letters alone in place of the picture, and
`graphics` goes back (`0x7627`). This game uses it for its help.

On an EGA it's the computer's text mode, of 640 by 350 pixels and 25 rows of
40 letters, 14 pixels high. Any of the 16 colours can be the letters' there,
and the first 8 the background's. The highest bit of a background's number
makes the letters blink instead. So the help, which asks for black on white,
is black letters blinking on light grey.

### Letters over the picture

`set.text.attribute` chooses the colours for `display`. Over a picture
there are only two ways (`0x7728`): with a background of 0, letters of the
foreground's colour on black; with any other, black on white.

`clear.lines` and `clear.text.rect` clear whole cells: black for colour 0,
white for any other (`0x77d2`).

Past the last cell of a row, writing goes on in the next one, from the
first column. In the last row it goes on in the same row (`0x2a32`).

## In Reluva

`layOutText` lays out a message, its values given by a `TextValues`.
`Screen` writes, clears, and opens and closes windows. The letters are
Reluva's own
([cell-font.md](../../../../../common/graphics/cell-font.md)).

These differ on purpose:

- A message too long for a window is cut to 19 lines.
- The original goes on to print a laid-out message as a format of C's, so a
  `%` kept with `\` can still be taken for a code, as in `\%s`. In Reluva
  it's shown as it is.
- The text screen is of the same 320 by 200 pixels as the game, with the same
  letters, and nothing blinks on it.
- After a line break in a message, the original can still break the next
  line at a space before it, which shows a window of the wrong size
  *(from the code)*. Reluva doesn't.

But for the text screen, none of these shows in this game.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given.
- **How it was checked:** the original was run in DOSBox with scripts of
  our own that show messages at random, in windows, placed and not, and
  written over cleared cells
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#comparing-with-the-original-in-dosbox)).
  320 screens were compared with Reluva's: every pixel outside the letters,
  and for each letter that DOSBox showed one shape for it, always the same,
  and unlike the others'. 313 were the same. The other 7 have a `\%`
  before a letter of C's formats, or end in a `%`.
- The game's own messages, its help, its status line and the question before
  a new game were compared with recordings of the original
  ([TESTING.md](../TESTING.md#against-the-original)).
- `agi.unit.text` and `agi.unit.screen`, on made-up messages.

## Open questions

- Characters past 127, and those under 32 but for the line break: this game
  has none.
