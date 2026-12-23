# LEGO Alpha Team: input

> **Status:** done · **Checked against:** the original running in Reluva · **Confidence:** confirmed unless marked

## Overview

The mouse and the keyboard, as the game reads them.

## How it works

- Done: input. Found from LoadComp's `DDMouse` and the program's window
  procedure, the game reads:
  - **the pointer by its movement:** each frame `DDMouse::GetState` takes
    `GetCursorPos` against where it last put the pointer, then puts it
    back in the window's middle with `SetCursorPos`. Its own pointer, drawn
    by the game, is that movement added up: from 0 to 1 across the screen
    from the bottom left, 1/640 a pixel times the sensitivity
    *(from the code)*;
  - **clicks and keys as window messages:** `WM_LBUTTONDOWN` and the like
    go to `DDMouse::ProcessMouseClick`, which clicks where the game's
    pointer is, not where the message says. `WM_KEYDOWN` and the like go
    to `DDKeyboard::processKey`;
  - **DirectInput not at all:** `DDMouse::InitSystem` would make a
    DirectInput mouse, but only if a flag is set, and nothing sets it
    *(from the code)*.
    DirectInput is stood in for all the same
    ([x86.md](../../../../../common/x86/README.md)), for other games.

### The keys

Every key goes to one object: the interface behaviour (`PE0300.DLL` in
`Bhvr.pac`) routes them all to itself (one `DDKeyboard::SetKeyRoute`, for
key 0, as `at-run -watch` shows on Mission One). Its states then take the
keys they use:

- **Which keys:** the locale's `KBD_EN.TXT` (in `Locale_en.pac`) names 17,
  each with its key code, so a translation can change them: Escape, Enter,
  Space, Tab, Shift, the four arrows, and A, Q, R, S, W, X, Y and Z.
  `PE0300.DLL` reads each into a variable at start-up, the usual key by
  default (Escape `0x1b` at `0x1009ec70`, code from `0x10043b6b`).
- **Seen in a mission** (Mission One, each key pressed with `at-run -key`,
  the frames compared with a run without it):
  - **Tab:** the next camera view (with `CameraDownSound`, `0x10028698`);
  - **Space:** Go, as the panel's button (`GoStop`, `0x100284d7`);
  - **Escape:** from the placing view to the view behind Dash;
  - Enter, the arrows, A, Q, R, S, W, X, Y, Z, Shift, F, Page Up and
    Page Down, Alt and Ctrl changed nothing there, held for 90 frames or
    pressed once.
- **From the code only:** Escape and Enter also work the menus (beside
  `OptionsMenu`, `MainMenu` and `SingleMissionsMenu`); Y is read once, at
  `0x1004d571`. A pair of handlers (`0x100437a0`, `0x10043200`) keep the
  arrows, Page Up and Page Down, A, Z, Q, W, S, X, Alt, Ctrl and Shift
  held, and take F and R, and a camera function (`0x10053be0`) moves by
  them; no state reached in Mission One uses them. They look like a
  developer's camera *(inferred)*.

## In Reluva

- In exclusive fullscreen, changing the display mode makes it the
  desktop's size and puts the program's window over the whole screen, as
  DirectDraw does. The pointer and the window then agree.
- `at-run -click <frame>[@x,y]` clicks when a frame is shown (where the
  game's pointer is, without a place), and
  `-move <frame>@dx,dy` moves the pointer. A click on frame 20 leaves the
  demo for "Destination: Alpha Team Headquarters" and the main menu
  (Adventure, Single Missions, Options, Exit Game). Moving the game's
  pointer onto "Exit Game" and clicking brings up "Really Exit Game?".
  Everything the game imports is stood in for.

## Sources and checks

- **Where the facts come from:** LoadComp's `DDMouse` and the program's
  window procedure; the keys, `KBD_EN.TXT` and `PE0300.DLL`'s code
  (addresses above).
- **How it was checked:** `at-run`'s clicks and pointer moves taking the
  game from its demo to the main menu and "Really Exit Game?"; each key
  pressed in Mission One (above).
