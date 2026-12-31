# Running a 16-bit game for a player

## What it is

What stands between a player and a game's own 16-bit program on
[Windows for 16-bit programs](win16.md), as far as it's shared: the game's
folder and Reluva's, and their input.

## What Reluva supports

- **Files** (`x86::Win16Folders`, `src/emulation/x86/win16_folders.h`): the
  program sees its folder as `C:\GAME`. It's read from the player's copy,
  but whatever is opened for writing goes in Reluva's folder, first copied
  there if the game has it, and is read from there afterwards. A listing
  has both folders' files. What's written in `C:\WINDOWS`, `WIN.INI`
  included, goes in a folder `WINDOWS` in Reluva's. Nothing else is there.
- **Input** (`x86::Win16Bindings`, `src/emulation/x86/win16_bindings.h`): a
  program's keys are fixed in its code, so each control names the key or
  mouse button it is, and that's what the program is given for whatever the
  player has bound to it: a key, a button, the wheel or a controller. The
  same table makes the list in Game Controls (`x86::win16Actions`).

## How it works

**Controls.**

- One is held for at least 100 milliseconds, since a program may look at
  Shift and Ctrl as they are when it comes to a key.
- Shift, Ctrl and Alt are given as the control pressed last needs them,
  whatever the player holds to press it.
- A control that repeats does so as a keyboard repeats a key: after 400
  milliseconds, then every 33. A keyboard's own repeats aren't added.
- A key or button taken from a control does nothing, unless it's given to
  another. One that's no control's goes to the program as it is.
- While `Win16User::takesKeys` says a menu, a dialog or a box for text has
  them, every key and button is itself. What's let go then is what was
  pressed, whichever it went as.
- When the window loses the keyboard, and as the help opens, everything is
  let go.

## Sources and checks

- `common.unit.win16_folders`: writing beside the game's folder, never in
  it, and listing both.
- `common.unit.win16_bindings`: the keys and buttons a program is given, by
  default, changed, repeating, and in a dialog.
- **Confidence:** the design is Reluva's own.

## Used by

- **`simant`**: SimAnt's whole program
  ([running.md](../../engines/simant/systems/running.md)).
