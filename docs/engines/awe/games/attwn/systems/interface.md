# And Then There Were None: the interface

> **Status:** done · **Code:** `src/engines/awe/ui/dialogue_box.cpp`, `src/engines/awe/ui/game_text.cpp` (shared), `src/engines/awe/games.h` (`GameFont`, `DialogueBoxLayout`), `src/engines/awe/attwn/attwn.cpp` (this game's) · **Checked against:** the code (`ac.exe`); the dialogue box against gameplay footage · **Confidence:** from the code unless marked

## Overview

Orient Express's interface
([../../motoe/systems/interface.md](../../motoe/systems/interface.md)) is
its own: the train's cars along the top, the scrapbook, the passports and
the fingerprint cards. This game has none of those; its own are an
inventory sack, a journal, and its menus, which phase 4 of
[../PLAN.md](../PLAN.md) brings in. What both games share and this page
compares: the fonts, and the dialogue box.

## How it works

### The fonts

There's no `Text/fonts.txt`. The code adds the six font files in
`Interface/Fonts` to Windows (`AddFontResourceA`, `0x4151f6`) and makes
nine fonts of them by face name, size in points and bold (`0x40eb10`),
kept in the screen object at `+0x4` on (none of the six is a bold face,
so Windows makes the bold ones, drawn by Reluva as Evil Under the
Sun's: its `systems/interface.md`):

| | Face | File | Points | Bold |
|---|---|---|---|---|
| 0 | Arial | `arial.ttf` | 12 | yes |
| 1 | Arial Narrow | `arialn.ttf` | 12 | |
| 2 | Industrial | `innswfte.ttf` | 38 | |
| 3 | Arial | `arial.ttf` | 10 | yes |
| 4 | RulyRG | `rulyrrg_.ttf` | 14 | |
| 5 | RulyRG | `rulyrrg_.ttf` | 14 | yes |
| 6 | Arial Narrow | `arialn.ttf` | 10 | |
| 7 | Industrial | `innswfte.ttf` | 18 | |
| 8 | Industrial | `innswfte.ttf` | 24 | |

The face names are the files' own (their `name` tables): `inhswfte.ttf`
is Industrial Heavy and `rulyssc_.ttf` RulySC, neither asked for. A size is
turned into pixels as Orient Express's are (`MulDiv` by the screen's
pixels an inch, over 72: `0x40ecc7`). Text is drawn by `0x415d70`
(the font's number, its top-left corner, the colour, the text, and 0
plain, 1 outlined in black, 2 with a black shadow) and measured by
`0x415ed0`; by the numbers they're given:

| Font | Used for |
|---|---|
| 0 | the name of the object under the mouse (below) |
| 1 | the dialogue: the table loader's measure and the box (`0x431caa`, `0x434a12` on) |
| 2 | "LOADING" in the act's loading step ([acts.md](acts.md)) |
| 3 | the developers' list of tags and values (`0x415ef0`, `"%s = %d"`) |
| 4 | the journal's entries |
| 5 | the journal's tabs and sub-headings ([journal.md](journal.md)) |
| 6 | the inventory's description ([inventory.md](inventory.md)) |
| 7 | the save and load screens and the options' labels |
| 8 | the yes-or-no box, and "Please Wait" and how far in the loading step |

**The object's name** (`0x416080`): with the mouse over an object, the
first of its `listA` texts whose condition holds, else its `name`
field (`0x410250`), in font 0, outlined, colour `0xffd7c8a0`, centred
across with its foot at y 595. No object of the install has a `listA`,
and of the five with a name, the two `CHEAT` hotspots show only under
the condition `debug`, the rest can't be clicked: so nothing shows in
play, and Reluva draws none.

### The dialogue box

Drawn by `0x434220` each frame, its rows by `0x434bb0`:

- **The windows:** `interface\dialoguewin01.tga` to `03` (made at
  `0x415b2f`), one of them by the choices' rows
  ([dialogue.md](dialogue.md#the-dialogue-manager)): 90, 115 or 141
  pixels high, its top that much above the foot of the 600-line frame.
  `dialoguewin04` and `05` are the bullets, as in Orient Express.
- **A line said:** centred across the 800-pixel frame (`0x434c0a`), and
  down the box: its top at the box's top plus half what its rows leave
  (`0x4343e2`).
- **The choices:** from x 25 and 10 pixels below the box's top (Orient
  Express: 40 and 25), each `rows × row height + 4` below the last
  (`0x434460`), a bullet 14 pixels before it and 5 down (`dialoguewin05`
  for the one under the mouse); the part's choices, the character's
  extras, then the goodbye. A row that would start at y 585 or lower
  isn't drawn (`0x434bc5`). No pictures as choices.
- **The colours** are the code's, not a table's: `0xd2aa6e` for the
  choices and Narracott, `0xf2e7bd` for the choice under the mouse
  (`0x430af6`), `0xc08a6f` and `0x8f9cb0` for the others.

### The cursors

`Interface\cursor*.tga`, loaded in this order and numbered by it
(`0x4158d2`): 0 `cursor01`, 1 `cursor02`, 2 look, 3 take, 4 open, 5
walk, 6 talk, 7 listen, 8 stairs, 9 keyhole, 10 back, 11 empty, 12
operate. Orient Express's numbers run the same to 10, then operate,
shadow, up, down and empty; no object of this game's install has a
cursor above 10, so the two read alike. The draw (`0x416180`): `cursor01`
at the mouse (`cursor02` for an object's cursor 1), then an object's
cursor above 1 over it, or with an item in hand the inventory's
([inventory.md](inventory.md#picking-up-and-putting-down)).

## In Reluva

`GameInfo::fonts` lists a game's fonts when its code makes them, read in
place of `fonts.txt` (`GameFonts::load`); this game's dialogue font is
"dialogue", the rest "font 0" to "font 8" by their place.
`DialogueBoxLayout` holds the box's pictures, where the choices go, where
they stop and the colours; Orient Express's are the defaults. The
Scenes page draws this game's box so (`awe page-shot <game> scenes out.tga
"run:act 01a, talk marston a forcegen" ms:17000`).

The inventory ([inventory.md](inventory.md)), the journal
([journal.md](journal.md)) and the menus ([saves.md](saves.md)) have
pages of their own.

## Sources and checks

- **Where the facts come from:** `ac.exe`: the font set-up (`0x4151f6`
  on), the box's draw (`0x434220`, `0x434bb0`), the colours'
  assignments; the font files' `name` tables.
- **How it's checked:** the box drawn by Reluva in the Scenes page, a
  line and the choices, compared with what the code places; and with
  gameplay footage (Chapter One, 2:31 and 2:36, 640×480 scaled to the
  game's 800×600): two of 1A's lines with Narracott, as Reluva draws
  them after `start:01a` and `talk marston a forcegen`. The text's ends
  within 1 to 4 pixels of the footage's (the words' widths within 1.5 %:
  TrueType's edges against Windows'), its rows 1 to 2 pixels higher, the
  gaps between words the same. A line that fits has one space after a
  sentence's end, not two ([dialogue.md](dialogue.md#the-columns)). The
  box's pictures and colours were compared with the footage as well.
