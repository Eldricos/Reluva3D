# The Mystery of the Mummy: the menus, the letters, and how the game runs

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/panels.cpp`, `src/engines/phoenixvr/game/game.cpp`, `src/engines/phoenixvr/phoenixvr.cpp` · **Checked against:** game.exe's code; the logos, the main menu, a new game, the general menu, the options, the box to leave and the letters in Reluva; recordings of the original; game.exe run in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

The game starts with its logos and its main menu, and from there plays
its five levels one after another. In a level, the frame's notebook
button opens the *general menu*, which leads to the letters Holmes has
found, his notebook ([notebook.md](notebook.md)), loading, saving and
the options. Each is a panel ([inventory.md](inventory.md#the-panels))
shown on a warp of its own; the buttons are drawn over it.

## How it works

### How the game runs

(0x427440, 0x40b470, 0x40b580.)

1. **The logos:** `Logos.lst`, whose one warp plays `logos.4xm` and
   ends its script.
2. **The main menu**, over and over until the game is left: panel 0
   shown, and the game folder's `Script.lst` run, its first warp
   `Main_Menu.vr`. It ends when a new game is started: the menu's
   button goes to `LoadBack.vr`, whose `End_Script` ends the script.
3. **The levels**, from level 1 (or the one a loaded game is in, or the
   command line's): each level's `script.lst` with panel 2 shown
   (0x40b5ea), the next when its script ends (`End`, `End_Script`), back
   to the menu after the fifth or on `Main_Menu`. Each level's end keeps
   the letters had and empties the inventory but for three items, and the
   notebook ([saves.md](saves.md#a-levels-end)).

`Main_Menu()` (0x412390) ends the script and goes back to the menu, as
`LoadBack.vr`'s screen for a game lost does; `Exit_Game()` (0x4123d0) leaves.

Each time round, before the menu's script, the game sends two events to
its loop (0x40b49e): 9 loads its own sprites into the engine, and 1
shows panel 0. Its own sprites are a list of names and files (0x48bb08,
340 bytes each) that it fills as it sets up (0x40acd0): the frame's,
the menus' buttons, the notebook's (`FrameNotes`); those it wrote out
itself (the entry's first byte set) are deleted when it ends (0x40a0f7).
Event 9 gives each to the engine's sprite loader, as `Sprite_Load` does
(0x40b1b0, vtable +0x80, 0x43d8b0).

`Exit_Game` (0x40abd0) drops the events waiting (0x40d7d0), sets the
flag that ends the game's loops (0x48c03c), raises a count (+4 of the
game) and sends event 7. The count goes down once after each frame is
drawn (0x40b3b0, by the engine's after-drawing hook, 0x43fc02), and
event 7 waits in the queue while it isn't 0 (0x40d4be), then ends the
script (0x43ab20): so the game draws one more frame before it ends.

No key opens a menu: the window's keys are only kept (0x43f790), and in
play only the filter's key (`Set_Filter_Key`) is acted on (0x43ec36).
Esc and the space bar skip a movie ([movies.md](movies.md)); otherwise
Esc does nothing. The engine reads Esc only in its states 1 and 2
(+0xc, 0x43ea53), where it ends the script as `End` does, without
letting go of what's loaded (+8 cleared, 0x43eafa). The engine's set-up
(0x438660) puts it in state 1 if its second argument is set, else 0, and
the game passes 0 (0x427419). A code typed in play steps the state: the
developer's mode ([panorama.md](panorama.md#the-developers-mode)). So
in play Esc is passed over, and the game is left by the menus' Quit or
by closing its window.

### A panel's warp

A panel with a warp goes to it when shown (event 3) and back when taken
away (event 5, 0x4277b0): the general menu `General_Menu.vr`, the
options `Options_Menu.vr`, loading and saving `Load_Menu.vr`, the
inventory `Inventory.vr`, the letters `letter_inventory.vr`, the
notebook `Notes_Menu.vr`. `Sh_Goto_Warp` to one of these shows the
panel instead (0x412c40). The levels' scripts give each a `[test]:0`
of `Display(0)` on one hot spot, which takes the panel away.

Over a menu's button the idle pointer is the hand (0x403a00); elsewhere
the pipe (0x429430).

### One panel over another

`Display` (0x40c430) shows a panel by taking away the one shown, by its
event 5 (0x40c4f4), and then posting the new one's event 3. So the Save
or Load button in the general menu goes back to the room first, whose
test −1 runs, and then to `Load_Menu.vr`: what the room's test resets
is saved reset (level 3's `puzzle_divan_open`). Taking a panel away
sends its event 5 and puts back the panel under it (0x40e850), shown
again by its event 3 (0x40c626). Seen running the original
([research/running.md](../research/running.md#what-was-seen)).

Showing the main menu, the general menu, the options, the inventory, the
letters or the box that asks (0x42b570, 0x429430, 0x42a460, 0x421f90,
0x42a710, 0x42bc00) chooses the scripts' pointers, idle 0 and test 1,
which a save keeps ([pointers.md](pointers.md#which-is-shown)).

### The buttons

Each frame a button takes the mouse (0x404240): over it, it is *over*;
pressed over it, *held*; let go over it while held, it is clicked, and
both are cleared. So a click is taken when the button is let go, not when
it's pressed. Taken off it while still pressed, it lets go without a
click; let go in the very frame it was left, it stays held, and clicks
when the pointer next comes over it.

The buttons' mouse is the game's own: a press of either button sets it
held and letting go clears it, from the window's messages (0x48c158,
0x437dc0), and taking a panel away clears it too (0x40c5d1). So a press
that takes a panel away isn't the buttons' after it: the letters' way
back is under the frame's bag, and in the recordings the players close
the letters with the hand there, the room coming back with the bag
under it, and the inventory doesn't open (25 times of 26; the one that
opened is taken to have been a second press). A press that only goes to
another warp is still held there.

A button is drawn held as its `<name>_down.tga`, over (or held, without
a `_down`) as its `<name>_over.tga`, else as itself (0x404420); a file
that isn't there is passed over. The menus' buttons have all three; the
frame's `inventory` and `notebook` only `_down`; `b_back3` neither. A
check box (0x4045a0) is never over: drawn `_down` when on, it turns on
or off when let go (0x404640).

Most of the menus' buttons have a **tip**: their name, as the program's
own table gives it (0x47cbe0), shown while the pointer is over the button
but not in the frame it's clicked (a check box's then too). It is a
picture the text's length × 8 + 2 wide and 16 high: a black edge, inside
cyan seen three quarters through, and the text in red in `Courier8_14`
from (1, 1) (0x413a40). It is drawn by its middle at the pointer's x, 16
above its y (the font's height and 2, 0x40432e).

The **pointer's place the panels have**, for their buttons and tips, is
taken on each mouse message: the game's window procedure keeps it
(0x437dc0, by the engine's +0x34, 0x43e150, truncated to pixels), then
passes the message to the engine's, which keeps the move for the frame
(0x43f862, 0x43e1f0). So it's the place as it was before the last
message's move. Under emulation it stayed so: after a move ending in one
count, the tip at (387, 115) and the pointer drawn at (388, 114). On
Windows the pointer put back at the screen's middle (`SetCursorPos`,
0x43f8cf) moves the cursor again, and a message for that would bring the
place up to the pointer *(inferred)*; Reluva gives the panels the place
the pointer is drawn at.

| Panel | Tips |
|---|---|
| Main menu | Start New Game, Options, Load, Save, Quit, Credits |
| General menu | Letters, Notes, Load, Save, Quit, Options, Back |
| Options | Show Notes on the check box and on a box with no picture over the frame's sign at (236, 249); Filtering on the filter's slider and on another at (236, 156); Back |
| Loading and saving | Back on `b_back2` |
| A box that asks | OK, Cancel |

The inventory's, the notebook's and the frame's buttons have none. The
two boxes with no picture are only there for their tips: the pointer
over them stays the pipe.

### The main menu (panel 0)

The panel at 0x42a780 lies over `Main_Menu.vr`, Baker Street with an empty frame. It has no warp
of its own.

| Button | Middle | Each way | What it does |
|---|---|---|---|
| `b_newgame` | (255, 120) | 47 x 40 | the menu taken away, and on to `LoadBack.vr` (0x42b470) |
| `b_options` | (387, 118) | 47 x 40 | the options |
| `b_load` | (227, 223) | 48 x 39 | loading (panel 5) |
| `b_save` | (419, 223) | 48 x 39 | nothing |
| `b_quit2` | (388, 326) | 48 x 39 | asks whether to leave (0x4293a0) |
| `b_credits` | (258, 326) | 48 x 39 | plays `credits.4xm` of the game's folder (0x42b400) |

### The general menu (panel 3)

The panel at 0x4283c0 is opened by the frame's notebook button (0x427d00), which also keeps the
warp's name (engine +0x3f8) and takes a picture of the screen, 135 x
120 (0x40b910), for a saved game ([saves.md](saves.md#saving)).

| Button | Middle | Each way | What it does |
|---|---|---|---|
| `b_letters` | (255, 120) | 47 x 40 | the letters (0x429300) |
| `b_notes` | (387, 118) | 47 x 40 | the notebook (0x429320) |
| `b_load` | (227, 223) | 48 x 39 | loading (panel 5, 0x429360; [saves.md](saves.md#loading)) |
| `b_save` | (419, 223) | 48 x 39 | saving (panel 6, 0x429340; [saves.md](saves.md#saving)) |
| `b_quit` | (317, 396) | 26 x 23 | asks whether to leave |
| `b_options` | (257, 327) | 47 x 40 | the options (0x429380) |
| `b_back` | (388, 326) | 48 x 39 | closes it (0x4292d0) |

Leaving asks in a box (0x40c270, 0x42b680): `window1` (263 x 139) by its
middle at the screen's, the first line of `winmsgs.txt`
([text.md](../formats/text.md)) written in it white from (50, 40), so
in lines of 20 characters; `b_active` (OK) at (286, 267) and `b_cancel`
at (354, 267), 17 x 13 each way. While a box is shown the panel under it
takes no mouse at all (0x40b28f), only the box's buttons; the idle pointer
is the pipe, the hand over them. OK takes the box away and closes the
window (0x40ac90); Cancel takes it away (0x42bb30). The other two lines
are the loading and saving menus' boxes ([saves.md](saves.md)).

### The options (panel 4)

The panel at 0x429550:

| Control | Middle | What it does |
|---|---|---|
| a slider of three steps, `Slider` and `SliderBall` | (357, 161), 77 x 6 | the filter (0 to 2, 0x42a380), as `Set_Filter_Mode` sets it |
| `check`, `check_down` when on | (359, 250), 18 x 18 | "Show Notes": the messages shown and heard, 1 at first (0x47cdf0, 0x42a3d0) |
| `b_back2` | (319, 373), 32 x 26 | closes it |

A slider (0x4035c0) takes the mouse each frame (0x403b30). Pressed on
its track, 10 short of each end and as high as the slider (+0x38), it is
held (+9) and its step is the one under the pointer: the track's inside,
2 × 77 − 20 = 134 wide, cut in equal parts, the last step at the right
end. It moves while held and stays when let go; off the
track it is let go. A step changed gives the slider's value, step /
(N − 1), to its callback; the filter's (0x42a380) takes twice it,
rounded, as the filter's mode (0x47cdfc) and the renderer's. The tip
shows while the pointer is on the track, the hand with it. `Slider` is
drawn by its middle and `SliderBall` (`SliderBall_down` while held) 3
below it, from 10 in from the track's left end on the first step to as
far from its right on the last (0x403db0): at x 290, 357 and 424. Two
buttons with no picture or click are made beside it (0x4035c0), above
and below its left end, 12 x 12; Reluva leaves them out. The options'
refresh (0x42a460) puts the knob on the filter's mode.

The filter's modes are none, once the view is still and always: in mode
1 the filter is on when more than 0.025 seconds (0x47642c) have gone by
since the view last moved (renderer +0x88, 0x438a66), and never on a
still (its warp's +8). The renderer hands it to its drawer (vtable
+0x4c). The game makes the drawer of type 0 (0x427419, 0x440a10), which
draws with no OpenGL: a still is copied row by row whatever the filter,
and with the filter on a panorama is drawn twice as wide and high
(0x44b180) and halved, each pixel four of the big one's summed with a
remainder carried and divided by 4 (0x44d6a0;
[panorama.md](panorama.md#the-filter)). The OpenGL drawer, type 1
(0x443290), passes the filter over (0x443e00). No script
sets the filter (`Set_Filter_Mode`, `Set_Filter_Key`).

Sliders for the music's and the sounds' volumes are made (0x47cdf4,
0x47cdf8, at (357, 106) and (357, 161)) but never shown. The options
are kept with the game's context and its saves, not in `sh.ini`, which
is only read.

### The letters (panel 8)

The panel at 0x42a5f0 has no buttons: the warp's script does it all. `Load_Letters()`
(0x412650) loads the letters' pictures as sprites, 36 of them by the
table at 0x47b950, from `data\EN\Sprites\Letters\<file>.tga`
(0x40ab80); four show a file under another's name (`TEXT_BOOK_3` is
`TEXT_MONTKALF_NOTE5`'s). The table's last, `TEXT_JP`, isn't among the
English release's files and no script names it; Reluva reports it
missing and goes on. The scripts number the letters (`L_<name>`,
1 up, `L_WRAP` one past the last), keep the one shown in `L_POS`, and set
`TEXT_<name>` to 1 when Holmes has it. `letter_inventory.vr`'s script
puts the one shown in warp sprite slot 0 (`Sprite_Warp(0, TEXT_<name>,
359, 90, ...)`); its hot spots 1 and 2 step back and on to the next had,
and 0 closes it. Picking a letter up shows it at once:
`L_POS = L_<name>`, `sh_goto_warp(letter_inventory.vr)`.

The stepping is `Call` (0x4270f0): `Call(n)` runs test *n*'s click,
as `Event(n)` does (0x438fd0). The letters' tests 20 and 21 call each
other until a letter had is found.

## In Reluva

`src/engines/phoenixvr/phoenixvr.cpp` runs the game as above.
`src/engines/phoenixvr/game/panels.cpp` holds the panels' buttons and
their warps, and draws them; `src/engines/phoenixvr/game/game.cpp` gives
`Load_Letters`, `Call`, `Main_Menu` and `Exit_Game` and does what each
button does; `Button::track` is a button's frame of the mouse, and
`Panels` the boxes that ask, drawn over the panel, as their slots put
them ([sprites.md](sprites.md#drawing));
`Slider::trackMouse` is the filter's slider's frame of the mouse, its
mode kept by `Game` and in its saves, and the filter drawn as the game
draws it ([panorama.md](panorama.md#in-reluva)). Esc is kept as a key
and does nothing else. Not as the original:

- `Call` is cut short past 64 deep, where the original's would run out
  of stack.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-notebook-the-letters-and-the-menus));
  the scripts; the menus' pictures.
- **How it was checked:** in Reluva: the logos skipped into the main
  menu, its buttons in its frames; the options from it, the check box
  ticked and taken off; a new game into level 1's intro and hall; the
  frame's notebook button opening the general menu, its seven buttons
  in their frames; the notebook from it and back; the letters from it,
  Elisabeth's letter shown. The unit tests (`phoenixvr.unit.game`): the
  menus' buttons clicked, the panels' warps there and back, a panel's
  warp opening the panel, `Call` and its depth, `Main_Menu`, a new game,
  a script of the game's folder; a button over, held, clicked when let
  go, let go off it, and held from the frame it was left; the box to
  leave, the menu under it taking no click, Cancel and OK; the slider's
  steps, knob, dragging and track, and the options' slider setting the
  filter, written in a save. In Reluva's
  window: the main menu's options over, with its tip; the box to leave,
  Cancel, and OK closing the window; the filter's slider pressed to its
  first step, the knob there, the hand and "Filtering" over it. Against recordings of the original:
  the main menu, the general menu and the options laid out the same, to
  the pixel but for the options' slider, which Reluva didn't draw then,
  the pointer starting in the middle; Elisabeth's letter, line for line; a
  tip, "Back" on the general menu's way back: 34 x 16, by the pointer,
  the box's inside bluer and less red than the button around it, as cyan
  makes it, and its letters red-brown, as red is through the recording's
  blur. The notebook and the boxes that ask aren't in the recordings.
  `game.exe` run in Reluva's x86 emulator
  ([research/running.md](../research/running.md)): the main menu's box
  to leave drawn over the panel; the general menu's the same as Reluva's
  at every pixel, in 5-6-5; the loading menu's box to load a game, and
  OK loading it; the main menu's "Options" tip, at the place the
  original's panels had, the same as Reluva's at every pixel, in 5-6-5.

## Open questions

- Whether, on Windows, the panels' place catches up with the pointer
  once it's put back at the screen's middle, as Reluva has it, or stays
  a move behind, as under emulation.

