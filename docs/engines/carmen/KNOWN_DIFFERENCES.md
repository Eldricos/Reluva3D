# Carmen Sandiego: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The mouse and controllers always move the pointer,** whether Tab has
  the game in mouse or keyboard mode. So there's no joystick mode, which
  Tab also goes to in the original if it finds one
  ([systems/screen.md](systems/screen.md#in-reluva)).
- **The sound's device is chosen in the launcher,** and is a Sound Blaster,
  an AdLib or the PC speaker. The original also has the Game Blaster,
  Covox, Tandy and PS/1, and looks for the one there is
  ([systems/sound.md](systems/sound.md#in-reluva)).
- **The game's clock keeps time while a tune plays,** where the original's
  loses a little ([systems/sound.md](systems/sound.md#in-reluva)).
- **A click ends the wait for the lift's bell,** as a key does
  ([systems/lift.md](systems/lift.md#in-reluva)).
- **The roster is in the player's saves folder,** not the game's, with
  zeros past its last agent. It's written before the game goes on, and a
  message says if it can't be. A damaged one stops the game from starting
  ([formats/saves.md](formats/saves.md#in-reluva)).
- **Loading takes no time,** where the original reads its disk
  ([systems/lift.md](systems/lift.md#in-reluva)).

What's planned to differ is in [PLAN.md](PLAN.md#decisions).

## Bugs fixed

None yet.

## Not yet as the original

- **Promotions** aren't there: an agent's cases are counted, but their rank
  stays, and there's no question, letter or last case.
- **A case can't be saved:** Abort's button for it says that it couldn't be.
  Leaving the game gives the case up
  ([systems/chronoskimmer.md](systems/chronoskimmer.md#in-reluva)).

## Additions outside the game

- **Controllers,** and Game Controls, where every control can be put on any
  input ([README.md](README.md#controls)).
