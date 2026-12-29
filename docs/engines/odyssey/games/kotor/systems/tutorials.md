# Knights of the Old Republic: tutorial windows

> **Status:** partial · **Code:** `src/engines/odyssey/game/chargen_menu.h`, `src/engines/odyssey/gui/message_box.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `tutorial.2da`, `confirm.gui` and `dialog.tlk` · **Confidence:** from the code unless marked

## Overview

The game explains some screens and events the first time they come,
each in a small window with a message and a button. `tutorial.2da`
has 43 of them; character creation shows two.

## How it works

### The table

`tutorial.2da`'s rows have a `label`, up to three strrefs in
`message0` to `message2`, and an `icon`, a picture's name. The program
holds the table at +0x118 of its tables (0x5c0c6a). Row 17,
`Enter_Skill_Screen_Char_Gen` (41885), and row 18,
`Enter_Feat_Screen_Char_Gen` (41886), are character creation's; both
have the icon `lbl_icn_abi3`.

### When one shows

0x627c50 lets a row show when the game options' bit 2 is set (the
`Tutorial Popups` switch, read at 0x6743a5), the row is below 43, its
bit in a field of 43 bits (+0xba8 of the object that holds it) isn't
set yet, and the row has a `Message0` (0x6a6fb0). Two more conditions
aren't traced: a word at +0xb4 that must be 0, and 0x623680's answer.
Showing it sets its bit (0x627d26), so each shows once: the field is
the game's, so not again while it runs *(from the code)*; whether it's
kept in a saved game isn't traced.

- **The skill screen** asks for row 17 as it opens (0x6ef2a0), so the
  window comes over it.
- **The feat screen:** the step asks for row 18 (0x6ed830), and when
  the window will show, opens the feat screen only as it closes
  (0x6ed540); otherwise at once. It does this only with a flag's bit 4
  set (+0x19f4 of the step's object), which isn't traced.

### The window

The window is the `confirm` layout's, a message box (0x61f4e0): its
panel, `LB_MESSAGE`, `BTN_OK` and `BTN_CANCEL`. For a tutorial
(0x6a7480) it has one button, which reads 38623 "Continue" while
another message follows and 1580 "OK" for the last; the button shows
the next message, and after the last closes the window. A row's icon
is drawn above the message.

The box is fitted to its message (0x61d960), from the layout's sizes:

1. With an icon, the panel is 32 taller, the message 32 lower, and the
   panel 16 higher. With one button, the panel is the second button's
   height and 2 shorter, and half that lower.
2. While the message's lines don't fit in `LB_MESSAGE`, less its
   padding at the top and the bottom: if the panel is over 160 high and
   less than 440 wide, it's 40 wider and 20 further left, as is the
   message; otherwise, while it's less than 280 high, it's a line
   taller and half a line higher, as is the message. Past both, the
   list's scroll bar shows the rest.
3. The lines are as wide as the list's row (`PROTOITEM`), which leaves
   the scroll bar's room.
4. `BTN_OK` goes 4 under the message, `BTN_CANCEL` 2 under it, each
   centred across the panel (0x61dda9).

## In Reluva

- `placeMessageBox()` (`gui/message_box.h`) fits the layout as above.
- `CharacterCreation` reads `tutorial.2da` and shows rows 17 and 18 as
  above, with the option read from `swkotor.ini`; while the window is
  open it takes every event. Each shows once in a character creation.
  The same window shows the ability and skill screens' complaints, with
  OK, and the skills' question, with OK and Cancel
  ([chargen.md](chargen.md#skills)).
- **What's guessed:** the icon's box, 32 square, 8 from the panel's top
  and centred; the flag of the feat step taken as set; the message's
  lines drawn as the row's text says (centred), from the list's
  padding.
- Not yet: the other 41 rows, with the screens and events they're for
  (phases 7 and 10), and the field of rows shown kept for a game.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the 1.0 release's `tutorial.2da`, `confirm.gui` and `dialog.tlk`.
- **How it was checked:** `odyssey.unit.menus`'s `message box` case
  fits the 1.0 release's layout to messages of one line, of many and of
  too many, with one and two buttons and an icon; the game-files
  test's `menus` step makes a Custom Character through both windows and
  through the two steps again, with no window the second time; the
  skill and feat steps drawn at 800 x 600.

## Open questions

- What the word at +0xb4 and 0x623680 hold back a window for.
- What sets the feat step's bit 4.
- Whether the rows shown are kept in a saved game.
- How the original draws the icon and the message, to set beside a
  screenshot.
