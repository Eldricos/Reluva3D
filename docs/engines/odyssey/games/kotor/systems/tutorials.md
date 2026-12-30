# Knights of the Old Republic: tutorial windows

> **Status:** partial · **Code:** `src/engines/odyssey/game/chargen_menu.h`, `src/engines/odyssey/game/tutorial_windows.h`, `src/engines/odyssey/gui/message_box.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `tutorial.2da`, `confirm.gui`, `dialog.tlk` and the Endar Spire's modules · **Confidence:** from the code unless marked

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

### Who asks for one

0x5f03f0 is the general way in, through 0x5ea7e0, and it asks 0x627c50
and 0x623680 before it shows the row *(from the code)*. Each caller
pushes the row it asks for *(from the code)*:

| Row | Label | Asked at |
| --- | --- | --- |
| 41 | `Party_Selection` | 0x6b95e4, the party selection screen ([party.md](party.md)) |
| 17, 18 | the skill and feat screens' | 0x6ef2bb, 0x6ed857 |
| 9, 40, 42 | by a script | 0x547020, below |

and 0x6e252b row 10, 0x6afbce row 20, 0x6b2f59 row 11, 0x69056a row 13,
0x69063a row 39, 0x6a9dd2 row 36, 0x61f4d9 row 12, 0x61e8fb row 14,
0x65f448 row 15, 0x5f6d80 row 21, 0x612d6e and 0x612d8c rows 35 and
34, 0x614400 and 0x614483 rows 0 and 1, 0x619ad4 row 7, 0x619c69 and
0x61a1e2 row 6, 0x67efd1 and 0x6807f1 row 33, 0x684d9f to 0x68788e
rows 5, 6 and 32, 0x60b831 row 3, 0x6eb9db row 19, and 0x6f16cb row
16, which screen each is in not traced.

`ShowTutorialWindow`, routine 517, is 0x547020: its number 0 asks for
row 9 (`Start_Swoop_Race`), 1 for row 40 (`Return_To_Base`) and 2 for
row 42 (`Movement_Keys`), as `nwscript.nss`'s `TUTORIAL_WINDOW_`
constants name them; any other asks for none *(from the code)*.

In the Endar Spire only `k_pend_pctut` calls it, with 2, from the
`OnEnter` of `nulltrigger.utt` (tagged `NullTrigger`) when the one
entering is the first player character *(confirmed)*. `end_m01aa`'s
GIT places that trigger in the first room, at (22.33, 22.96), so the
movement keys' window, 49121, comes as the player first walks into it.
The party screen's, with its two messages, 47886 and 47887, comes as
Trask joins.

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
- In play, `TutorialWindows` (`game/tutorial_windows.h`) shows a row
  over the area by the same rules, its message box `MessageBox`
  (`gui/message_box.h`), with the option from `swkotor.ini`. The party
  selection screen asks for row 41 as it opens, and the world takes
  `ShowTutorialWindow` by the numbers above and
  `SetTutorialWindowsEnabled`; with that off, none asked for shows,
  as what it holds back isn't traced *(guessed)*. A row asked for while
  another is up waits until it closes *(guessed)*. The rows shown, and
  the switch, go on from one module to the next with the party
  ([party.md](party.md#in-reluva)). While one is up it takes every
  event, and the area's creatures stand still *(guessed)*; its button,
  or Escape, shows the next message or closes it. The render tool prints
  `tutorial: row <row>, message <index>` while one is up.
- **What's guessed:** the icon's box, 32 square, 8 from the panel's top
  and centred; the flag of the feat step taken as set; the message's
  lines drawn as the row's text says (centred), from the list's
  padding.
- Not yet: the other rows, with the screens and events they're for
  (phases 9 and 10); character creation's windows and play's are kept
  apart, and the rows shown aren't kept in a saved game.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the 1.0 release's `tutorial.2da`, `confirm.gui` and `dialog.tlk`.
- **How it was checked:** `odyssey.unit.menus`'s `message box` case
  fits the 1.0 release's layout to messages of one line, of many and of
  too many, with one and two buttons and an icon; the game-files
  test's `menus` step makes a Custom Character through both windows and
  through the two steps again, with no window the second time; the
  skill and feat steps drawn at 800 x 600. `odyssey.unit.menus`'
  "tutorial windows" case shows a small table's rows: one of two
  messages and an icon through Continue and OK, one of none, each once,
  none while one is up, and none with the option off;
  `odyssey.unit.scripts`' "world tutorial windows" case runs
  `ShowTutorialWindow` with 2 and 7 and `SetTutorialWindowsEnabled`.
  `reluva-tool odyssey mainmenu ... key run:k_pend_traskdl29@end_trask
  ms:300`, at 800 by 600, draws the party screen's window over it, and
  `click:398,384` its second message.

## Open questions

- What the word at +0xb4 and 0x623680 hold back a window for.
- What sets the feat step's bit 4.
- Whether the rows shown are kept in a saved game.
- How the original draws the icon and the message, to set beside a
  screenshot.
