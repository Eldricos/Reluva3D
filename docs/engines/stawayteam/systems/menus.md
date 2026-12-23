# Star Trek: Away Team: the menus

> **Status:** partial · **Code:** `src/engines/stawayteam/ui/main_menu.cpp`, `src/engines/stawayteam/ui/button.cpp`, `src/engines/stawayteam/ui/font.cpp`, `src/engines/stawayteam/ui/credits.cpp`, `src/engines/stawayteam/ui/widgets.cpp`, `src/engines/stawayteam/ui/difficulty.cpp`, `src/engines/stawayteam/ui/settings.cpp`, `src/engines/stawayteam/ui/sound_options.cpp`, `src/engines/stawayteam/ui/key_config.cpp`, `src/engines/stawayteam/game/options.cpp`, `src/engines/stawayteam/game/controls.cpp` · **Checked against:** the code only; Reluva's run on the US English retail install's files · **Confidence:** from the code unless marked

## Overview

The game's menus are screens laid out by `Rules.txt`: each a
`CAnimatedMenuInfo` under `Custom Rules`, `Menu`, with its name and a
definition, an object of the menu's own class that places its buttons
and what's on its screen. The program makes the buttons, names them and
says what each does. Its other windows (the credits, the difficulty,
the settings, the escape menu) are built by a toolkit of the program's
own, which places its widgets itself. So far Reluva has the main menu,
the credits, the difficulty window and the dialog that asks before
quitting.

## How it works

### Text in the game's fonts

A font (`Cache/Fonts/<name>.seq16`, a `CFont`,
[formats/binary-object.md](../formats/binary-object.md)) has a picture
for each character from its `First ASCII` to its `Last ASCII`. The game
draws a line of text a character after another (`0x4b15b4`):

- **Nothing between characters:** each starts where the one before ends,
  so a line's width is the sum of its characters' (`0x4b1440`).
- **Characters it hasn't got** are drawn as its first; those under 20
  (hex 14) are left out (`0x4b15ce`).
- **Capitals only:** a font whose `Last ASCII` is under 95 has its text
  drawn in capitals (`0x4b15bc`). None of the retail fonts is one: all go
  to 255.
- **Cells:** a caller can give a character whose width makes a cell for
  every character, each then drawn in the middle of its cell (the
  drawing's sixth argument, `0x4b1440`, `0x4b1600`). Only two callers
  give one, `X` (`0x4d599a`) and `0` for a table of numbers
  (`0x54cc50`); the menus give none. The fonts' own `Fixed Width` (1 in
  Courier and DebugFont only) isn't what the drawing looks at, and
  Reluva doesn't use it.
- **Lines** of text that has more than one are a font's height (its
  sequence's bounds) apart, and a spacing its caller gives (`0x4b16ce`).
  The dialog's spacing isn't traced; Reluva puts none.

CFont's first property of its own, which has no name, is the row the
characters stand on: a shortcut's line goes a row under it (`0x5cd191`).
Placar Condensed's is 25, Placar Blue's 9.

### Buttons

A button has a picture for each state, `<name> Default`, `<name> Hover`
and `<name> Press`, from `Cache/Interface/Screens/<menu>/`, and a label
(`0x5ccdc0` sets it, with where it goes, its font and how it's aligned):

- **The label's place:** its top at the button's top and the text
  position's y. Centred across the button (the menus' buttons are, `push
  0x1` at `0x5036fa`), the label starts at half the button's width less
  half the label's, less the text position's x (`0x5cd0d1`); aligned
  right, at the width less both; aligned left, at the x.
- **The shortcut:** an `&` in the label isn't drawn, and the key after it
  is the button's shortcut, its place kept at the button's `+0x55`. A
  line is drawn under it while the button and its window are enabled
  (`+0x5d`, `0x409700`), whether or not Alt is held (`0x5cd148`): a row
  under the font's baseline, but inside the button, from 1 in from the
  character's left to 1 in from its right, in the toolkit's light blue
  (63,154,255, set at `0x408511`), its alpha the label's brightness.
- **Its state** (`0x4e8140`): 2 if it's disabled; else, under the
  mouse, 0 if it's held down on or checked and 1 if not; away from it, 0
  if it's checked and 3 if not. Each state has its picture (Press, Hover,
  Disable, Default).
- **Fading between states** (`0x5ccfc0`, `0x5cd290`): as the state
  changes, the new state's picture fades in, drawn at a brightness going
  from 0 to 1, over the old one's going from 1 to 0 (`0x5ccef0`); and the
  label's brightness, 0.66 plus 0.34 times a number going to 1 (states
  0 and 1) or 0 (2 and 3), so 0.66 for an idle or disabled button and 1
  for one lit (`0x5cd0fe`). Both move at the button's rate a second (the
  windows' update gets the frame's time as the mission's clock does,
  in seconds, `0x4f6482`, `0x5b598c`): at
  once (100000, `0x5ccc51`) but for the main menu's, 4 (`0x50377e`), a
  quarter of a second. Through the toolkit's brightness, 0.66 is a
  quarter of the colours.

### The main menu

The program names its six buttons, top to bottom (`0x503657`), and what
each opens (`0x503e50`):

| Button | Shortcut | Opens |
|---|---|---|
| START NEW GAME | S | A new game (`0x48be40`) |
| LOAD SAVE GAME | L | The saved games (`0x5017f0`) |
| PLAY NETWORK GAME | N | Network games (`0x5115c0`) |
| SETTINGS | E | The settings, with CONTINUE (`0x4863b0`) |
| CREDITS | C | The credits (`0x5bb410`) |
| QUIT | Q | The confirm dialog, then the game ends (`0x486fd0`) |

Their pictures are `Main Menu/Main Button Default`, `Hover` and `Press`,
334x34, and the font Placar Condensed, named by the program
(`0x50359a`). `Rules.txt`'s `CStarTrekMainMenu` places them
(`0x503d40`): the first's top left at its `Menu Pos` (155,109), each
next under the one before, `Button Spacing` (8) between them; the labels
at `ButtonText Pos` (0,5). A click plays `Interface/Main Screen
Button.wav` (`0x5036b9`), the `.ogg` of that name in `DATA.dat`'s
`Sounds/`, as all the game's sounds are: its file finder tries a name
with the other extensions it's given (`0x4ac7b0`), `Music/` its `.wav`
names as `.ogg` (`0x4d515d`), and the sounds' loader likewise with the
one it's handed (`0x56dc5a`). What's behind the
buttons is the main menu's screen ([startup.md](startup.md#the-main-menus-screen)).

### The loading screen

As the world starts a mission, loads a save or opens a map, it shows
`Interface/Loading` (640 by 480) at once and loads behind it
(`0x5c5816`, `0x4f7921`, `0x4f85e8`). On it, made with the world
(`0x5c5700`): LOADING (`0x649a48`, through the program's text lookup)
in Placar Condensed, its right end at x 500 (the drawing's fifth
argument 2, `0x4b1440`; 1 centres) and its bottom at y 363; and the
`Loading Spinner` sequence (`Cache/Sequences/Interface`). Showing it
(`0x4f7860`) draws the picture, then three times the spinner's frame at
(515, 335) and the screen; the same drawing is the loader's callback
till it's done (`0x40d5f0`, cleared at `0x4f78c0`). Each call steps the
spinner a frame, no more, toward the one its time and frame rate give,
at most once every 50 ms (`0x4f776b`, `0x4f77d1`). A recording shows it
for about 0.23 s before Mission 16's map, the spinner by LOADING's
right end
([walkthrough-recording.md](../research/walkthrough-recording.md#elsewhere)).

### The confirm dialog

Quit asks "Are you sure you want to exit the game?" (`0x640058`, through
the program's table of text at `0x503400`), in the dialog `Rules.txt`
calls `Confirm Dialog` (`CStarTrekConfirmDialogMenu`):

- **Its picture:** `Confirm Dialog/Background`, 414x127.
- **The question** (`0x487270`): in Placar Blue, named by the program
  (`0x4872b5`), not `Rules.txt`'s `Menu Font` (Bach White); centred across
  the dialog, its top at `TextCenter Pos`'s y (28), broken into lines no
  wider than the dialog less 128. `TextCenter Pos`'s x (299) isn't used.
- **Yes and No:** at `YesButton Pos` (68,88) and `NoButton Pos`
  (222,88), their pictures `Confirm Dialog/Yes ...` and `No ...` (123x19),
  their labels `&Yes` and `&No` centred, at `Text Pos` (0,4), in Placar
  Blue; a click plays their `Press Sound`, `!None.ogg`, a silence. The
  dialog's `OkButton` (146,86, `O&K`) is for dialogs that only tell. In
  Reluva one says so when a network game's host leaves, OK alone its
  default and cancel button, drawn with Yes's pictures, the data having
  none of its own *(inferred)*.

### The credits

Credits opens a window over the main menu (`0x5bb410`), which shows
through it:

- **Its picture:** `Escape Menu/Escape Menu Background` (`0x5bb625`),
  414x232, the escape menu's: its middle is black and part see-through
  (alpha 211). It sizes the window.
- **RESUME** (`&RESUME`, `0x642598`), which closes it: a picture button
  ([below](#the-window-toolkit)) on `Escape Menu/Button Background`
  (276x22, `0x5bb4f4`), at 69 across and 27 above the window's bottom
  (`0x5bb674`), its label in Placar Condensed, named by the program
  (`0x5bb4a2`).
- **The credits** roll in the area `Rules.txt`'s `Credits` gives,
  `Credit Pos` (61,21) and `Credit Size` (292x155), in Placar Blue
  (`0x5bb547`), not the `Menu Font` (Bach White).

The roll (`0x4873f0` reads it, `0x487530` draws it):

- **Its lines:** `Credits.txt`'s, up to 999 of up to 255 characters;
  those starting `/` are the file's comments and left out. Blank lines
  are kept.
- **Moving:** the lines are a font's height and 2 apart; the roll moves
  up a line's height every 500 ms (0.002 lines a millisecond), the first
  line coming up from the area's bottom. Once the last has gone up past
  the top by the area's height, it starts again.
- **Fading:** each line's brightness is `sin(pi * top / height)` for its
  top in the area, 0 to 1: dark at the bottom and top, full across the
  middle. The game sets it as a brightness for the drawing (`0x44c4f0`),
  as a level of 0 to 255 whose colours are shifted right by 5 less its
  sixths (`0x44c1e8`): darkened toward black in six steps, a 32nd at the
  dimmest, not made see-through.
- **Each line**, centred across the area, as the file's comments say:
  - `Role: Name`: with a `:` (the last, if more than one, and not the
    first character), what's before it ends at the middle and what's
    after it starts there.
  - `_Heading`: a heading, with a line under it in dark red (156,0,0).
  - `+Role`: a role, with a line under it in green (0,150,0).
  - The lines under them fade with them another way: their colours take
    the brightness's level, 0 to 255, as their alpha (`0x4876f8`,
    `0x48777c`), so they're part see-through toward the edges. The
    rectangle's fill (`0x4b6b10`, a surface's slot `0x64`) puts a colour
    of alpha 255 as it is, and moves each 16-bit pixel toward any other
    by its alpha: a quarter of it 64ths of the way in green, half that
    32nds in red and blue, rounded down (`0x4b6e3f`), as the warp's noise
    is blended ([items.md](items.md)).
- **Stopping:** nothing is drawn once the first line it would draw is
  the last line or past it (`0x4875d5`), as the last goes up past the
  top; a roll of one line never shows.
  - Anything else, as it is.

  The line under a heading or role is one pixel high, a row below the
  text's height, as wide as the text and one more (`0x48774d`).

### The window toolkit

The program's windows other than the main menu are made of widgets of
its own toolkit, each placed as it's added to its window (`0x4097f0`,
the placing at `0x40a6d0`):

- **Placing:** a widget is placed by a mode and a distance across and
  down. Of the 23 modes, those the menus so far use: 1, from the window's
  top left; 6, in the middle of the window; 7, under a given widget,
  lined up on its left; 8, under the widget added before (1 if it's the
  first); 13, right of a given widget, lined up on its top. A distance
  given counts in fifths of the font's baseline (Placar Condensed's 25:
  5 pixels each); one left out takes the window's margin (modes 1-4) or
  spacing (most others), both four fifths of its font's baseline, which a
  window can change. Windows then often move widgets to places of their
  own.
- **Windows on the screen:** the menus open their windows on the
  screen's top window (`0x409750`), nearly all with mode 6 (17 of the
  19 calls; the difficulty and saved games' windows among them,
  `0x503fe0`, `0x504016`). Mode 6 (`0x40aea0`) puts a window
  in the middle of its parent's inside: half of what's left across and
  down, each half rounded toward 0.
- **Picture buttons** (`0x5ba890`): a picture (`Button Background`), the
  label on it in the button's font, from its left at 21 and 1 above its
  top (`0x5eff58`, from the 20 and -2 the button sets at `+0x13c` and
  `+0x138`), a pixel further right and down while it's held down. The
  picture is drawn at a brightness (`0x5ba910`) that starts at 1, goes to
  0.4, and to 1 again while the mouse is over it, 2 a second
  (`0x5efe60`, `0x5f0056`).
- **Toggles** (`0x4e8620`): a box, its widest picture, square, and the
  label after it, at its right and 1 down (`0x4e89c3`); the toggle is as
  wide as both and 1 more, and as high as its highest picture
  (`0x4e8b72`). Drawn (`0x4e6310`): held down on, its `Press` picture;
  checked, its `Press` picture with a cross corner to corner, a pixel in,
  in the toolkit's grey (186,186,186, `0x4084e4`); otherwise its
  `Default` picture. Toggles can be one of a group, one checked at a time
  (`0x4e49b0`).
- **Colours:** the toolkit's widgets have their own, set as each is made
  (`0x408150`): light blue (63,154,255) and others for frames, which the
  menus so far don't draw.
- **Sounds:** the toolkit loads `UI/Button Action.wav`, `UI/Button
  Switch.wav` and `Error.wav` (`0x4082c5`); `DATA.dat` has the first two
  as `Sounds/Button Action.ogg` and `Sounds/Button Switch.ogg`. A button
  pressed is set off as the mouse is let go over it (`0x4e47c0`), or by
  the program's key 32, Space (`0x4e4890`): its sound (slot `0x140`, `Button
  Action` unless it has its own) and then its action (`0x4e4ab0`).
  `Button Switch` plays as a group of tabs or toggles changes to another
  (`0x40786f`, `0x407bd8`) and as a check box changes (`0x4e64b0`).
  Coming over a button does nothing (`0x5d2330`). Reluva plays Button
  Switch as the difficulty window's level changes, as the keyboard
  screen's tabs change, and as the settings' and keyboard screen's check
  boxes change.

### The program's keys

The program's message loop (`0x5fa800`) turns a key pressed into the
program's own number for it (`0x5fa470`, a switch on the Windows key code,
its table at `0x5fa768`) and a typed character into its character code
(`0x5fa948`): Tab 9, Home 5, Up 6, Page Up 7, Down 10, Left 11, Right 12,
End 14, Page Down 15, Insert 16, Delete 17, F1 19, F4 20, F7 21, F8 23,
F10 25, F11 26, F6 28, F9 29, F12 30, and the digits their characters,
these and Tab only with Ctrl held (`0x5fa4b2`, `0x5fa4e5`); others none. Enter (13), Esc (27), Space (32) and the letters come as
typed characters. The scan code is kept too (`0x4e8ec0`).

- **The focus:** a window hands a key to the child that has its focus
  (`0x409250`); Tab gives the next child the focus, with Shift the one
  before.
- **Shortcuts need Alt:** the key goes first to the window's shortcuts
  only while Alt is held (`0x406fcc`, slot `0x40`), then to its keys
  (slot `0x3c`). A shortcut (`0x4093e0`) matches a child's key in upper
  case; an enabled one gets the focus and is pressed, a disabled one
  plays `Error.wav`. Without Alt, a letter is only the focused child's.
- **A dialog's keys** (`0x401e00`, the menus' own windows' key handler
  after the toolkit's): Up or Left gives the child before the focus
  (`0x409ba0`), Down or Right the next (`0x409b60`), as Shift+Tab and Tab
  do; Enter presses the child with the focus, or else the dialog's
  default button (`+0x11c`); Esc presses its cancel button (`+0x120`).
  The children make a ring: the one with the focus is moved to its
  start (`0x409a70`), and the next or the one before is the nearest
  that takes the focus (`+0x59`) and is shown (`+0x5c`), round past the
  end (`0x409be0`, `0x409c30`); a window's children are kept in the
  order they're made, each put at the end (`0x409869`). Most dialogs
  give their default button the focus as they're made (`0x409a70`: the
  confirm dialog's, `0x4871e9`; the difficulty window's, `0x48c1b3`; the
  settings', `0x486adc`; the credits', `0x5bb620`; the escape menu's,
  `0x5bae31`); the main menu, the sound window and the End Game Menu
  give none, so the focus is on their first child made: the main menu's
  START NEW GAME (`0x50382b`), the End Game Menu's first button, and the
  sound window's "Master Volume" label. Enter asks the child with the
  focus to press itself (slot `0x44`), and only if it won't (a label's
  says no, `0x401030`) presses the default: in the sound window Enter is
  CONTINUE's until the focus moves. Pressed, a button plays its sound and does what a click does.
  The menus set them:

  | Window | Default (Enter) | Cancel (Esc) |
  |---|---|---|
  | The main menu | START NEW GAME | QUIT (`0x503911`) |
  | The confirm dialog, Yes and No | No | No (`0x4871dd`) |
  | The confirm dialog, one button | OK | OK |
  | The difficulty window | START GAME | CANCEL (`0x48c1ad`, `0x48c1c0`) |
  | The settings | CONTINUE | CONTINUE (`0x486ad0`) |
  | The sound's settings | CONTINUE | CONTINUE (`0x56f46b`) |
  | The credits | RESUME | RESUME (`0x5bb614`) |
  | The escape menu | RESUME, made last | the same (`0x5bae25`) |

- **Esc elsewhere:** a drag is given up, the mouse put back where it
  started (`0x409382`); the text entry's dialog closes (`0x4dfd0a`,
  Enter takes what's typed, `0x4dfca0`); in a mission the screen's own
  handler (`0x4f6ee0`, from `0x5c8f46`); and a drop-down list closes, as
  Enter or F4 choose from it (`0x4055d0`).
- **The order made,** for the focus to go round: the difficulty
  window's CANCEL, START GAME, then the levels (`0x48bef9`, `0x48bf5b`,
  `0x48c0ab`); the settings' CONFIGURE KEYBOARD and SOUND, the three
  labels (which don't take it), the sliders, the check box, then
  CONTINUE, RESET DEFAULTS and DIFFICULTY SETTING (`0x486499` to
  `0x486a6f`); the escape menu's from CONFIGURE to RESUME.
- **A group of buttons** (tabs, toggles, linked in a ring, `0x4e43ad`):
  Right gives the next the focus and presses it, Left the one before
  (`0x4e4890`).

### The difficulty window

Start New Game opens it (`0x48be40`), over the main menu:

- **Its picture:** `Difficulty Menu/Background`, 414x174; its font
  Placar Blue, named by the program (`0x48be90`).
- **"Select a difficulty level"** (`0x63be90`), centred across it, its
  top at 24 (`0x48c240`).
- **The levels:** a toggle each, Easy and Normal (the program's table at
  `0x63be78`), with `Toggle Default` and `Toggle Press` (15x15): placed
  in the middle (mode 6), then the first 16 above the middle's top less
  the toggle and 4 more, the second 16 above it (`0x48c0c1`); both lined
  up on the left with the widest in the middle across (`0x48c107`). The
  game's level is checked to start with (`0x48c144`): the options'
  `Difficulty`, 2 (Normal) if they don't have it, and 1 at least
  (`0x5c5f63`, `0x5b92a0`).
- **START GAME** (`&START GAME`) in the middle across, 20 above the
  window's bottom (`0x48bf76`), and **CANCEL** (`CA&NCEL`) 4 above it
  (`0x48bfc6`): picture buttons on `Difficulty Menu/Button Background`,
  their labels in Placar Condensed (`0x48bf88`). Opened from a game in
  progress, START GAME is CONTINUE (`0x48bf0b`).
- **START GAME** sets the game's level to the one checked, Easy 1 and
  Normal 2, or leaves it if none is (`0x48c2b5`), and starts the game;
  CANCEL closes the window (`0x48c31a`).

### The settings window

Settings opens it (`0x4863b0`), over the main menu. The program lays it
out with the toolkit, then moves most of it (the numbers below are where
everything ends up, on the window):

- **Its picture:** `Configure Menu/Background` (428x277); its spacing
  set to 4 (`0x486406`) and its widgets' border to 0 (`0x40a080`).
- **CONFIGURE &KEYBOARD** and **CONFIGURE &SOUND**, picture buttons on
  `Configure Menu/Button Background` in Placar Condensed: the first
  placed by layout 1 a fifth of the baseline (5 pixels) each way, then
  moved to 69 across and 36 further down, to 41 (`0x4864a4`); the second
  under it, 5 apart (layout 8, 1 fifth). They open the keyboard's
  settings (`0x4ea060`) and the sound's (`0x56e8f0`).
- **Brightness:, Scroll Speed:, Scroll Accel:** labels in Trek Small
  (`0x486505`), right-justified (`0x4865f8`), each 4 under the one before
  (layout 8), the first 4 more (`0x486568`): at 69 across and 98, 112 and
  126 down. A label is its text's width and the font's baseline and 2
  high, its text a pixel left of its corner and one down (`0x4e669e`).
- **A slider for each** (`0x4e4b10`, 0 to 99) at its label's right (layout
  13, 4 apart), as wide as the window less the label and 200; then all
  made as wide as the widest, their right edges lined up and moved 8
  right (`0x486773`): from 12 after the shortest label to 119 in from the
  window's right edge.
- **&Pause Game When Hit Off-screen,** a check box (`0x4e6020`) under the
  last label (layout 7), 4 apart and 4 more (`0x4868a2`): at 69 across,
  144 down.
- **At the bottom:** CONTINUE 29 above the window's bottom (`0x48697e`),
  RESET &DEFAULTS 4 above it, and, while no game is in progress
  (`0x486a01`), DI&FFICULTY SETTING 4 above that.

What they change (`0x486c50`), each kept at once in the game's options
(`0x5bd020`, `0x5bd080`...), under "Options":

| Widget | Option | Default | Slider's 0-99 |
|---|---|---|---|
| Brightness | `Screen Brightness`, the display's gamma (`0x558fc0`) | 1 | gamma 1 + slider x 0.005, to 1.5 |
| Scroll Speed | `Scroll Speed` | 450 | 112.5 to 1800 |
| Scroll Accel | `Scroll Acceleration` | 15 | 7.5 to 75 |
| Pause Game When Hit Off-screen | `Pause Game When Hit` | on | |

A slider's value for an option between its least and most is the
fraction across times 100, cut to a whole number (`0x486b9e`); back, the
least and the range times the value / 100 (`0x486f04`). RESET DEFAULTS
puts back both scrolls' defaults (`0x5bcfa0`, `0x5bcfb0`), gamma 1 and
pausing when hit (`0x486d32`).

The "gamma" isn't a curve: the display keeps it (`0x558fc0`) and, as a
frame goes to the screen in 16-bit colour (`0x558780`), adds
(fade x gamma - 1) x 128, cut to a whole number, to every colour, the
fade being the screen's own fading in and out (1 when shown). The add
(`0x455c50`) is kept to 0-255 and goes in a 5-bit red's and blue's steps
(an eighth of it) and a 6-bit green's (a quarter), each kept to its
most; under 8 nothing is added, and below 0 the screen is darkened
instead (`0x455d80`). In 8-bit colour the palette's colours are moved
the same way (`0x5584b0`), and a third drawing mode (`+0xd4`) takes
steps of 4 (`0x4596a0`).

With Pause Game When Hit on, an officer hit in a single-player game
stops time if they're out of the view or on a map not shown
(`0x5ca290`). The first time, while the options' `Show Pause When Hit
Help` (on to start) is, it's turned off for good, Rules.txt's `First
Hit Action` runs (a camera script whose one step pauses the game and
shows Data's word at once, then waits its 14 seconds, the voice-over's
length, with the characters held), and time stops, in view or not, as a
recording shows. Reluva does both (`MapScreen::officerHit`).

DIFFICULTY SETTING opens the difficulty
window with CONTINUE in place of START GAME (`0x486dff`). CONTINUE
closes the window.

### The sound window

The settings window's CONFIGURE SOUND opens it (`0x56e8f0`), over the
settings:

- **Its picture:** `Sound Options Dialog/Background` (428x247); its font
  Trek Small, its spacing 5 (`0x56e985`) and its labels' border 2 fifths
  of the font's baseline, 2 pixels (`0x56e989`).
- **Six rows of labels,** "&Master Volume", "S&fx Volume", "M&usic
  Volume", "Voiceovers", "Stereo" and "Sound Mixing" (`0x645728`...): the
  first at 100 across, down by half the window less 6 times its height
  and 8 (`0x56eaa3`); each next 5 under the one before, lined up on its
  right (layout 9). A label is its text's width and its border twice,
  the font's baseline, its border twice and 2 high; its text at its
  border across and a pixel more down (`0x4e66f2`). Its `&` is drawn.
- **The volumes,** in the first three rows: after the label (layout 14,
  5 apart), a mute button (`Mute Default`, `Hover`, `Press`, 15x15: green,
  and red when pressed or muted) and a slider, 125 wide (`0x56f121`),
  from 0 to 3333 (`0x56eb12`).
- **Two buttons a row** in the others (`Button Default`, `Press`,
  70x13), the second at the sliders' right edge, the first 4 before it
  (`0x56f2f2`), their labels in Small Blue (`0x56ea39`) in their middle:
  ON and OFF, STEREO and MONO, FASTER and BETTER. The one set shows its
  Press picture.
- **CONTINUE,** a picture button on `Sound Options Dialog/Button
  Background`, at 69 across, 29 above the bottom (`0x56f23a`).
- **The order made,** for the focus to go round (`0x56ea8b` on): each
  row's label, then its mute and slider or its two buttons, then
  CONTINUE. The labels don't take the focus (`0x408212`); the mutes and
  paired buttons do, being in no group (`0x4e4381`), and the sliders
  (`0x4e4b39`). Enter presses a focused button as a click does, and
  CONTINUE for a slider or the first label; a focused slider takes Left
  and Right itself.

What they set (`0x56f540`), at once, kept in the game's options under
"Options", with the program's spelling:

| Control | Option | Default | Set to |
|---|---|---|---|
| Master slider | `Master Voume`, hundredths of a decibel | 0 | slider - 3333 |
| Its mute | `Master Mute` | off | volume -3333 while muted, the slider disabled |
| Sfx slider | `SFx Voume`, a scale | 1 | (slider / 3333 + 1) / 2, 0.5 to 1 |
| Its mute | `SFx Mute` | off | scale 0.25 while muted |
| Music slider | `Music Volume`, hundredths of a decibel | -800 | slider - 3333 |
| Its mute | `Music Mute` | off | volume -3333 while muted |
| ON / OFF | `Play Voiceovers` | on | |
| STEREO / MONO | `Stereo Sounds` | stereo | |
| FASTER / BETTER | `Sounds Mixing Channels` | 32 | FASTER 32, BETTER 5 |

The game sets the master on its sound device, the music on its music
player and the effects' scale on its sounds (`0x56f7a2`, `0x56f930`,
`0x56f877`), and all of them as it starts (`0x56e7b5`).

### The keyboard screen

The settings window's CONFIGURE KEYBOARD opens it (`0x4ea060`), as does
Ctrl+S on a map ([maps](maps.md#the-number-keys)), over the whole
screen: `Key Config/Background` (640x480), laid out by `Rules.txt`'s
`Config Control Screen` (`CStarTrekConfigControlMenu`).

**The game's actions.** As it starts, the program registers 48 actions,
each with an id, a category, a name and a default binding (`0x5bd649` to
`0x5bdea9`): Movement (Walk W, Run R, Crouch C, the map scrolled by the
arrows), General (Pause Enter, the vision and sound cones V, S and Tab,
Cancel Orders Backspace, Skip In-game Movie Space, the zoom on the
keypad's +, - and *...), Inventory (next and previous ] and [, and the
wheel down and up; Hypospray H, Enhanced Mind Meld D, eleven others
unbound) and Weapons (Phaser P, Sniper Rifle F, the grenades G and E,
Neural Disruptor N, Vulcan Nerve Pinch K, six others unbound). A binding
(`0x484f00`) is a key by its PC scan code (an extended key's with 0x100:
Left is 0x14b), a key held with it, a joystick's button, and the mouse's
(bits 1, 2 and 4 its buttons, 8 the wheel down, 16 up). A key is
bound by its place on the keyboard, whatever the layout, and named by
Windows (`GetKeyNameTextA`) as the player's layout names it: "A" where
a French keyboard has it, and the others in Windows' language. Reluva on
Windows asks Windows the same way (`GetKeyNameTextW`, its UTF-8 turned
to the fonts' Latin-1). Elsewhere, where the system names no keys so,
it takes the key's place from the platform and asks it for the layout's
name of a key that types something; the other keys have Windows' English
names, the table in `controls.cpp`.
Shown, a binding is the held key's name, "+" and the key's, then the
joystick's, then the mouse's joined by "+" ("Wheel Down", "Mouse Button
1"), all apart by ", ". They're kept (`0x4845c0`) in a section "NO
JOYSTICK Control Configuration" (the joystick's name, none here), a key
"Category Name" each, the four numbers as "%d,%d,%d,%d".

**The joystick.** The game reads it through Windows' `joyGetPosEx`
(`0x4e11b0`), as bits of one number: the buttons the low 24 bits, the
hat's left, right, up and down bits 24 to 27 (by the hat's angle), and
the stick's left, right, up and down bits 28 to 31. The stick's two
axes are taken from -1 to 1 with a dead zone of 0.2 in the middle
(`0x4e0f9b`), the rest stretched back to the whole range (by 1.25); out of
the dead zone is a direction held. A stick that hasn't moved more than 0.35
(`0x622a18`) in 30 seconds counts as at rest, so one left off centre
lets go of its direction; at the start the clock is set 30 seconds back.
A binding's joystick part is a mask of these bits, so the stick and hat
bind like buttons; it's named "Joy " and each bit's name joined by "+":
"Button 1" on, "Hat Left", "Left" (`0x4e14a0`, `0x4e1730`). In Reluva a
joystick's buttons, stick and hat set off on the map what's bound to
them as a key does, and pressed on the keyboard screen while an action
waits, bind it, taking it from any other *(inferred)*; the bindings stay
under "NO JOYSTICK".

**The screen:**

- **Rules.txt's texts** (`CStaticTextNernie`): "KEY CONFIGURATON" (sic)
  at 47,6 in Placar Condensed, and "Click on an action to bind it to a new
  key." at 220,107 in Trek Small Red, 181 wide.
- **A tab for each category,** in the order the actions bring them, text
  buttons in Placar Condensed (`0x4ea441`), each its label's width and 2
  by the font's baseline and 2, with no margin (`0x4ea4c7`, `0x4e4730`,
  the margin 0 fifths at `0x40a080`), the first at `ButtonStart Pos`
  (62,75), each next the first's height and `Button Spacing` (6) under
  the one before (`0x4eaaf0`); the one chosen is checked, so bright.
- **Its panel** at `ConfigStart Pos` (208,72), `ConfigStart Size`
  (198x317): the category's name in Placar Condensed, in the middle across
  (`0x4ea623`); 24 under it, an action a row (`0x4e97c0`), text buttons in
  Trek Small as wide as 33 X's (132) and the baseline and 6 high (14), 2
  apart, the name 3 in from the right; what it's bound to just after the
  row (`0x4e99e0`). The title and the bound keys are labels with
  borders 2 wide (`0x4ea588`, `0x4e9a34`), the text inside them. Its
  list of changes takes each at its end (`0x4eaa07`, a list that grows at
  its end, `0x48c3a0`).
- **Binding:** a click on an action makes it wait for a key, checked
  (`0x4e9c30`). While it waits (`0x484060`, reading the keys as they're
  down): Esc gives up, the binding as it was (`0x48417e`); Delete takes
  its key away (`0x484149`); the keys kept for the program can't be
  bound and play `Error.wav` (`0x484213`, the list at `0x63b6e8`: the
  Windows keys, F1, F8 to F12 and 1 to 6); any other key down becomes the
  key, the one down before it, if there was one, the key held with it
  (`0x4841c6`), whatever keys they are; once every key is let go, it's
  bound (`0x4841d6`). Any other action bound to that key loses it, and "Name action deleted." shows in the list of
  changes at `KeyChangeList Pos` (62,208) for 10 seconds (`0x4ea960`). With
  an action chosen, Delete and Backspace take its key away (`0x4e990f`,
  the program's keys 17 and 8). EXIT is the screen's default and cancel
  button, and has the focus (`0x4ea923`).
- **The mouse's panel** at `Mouse Pos` (412,94) (`0x4e90c0`): "MOUSE
  CONFIG" in its font, Trek Small, at `MouseTitle Pos`; `Key Config/Mouse`
  at `MouseImage Pos` (8,32); each button's use at `Button1-3 Pos`, wrapped
  to its size (`0x4e9461`): normally the left one "Move Button", the right
  "Action Button" (the texts are Rules.txt's), the middle "Cycle
  Inventory" while both inventory actions are on the wheel and "Custom"
  otherwise; the reversed scheme swaps the first two. The help of the
  button under the mouse at `HelpText Pos`. "Reverse Mouse Buttons", a
  check box at `ReverseMouse Pos`, sets the scheme, kept as `Control
  Scheme` under "Options".
- **EXIT and RESET** (`Key Config/Exit` and `Reset`, Default, Hover,
  Press, Disable, 163x19) at `ExitButton Pos` and `ResetButton Pos`, their
  labels from Rules.txt in Placar Blue, lined up on their right
  (`0x4ea165`). RESET asks "Are you sure you want to reset your controls?"
  (`0x63f160`) and puts every default back.

### Game Controls

Reluva's own, not the game's. The launcher's Game Controls lists the
keyboard screen's 48 actions under its four tabs (`launcherActions` in
`game/bindings.cpp`), each with the game's default, as tokens
(`key:W`, `wheel:down`): ids are the names in lower case (`walk`,
`chat_network_only`), saved as `binding.movement.walk`. No two actions
may share an input, whichever tab, as on the game's screen.

- **In play.** An action set in Game Controls is read from what it's bound
  to there, any key, mouse button, wheel or controller input, through the
  shared resolver, and its binding on the keyboard screen does nothing;
  the others keep the game's. They work on the map only, with nothing
  over it; one held as the map comes back waits to be let go. The mouse's
  Move and Action buttons, Esc, Ctrl+S and the number keys stay the
  game's, as its screen has them fixed too.
- **Synchronized** (Import Native Controls, Export Launcher Controls,
  then as the game starts and ends): options.ini's bindings
  (`OptionsBindingAdapter`). An action is offered when the whole of its
  binding has tokens: one key, held with Ctrl, Shift or Alt at most; the
  middle button and the wheel; the joystick's buttons (`joybutton:N`), hat
  (`hat:left`...) and stick (`joyaxis:0-`...). A key the launcher can't
  name (; ' ` \, the locks, Esc), one held with another key or with the
  right Ctrl, Shift or Alt leaves the action out, and the game's. Written,
  only the actions changed are; the launcher's inputs the game can't hold
  (two keys, a controller's, the keys it keeps for itself) and two actions
  sharing one refuse the whole sync.
- **Differences in play:** the launcher reads a key by what it types, the
  game by its place, so on another layout a letter set in Game Controls
  is where that layout has it. A stick set there is held past half its
  travel, not a fifth, and isn't let go after 30 seconds still.

### Pause and frame rate

Reluva's, as Continue Game is; the game has no Pause/Break of its own,
only Pause Time on a map.

- **Pause/Break** and losing the focus stop the system's clock, which is
  the game's time for everything: its world, its windows, its songs'
  fades and its movies. The sound stops with it. What's held as it
  pauses (a scroll key, the zoom, a box being dragged, an action set in
  Game Controls) is let go (`MapScreen::letGo`), as the key's let-go
  isn't told while paused: the view coasts to a stop as if let go, and
  the zoom stays where it got to, as it does away from the map's size.
- **Not in a network game**, from choosing one till back at the main menu:
  the other copy waits on this one, so neither Pause/Break nor losing
  the focus pauses it there (`setFocusPauseAllowed`).
- **The frame cap** may be set from 30 to 60. The world moves by the
  time passed each frame, and the scrolling and zoom in steps of a
  thirtieth of a second however many frames there are, so it plays alike
  across that range (the map test runs a guard sighting and shooting an
  officer at 30, 45 and 60 and finds the same). Under 30 the scrolling
  takes more than one step a frame, and over 60 hasn't been tried.

### The toolkit's sliders and check boxes

- **Frames** (`0x408000`): as many pixels thick as a fifth of the font's
  baseline, each ring a pixel in from the last; raised, light grey
  (200,200,200) on the top and left and dark (80,80,80) on the bottom and
  right, sunken the other way round (`0x408430` makes the greys).
- **A slider** (`0x4e4bd0`): as high as its font's baseline, 4 fifths of
  it and 2; a sunken track, 2 fifths and a pixel in from the top and
  bottom; a groove across its middle, a dark line over a light one; a
  thumb the baseline and 1 wide, its whole height, filled with
  `Interface/Window Texture` (`0x40b670`, the picture the toolkit loads at
  `0x408330`) from the texture's corner at the thumb's top left (the
  drawing's source starts at 0,0, `0x4e4d84`) and framed raised. The
  texture's 256 by 256, bigger than any thumb, so none runs past it. The
  thumb's left is the width less the
  thumb's, times the value / 99, rounded. Held down with the mouse, the
  value follows it, the thumb's middle under it, kept to one less than
  its maximum (`0x4e4ed0`); the program can set it to its maximum
  (`0x4e50c0`). Its step is its maximum and 10, over 20, at least 1
  (`0x4e4b59`): 5 for 0-99. The mouse's wheel up adds a step, down takes
  one (`0x4e4f70`); with the keyboard's focus, the program's key 5 (Home)
  sets it to 0, 14 (End) to one less than its maximum, 11 (Left) takes a
  step and 12 (Right) adds one (`0x4e4fa0`, its table at `0x4e50b4`);
  Up and Down aren't its keys.
- **A check box** (`0x4e6310`): its label first, at the box's right and 1
  down; the box, the font's baseline and 2 square, framed raised, or
  sunken while held down on or checked; checked, the grey cross over it.

### Saved games

The escape menu's SAVE GAME and LOAD GAME, the main menu's Load Save
Game and the End Game Menu's LOAD GAME open Rules.txt's `Save Game
Screen` (`CStarTrekSaveGameMenu`) and `Load Game Screen`
(`CStarTrekLoadGameMenu`), on `Save Game/Background` and `Load
Game/Background`:

- **Their places:** the SAVE GAME or LOAD GAME, DELETE GAME and CANCEL
  buttons (`SaveButton Pos` 472, 257...) in `Placar Blue`, each of the
  screen's `Save`, `Delete` and `Exit` pictures; the list at `List Pos`
  (57, 96), `List Size`; saving, the name typed at `Edit Pos`, `Edit
  Size`; loading, the chosen one's at `Static Pos`; its time at `Time
  Pos`, `Time Size` ("Total Game Time"); a picture at `Image Pos`,
  `Image Width` (129); loading, `GameInfo Pos`.
- **The picture:** the save screen takes a copy of the map's view as it
  opens, shrunk to `Image Width` across and as many down as keep the
  view's shape (`0x5550ef`, `0x5551ab`); saving writes a `.DSC` and the
  picture under the save's file name beside it (`0x5c7ac0`,
  `0x5c7c25`, `0x5c7c97`). The load screen reads the chosen save's (`0x502626` to
  `0x502675`), and both draw it at `Image Pos` (464, 76; `0x5021f3` to
  `0x50220d`).
- **The list** (the toolkit's tree list, `0x402d90`): a row a save, its
  name, and at its right its `Mission Time` as hours, minutes and
  seconds of two figures, in columns as wide as the widest of "55", "22"
  and "00" with `:` between, starting 3 widths of "22", 2 of `:` and 4
  in from the row's right, less the scroll bar's (`0x554530`,
  `0x554631`, `0x5c4700`); a time below 0 isn't drawn. A row is the
  font's baseline and 1 high: the list's spacing is set to 1
  (`0x5540c4`), a row being the baseline and that (`0x405050`). The
  chosen row lies on a bar of the toolkit's selection colour, (77, 62, 53) opaque
  (`0x40857b`), from a frame's width (the font's baseline over 5) and 1
  in at the left to as far from the right, less the scroll bar, a row
  high (`0x4029a0`). No picture is drawn for it: `Load Game/Select
  Overlay` is in the data, but no name of it is in the program.
- **The times:** at `Time Pos` the mission time, `HH.MM.SS`, a day and
  more wrapped back into the last day (`0x5546b0`): saving, the game's
  as it stands (`CStarTrekSaveData`'s `Mission Time`, `0x554fee`);
  loading, the chosen save's (`0x502620`). Loading, at `GameInfo Pos`
  three lines, each the font's height and 1 under the last (`0x5022fc`):
  "Mission: " and the mission's name, "Time: " and the mission time,
  "Total Game Time: " and the description's `Total Time` (`0x5026ac` to
  `0x50288a`), the words looked up in the game's strings (`0x503400`).
- **Their words:** "NO SAVE GAMES" with none (`0x5017a1`), and "Are you
  sure you want to delete this game?" (`0x5017b5`).
- **The files:** in `Save Game` in the game's folder (`0x640008`; `Save
  Games`, `0x640014`, is only the name the list's registered under,
  `0x501a49`, `0x5cbd81`). Each save is three files named `SaveGameNN`,
  the name typed its description's `Mission Desc` (`0x555575`): a new
  name takes the first number not used, one typed over a save's takes
  its files (`0x5556c1`). The list is the folder's `.DSC`s (`0x5cbd70`,
  `0x5cbde2`), so a save without one isn't listed. DELETE GAME deletes a
  save's three files together (`0x5c83a0`). The quick save is the files
  `QuickSave`, described "Quick -- Mission 01: <the mission's name>"
  (`0x5c8e9d`, `0x5c8c7a`).
- **The start save:** as each mission begins, before its briefing and
  with no map loaded, the game saves (`0x5c2a70`'s state 0, and 11, the
  escape menu's RESTART MISSION beginning it again, at
  `0x5c3057`): described "Start -- Mission 01: Klingon Base on Rigel 4"
  (`%s -- %s %02d: %s`, `0x649ba0`, "Start" and "Mission" looked up in
  the game's strings), with no picture, and over the save of the same
  description if there is one, else as a new `SaveGameNN` (`0x5c27b0`):
  one each mission, the last start's. Not in a network game, whose
  lobby begins its mission by state 8, which passes it over
  (`0x515f8e`, `0x5c2f3d`), nor as a save's loaded (state 9,
  `0x5c7ee5`). Nothing loads it but the load screen. The first save of
  an installation is so a start save, and has no `.DSC`: its writer
  (`0x40d7b0`) asks first that its folder be there (`0x4ad370`,
  `0x4af9e0`), and the folder's only made as the `.sav` is opened after
  it, with its folders made (`0x5c7cae`, flags `0x123`; `0x4afb30`); so
  it isn't listed. A save made from the save screen then takes
  `SaveGame01`.
- **Continue Game** (Reluva's, not the game's): the launcher lists
  Reluva's own saves in `Save Games`, the start saves too, newest first,
  each by its file name and named as the load screen names it; one that
  doesn't read or isn't of one of the 18 missions isn't listed. The
  original's are left to the load screen, as Reluva reads them only in
  part. Chosen, the save is read again as the game starts, and loaded as
  the load screen would, without the opening movies or the main menu's
  song; one that's gone, or won't read, stops the game with an error
  rather than start it anew. A save whose maps won't read begins its
  mission again, as from the load screen.

### The original's saves

Saving (`0x5c7ac0`, its file name, its description, whether it's the
quick save, and its picture) writes, in `Save Game`, through the game's text
object writer ([text-object.md](../formats/text-object.md)):

- **`<name>.sav`**: the number 1001, the text's size, then the text as a
  zlib stream (`0x5c7cf1`, compressed by `0x6018b0`); the reader inflates
  it after a 1001 and otherwise takes the file as the text itself
  (`0x5c7fb4`, `0x601910`). The text is three objects one after another
  (the game's slot `0xdc`, `0x5c7a50`; `0x4f76f0`, `0x5b6f90`), then
  `Referenced Objects`, a count and the `Object ID` of each object
  something refers to, the `CLayerHolder`'s `Referenced Object List
  Location` its place in the text:
  - a `CLayerHolder`: `Current Active Layer=` the number of the map
    shown, then a `Layer` field each map the mission has opened, its
    `CLayerSaveData` as a map's `.zax` holds it but as it stands
    (`0x4f4400`, `0x4f1360`), each naming itself by its `Partial File
    Name` ("Mission 03/03 Outpost"); an empty `Layer` for none. The
    team on a map are its `CEntityStarTrekTeamMember` parts, by their
    `Team Member Info`.
  - a `CPlayerListHolder`: its `Player` array, of references.
  - the game's `CStarTrekSaveData` (`0x5b4300` on registers it):
    `Current Team`, references to the officers' parts ("0x0C700FD8
    (CEntityStarTrekTeamMember)"); the `Roster` (a `CTeamMemberInfo`
    each, its `Inventory` of `CStarTrekInventoryItemHolder`s, an item's
    `Count` -1 for none); `Mission Time`, `Current Mission` and `Next
    Mission` ("Mission 03/Mission 03"); `Current Objectives` (the
    mission's objective manager as it stands, a protect's or rescue's
    `$instigator` written as the officer's name, as a retail save has
    `WhoToProtect=Marcus Refelian`; one saved as `$instigator` showed
    "Rescue $instigator" in the program's list); `Discovered Items`, an `Is
    Discovered` for each item definition, in the order of their names
    with their folders under `Item Definitions` ("Enemy Weapons/Borg
    Gun"), a name that begins another first: a new game's 60 are each
    definition's `Starts Discovered`; `Initial Team` and `Current Team
    Member`, the officers by their places in the roster; `Net Player
    Info`, a `CStarTrekNetSaveData` each player, its `Selected List`'s
    `Currently Selected` a `CSelectInfo` each officer chosen, by `Who Is
    Selected` and their `Handle` (`0x5b1d04`, `0x5b2795`); the info line
    (`Info String`, a `CSlowText` of its text and how far it's typed,
    `Info Icon`, `Info Time`, `0x5b3c96`), naming no voice-over;
    `Simulation Time`, the game's clock (a double at `+0x118`,
    `0x5b484d`), `Score`; the `Noise Manager`, a `CNoiseManager`
    registered with no fields (`0x5191a0`), so no noise is saved; and
    the move list.
  - each map's `Action Queue`, a `CActionQueue` whose `Items` are the
    actions waiting, a `CActionQueueItem` each: `Time To Execute` on the
    game's clock, `Action`, `Instigator`, `TriggerAI`, `TriggerPart` and
    `TargetPart` (`0x411b60`); the queue runs each as the clock reaches
    it (`0x4123e0`).
  - what each AI and action has under way, in its own fields: a
    touching trigger's `Touching LayerPart` and `Next Repeat Time`, on
    the game's clock (`0x417460`, `0x4174d9`, held against it at
    `0x417797`); a repeat timer's `Seconds Till Next
    Execute`; a series action's `Next Action Index`; a `CSeriesAI`'s
    `Current AI`; a `CLimitedTimeAI`'s `Time Left`; an officer's order
    in their `CPlayerAI`'s `AIs`, a `CPlayerMoveToPos` whose `Final
    Pos` is the place clicked (`0x53b1d0`, `0x5b7e50`), empty in both
    saves looked at.
  - a map's characters as they stand: `Cur Damage`, the hurt they've
    taken out of their model's `Hit Points` (`+0x88`, `0x495220`), their
    facing, their `Inventory` of items with their
    counts (`Rounds`), charge (`Current Energy`) and `Weapon Setting`, a
    team member's `Team Member Move State` (0 crouching, 1 walking, 2
    running, 3 running as sent with Ctrl, `0x4aa000`), an enemy's `CBorgAI` and its
    `Current State`.
- **`<name>.DSC`**, a `CSaveGameDescription` (`0x553cf0`, written by
  `0x40d7b0`): `Version`, `Mission Time`, `Total Time`, `Mission`,
  `Mission Name`, `Mission Desc`, `Is In Game`, `Is Quick Save`; its
  `Total Time` is the game's clock, `Simulation Time` (`0x5c7bc4` reads
  the same `+0x118`), so a Mission 1 save's is a moment past its
  mission's time. The clock runs on from one mission to the next: Star
  Trek Start New Game keeps it across the reset in Start New Game
  (`0x5c3966`, `0x4f8540`), and only Read Save Game sets it to 0
  before the save's is read (`0x4f790e`); so `Total Time` less
  `Mission Time` is the time of the missions before.
- **`<name>.frm16`**, the map's picture, as the screen's depth names it
  (`0x4b32a0`: `.frm`, `.frm16`, `.frm24`, `.frm32`; the game runs in 16
  bits).

The text writer gives an array a count (`Item Count=`) and its items
under their element's key, as in the game's files, and names none
(`0x40f840`); references are written as numbers (`%s=0x%08X`, `Object
ID`, `0x40d8f7`).

### Writing the original's saves

What a save must have for the program to read it, worked out from its
two retail saves and the fields its reader registers, as Reluva writes
one, not yet loaded by the program *(inferred)*:

- **The `.sav`'s text** as above, compressed or not: the reader takes
  either (`0x5c7fb4`); Reluva writes it as stored zlib blocks, with the
  stream's Adler-32 at its end. Lines end in CR LF, fields indented a
  tab a level.
- **Each map** as the program's own save writes it: its `.zax`'s
  `CLayerSaveData` with `Has Begin Been Called` 1, `View Position` and
  `Int View Position` the view's top left corner on the map, not its
  middle as in a `.zax` *(inferred)*: a retail save's thumbnail has its
  team 268,264 pixels into the 565x423 view, and its `View Position`
  278,242 up and left of them. Its parts as they stand. Each
  officer is a `CEntityStarTrekTeamMember` part of their own, its fields
  in the order the retail saves have them: a `CPlayerAI` and a
  `CBehaviorAI`'s `Idle AI`, its `Broadcaster`'s listeners the map's
  `Monitor`, the `CPlayerListHolder` and the `CStarTrekSaveData`, an
  entry in the map's `Monitor List`, and their items, each from its
  definition's `Default Inventory Item` with its `Rounds`, `Current
  Energy` and `Weapon Setting`, or, with none (Computer Systems,
  Terminal Repair), a plain `CStarTrekInventoryItem`, as a retail save
  has Computer Systems. `Cur Focus Index` is the chosen one's place in
  that list, -1 for none (an empty place clicked chooses none, items
  or not). A save whose hostage had 2 there with two items listed (her
  Terminal Repair left out) crashed the original as it loaded, taken
  to be why *(inferred)*. Their move as `Movement Speed`'s
  `Walk`, `Run` and `Crouch`, the last named by guess.
- **An enemy's state** is its `CBorgAI`'s `Current State` by the
  program's own names for them (`0x6379c8`): "End Recharge", "Got a
  Target", "Run Away", as the maps have "End Recharge", not the names
  of the AI's fields for them ("EndRecharge"). One alerted is written
  patrolling: the program sets a state's AI going only as the state's
  entered (`0x4348d9`, when its `Need To Change State` is set), and its
  saves keep no target, so a Romulan saved in Alert stood still, its
  back to the officer, as the program loaded it. On patrol it looks
  again and is alerted by whom it sees: so saved, the Romulan went on
  to attack as the program loaded it. One saved
  attacking attacked once the game went on.
- **An enemy walking a path** (`CPatrolPathAI`, `CFollowPathAI`) has
  its `Target Point` the corner it's making for and its `Order` its way
  along the path now ("Forth and back" turned about is "Back and
  forth"), with `Revising Data` 1, `Revise Point` that corner and
  `TimeBeforCanReviseData` 0: as when it's lost its way, its first
  update begins its walk there again from where it stands (`0x532bb4`,
  `0x532cf0`), before looking at its `Moving`. Its `Moving` is still the
  map's, a walk from the path's start: a Mission 13 Borg saved with the
  map's `Target Point` 0 took up that walk from where it stood, its
  path turned, and stuck on a wall. So saved, the program's Borg walked
  their paths on, 4 and 20 seconds into the mission.
- **An enemy killed** is left on the map, its `Cur Damage` its whole Hit
  Points, as dying sets it (`0x495419`); its `CBorgAI` in `Dead`, its
  sequence `Dead`, not collided with, as neither retail save has one
  *(guessed)*. One alive whose hurt the map set past its Hit Points
  (Mission 13's infected Borg, 70 of 60) keeps it, unhurtable
  (`0x4952a2`).
- **Each chosen officer's selection ring**, as the retail save has one
  for each of the four chosen: a `CEntityAnimatedClient` named
  `Temporary Entity` (model `Interface/Selection`, sequence `Walk`)
  where they stand, `Created By` them and among their listeners, its own
  listener a `CTemporaryEntity` in the game data's `Temporary Entity
  Manager` (`Ref Count` 1, `Active Count` 0). The manager holds them in
  the order chosen: an officer's `Handle` in the `Selected List` is their
  ring's place in it. In the retail save each Handle's entry is the ring
  its officer made; a save whose rings were in the team's order showed
  the chosen officer without one, and one in the Handles' order showed
  each chosen officer's ring under them, in the program. The program
  crashed loading a save with none, and with only seven empty manager
  entries, but loaded one with linked rings, and one whose rings named
  no officer. A ring for an officer not chosen stayed on the ground,
  ownerless. A map's rings as read are left out, and Reluva makes its
  own.
- **An officer taken off the team** (Mission 13's hostages) is still
  their own `CEntityStarTrekTeamMember` part where their stand-in lies,
  in its sequence, with the AIs given them, its listener only the map's
  `Monitor`, of the categories `Is Selectable As Team Member,Team
  Member`, without the `Player` joining the team sets (`0x57a9f0`)
  *(guessed)*; not in the data's `Current Team`, `Initial Team`,
  `Current Team Member` or `Move List`, nor the `CPlayerListHolder`'s.
  Written there as a reference to nothing, the program crashed loading
  the save. A `CTemporaryTaskAI` among their AIs (the one laying a
  hostage out, playing `dead`) is in the place of the officer's own
  `CPlayerAI`, which it holds as its `Original AI` and gives back when
  it's done (`0x5edfb0`). With the two side by side, the hostages loaded
  standing, the officer's idle playing over the task's *(inferred)*.
- **The `Roster`** as its files have it: in both retail saves, each
  officer's items are their starting roster's list, those not yet found
  and those on the team too; what an officer carries is on their part.
- **Object IDs:** every object something refers to has one, none the
  same as one in the maps; a reference to nothing written is left empty,
  but taken out of a list, with an update monitor's entry for such a
  part, as neither retail save has a listener or monitor entry naming
  nothing; `Referenced Objects` lists, in order, every ID referred to.
- **Banter Used:** a flag for each of Rules.txt's 14 banters, set for
  those the game has played ([maps.md](maps.md#screenplays-banter)); both
  retail saves have 14 zeros. They're read back from the original's
  saves too.
- **The `.frm16`:** a raw frame ([frm16.md](../formats/frm16.md)) of
  the map, 129x96 as the program's are, made from the screen by the
  nearest pixel.
- **The `.DSC`** last, so a save without it isn't listed: `Version` 2,
  `Is In Game` 1, `Is Quick Save` 0.

## In Reluva

- **Fonts:** `Font` (`ui/font.cpp`) reads one from `DATA.dat` and draws
  text with it by the rules above.
- **Buttons:** `Button` and `ButtonGroup` (`ui/button.cpp`): the
  pictures for each state, the label and shortcut; lit under the mouse,
  pressed while it's held down on one, chosen when it's let go on the same
  one, or by its shortcut's key held with Alt (not Ctrl), in either case;
  its line drawn under it as above. Its states, fading and the label's
  brightness as above, the main menu's at 4 a second; a disabled
  button's shortcut plays nothing.
- **The loading screen:** `LoadingScreen` (`ui/main_menu.cpp`), shown
  as above as each map's loaded, the first time it's opened; the
  spinner's frame by the time alone, the screen shown once a load, not
  stepped during it, since Reluva's loading has no callback.
- **The main menu:** `MainMenu` (`ui/main_menu.cpp`), its screen and its
  buttons as above; Enter and Esc press the focused (START NEW GAME to
  start with) and cancel buttons as above, the button's sound played,
  and the arrows and Tab move the focus round the buttons. In the
  difficulty window, the settings, the escape menu and the End Game
  Menu (`moveFocus`, `ui/widgets.cpp`) the arrows and Tab move the focus
  round their children in the order above, from the button the window
  gives it, a focused slider or level taking Left and Right itself;
  Enter presses the one with it, or CONTINUE for a slider. Quit opens the confirm dialog, in
  the middle of the screen; Yes (or Y) ends the game and goes back to the
  launcher, No (N, Enter, Esc) closes it. Credits opens the credits
  window (`CreditsWindow`, `ui/credits.cpp`, the roll a `CreditsRoll`),
  in the middle of the screen; RESUME (R, Enter, Esc) closes it. Start New Game opens the difficulty
  window (`DifficultyWindow`, `ui/difficulty.cpp`), in the middle of the
  screen, Normal checked to start with: START GAME (S) keeps the level
  checked and closes it, as the game isn't there to start yet; CANCEL
  (N, Esc) closes it, Enter pressing START GAME. Settings opens the settings window
  (`SettingsWindow`, `ui/settings.cpp`), in the middle of the screen:
  its sliders and check box change the game's options as they're set,
  kept in `options.ini` (`GameOptions`, `game/options.cpp`) where Reluva
  keeps the game's files, with the program's names; RESET DEFAULTS puts
  the defaults back; DIFFICULTY SETTING opens the difficulty window over
  it; CONTINUE (Enter, Esc) closes it. The brightness is added over all Reluva draws
  as the 16-bit display adds it. CONFIGURE SOUND opens the sound window
  (`SoundOptionsWindow`, `ui/sound_options.cpp`), its controls set as
  above and kept with the others; CONTINUE (Enter, Esc) closes it. On
  Reluva's mixer the master volume and the music's or the effects'
  multiply, as gains (a hundredth of a decibel each), into its music and
  effects volumes; speech, the movies' and voiceovers', has the master
  alone, as the game's voice-over streams are given no volume of their
  own (only the music player sets one, `0x5dea70` from `0x4d5674`) and
  it never calls Bink's volume. A child pressed by the mouse takes its
  window's focus, as the toolkit gives it (`0x408d70`, `0x408dd3`).
  Voiceovers turn the briefing's voice-overs and movie sound
  on and off ([briefing.md](briefing.md)); MONO folds the mix to one
  channel, as the game opens its sound device with one (`0x56c080`,
  22050 a second in 16 bits, `0x56cb90`). The mixing channels are kept
  on the device (`0x504400`), where nothing found reads them, and change
  nothing in Reluva either. CONFIGURE KEYBOARD opens the keyboard screen
  (`KeyConfigScreen`, `ui/key_config.cpp`; the actions and bindings in
  `Controls`, `game/controls.cpp`, kept with the options): a click on an
  action, then keys, bind it as the game does, a key held before
  another with it; Esc while waiting gives up,
  Delete clears it; Delete or Backspace takes the chosen action's key
  away; EXIT, Enter or Esc closes it. The maps take their keys from
  the bindings, and a joystick's buttons too. A slider with the focus,
  by the keys or clicked, takes Home, End, Left and Right. Play
  Network Game opens Choose Netgame ([network.md](network.md)).
- **The toolkit's widgets:** `PictureButton`, `Toggle`, `Slider`,
  `CheckBox` and the frames' `drawBevel` (`ui/widgets.cpp`), as above, placed where the program's layout puts
  them, worked out by hand for each window. A picture button's click plays
  `Button Action`; a toggle's and a tab's change, `Button Switch`. Picture
  buttons and text buttons fade through the toolkit's brightness, in its
  six steps (`0x5ba92e`, `0x5f0135`); the debriefing's panels fade
  see-through instead, as a recording shows them
  ([objectives.md](objectives.md#in-reluva)).

- **Saved games:** `SaveGameScreen` (`ui/save_menu.cpp`), the screens as
  above: the list's rows a line of the menu's font each, its
  baseline and 1 apart, with their mission times and the
  chosen one's bar, and the times and lines as the program draws them,
  the total being the missions done and this one's time. Saving offers
  the mission's name, typed on or replaced by one chosen, and saves with
  SAVE GAME or Enter; loading, LOAD GAME or Enter; DELETE GAME asks
  first. Their random-number nernies roll as the
  briefing's do ([briefing.md](briefing.md#the-screen)). Saves are Reluva's own
  (`game/campaign.cpp`), `.sav` files of text in `Save Games` where
  Reluva keeps the game's files: the mission, as it began, its score,
  time and difficulty, the items found, and the mission's name and the
  time into it. Beside each, the game as it
  stands (`.state`) and the map's picture (`.png`, shrunk as the
  game's, nearest pixel *(inferred)*), shown at Image Pos; DELETE GAME
  deletes all three. The state (`game/state_io.cpp`, `ui/map_state.cpp`,
  `MainMenu::gameState`) is each map opened, as `MapScreen::state` has
  it: its parts, the team on it, the enemies, the triggers, what's in
  flight and its particles; the mission's progress, the team it began
  with, and the map shown. What points into the game's files (an AI, an
  action) is saved as its file and its place there, object by object.
  Loading one opens its maps again as they're first opened, without
  their spawn actions, and reads it back over them; the windows open
  aren't kept. A dialog's voice-over playing goes on from where it was
  (`MapScreen::resumeVoice`), which the original's saves can't do: they
  name none. A save without it (or one that won't
  read) begins its mission again from its briefing.
- **The start save:** as a mission begins (`MainMenu::beginMission`),
  Reluva saves it as the program does, "Start -- Mission 01: <the
  mission's name>", over its save of that name or as a new one, with the
  campaign as the mission began and no state, so loading it begins the
  mission again from its briefing (`writeStartSave`); and as the escape
  menu's RESTART MISSION begins it again, not the End Game Menu's
  RESTART; not as a save's loaded, nor in a network game. A start save of the original's has no
  maps, so loads the same way.
- **The original's saves** (`game/original_save.cpp`): the load screen
  lists those in `Save Game` in the game's folder, then those Reluva
  wrote for the program (below), after Reluva's own, by
  their `.DSC`s, their name its `Mission Desc`, mission time and picture
  as above; DELETE GAME is off for them. Loading one reads its `.sav`: the
  mission, score and items found from its `CStarTrekSaveData`, the time
  of the missions done as `Total Time`, the game's clock, less `Mission
  Time` *(inferred)*,
  and the team, `Current Team Member`'s places in the saved `Roster`,
  each matched by name to the game's roster, with their saved items. The
  items found go by the program's order of the definitions (`itemOrder`). Each saved map opens from its `CLayerSaveData` in place of its
  `.zax` (`readMap`, `game/map.cpp`), without its spawn actions or
  camera scripts, the team where their parts stand
  (`MapScreen::restoreTeam`), the one shown the `Current Active Layer`;
  the objectives as `Current Objectives` has them, and the mission's
  time. What Reluva reads from a map's parts comes back as saved: where
  they are and whether they're there, the characters' hurts, the
  enemies' states, and each officer's facing, move and items with their
  counts, charge and setting (`MapScreen::restoreOfficer`); their move
  state, 3 as running, the move it stood in for not being saved; how
  long each has stood there; and the place each was ordered to, walked
  on to once all are in place. What was under way comes back too
  (`MapScreen::restoreUnderway`), by the parts' `Object ID`s: the
  actions waiting in each map's queue, at their time less the clock's;
  each series action's next; a touching trigger's one in it and its next
  repeat, on the clock; an
  enemy's `CSeriesAI` at its AI and a `CLimitedTimeAI`'s time gone; and
  the officers chosen, the first by `Handle` the one shown
  *(inferred)*. Still afresh: an enemy's other AIs' progress; the
  noises, as the program saves none.
- **Writing the original's saves** (`game/original_write.cpp`,
  `ui/map_original.cpp`, `MainMenu::writeOriginal`): each of Reluva's
  saves is written again for the program, as the first free
  `SaveGameNN` in `Save Game` where Reluva keeps the game's files,
  beside `Save Games`, not in the game's folder, so that Backup takes it
  and the install is left as it was; copied into the game's own `Save
  Game`, the program loads it, as [above](#writing-the-originals-saves)
  says. The load screen lists it once, Reluva's own beside it. Not
  written: the officers' orders under way, whose AI's fields aren't
  known, so they stand where they are.

## Sources and checks

- **Where the facts come from:** `Star Trek.exe`, disassembled with
  `objdump`, at the addresses given; `Rules.txt`; the pictures and fonts
  in `DATA.dat`.
- **How it was checked:** Reluva run on the retail files, the screen
  looked at: the buttons where `Rules.txt` puts them, their labels in the
  middle, lit and pressed under the mouse, and the dialog's question on
  one line inside its frame, Yes lit under the mouse; the credits rolling
  and fading inside their window, the headings and roles underlined, the
  main menu showing through; the difficulty window's heading, toggles and
  buttons, a level checked by a click, START GAME lit under the mouse;
  the settings window's buttons, labels, sliders and check box at their
  places, a slider dragged and the screen brightening. Not yet against
  the original running. Unit tests (`stawayteam.unit.menus`) on a font,
  buttons, the toolkit's widgets, frames, slider and check box, the
  credits' lines and the options' file, made in the test; the engine test
  opens and closes the difficulty window, the settings (a check box
  unchecked, the difficulty window over them), the credits and the
  dialog, and quits through it.

## Open questions

- **The original's saves:** which of the officers chosen is the one
  shown as a save is read, `Currently Selected`'s first taken.
