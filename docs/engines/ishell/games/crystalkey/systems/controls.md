# The Crystal Key: controls

> **Status:** done · **Code:** `src/engines/ishell/controls.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

The game is played with the mouse and its left button. It has no controls
menu; its documents name the few keys they answer.

## How it works

| Control | What it does |
|---|---|
| Left button | Clicks; held on a view, turns it ([panorama.md](panorama.md)) |
| Esc, X or Q | Back to the main menu; past the logos, the intro or the credits |
| S | In a world, opens the page that saves the game |
| Return | There, saves or loads, as its button |
| Shift, Ctrl | Zoom in and out, QuickTime VR's own keys *(published)* |

A key goes to the field being typed in, else to the document, then to what
is around it, until one has an event for it
([runtime.md](runtime.md)).

## In Reluva

*Game Controls* lists them all (`playActions`), and any can be on a key, a
mouse button or a controller. By default the controller's left stick moves
the pointer, its bottom face button clicks, Start goes to the menu, Back
saves, and the shoulder buttons zoom.

X and Q always do as Esc. A letter given to an action still types itself
into a field, in the translation's code page, Windows-1252 without one
([translation.md](translation.md)). Reluva draws the pointer itself, as a controller moves it
too.

## Sources and checks

- **Where the facts come from:** `cKeyboardEvent` in the documents; Apple's
  QuickTime VR guides for Shift and Ctrl.
- **How it was checked:** the keys with `reluva-tool ishell play`.
- **Tests:** `ishell.unit.controls`.

## Open questions

None.
