# The Haunting of Majesty Manor: starting, pausing and its files

> **Status:** partial · **Code:** `src/engines/tgb/program.cpp`, `src/engines/tgb/script/files.cpp` for the files · **Checked against:** the original running, and its log · **Confidence:** confirmed unless marked

## Overview

The game opens at 1024 x 768 on the whole screen, plays the publisher's
and the makers' logos, and goes to its menu.

## How it works

### Starting

The original writes each script's name in `console.log` as it loads it, in
this order:

1. `main.cs`, which is text and isn't logged, then `common/main.cs`.
2. `common/preferences/defaultPrefs.cs` and `prefs.cs`, then the scripts in
   `common/gameScripts/` and `common/gui/`. The window opens after
   `cursor.cs`.
3. `ghost_hunter/main.cs`, then `managed/datablocks.cs`, `persistent.cs`
   and `brushes.cs`.
4. `gameScripts/audioSetup.cs`, `gui/customprofiles.cs`,
   `gui/mainScreen.gui` and `gameScripts/game.cs`, which load the other
   scripts and screens.
5. `data/Levels/empty_Level.t2d`, a level with nothing in it, before the
   first room.
6. A room's two scripts, when it's first opened
   ([rooms.md](rooms.md#a-rooms-scripts)).

### Finding files

Scripts name files in capitals or not as they like: `restartATTIC.gui` is
`restartAttic.gui.dso` on the disc. `~/` at a path's start is the top
folder the script is in: `ghost_hunter/`, or `common/`. `./` is the
script's own folder.

`setModPaths` says which top folders the scripts see: `main.cs` gives
`common` and `ghost_hunter`. Files beside them, such as `main.cs`, can be
read too, but not written with a `FileObject`.

### Losing focus

When the window loses focus, the program calls the script function
`windowFocusChanged` with 0, and with 1 when it's back (0x4d1736). The
game's own, in `game.cs`, pauses the game on losing it, and only logs that
it's back: the player goes on with a click. *(from the code)*

### The trial check

The scripts can end a trial after a time. They ask two functions of the
program *(from the code)*:

- **`RegisteredVersion`** (0x424e3d) is false only if the environment
  variable `ALTUSERNAME` is `DEFAULT`. A trial's wrapper would set it.
- **`getTrialTimeLeft`** (0x423c88) gives the variable `TIMELEFTTOTAL`.

Started without a wrapper, as the CD's release always is, the first gives
1 and the second nothing: a full game, with no time limit.

### The files it writes

All in its own folder:

| File | What |
|---|---|
| `ghost_hunter/data/savefiles/` | The players and their saves ([xav.md](../formats/xav.md)) |
| `common/preferences/prefs.cs` and its `.dso` | Settings |
| `console.log` | What it did |

## In Reluva

`Program` starts `main.cs`, which goes on to the rest in the same order.
`ScriptFiles` finds files as said above, and keeps those that scripts
write in the game's saves folder, laid over the game's own, which never
changes. The program's two answers about a trial are those of a full
game. Leaving, by the game's button or the window's, calls `onExit`, which
writes the settings.

## Sources and checks

- **Where the facts come from:** the original's `console.log`, from
  starting it to entering a room; the program and the scripts.
- **How it was checked:** the original was run, and a script of ours
  logged the trial's two answers.

## Open questions

- **Windowed play,** and what the settings change.
