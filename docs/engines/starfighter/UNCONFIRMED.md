# Star Wars: Starfighter: unconfirmed items

What these pages say that hasn't been checked against the running original.
Reluva only runs the game from `reluva-tool`, with no window.

## Read from the code, not seen running

- **The renderer, sound and input are named by registry values** and picked
  by the Windows version. The trial gave the emulator's version, Windows
  XP's. A trace on Windows 98 would show the other names.

## Seen running, not traced in the code

- **The frame rate:** 25 to 30 frames a second in the menus, and 38 to 54
  in mission 1, so the game doesn't hold flight to 30. Whether it plays the
  same at each rate isn't known; its use of the clock would settle it.
- **Steering by the arrow keys:** pressed for half a second each in
  flight, but not told apart from the ship's own path in the pictures. A
  person flying it would settle it.

## Inferred

- **No CD check**: none in the program's strings, and the trial ran without
  a CD. A run of every mission would settle it.
- **The 14 campaign missions** are taken from the names of the scripts and
  missions ([research/first-survey.md](research/first-survey.md)), not from
  play.
- **Eight-digit numbers in the installer's script are 32-bit registry
  values.** An install on Windows would show their kind.

- **Other releases** (other languages, the later downloads) have the same
  program, libraries and packfile names, so are found as an unknown release.
  None has been seen; a listing of one would settle it.

## Guessed

None yet.

## Settled

- **A save's date, 12/31/8904 in the trial**, was the emulator's:
  `LECSystem.dll` reads it with `GetFileInformationByHandle`, which wasn't
  there. With it, a save shows the day and time it was made.
