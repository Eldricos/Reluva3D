# Running a 16-bit game for a player

## What it is

What stands between a player and a game's own 16-bit program on
[Windows for 16-bit programs](win16.md), as far as it's shared: the game's
folder and Reluva's, `x86::Win16Folders`
(`src/emulation/x86/win16_folders.h`).

## What Reluva supports

- **Files**: the
  program sees its folder as `C:\GAME`. It's read from the player's copy,
  but whatever is opened for writing goes in Reluva's folder, first copied
  there if the game has it, and is read from there afterwards. A listing
  has both folders' files. What's written in `C:\WINDOWS`, `WIN.INI`
  included, goes in a folder `WINDOWS` in Reluva's. Nothing else is there.

## Sources and checks

- `common.unit.win16_folders`: writing beside the game's folder, never in
  it, and listing both.
- **Confidence:** the design is Reluva's own.

## Used by

- **`simant`**: SimAnt's whole program
  ([running.md](../../engines/simant/systems/running.md)).
