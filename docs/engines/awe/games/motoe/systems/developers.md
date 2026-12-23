# Murder on the Orient Express: the developers' mode

> **Status:** done · **Code:** `src/engines/awe/game/scene_developer.cpp`, `src/engines/awe/game/scene_saves.cpp` (the code's box), `src/engines/awe/games.h` (`DeveloperMode`) · **Checked against:** the code (`motoe.exe`, English 1.0; `euts.exe` beside it) · **Confidence:** from the code unless marked

## Overview

The release keeps a mode of the developers', reached by a code typed in
a box F12 opens. With it on, F shows the frame rate, Ctrl and a letter
list the story's values, a digit on the main menu picks the act Play
starts, and the main menu shows the developers' buttons. Evil Under the
Sun has the same mode, with a fourth list and another build
([../../euts/systems/developers.md](../../euts/systems/developers.md)).
And Then There Were None has none: `ac.exe` holds no code.

## How it works

**The switch** is `[0x48b084]`, 1 in the file and written only by the
code's box (`0x432d23`). The `master` condition reads it, holding while
it is 1 (`0x408409`): the main menu's ten `!master` buttons show only
with the mode on. Nothing turns it off again but quitting.

**The box** (`0x4329e0`, from F12 at `0x4166ef`, once no box is up) is
the yes/no popup's (`0x432930`) in its third mode: `interface.txt`'s
`code` ("Enter Code") as the question, `ok` and `cancel` as the words.
- Drawn (`0x432d60`): the question's foot at 364, centred; what is typed
  centred on the middle row of the screen, `(768 - h) / 2`;
  `elements\interface\menus\cutouts\caret.tga` after it, or centred if
  nothing is typed, blinking every 0.33 seconds (`0x432612`); OK centred
  in m pixels ending at 492 and Cancel in m from 532, at y 404, m the
  wider word. The fonts and colours are the yes/no box's.
- Clicked (`0x4330c0`, the same function as the yes/no box's): on the
  row at 404, but at Yes's and No's places (482 and 542), so a click
  lands ten pixels left of OK and right of Cancel.
- Keys (`0x432790`, key repeats ignored): Escape puts it away, Enter
  plays `select2` and answers. Letters and digits are added as their key
  codes, so in capitals, and Space as a space, up to 31 and no wider
  than 225 pixels; Backspace and Delete take the last off.
- The answer (`0x432c70`): the text against `semagewa` ("awegames"
  backwards), in any case. If they match, the switch is cleared and
  the scene's objects are tested again (`0x436280`, what `update` does,
  `0x40b4be`), so the main menu's `!master` buttons show at once.

**The yes/no box's keys**, in the same function: in its yes/no mode the
first letters of `yes` and `no` (`Y`, `N`) answer as Enter and Escape
(`0x4327c3`, `0x4327e9`), and Enter, or `Y`, plays `select2` before the
answer.

**F** (`0x41651f`), before any other key and with Ctrl or not, flips the
frame rate shown (+0x19c), unless the interface's flag at +0x14fc is
set (not traced). It is
counted over each second and drawn as "%.02f fps" centred across the
top at y 5, centred by the width of "100.00 fps" so it doesn't move
(`0x414e40`).

**Ctrl and S, T or A** (`0x416607`) flip three lists, each on its own,
and the key goes on: Ctrl and S also opens the save screen. They are
drawn in `fonts.txt`'s fourth style ("debug info") and fifth colour
("debug text"), from (5, 0), a row every 15 pixels, a new column 200 on
when the foot is reached:
- T (+0x150): the number tags, "`<name>` = `<value>`", except those
  whose name holds `.ac2`; the column's foot at 750.
- S (+0x154): the text tags, "`<name>` = `<text>`", foot at 590.
- A (+0x15c): a column for each character (`NPCX`, `PCXX`): its file's
  name after the last `\` at y 10, then the animations it has playing,
  one every 15 pixels from 25; the next column the name's width and 10
  on.

**The build** (`0x415266`): with the mode on and the frame rate off,
"11.05.06 Build" centred across the top at y 5, in the seventh style
("inventory item descriptions") and the twelfth colour ("highlighted
popup menu text").

**The act** (`0x416700`): on the main menu, with the mode on, a digit
sets the act Play's bare `act` starts (`[0x48b088]`; 0 is the tenth)
and A to H its letter (`[0x48b08a]`).

## In Reluva

- `GameInfo::developer` (`DeveloperMode`): the code, the build, and
  Evil Under the Sun's differences. F12 opens the box only where the
  launcher doesn't take it: its Screenshot Shortcut is F12 by default, so
  set it to F11, Print Screen or Disabled (Game Settings) to reach the
  box. In `reluva-viewer`, which has no such shortcut, F12 in a game opens
  the box and Shift+F12 saves a screenshot.
- The yes/no box takes `Y` and `N` and plays its click on Enter, as the
  game does (`YesNoLayout::initials`).
- The lists walk the story's lists in their order, the order the values
  were first set ([saves.md](saves.md#the-lists)); after the code the
  scene's objects are tested again.

## Sources and checks

- The code at the addresses above, against Evil Under the Sun's.
- `awe page-shot` with `-3d`: F12 and the code typed in a game; the
  build line, the frame rate and the lists drawn (see Evil Under the
  Sun's page).
