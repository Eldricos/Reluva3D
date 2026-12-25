# Star Wars: Starfighter: unconfirmed items

What these pages say that hasn't been checked against the running original.
Reluva runs the game, but nobody has played it to the end of a mission.

## Read from the code, not seen running

- **The renderer, sound and input are named by registry values** and picked
  by the Windows version. The trial gave the emulator's version, Windows
  XP's. A trace on Windows 98 would show the other names.

- **The same game at each frame rate:** the world moves on by the time each
  frame took ([graphics.md](systems/graphics.md#time)), but whether every
  part of it, such as its computer pilots, uses that time wasn't traced. A
  mission played at 30 and at 60 frames a second would show it.

## Seen running, not traced in the code

- **The keyboard steers with a controller connected** in Reluva, where the
  readme says it doesn't ([controls.md](systems/controls.md)). A run on
  Windows with one would show whether the emulator differs, or the readme.

## Inferred

- **A controller connected after the start isn't noticed.** The game was
  only seen looking for one as it starts.

- **No CD check**: none in the program's strings, and the trial ran without
  a CD. A run of every mission would settle it.
- **The 14 campaign missions** are taken from the names of the scripts and
  missions ([research/first-survey.md](research/first-survey.md)), not from
  play.
- **Eight-digit numbers in the installer's script are 32-bit registry
  values.** An install on Windows would show their kind.
- **How materials look:** the second picture as a pattern mixed in by its
  strength, the clamped edges, and the notes such as `scroll`
  ([formats/mtl.md](formats/mtl.md)). The same model side by side in the
  game and the viewer would show them.
- **A `File` node's place** is used instead of the place of what it stands
  for ([formats/mdl.md](formats/mdl.md)): seen to fit in `base.pmdl`.
- **A weapon's two lists of settings** are its own and its shot's
  ([formats/c3po.md](formats/c3po.md)), from the settings' names.
- **Other releases** (other languages, the later downloads) have the same
  program, libraries and packfile names, so are found as an unknown release.
  None has been seen; a listing of one would settle it.

## Guessed

None yet.

## Settled

- **A save's date, 12/31/8904 in the trial**, was the emulator's:
  `LECSystem.dll` reads it with `GetFileInformationByHandle`, which wasn't
  there. With it, a save shows the day and time it was made.
- **Steering:** left and right, pressed from the same moment of mission 1,
  turn the ship opposite ways, by the keyboard, the mouse and a controller.
