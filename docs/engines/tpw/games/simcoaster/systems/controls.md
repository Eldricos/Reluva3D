# SimCoaster: the park's controls

> **Status:** partial · **Code:** `src/engines/tpw/ui/park_controls.cpp` · **Checked against:** the tips of the day, and the park as Reluva plays it · **Confidence:** inferred unless marked

## Overview

The game is played with the mouse: its buttons, menus, windows and
tools. A few keys do the rest in a park, and the game has no menu to
change them: its Options window has none ([options.md](options.md)).
Reluva lists those keys for the launcher's Game Controls, where any of
them can be bound to another key, a mouse button, the wheel or a
controller.

## How it works

| Action | The game's key | What it does |
|---|---|---|
| Move Camera Forward, Back, Left, Right | the arrow keys | Moves the camera along the ground, as it faces ([park.md](park.md#in-reluva)) |
| Turn Camera Left, Right | Q, E | Turns it, as the compass's arrows do |
| Zoom In, Zoom Out | Page Up, Page Down | Zooms, as the compass's magnifiers do; the wheel zooms too |
| Reset Camera | Home | The view the park opened on |
| Tip of the Day | F1 | A tip, at any time but over the game's menu (`TOTD` 89, [park-windows.md](park-windows.md)) *(confirmed)* |
| Game Menu, or Cancel | Esc | The game's menu; closes a window, drops what's being placed, gets off a ride |
| Undo Path or Queue | Backspace | Takes up the path or queue last laid (`TOTD` 4, [paths.md](paths.md)) *(confirmed)* |
| Turn Object Left, Right | `,` and `.` (`<` and `>`) | Turns what's being placed: "Rotate using < and >" (`UIHELPTEXT`, [building.md](building.md)) *(confirmed)* |

Ctrl changes a click: held as an attraction is clicked, another is
bought (`TOTD` 2); held as one is placed, another follows (`UIHELPTEXT`
146; [building.md](building.md)) *(confirmed)*. It isn't an action.

The game's own keys for the camera, the zoom, Reset Camera and the menu
aren't named in its strings that have been read; they're the keys Reluva
gives them *(guessed)*.

## In Reluva

`parkActions` declares the actions (context `park`); `ParkControls`
reads them in `playPark` through the shared `input::Resolver`. An input
bound to an action presses and lets go of the game's key for it, which
the park reads as before; the inputs bound to actions, and the game's
keys themselves, don't reach the park as they are. So a key moved to
another action no longer does its old one. While the game takes typing
(a save's name, a name given to the park, an attraction or a member of staff,
the staff's wages), the keys
are what's typed, and the actions are let go.

Defaults: the game's keys, and on a controller the D-pad to move, L1 and
R1 to turn, Y and A to zoom, L3 to reset the camera, Back for the tip,
Start for the menu, B to undo, X and R3 to turn an object.

A pause (Pause/Break, or leaving the window) lets go of every action,
key and compass button held: nothing let go while paused is told to the
game, so without it the camera would drift on afterwards.

What isn't an action:

- **The pointer and its buttons** are the mouse's alone: no controller
  moves the pointer, so a park can't be played without a mouse.
- **The front end, the briefing and the fly-in** read their clicks and
  keys as they come: a key or a click skips, Esc leaves, names are typed.
- A key held down doesn't repeat its action: Backspace held takes up one
  piece, not one for each repeat.

## Sources and checks

- **Where the facts come from:** the tips of the day (`TOTD` 2, 4 and
  89) and the interface's help (`UIHELPTEXT`) for Ctrl, Backspace, F1,
  `<` and `>`; the rest from the park as Reluva plays it ([park.md](park.md)).
- **How it was checked:** the unit tests (`tpw.unit.ui`, *park-controls*):
  an arrow key gives the park its key once; a controller's Start held
  over two frames is Esc pressed once; the game's key for an action
  rebound does nothing, and its new key, and the wheel, do it; typing
  passes keys on; an arrow held as the window loses focus is let go.
  The launcher's tests (`gui.unit.library_maintenance`) check the game
  offers Game Controls.

## Open questions

- Which keys the original program reads, beyond those its tips and help
  name: its code is encrypted ([executable.md](../formats/executable.md)).
