# The Mystery of the Mummy: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Saved games in Reluva's folder for the game**, as for its other
  games, not `C:\TMOTM\data\` ([saves.md](systems/saves.md#in-reluva)).
- **60 steps a second, on any display**, the rate the original was
  recorded at, where its steps were as fast as it drew, and so as fast
  as the display refreshed ([panorama.md](systems/panorama.md#how-fast-it-steps)).
- **Drawn as often as the display refreshes**, the game still stepping
  60 times a second: the turning drawn between steps, a step behind,
  and the pointer where the mouse is, not waiting for a step. The
  launcher's Frames setting draws once a step, as the game
  ([panorama.md](systems/panorama.md#in-reluva)).
- **Level 5's picture grid and level 4's letters' board read from the
  player's `game.exe`**, where their pictures and sentence are kept:
  Reluva can hold no copy
  ([puzzles.md](systems/puzzles.md#in-reluva)).
- **A press let go within a step still clicks**, where the original's,
  let go before its next frame, is lost. At 60 steps a second that's a
  press under about 17 ms, which a mouse button seldom is, but a
  touchpad's tap, and tools that send a press and its letting go at
  once, always are ([interpreter.md](systems/interpreter.md#in-reluva)).
- **`Call` goes at most 64 deep**, where the original's would run out
  of stack and end; past it the call is reported and passed over. No
  script goes so deep.
- **`Sh_Goto_Warp` finds a panel by its name in any case**, where the
  original matches it as written and would look for a warp of that name
  ([interpreter.md](systems/interpreter.md)). The scripts always write
  the panels' names as the game does.

- **A 15-bit display's colours aren't followed**, only a 5-6-5 one's:
  the original takes everything to 5-5-5 on such a display, which few
  had ([colour.md](systems/colour.md#in-reluva)).
- **In a fair session the game's own skips do nothing**: the keys that pass
  level 2's slider and level 4's start, and the hot spot that fills in part
  of level 5's grid ([achievements.md](systems/achievements.md#cheats)). In
  a casual one they work as in the original.
- **The developer's mode isn't there**: the number pad's 4, X, 4, X
  does nothing, where the original's engine went into its own mode,
  with Esc ending a level's script, a readout of its timings, and an
  editor of the hot spots: the developers' tools, not the game
  ([panorama.md](systems/panorama.md#the-developers-mode)).

## Bugs fixed

None yet.

## Not yet as the original

- **A saved sound's path starts with a Windows folder Reluva has to be
  told**: the setting *Original Game's Folder*, else the release's own,
  `C:\PROGRA~1\DREAMC~1\THEMYS~1\`, or the one a game loaded had; the
  original's starts with wherever its `game.exe` is. Copied to an
  original in another folder, a save from Reluva plays its sounds again
  only once the scripts start them; with the setting given, as the
  original's own ([saves.md](systems/saves.md#the-original-games-folder)).
- **The filter's last row** takes black from under the picture, where
  the game's reads past it, into what Windows has there: black on
  Windows NT *(inferred)*, the screen's top rows in Reluva's emulator
  ([panorama.md](systems/panorama.md#the-filter)).

## Additions outside the game

- **24-bit colour**, by the launcher's Colours setting: the pictures'
  own colours, with no dither's grain, where the game's are 16-bit
  ([colour.md](systems/colour.md#in-reluva)).
- **Continue Game**, from the launcher: a saved game loaded over the
  main menu as its Load does, without the logos first.
- **An install that isn't Full** isn't played from its folder, as the
  game would play it with its CD in the drive: it's imported with the
  CD's files ([game-files.md](systems/game-files.md#the-cd-and-the-install)).
- **Controls bound anywhere**: each of the game's controls in Game
  Controls, to any key, mouse or controller input, and a controller's
  stick moving the pointer ([controls.md](systems/controls.md)).
