# Mixed-Up Mother Goose: keys and typing

> **Status:** done · **Code:** `src/engines/agi/controls.cpp`, `src/engines/agi/game/input.cpp`, `src/engines/agi/game/typed_words.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

The child is walked with the arrow keys, and everything else is a key or a
menu. The player types only a name for a new child, and "yes" to start
again.

## How it works

### The queue

What the player does waits in a queue until the game takes it. It is one of
three things:

- a **direction**, from an arrow key or the number pad, 1 to 8; and 0 when
  it's let go, once the scripts have asked for keys to be held
  (`hold.key`), which this game does as it starts;
- a **key**, as the PC's BIOS gives it: a character, or a scan code for a
  key without one;
- a **controller**, a number that a menu's item or a key stands for.

It has room for 19, and what doesn't fit is lost *(from the code)*.

The keyboard is looked at once a tick, but letting an arrow go is put in the
queue at once, by the interpreter's own keyboard interrupt (`0x5fdc`). So a
quick tap can come to nothing, if both come within a cycle. Or it can go on
after it's over, if it was let go before the tick that sees it pressed
*(from the code)*.

### What the game takes

Once a cycle all that's in the queue is taken (`0x357a`):

- A direction goes to variable 6. The one the child already goes in stops
  it instead.
- A key is looked up among those the scripts gave to a controller with
  `set.key`. If it's one, that controller is set for this cycle, for
  `controller` to ask about. If not, its character goes to variable 19.

`have.key` asks for a key at once, in the middle of a cycle, and takes it
from the queue; directions and controllers before it are lost (`0x9be`).

### The game's keys

Logic 101 gives keys to controllers.

| Key | What it does |
|---|---|
| *F1* | Help |
| *F2*, *Ctrl+S* | Sound on or off |
| *F5* | Puts away the game (saves it) |
| *F7* | Begins where one left off (loads it) |
| *F9* | Begins a new game |
| *Alt+Z* | Quits |
| *Esc* | Opens the menus |
| *+* or *=*, *-* | Louder, quieter: variable 23, which only the sound chip of a Tandy or a PCjr heeds ([sound.md](sound.md#loudness)) |
| *Ctrl+J* | Sets up a joystick *(from the code)* |
| *Ctrl+R* | Changes a CGA between its two monitors *(from the code)* |
| *Alt+D* | Nothing: no script asks about it *(from the code)* |

### Typing a line

`get.string` writes its question and lets the player type after it
(`0xc44`, `0xda9`):

- The cursor is the letter given to `set.cursor.char`, here `_`, and is
  shown while the game waits.
- *Backspace* takes back a letter, and *Ctrl+C* or *Ctrl+X* all of them.
- *Enter* keeps the line. *Esc* leaves it empty.
- No more letters are taken than the command says.

Time goes on meanwhile, but no cycle does, so nothing moves.

### Understanding it

`parse` finds a line's words in `words.tok` (`0x1956`, `0x18aa`):

- Spaces and `,.?!();:[]{}` end a word. The apostrophe, the backquote, `-`
  and `"` are left out of it.
- The longest run of words that `words.tok` has is taken. "a" and "i" by
  themselves are passed over, and so are words of group 0.
- At the first that isn't known it stops, and variable 9 has which one it
  is.
- Flag 2 is set if there was any word.

`said` is true if the words typed are of the groups it's given, one by one
and all of them (`0x95c`). Group 1 stands for any word, and 9999 for all the
rest *(from the code)*. When it's true it sets flag 4, and no other `said`
is true until the next line.

## In Reluva

`InputQueue` is the queue and `KeyMap` what `set.key` gave. `Controls` turns
the player's keyboard, mouse and controllers into what goes in the queue, by
the actions of *Game Controls*: the eight directions, *Enter*, *Esc*, and
each of the game's keys above but the last three.

| Action | Keyboard | Controller |
|---|---|---|
| Walk up, right, down, left | Arrow keys, number pad | D-pad, left stick |
| Walk slantwise | *Page Up*, *Page Down*, *End*, *Home*, number pad | Two directions together |
| Choose, or close a message | *Enter* | The lowest of the four buttons |
| Menu, or cancel | *Esc* | *Start* |
| The game's other keys | As in the original | None |

- **Two arrows together walk slantwise.** In the original the last one
  pressed counts.
- **A quick tap always counts,** for one cycle: a direction isn't let go in
  the queue until the game has taken it.
- **While a line is typed**, the keys bound to actions only type.
- **A key that no action has** still types its character, as any key does in
  the original.
- *Ctrl+J* and *Ctrl+R* do nothing: a controller needs no setting up, and
  there's one display.

`findWords` and `said` do the understanding.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given; logic 101
  for the keys.
- **How it was checked:** walking, *Esc*, *F1*, *F2*, *F5*, *F9*, *Alt+Z*,
  a name typed and "no" at the question before a new game, all against
  recordings of the original
  ([TESTING.md](../TESTING.md#against-the-original)).
- `agi.unit.input` and `agi.unit.typed_words`.

## Open questions

- None known.
