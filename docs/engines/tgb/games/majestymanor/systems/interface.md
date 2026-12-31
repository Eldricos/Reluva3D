# The Haunting of Majesty Manor: the interface

> **Status:** partial · **Code:** `src/engines/tgb/interface/`, `src/engines/tgb/program.cpp` · **Checked against:** the original running, its screens and its log · **Confidence:** confirmed unless marked

## Overview

Everything on the screen but a room's things is made of controls:
objects in one another, each with a place, a size and a profile that says
how it looks. The scripts make them, and are told what the player does
with them.

The screen is 1024 x 768, on the whole display. Numbers here are pixels.

## How it works

### The canvas

`Canvas` holds what fills the screen, and over it dialogs, each on a
layer.

- **`setContent`** puts away all that's there, dialogs too, and makes the
  new control as large as the screen. A dialog keeps its own
  size.
- **`pushDialog`** puts a control in front of those of its layer and
  behind those of higher ones. It wakes, and then its `onDialogPush` is
  called. It may push another as it wakes, which is then in front of it.
- **The keys** go to the first control in it that Tab stops at. Without
  one they stay where they were, behind it.
- **`popDialog`** calls `onDialogPop`, and then the control sleeps. If it
  had the keys, they go back to what had them last in what's now in front.
- **A text box is told** that it lost the keys, and runs its `validate`,
  only if another control takes them: not when it's hidden, deleted, or
  goes with its page.
- **Waking and sleeping:** the controls in one are told before it is.
- **Pictures and buttons with pictures** become active each time they wake,
  even if a script had turned them off. Other controls stay as they were.
  The game relies on it: it turns off *Hint* and *Map* as a room is done,
  and never on again.
- **Nothing is cleared** between frames: what no control covers stays as
  it was.

### What a control does with the mouse and keys

- **A button** acts when the mouse is let go on it: `onClick`, then its
  command. One that stays down (`ToggleButton`, a check box) sets its
  variable first.
- **A text box** runs its command after each change. Its variable still has
  the text from before then. Return runs `altCommand`, Escape
  `escapeCommand`, and `validate` is run when it loses the keys, but not
  to a dialog. Tab and Shift+Tab go to the next box and the one before.
  Down empties it.
- **A list** calls `onSelect` with the row's number and text. A second
  click soon after calls `onDoubleClick`, and then runs `altCommand`.
- **A slider** runs `altCommand` each time the mouse moves it, and its
  command once it's let go.
- **A fading picture** calls its `click` when it's pressed.

### Fading pictures

`GuiFadeinBitmapCtrl` comes up from black, waits, and goes back to black,
evenly, by the clock from when it wakes. `done` is 1 after all of it. It's
set to 0 on waking: the game's screens are saved with it as 1.

### Pictures

- **Stretched** pictures are mixed from the four pixels nearest, from
  the middle of a pixel to the middle of the next.
- **`GuiChunkedBitmapCtrl`** is drawn in squares of 256 x 256 of the
  picture's own pixels. Each goes to its share of the control, rounded
  down, and is stretched by itself.

### Themes

A profile's picture holds the parts of a control, apart by lines of the
colour of its first pixel. They're found in rows, and in a row by its own
height.

| Control | Its parts, in order |
|---|---|
| Any with a border below 0 | Nine: corners and sides, by rows. The middle isn't drawn, but a text box's is. With -2, eight, without a middle |
| A button | Nine for each of: as it is, pressed or on, under the mouse, and off |
| A check box | Off, on, and each when it can't be used |
| A slider | The track's ends and middle, and the button: as it is, and under the mouse |

### Text

- **A line** is drawn from the pen, each letter by its place and advance
  in [the font](../formats/uft.md#a-letter).
- **A text box's** text is 3 from its left side if the profile gives no
  `textOffset`. It can go by the right or be in the middle, too.
- **A window's bar** is bright if the keys go to something in it, or to
  nothing at all, and plain if they go elsewhere. A click on it gives them
  to the first control in it that Tab stops at.
- **A window's title** is in the middle of what's left of its width less
  6, and then moved by `textOffset`.
- **A button** shows its `setText` in the capitals that the scripts first
  used for that word: `Add` may come out as `add`.

### Pages of text

`GuiMLTextCtrl` shows text with tags. Those Reluva knows, all
that the game uses among them:

| Tag | What it does |
|---|---|
| `<font:name:size>` | The font from here on |
| `<color:rrggbb>`, `<linkcolor:rrggbb>` | The colour of text, and of links |
| `<just:left>`, `right`, `center` | The side the lines go by |
| `<bitmap:name>` | A picture, that the text goes beside |
| `<br>` | A new line |
| `<lmargin:n>`, `<rmargin:n>`, with `%` for a share | The room at the sides |
| `<tab:n,n>` | Where tabs go to |
| `<spush>`, `<spop>` | Keeps all these, and goes back to them |
| `<shadow:x:y>`, `<shadowcolor:rrggbb>` | A shadow |
| `<a:...>`, `</a>` | A link, underlined |

- **Lines break** after a space, or in a word longer than the line. A
  space right at the end isn't shown.
- **A piece is measured without its last letter**, so what follows a tag
  starts over it. The game's texts have spaces there.
- **Letters of a line** stand on the foot of the largest font in it.

### The mouse pointer

A `GuiCursor`'s picture is drawn with its `hotSpot` at the mouse, and
moved up and left by `renderOffset`, in widths of the picture both ways.
All of the game's have an offset of 0.

## In Reluva

- **`Painter`** draws by the processor, blending as the graphics card
  does. `Interface` gives the scripts the classes of controls, a file for
  each kind.
- **`Program`** is the whole: scripts, screen, keys and mouse. The engine,
  the tests and `reluva-tool tgb play` run the same one.
- **The pointer** is the system's, with the game's picture.
- **Fonts:** a letter or font that the game doesn't bring is taken from
  the nearest size it does, or from its Arial.
- **Rooms** are in a control of their own ([rooms.md](rooms.md)).

## Sources and checks

- **Where the facts come from:** pages of controls of our own, shown in
  the original and photographed; its log; the game's scripts and pictures.
- **How it was checked:** Reluva showed the same pages, and each pixel was
  compared.
  - The game's own screens, 31 of them: 26 are the same everywhere to
    within 2 levels in 256. Two show the rooms' window, which without a
    room has an outline in the original, and in two the mouse was
    elsewhere. The last is off at 2 pixels.
  - From the logos to the choice of rooms: the scripts load in the same
    order, and the screens differ only in the pointer and in what the
    game draws lots for.
  - 41 steps of clicks and keys over buttons, text boxes, a list and a
    slider, and of dialogs put up and taken away: the scripts are told the same things in the same order
    (`tests/engines/tgb/data/scripts/controls.cs`).

## Open questions

- **The middle of a stretched theme part** is up to 8 levels off in the
  original's buttons and sliders. The game shows none so large.
- **Borders 2, 3 and 4** have colours of their own, which the game doesn't
  use.
- **Text by the right side** wraps oddly after a tag in the original. The
  game has none.
