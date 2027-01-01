# Mini Golf Master 2: controls

> **Status:** done · **Code:** `src/engines/lithtech/controls.cpp`, `GameProcess::playing` in `src/engines/lithtech/host/game_process.cpp` · **Checked against:** runs of `client.exe` in the x86 emulator, and `cshell.dll` · **Confidence:** confirmed unless marked

## Overview

What the game can be told, by which key, and the two ways it reads them.
Reluva's Game Controls lets each be given another key, a mouse button or a
controller's button or stick; this page says how the game is told of them.

## How it works

### On a hole

| Control | Keys | Mouse | Joystick | Read from |
|---|---|---|---|---|
| Putt: start the meter, set the power, and for a Pro the aim | Space | Left button | | DirectInput |
| Aim left and right | Left, Right | Movement across | Left and right | DirectInput |
| Tilt the camera | Up, Down | | | DirectInput |
| Change the view | V | Right button | Pulled back | DirectInput |
| Change the tee position | C | | | DirectInput |
| Previous and next hole, in Practice | Comma, full stop | | | DirectInput |
| The score card, in a game; not in Practice | Tab | | | Both given |
| Restart the hole | R | | | Both given |
| End the program at once | Q | | | Both given |
| Help, shown and put away | F1, H | | | Messages |
| The menu, and back to the hole | Escape | | | Messages |

*Both given* means the key was pressed with both, and which of them the
game took wasn't tried. Space puts the score card away by the window's
message (0x10082300 in `cshell.dll`, by way of 0x1005629c)
*(from the code)*, though it starts a putt by DirectInput. Moving the
mouse up or down changes nothing.

A putt doesn't start in the view from further back that V gives, on Wood
Ridge A's first hole at least. Q does nothing while a putt is under way.

### In the menus

The arrows move, Enter chooses and Escape goes back, all by the window's
messages. DirectInput's keys do nothing there. The pointer moves by
DirectInput ([running.md](running.md#the-pointer)). A name is typed in the
same way as the menus are worked.

### Which of the two holds

The client shell keeps a number for what the game is doing, 0x2780 bytes
into a record whose address is at 0x100f5f4c in `cshell.dll`:

| Value | What |
|---|---|
| 1 | A hole |
| 2 | The menus |
| Others, up to 0x10 | Starting, loading and the movies *(inferred)* |

## In Reluva

- **Controls left as they are** are the game's own affair: it gets the keys,
  the mouse and the joystick as they come.
- **A control that was changed** loses the inputs it had, and the game's first
  key for it is pressed while a chosen input is held. The key goes by both
  ways, so it works whichever the game reads.
- **Two lists.** What's chosen for a hole holds while the number is 1, and what's
  chosen for the menus otherwise. As one gives way to the other, what's held
  is let go, and has to be pressed anew.
- **Aim Freely** is the mouse's movement across. A stick chosen for it turns the
  aim at up to 6 counts of the mouse a frame, a speed of our choosing.
- **The number is trusted only in the known program.** If the code that loads the
  address, or the code that reads the number, isn't the one expected, the
  menus' list holds throughout, and what's chosen for a hole does nothing.

## Sources and checks

- **Where the facts come from:** `default.cfg`'s bindings, the game's Help
  screen and `instructions.htm` for what there is; the code at the
  addresses given.
- **Which way each is read:** each key pressed in a run with only
  DirectInput told of it, and with only the window.
- **The controls moved,** in scripted runs of `reluva-tool lithtech play`: a
  course chosen and putted with a controller alone; the aim, the view, the
  menu, Help and the score card each moved to another key, button, stick or
  the mouse, with the old input doing nothing. In `reluva`, the putt on
  another key and the menu on the wheel, after the window lost the focus
  and had it back.

## Open questions

- **B, M, W, E, S and U** did nothing seen on a hole, though some are bound
  ([running.md](running.md#keys-bound-by-letter)).
