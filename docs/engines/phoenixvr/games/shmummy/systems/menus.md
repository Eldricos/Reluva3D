# The Mystery of the Mummy: the menus, the letters, and how the game runs

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/panels.cpp`, `src/engines/phoenixvr/game/game.cpp`, `src/engines/phoenixvr/phoenixvr.cpp` · **Checked against:** game.exe's code; the logos, the main menu, a new game, the general menu, the options and the letters in Reluva · **Confidence:** confirmed unless marked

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

No key opens a menu: the window's keys are only kept (0x43f790), and in
play only the filter's key (`Set_Filter_Key`) is acted on (0x43ec36).
Esc and the space bar skip a movie ([movies.md](movies.md)).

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

Leaving asks in a box (`window1`, 263 x 139, 0x40c270) with the first
line of `winmsgs.txt` ([text.md](../formats/text.md)), `OK` at (286,
267) and `Cancel` at (354, 267), 17 x 13 each way; OK closes the window
(0x40ac90).

### The options (panel 4)

The panel at 0x429550:

| Control | Middle | What it does |
|---|---|---|
| a slider of three steps, `Slider` and `SliderBall` | (357, 161), 77 x 6 | the filter (0 to 2, 0x42a380), as `Set_Filter_Mode` sets it |
| `check`, `check_down` when on | (359, 250) | "Show Notes": the messages shown and heard, 1 at first (0x47cdf0, 0x42a3d0) |
| `b_back2` | (319, 373), 32 x 26 | closes it |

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
button does. Not here yet:

- the box asking whether to leave: the quit buttons leave at once;
- the filter's slider, as Reluva draws without the filter;
- the buttons' `_over` and `_down` pictures, and their tips;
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
  a script of the game's folder. Against recordings of the original:
  the main menu, the general menu and the options laid out the same, to
  the pixel, the pointer starting in the middle; the options without
  their slider in Reluva (above); Elisabeth's letter, line for line. The
  notebook isn't in the recordings.

## Open questions

- Where the slider's knob is for each step, and how it is dragged.
- Whether the check box's 18 x 18 is its box's whole size or half:
  Reluva takes it as the whole.
- What the main menu's events 9 and 7 do (0x40b470, 0x40abd0).
