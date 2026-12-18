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

## Bugs fixed

None yet.

## Not yet as the original

- **Level 5's picture grid needs the game's `game.exe`**, its picture
  read from there, and a cell's last row is clear past its piece
  ([puzzles.md](systems/puzzles.md#in-reluva)).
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
- **`Call` goes at most 64 deep**, where the original's would run out
  of stack; past it the call is reported and passed over.
- **A press let go within a step still clicks a hot spot**, where the
  original's, let go before its next frame, is lost
  ([interpreter.md](systems/interpreter.md#when-a-test-runs)).

## Additions outside the game

- **24-bit colour**, by the launcher's Colours setting: the pictures'
  own colours, with no dither's grain, where the game's are 16-bit
  ([colour.md](systems/colour.md#in-reluva)).
