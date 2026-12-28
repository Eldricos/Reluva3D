# Knights of the Old Republic: the start and the main menu

> **Status:** partial · **Code:** `src/engines/odyssey/game/game.h`, `src/engines/odyssey/game/main_menu.h` · **Checked against:** `swkotor.exe` read as a file, and the game's files · **Confidence:** from the code unless marked

## Overview

As it starts, the game takes its window's size from `swkotor.ini`, plays
three films of logos, and shows the main menu: its layout
([gui.md](../formats/gui.md)) over a 3D view of the `mainmenu` model,
Darth Malak standing before a metal frame, with the menu's music.

## How it works

### The window

0x5ed3c0 reads `[Graphics Options]` `Width` and `Height`. The width is
kept only if it's 800, 1024, 1280 or 1600 and the height only if it's
600, 768, 960 or 1200; if either isn't, both become 800 x 600
(0x5ed5cc). So the game never runs in a 640 x 480 window, and `mainmenu`,
the one main menu made for that size, is never taken. The install's
`swkotor.ini` gives neither, so it runs at 800 x 600.

### The logos

0x5ff1b0 queues `leclogo`, `biologo` and `legal` in turn (0x5ff1d9,
0x5ff20e, 0x5ff243), then plays them (0x5ff130), when a flag at +0x1fc
isn't set. The three are 640 x 480 Bink films of 9.7, 8.7 and 5.0
seconds, at 29.97 frames a second.

### The main menu

- **Its layout** is the one for the window's width
  ([gui.md](../formats/gui.md#the-main-menus-layout)): `mainmenu8x6` at
  800, all four of them 800 x 600.
- **Its 3D view** is a scene, `gui3D_room` (0x6791b7), of the model
  `mainmenu` (0x6791f7), playing its animation `default` (16 seconds) at
  speed 1 (0x67923b), seen from its node `camerahook` (0x679255) with a
  field of view of 22.726 (0x679262). The model holds the frame
  (`Plane01`, textured `loadscreen3`), the floor, and Malak with his cape
  moving; `mainmenu_model` is a like model that the program doesn't name.
- **Its music** is chosen by a flag at 0x5f5e21: `mus_theme_cult` when
  it's set, `mus_theme_rep` when it's not. Two of its three callers
  (0x5f8e1b, 0x5f8f60) set it; the third (0x5ff850) passes one of its
  own. All three ask for volume 127.
- **Its pointer** is `gui_mp_defaultu`, and `gui_mp_defaultd` when a
  button is down: 32 x 32 textures in the interface's pack, the arrow's
  tip at the top left *(seen, not traced)*. `gui_mouse.mdl` is a model of
  a pointer, its plane textured `pointer_00_02_01`.

## In Reluva

- `runGame` (`src/engines/odyssey/game/game.h`) takes the window's size
  as the program does, plays the logos, then shows the main menu until
  Quit, or the launcher's quit. It draws everything through the 3D
  renderer, a frame of the films' pictures or the menu's layout as the
  overlay.
- **The logos** are played whole-window, scaled to fit, their sound as
  music clocking their frames (`game/film.h`); a key or a click ends the
  one playing *(guessed)*, and the pointer is hidden meanwhile
  *(guessed)*.
- **The main menu** (`game/main_menu.h`) draws the model from the camera
  hook, looking down its -Z with its Y up, so placed it looks at Malak
  *(inferred)*; the field of view is taken as the vertical one, so taken
  the frame fills the window exactly *(inferred)*. Over it, the layout, stretched
  from 800 x 600 to the window *(guessed)*. Left out: the panel's own fill,
  `lbl_back01`, opaque, which the 3D view drawn over the whole panel
  hides *(inferred)*; `LBL_3DVIEW`, whose fill is the model's backdrop
  *(inferred)*; `BTN_WARP`, `LB_MODULES` and `LBL_NEWCONTENT`
  *(guessed)*. A button under the pointer has its text drawn halfway to
  white, as its `HILIGHT` draws nothing *(guessed)*; one is chosen as the
  button is let go over the one it was pressed on *(guessed)*. Options
  ([options.md](options.md)) and Quit do something; the rest not yet.
- **The music** is `mus_theme_cult`, looping, at the mixer's full
  volume, as the menu's two fixed callers ask *(inferred)*;
  `swkotor.ini`'s volumes aren't applied yet.
- `reluva-tool odyssey mainmenu <game folder> <width>x<height> <out.png>`
  draws the menu in a window's renderer, with the pointer's place and the
  time given; `reluva-tool odyssey play <game folder> <steps>` runs the
  game with no window, and is the game-files test's `play` step.
- `odyssey.unit.menus` checks the window's size from the ini, the logos'
  order and the buttons' choices.

## Sources and checks

- **Where the facts come from:** `swkotor.exe` read as a file, at the
  addresses above, and the game's models, films and textures.
- **How it was checked:** the menu drawn at 800 x 600 and looked at:
  Malak on the left, the logo and buttons on the right, as the original
  shows it. Not yet set beside a screenshot of the original. The run from
  the logos to Quit is the `play` step of the game-files test.

## Open questions

- How the 800 x 600 main menu fills a window of 1024, 1280 or 1600:
  stretched or not.
- What a button under the pointer looks like.
- Whether a key or a click skips a logo, and what the flag at +0x1fc
  that skips them is.
- What the music's flag means, and so when `mus_theme_rep` plays.
- What `mainmenu_model` and the model's `malakhook` are for.
