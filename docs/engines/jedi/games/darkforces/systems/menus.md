# Dark Forces: the menus

> **Status:** done · **Code:** `src/engines/jedi/menus/`, `src/engines/jedi/game/front_end.cpp` · **Checked against:** the original running in DOSBox, every menu and all 14 briefings · **Confidence:** confirmed unless marked

## Overview

What's around the missions: the menu where a player chooses an agent and a
mission, the mission's briefing, the menu that Esc opens in a mission,
with the game's settings, and the data pad that F1 opens there. Who the agents are is kept in `DARKPILO.CFG`
([darkpilo-cfg.md](../formats/darkpilo-cfg.md)), what was set in `JEDI.CFG`
([jedi-cfg.md](../formats/jedi-cfg.md)).

Addresses are `DARK.EXE`'s.

## How it works

### From one to the next

At `0x105c5`:

1. The opening plays: scene 10 ([cut-scenes.md](cut-scenes.md)).
2. The agent menu (`0x198e4`). Leaving it leaves the game.
3. The agents are saved.
4. For mission n, by a table (`0xe499b`): scene n × 100, the briefing, the
   mission, and scene n × 100 + 50. A scene that isn't in the list is passed
   over: only missions 2, 5, 6, 8, 10 and 14 have one before them. The last
   mission is followed by the ending too *(from the code)*.
5. A briefing cancelled, or a mission given up, goes back to the agent
   menu. One finished goes on to the next *(from the code)*.

### What they share

**Pictures.** Each menu is an `ANIM` ([anim.md](../formats/anim.md)) whose
frames say where they go. The first is the menu itself; each button has one
for up and one for down; and some aren't drawn, but say where a list or a
text goes.

| Menu | Pictures | Buttons, by their numbers |
|---|---|---|
| Agents | `AGENTMNU.LFD`: `agentmnu` | 100 new, 110 remove, 120 leave, 130 begin |
| A new agent's name | `AGENTMNU.LFD`: `agentdlg` | 140 take, 150 cancel |
| Remove? Leave? | The same | 160 and 180 yes, 170 and 190 no |
| Briefing | `DFBRIEF.LFD`: what the list says | 200 go, 210 and 220 scroll, 230 cancel, 240 to 260 the difficulties |
| In a mission | `MENU.LFD`: `escmenu` | 310 abort, 320 next mission, 330 return, 340 settings, 350 leave |
| Next? Abort? Leave? | `MENU.LFD`: `yesno` | 410, 430 and 450 yes; 400, 420 and 440 no |
| Configuration | `MENU.LFD`: `config` | 500 done, 510 the joystick |
| Joystick | `MENU.LFD`: `joycalib` | 550 cancel |
| Message | `MENU.LFD`: `okaydlg` | 600 OK |

**Keys.** `HOTKEYS.MSG` ([msg.md](../formats/msg.md)) lists each button's keys
by its number: letters, and others as their codes, as in `<27>` for Esc.

**The mouse.** Either button works. A button of the menu acts when the mouse
is let go on it. The ones that scroll act while they're held, the first time
after about 340 ms, and then with every frame.

**Time.** The menus look at what the player does about every 86 ms.

**Colours.** Menus use the palette in `MENU.LFD` (`menu`), and briefings their
own. The program asks for a grey, a green or white, and takes the nearest
colour in the palette (`0xb26e6`); the text of a message is always entry 15.
The writing is `font8` ([font.md](../formats/font.md)), a pixel between
letters.

**Sound.** There's none: the program silences the sounds and the music while
a menu is open in a mission or a briefing is read *(from the code)*.

### The agent menu

At `0x9062b`. The agents are on the left, by name, whatever case
(`0x905b4`), and on the right the missions that the one chosen has reached.
Each mission before the furthest has a letter for how hard it was when last
finished.

- **The arrows** Up and Down move in one of the lists; Tab, Left and Right go
  to the other. The list they aren't for has a darker bar. They stop at the
  ends.
- **The mouse** chooses a line: the 8 rows from the top of its bar, which
  starts a row above the letters.
- **As it opens,** a mission past the furthest reached, or past the last, is
  brought back to it. The agent last played is still chosen; at the start of
  the game it's the first in the file.
- **With no agents** it asks for a name at once, but only as it opens.
- **New Agent** asks for a name of up to 18 letters. One of blanks alone is
  taken as none (`0xaabe2`). The caret is there for 32 ticks of a clock of
  145.65 a second, and gone as long.
- **With 14 agents** nothing happens. The button goes once the last is made,
  and is back when the menu next opens.
- **Remove Agent** asks first. The same line stays chosen, or the first if
  that was the last (`0x8fcc9`).
- **Begin Mission** does nothing without an agent.
- **Esc** asks whether to leave.

### The briefing

At `0x946d5`. The level's line in `BRIEFING.LST`
([briefing-lst.md](../formats/briefing-lst.md)) names the background and the
palette, and the text is the `DELT` ([delt.md](../formats/delt.md)) with the
level's own name, one picture taller than what's seen of it. A level that
isn't listed gets the list's first *(from the code)*.

- **The text** is clipped to the second picture's place, in the middle
  across, and that picture is drawn over it.
- **Scrolling:** Up, Down and the buttons move it by 12 rows, Page Up and
  Page Down by 120. The most is its height less 130, and then on to more than
  the next 12.
- **The difficulty** starts as the one the agent had in the last briefing.
  What's chosen is kept whether the player goes or not.

### The menu in a mission

At `0x19c94`, over the picture of the game, which has gone grey: each pixel is
entry 63 − (r / 4 + g / 2 + b / 4) / 2 of the palette, for its colour's parts from
0 to 63 (`0x4ead8`), as entries 32 to 63 go from white to black. *Abort
Mission* gives way to *Next Mission* once the goals are reached.
Both, and *Quit to DOS*, ask first. Esc goes back to the game.

### The data pad

At `0x19f88`, which opens it, and `0x936e0`. Its pictures are `MENU.LFD`'s `pda` `ANIM`:
the background, one drawn over what a page shows, and two for each of 14 buttons. A page
has the pixels from 15, 12 to 304, 167.

| Page | What's on it |
|---|---|
| Map | The map ([display.md](display.md#the-map)), and its layer's number, in `map-nums.fnt` |
| Weapons | One picture of `DFBRIEF.LFD`'s `guns` for each the player has (`0x2f880`) |
| Items | The same of its `items` (`0x2f940`) |
| Goals | The level's own `ANIM` there: the list, and a picture over it for each goal met; and the part of the secrets found |
| Briefing | The briefing's text, scrolled as in the briefing |

Space goes to the next page, and Shift+Space to the one before. Esc and F1 close
it. On the map the arrows move it by 20 pixels, `+` and `-` make it larger or smaller by a
quarter, `[` and `]` change the layer, and Alt+Tab shows all of them (`0x93b77`).

### Configuration

At `0x920ee`. Twelve rows:

| Row | Values | Row | Values |
|---|---|---|---|
| Screen size | 10 | Status display | 2 |
| Graphic detail | 3 | Super shield | 2 |
| Ship detail | 4 | Game: sound | 10 |
| Gamma correction | 5 | Game: music | 10 |
| Mouse sensitivity | 10 | Cut scenes: sound | 10 |
| Joystick | 2 | Cut scenes: music | 10 |

- **Up and Down** choose a row, and go round at the ends. **Left and Right**
  change it, which counts at once.
- **The mouse** moves a value for as long as it's held, wherever it goes, and
  the value counts when it's let go. At x, a row of n values from left to
  right gets (x − left) × n / (right − left) (`0x90e91`).
- **A volume** of 0 to 127 shows as (volume × 9 + 63) / 127, and value v is
  set as (v × 127 + 4) / 9, both cut off to whole numbers.
- `JEDI.CFG` is written when the player goes on (`0x19ec3`).

### The joystick

At `0x9240b`. *Calibrate Joystick* asks for the joystick's middle, its upper
left and its lower right, each to be told with one of its buttons, or Space.
Done to the end, the joystick is used; left with Esc or *Cancel*, it isn't.
The menu opens again on its first row.

Where there's no joystick the original turns it off by itself as it starts.

### Messages

At `0x94388`: a text with an *OK*, its lines 9 pixels apart and as wide as the
box. The program shows one for a film it can't load: *Unable to load all items
in cutscene*, with its name.

## In Reluva

- `FrontEnd` (`src/engines/jedi/game/front_end.h`) goes from one to the next.
  A mission is `MissionPlay`'s ([moving.md](moving.md#in-reluva)).
- `Menu` (`src/engines/jedi/menus/menu.h`) is what they share, with a class
  for each: `AgentMenu`, `NameDialog`, `BriefingMenu`, `MissionMenu`,
  `DataPad`, `ConfigurationMenu`, `JoystickMenu`, `Question` and `MessageBox`.
  `MenuScreen` (`src/engines/jedi/menus/menu_screen.h`) has their pictures,
  keys and colours.
- `MenuPad` (`src/engines/jedi/menus/menu_pad.h`) has a controller move the pointer, press and leave.
- On a larger or wider screen a menu is enlarged as it is, in the middle. In a mission the level stays
  behind it at its own size (`MenuScreen::present`). Cut scenes are shown the same way.
- `PlayerFiles` (`src/engines/jedi/game/player_files.h`) reads and writes
  the two files, in Reluva's folder for the game.
- `reluva-tool jedi menus <install> <action>...` does things in the menus
  without a window, and takes pictures of them.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given;
  `HOTKEYS.MSG`; and the original running in DOSBox, driven by scripted keys
  and clicks, for what each does.
- **How it was checked:** the same keys and clicks were given to both, and the
  pictures compared, every pixel:

  | What | Pictures | The same in Reluva |
  |---|---|---|
  | The agent menu, its questions and the name's, with none, one, two, four and 14 agents, and clicks at 11 heights of the list | 64 | All, but for the caret in four, caught at another time, and the order of two agents of one name in one |
  | Every mission's briefing, at its top and its end, and others scrolled part of the way and at another difficulty | 41 | All |
  | The menu in a mission, its questions, the settings and the joystick | 16 | All, but for the joystick's row in one, turned off where there was none, and the game behind them: that was compared at the start of the third mission, where only the gun and the status bar differ |
  | A message, with the original's own text | 2 | All, but for the screen behind it |
  | The data pad, each page, its map moved, larger, smaller and on other layers | 12 | All |

  Agents and settings were taken from each to the other
  ([darkpilo-cfg.md](../formats/darkpilo-cfg.md#sources-and-checks),
  [jedi-cfg.md](../formats/jedi-cfg.md#sources-and-checks)).
- **By the tests:** `jedi.unit.menus` and `jedi.engine`, on made-up pictures
  and keys ([TESTING.md](../TESTING.md)).
