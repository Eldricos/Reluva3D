# Running a 16-bit game for a player

## What it is

What stands between a player and a game's own 16-bit program on
[Windows for 16-bit programs](win16.md): their input, the picture and the
pointer, the game's folder and Reluva's, the help, and leaving.
`x86::runWin16Program` (`src/emulation/x86/win16_host.h`) does all of it,
from a `Win16HostOptions` the engine fills in:

| What the engine gives | |
|---|---|
| `name`, `program` | The game's name, for messages and the help's title, and its program's file name |
| `arguments` | Its command line, if any: a saved game to open |
| `game`, `saves` | The player's copy, and Reluva's folder for the game |
| `width`, `height` | The screen's size: at least 640x480 |
| `controls`, `settings` | The game's controls, and the player's bindings of them |
| `mixer`, `makeSynth` | Its sound, if there's a sound output, and what its music plays on |
| `editHelpTopic` | A help topic's title as it's to be shown, for a file whose own have more in them |
| `confirmQuit` | Whether the player does leave |

The engine keeps what's the game's own: finding and checking it, its
options, and its table of controls.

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
- **The picture:** 256 colours, shown when something in it changes, at most
  every 15 milliseconds.
- **The pointer:** the program's own cursor, as the system's pointer. Reluva
  can't move that one, so where the program puts the pointer itself
  (`SetCursorPos`), the system's is hidden and the program's drawn in the
  picture until the mouse is next moved; buttons are pressed there.
  A button's event isn't a move as well: the program is told of a move only
  when the mouse is somewhere else, as Windows does *(inferred)*.
- **Help** (`x86::Win16Help`, `src/emulation/x86/win16_help.h`): what a
  program asks of `WinHelp`, by contents or a topic's number, is shown over
  the picture in the viewer the other engines use
  (`src/graphics/help_viewer.h`). The program waits meanwhile; its sound
  goes on. A number that isn't in the file opens the contents *(guessed)*.
- **Leaving,** by closing the window or for the launcher, in the game or in
  its help, asks the engine and then stops the program where it is. The
  program isn't sent `WM_CLOSE`, so doesn't ask anything of its own.

Not supported: more than one program at a time.

## How it works

**Time.** The program's clock is milliseconds since it started. When it
waits for a message, Reluva waits too, a millisecond at a time, looking for
input. A program that asks for messages or the time over and over is given a
millisecond's wait once it has asked 64 times within one, so as not to keep
a processor busy; while it runs, input is looked for every 5.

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

**From a script.** `src/devtools/play_script.h` has a `play` command for an
engine's `reluva-tool` commands: it plays the game with no window from a
list of times and what to do at each (keys, clicks, a controller's
buttons), prints a checksum of the picture where it's asked to, and keeps
the pictures. The clock moves only as the program waits or looks at it, so
a script always gives the same. An engine's game-files test is made of
these.

## Sources and checks

- `common.unit.win16_host` runs a program of our own, in machine code
  (`tests/support/win16_program.h`), on a system with no window: what it's
  given for keys, clicks, changed bindings and a controller; the file it
  writes; the pointer it moves; its help, from two made-up files and a
  missing one; whether it finds a sound library; and leaving.
- `common.unit.win16_bindings` and `common.unit.win16_folders` take those
  two by themselves.
- **Checked by hand** with SimAnt for Windows (1.34, 1992), in a window and
  full screen
  ([what was tried](../../engines/simant/TESTING.md)).
- **Confidence:** the design is Reluva's own; confirmed by running it,
  unless marked.

## Used by

- **`simant`**: SimAnt's whole program
  ([running.md](../../engines/simant/systems/running.md)).
- **`simfarm`**: SimFarm's whole program
  ([running.md](../../engines/simfarm/systems/running.md)).
