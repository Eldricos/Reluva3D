# SimCoaster: saving and loading

> **Status:** partial · **Code:** `src/engines/tpw/ui/info_windows.cpp`, `src/engines/tpw/ui/park_screen.cpp`, `src/engines/tpw/tpw.cpp` · **Checked against:** the string tables · **Confidence:** guessed unless marked

## Overview

The game's menu over the park (Esc) has "Load Game" and "Save Game"
(`UITEXT` 768, 769), the Personnel File "Load A Game" (35). Their
windows' strings: "Save Game" and "Load Game" (777, 778), the list's
"Save name" and "Date" (779, 780), "New Save" (782), "FILE ALREADY
EXISTS ... A saved game called '{31}' already exists. Do you want to
replace it?" (781), and "Delete Savegame", "Are you sure you want to
delete this savegame?" (4, 5; "Delete selected savegame", `UIHELPTEXT`
357). "Select A New Player" warns "Your game WILL be saved" (775). The
first recording opens none of them; the second saves twice (`ch006`
3:21, `ch007` 1:56).

## How it works

- **Saving:** the Save Game window lists the player's saves by name
  and date, the date their file was written, "d.m.yyyy h:mm" at the
  right of the row *(confirmed)*. Below the list, a field holds "New
  Save", chosen, so that typing replaces it; a row clicked puts its name
  there *(confirmed)*. The tick saves under the field's name. If a save
  already has it, "FILE ALREADY EXISTS" asks first, in the game's
  dialog box over the dimmed park, and its tick replaces it *(confirmed)*.
  The park's clock stands while the window's up.
- **Deleting:** a save chosen, the bomb at the bottom left asks "Delete
  Savegame: Are you sure you want to delete this savegame?" in the same
  dialog box, and its tick deletes it, in either window *(guessed)*.
- **Loading:** the Load Game window lists them likewise; one chosen, the
  tick leaves the park for the save's, in its own world, with what the
  player had then: their rank, golden tickets, shares and challenges, as
  the save keeps the park's copy of them. It opens on the park, with
  neither the fly-in nor the briefing.
- **From the Personnel File**, "Load A Game", lit once the player shown
  has a game saved, opens Load Game over the file; the save chosen goes
  on into its park, past the globe.
- **Select A New Player**, in the game's menu, asks first ("SELECT A NEW
  PLAYER / Are you sure you want to quit this game and select a new
  player? / (Your game WILL be saved)", `UITEXT` 775). Said yes to, the
  game's saved, named for its world and date ("Land of Invention
  11.Jan.00"), over a save of that name *(guessed)*; the player's file
  keeps what the park did, as quitting does, and the Personnel File
  comes up over the globe, past the camera's path and the portrait, for
  a player, then their world or saved game *(guessed)*.

A ride's riders are let off as a saved park opens: the rides' scripts
start afresh, without them.

Saves are Reluva's own files ([reluva-saves.md](../formats/reluva-saves.md)),
a player's listed by their name.

## In Reluva

`SaveLoadWindow` (`src/engines/tpw/ui/info_windows.cpp`), laid out as
the second recording's (`ch006` 3:23, measured at 640 × 480): the
window at (114, 50), 460 × 327; the list's panel (138, 90), 420 × 228,
its headers and rows; the field (235, 326), 225 × 28; the tick, cross
and bomb along the bottom *(confirmed)*. The dialog box (`WindowKit::dialog`)
is the `!window` mesh at (156, 72), 316 × 186, as `ch007` 1:57 shows
it, the screen behind it dimmed *(confirmed)*; `ParkScreen::openSaveLoad`,
`saveChosen`; `playWorld` in `src/engines/tpw/tpw.cpp` loads a save in
a park's place. `reluva-tool tpw window-shot <game folder> <world
folder> <out.png> save` (or `load`) draws the window with two saves.
The unit tests (`tpw.unit.ui`) name a new save, replace an old one and
load one.

The launcher's Continue Game lists the saves of every player
(`TpwMetaEngine::savedGames`, by `listSaves`), and starts one
(`findResume`): its park opened as Load A Game opens it, with the save's
player chosen from the Personnel File, without the opening and the
front end. A save whose player has been deleted isn't started.

## Sources and checks

- **Where the facts come from:** `UITEXT.str`, `UIHELPTEXT.str`.
- **How it was checked:** `window-shot save` and `load` set beside the
  second recording's frames;
  `save-check` ([reluva-saves.md](../formats/reluva-saves.md#sources-and-checks)).

## Open questions

- Where the Load Game window differs from Save Game; whether the bomb
  is the game's delete button (the recording never deletes).
- What "Select A New Player" names its save, and where it comes back to.
- What the game's own saves hold besides the grid ([tpws.md](../formats/tpws.md)).
