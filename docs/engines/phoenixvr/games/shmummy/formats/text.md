# The Mystery of the Mummy: text lists (`.txt`)

> **Status:** decoded · **Code:** `src/engines/phoenixvr/formats/text.cpp` · **Checked on:** the English release's ten `.txt` files · **Confidence:** confirmed from game.exe's code and the scripts

## Overview

What the game shows in words is in plain text files under `data/EN/`,
an entry a line. There are four for the whole game and one for each
level:

| File | What its lines are |
|---|---|
| `data/EN/items.txt` | The inventory's things, by the number `add_item(variable, n)` gives them: 3 is "Seal", 13 "Piece of bandage" |
| `data/EN/winmsgs.txt` | The main menu's questions: leaving the game, loading, saving |
| `data/EN/tips.txt` | The menus' buttons: "OK", "Cancel" |
| `data/EN/msgs.txt` | Empty in the English release |
| `level<n>/data/EN/msgs.txt` | That level's messages, by the number `display_message(n)` gives them: Holmes's thoughts, "Unlocked", "It's locked" |

## Layout

ASCII, a line an entry, lines ending in CR LF, the last with no line
end. Blank lines, and lines of only spaces, hold the place of an entry:
the numbers after them don't move. Trailing spaces are kept.

A level's message can end in `&` and a number: how many times it may be
shown. 36 of levels 3 and 4's messages end in `&1`, thoughts said once
("Oh, I hope it is not a trap! &1").

## Behaviour

- **The numbers start at 1.** `display_message(n)` shows line *n*, as
  `add_item` names line *n* of `items.txt`; `display_message(0)` takes
  the text away. An item's line is shown only as its name in the
  inventory, under the grid, for the item in the hand; its picture is
  the sprite of its variable's name, not chosen by the number
  ([inventory.md](../systems/inventory.md#an-item)).
- **`display_message(n, seconds, ...)`**: the time is a float, 5 when
  it's left out; up to five more numbers can follow: the colour, the
  font and the place ([messages.md](../systems/messages.md)).
  A number past the list's end does nothing: the text on screen stays.
- **Shown so many times:** a message's text is the part before its `&`.
  When the number after it is above 0, each showing counts it down, the
  last leaving −1, not 0; at −1 the message does nothing, as one past
  the end. 0, or no `&`, is always. The count is kept in the list, as
  text, in memory (0x42e270), and a saved game keeps each line's that
  has one, −1 for the others (0x410007, [save.md](save.md)). Run under
  emulation with the hall's first message given `&3`, a save made after
  it was shown kept 2 for it.
- **Line ends:** a CR ends a line, and the byte after it is skipped
  whatever it is; an LF alone ends one too. A line is read into a buffer
  of 4,096 bytes (0x42e8c0), which a longer one would overrun; the
  release's longest is far shorter.
- **Comments:** each line is split at the separator with `strtok`, and
  one whose first part starts with `//`, or that has no part, only
  `&`s, adds no entry, so the numbers after it move up (0x42e9e8 to
  0x42ea01, 0x42eabb); an empty line keeps its place (0x42e910). Every
  list the game makes, its messages', `items.txt` and the rest, is given
  the same settings: `&` to split, `//` to skip, and no part lowercased
  (the flag for that, +0x22, set and then overwritten by the comment
  mark's ending zero; 0x407ff0, 0x40804f, 0x41e42d). No line of the
  release starts with `//`.

## In Reluva

`src/engines/phoenixvr/formats/text.cpp` splits a file into its entries
(`parseTextList`) and finds the one a script names (`textEntry`); a
level's messages are read with their counts (`parseMessages`) and
shown as `display_message` shows them (`showMessage`).
`parseTextList` leaves out the comments and the lines of `&`s alone, as
the game does. `reluva-tool phoenixvr text <file.txt>` lists them numbered;
`reluva-tool phoenixvr files-check <game folder>` reads every list,
picture and sound.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump
  ([research/game-exe.md](../research/game-exe.md#text-lists)): the
  reader at 0x42df60 reads the whole file and splits it at 0x42e860; the
  command at 0x412740 takes the number, and asks the level's list for
  entry *n* − 1 when it isn't 0; the level's list is made with `&` as
its separator (0x407fd9), and the handler reads an entry's second part
as a number, giving up when it is below 0 and writing it back less one
(0x412847, through 0x42e270, which writes it as decimal text), 0
written as −1 *(confirmed)*. The scripts agree: using
  a key shows 3 ("Unlocked"), a locked door 16 ("I need a key to open
  that door."), and the items' numbers name the things the scripts'
  variables are for (`I_FORK` 34, "Fork") *(confirmed)*.
- **How it was checked:** every list of the English release read
  (`files-check`); every number in the scripts' `display_message` calls
  is in its level's list. Three of them name a blank line: two are in
  comments, and level 2's 85, after the bath's movie, is blank in the
  file. The unit tests (`phoenixvr.unit.text`).

## Open questions

None.
