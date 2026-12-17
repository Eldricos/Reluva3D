# The Mystery of the Mummy: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Pictures in 24-bit colour.** `game.exe` takes its pictures to the
  display's 16-bit colour, with error diffusion; Reluva keeps the 24 bits
  the codec gives, which look the same but for the dither's grain and
  banding ([vr.md](formats/vr.md#colour)).
- **Saved games in Reluva's folder for the game**, as for its other
  games, not `C:\TMOTM\data\` ([saves.md](systems/saves.md#in-reluva)).

## Bugs fixed

None yet.

## Not yet as the original

- **Level 5's picture grid needs the game's `game.exe`**, its picture
  read from there; a cell's last row is clear past its piece, and the
  cheat's random numbers are Reluva's own, made as the game's library
  makes them ([puzzles.md](systems/puzzles.md#in-reluva)).
- **The bag's and the parcel's messages stay 5 seconds** when no message
  is shown, where the original's set no time of their own; a renamed
  item's picture is drawn at once ([items.md](systems/items.md#in-reluva)).
- **The gauge goes on with no panel shown at all**, which the original's
  would take as a menu; in a level the frame is always shown
  ([timers.md](systems/timers.md#in-reluva)).
- **Saving and loading are partly there** ([saves.md](systems/saves.md#in-reluva)):
  a sound's path is written without the game's root, as
  `Level<n>\<file>`.
- **A panorama's colours aren't cut to 5-6-5** ([panorama.md](systems/panorama.md#in-reluva)):
  each pixel takes the game's texel, but in the picture's own colours;
  through the filter a pixel can differ from the game's by a step of
  5-6-5, and the last row takes the row above where the game's reads
  past its picture.
- **`Call` goes at most 64 deep**, where the original's would run out
  of stack; past it the call is reported and passed over.
- **A movie's sound track isn't chosen**: `SH_Play_Movie`'s second
  number is passed over, the first track played; no script gives one
  and no movie has two ([movies.md](systems/movies.md#in-reluva)).
- **A press let go within a step still clicks a hot spot**, where the
  original's, let go before its next frame, is lost
  ([interpreter.md](systems/interpreter.md#when-a-test-runs)).
- **The game steps 30 times a second**, where the original steps as fast
  as it draws, its turning a step's
  ([interpreter.md](systems/interpreter.md#open-questions)).

## Additions outside the game

None yet.
