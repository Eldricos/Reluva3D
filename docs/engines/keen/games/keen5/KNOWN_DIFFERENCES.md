# Commander Keen 5: The Armageddon Machine: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Joysticks and pads are the launcher's.** The three lines for them in the
  Configure menu are off, and *Game Controls* binds them instead.
- **A turn of the mouse wheel**, or the mouse moved, holds the control bound
  to it for 80 milliseconds, longer than a step of the game.
- **Its files go in Reluva's folder** for the game: saved games, scores and
  settings. Those beside the game are read, never changed
  ([saves](../../formats/galaxy-saves.md#in-reluva)).
- **The screens in text** aren't shown: the one it starts with, which says what
  the computer has and waits for a key, and the one it leaves behind. The data
  viewer shows the first.
- **SVGA and smoother scrolling** can be chosen and are kept, but change
  nothing.
- **The window on the way into a level** stays for as long on every computer,
  40 of the monitor's pictures; the original's stays while it reads the level.
- **Past a level's edge,** where Keen gets only by the cheat that has nothing
  stop him, the original reads what its memory holds there, and Reluva finds
  nothing.
- **The cheat that goes to another level** does nothing for one that isn't
  there, 14 or from 16 on; the original tries to read it *(from the code)*.
- **Where a platform's track ends** it stays; the original gives up with an
  error. No track ends in the game's levels.
- **The story's picture** is uncovered in three quarters of a second on every
  computer; the original's takes as long as the computer needs to work out each
  row.

## Bugs fixed

None.

## Not yet as the original

- **Some keys for testing** are missing: with F10, those for the border's
  colour, the count of objects, the memory, recording a demo and
  looking through the sprites. So is F9, which hides the game behind a DOS
  prompt.

## Additions outside the game

- **Continue Game** in the launcher lists the saved games, and starts at one.
- **Pause/Break** pauses, where the launcher's setting has it do so.
- **Verify Game Files** checks every file of release 1.4
  ([files.md](../../formats/files.md#in-reluva)).
