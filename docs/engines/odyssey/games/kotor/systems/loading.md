# Knights of the Old Republic: the loading screen

> **Status:** partial · **Code:** `src/engines/odyssey/game/loading_screen.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `loadscreen.gui`, `loadscreens.2da`, `loadscreenhints.2da`, `end_m01aa`'s area and `dialog.tlk` · **Confidence:** the hints from the code, the picture inferred

## Overview

As a module loads, the game shows its loading screen: a picture for the
area, the game's logo, a progress bar, "Loading" and a hint. A new game,
once its character is made, starts in `END_M01AA`, the Endar Spire's
first area (0x67798b).

## How it works

### The layout

`loadscreen.gui` is a 640 x 480 panel with no picture of its own, and
four controls: `PB_PROGRESS`, a progress bar of 0 to 100 filled with
`bluefill`; `LBL_HINT`, the hint, in `fnt_d16x16`; `LBL_LOGO`, the
picture `logo_sw_02`; and `LBL_LOADING`, 42493 "Loading".

### The picture

An area's ARE has `LoadScreenID`, a row of `loadscreens.2da`, whose
`bmpresref` is the picture and `musicresref` the music. Its 13 rows are
`default` (`LOAD_DEFAULT`), `classsel` (`LOAD_CHARGEN`), three swoop
races' (`LOAD_SWOOP`) and seven of the turret game's (`LOAD_TURRET`),
all with `mus_loadscreen`. `end_m01aa`'s area has 0, so `LOAD_DEFAULT`.
That the panel takes the picture is *(inferred)*: the layout names
none, and `LOAD_DEFAULT`, 512 x 512, fits the layout's frame around the
logo when drawn over the whole panel. Where the program reads the field
(the string at 0x73f84c, used at 0x509343 and 0x588cb0 among others)
isn't traced.

### The hints

0x5f0a30 reads `loadscreenhints.2da` (92 rows, `gameplayhint` and
`storyhint`, each a strref) and takes the next hint of a column: its
byte argument 1 asks for the gameplay hint, 2 for the story hint, and
anything else asks the game which. Two counters, at +0x490 for the
gameplay hints and +0x491 for the story hints, give the row; the one
asked is moved on after it's read, and set back to row 0 when its row
doesn't read, past the table's end (0x5f0aef to 0x5f0c49). So the hints
of each column come in the table's order, starting over after the last
*(from the code)*. The first gameplay hint is 48412 "Combat is real
time, but you can manually pause using the Pause button to give orders
to party members."

## In Reluva

- `LoadingScreen` (`game/loading_screen.h`) reads the layout, the loaded
  module's IFO's first area's `LoadScreenID` and the tables, and takes
  the next hint into `LoadingHints`, kept while the game runs.
- After character creation's Play, the game loads `end_m01aa` and shows
  its loading screen with the bar full; it can't play the area yet
  (phase 8), so a key or a click goes back to the main menu.
- **What's guessed:** a `LoadScreenID` past the table's end taking
  `default`; the first loading screen of a new game showing a gameplay
  hint; the screen drawn on black; the music not changed.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x5f0a30, 0x67798b); the
  game's files above.
- **How it was checked:** the game-files test's `menus` step makes a
  character, loads `end_m01aa` and prints its loading screen's picture,
  music and hint; the screen drawn with `reluva-tool odyssey mainmenu`
  through character creation and looked at.

## Open questions

- Which hint the program asks for as a new game starts, and how it
  decides when asked for neither.
- Whether the program draws the picture over the whole panel, and plays
  `musicresref`.
- How the progress bar moves as a module loads.
