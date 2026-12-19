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
  Reluva can hold no copy. A cell's last row past its piece is clear,
  which looks as the original's did in its recordings
  ([puzzles.md](systems/puzzles.md#in-reluva)).
- **A press let go within a step still clicks**, where the original's,
  let go before its next frame, is lost. At 60 steps a second that's a
  press under about 17 ms, which a mouse button seldom is, but a
  touchpad's tap, and tools that send a press and its letting go at
  once, always are ([interpreter.md](systems/interpreter.md#in-reluva)).
- **A press held as a warp loads stays let go for the panels** until
  it's let go, where the original's is only if it's let go while the
  picture loads: so how long a machine took to load it isn't copied.
  Closing the letters with the hand over the frame's bag so never opens
  the inventory, as it did once in 26 times in the recordings
  ([menus.md](systems/menus.md)).
- **`Call` goes at most 64 deep**, where the original's would run out
  of stack and end; past it the call is reported and passed over. No
  script goes so deep.
- **`Sh_Goto_Warp` finds a panel by its name in any case**, where the
  original matches it as written and would look for a warp of that name
  ([interpreter.md](systems/interpreter.md)). The scripts always write
  the panels' names as the game does.

## Bugs fixed

None yet.

## Not yet as the original

- **A saved sound's path starts with the release's own folder**, in
  Windows' short names, `C:\PROGRA~1\DREAMC~1\THEMYS~1\`, or the one a
  game loaded had; the original's starts with wherever its `game.exe`
  was. Copied to an original installed elsewhere, a save from Reluva
  plays its sounds again only once the scripts start them, and starts
  them twice ([saves.md](systems/saves.md#in-reluva)).
- **The filter's last row** takes the row above, where the game's reads
  past its picture ([panorama.md](systems/panorama.md#in-reluva)).
- **The messages' and tips' text and boxes aren't put together in
  5-6-5**, but in 8-bit channels from the 5-6-5 pictures; and a 15-bit
  display's colours aren't followed, only a 5-6-5 one's
  ([colour.md](systems/colour.md#in-reluva)).
- **The developer's mode isn't there**: the number pad's 4, X, 4, X
  does nothing, where the original's engine went into its own mode,
  with Esc ending a level's script, a readout of its timings, and an
  editor of the hot spots
  ([panorama.md](systems/panorama.md#the-developers-mode)).

## Additions outside the game

- **24-bit colour**, by the launcher's Colours setting: the pictures'
  own colours, with no dither's grain, where the game's are 16-bit
  ([colour.md](systems/colour.md#in-reluva)).
