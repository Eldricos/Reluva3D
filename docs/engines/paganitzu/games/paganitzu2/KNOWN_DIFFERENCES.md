# Paganitzu Part 2: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Keys are never missed.** The original doesn't look at F1, Esc or P while an
  arrow is held ([menu](../../systems/menu.md#in-reluva)).
- **A page of a hint** goes away at a press. In the original a key held down
  turns page after page.
- **Short sounds are clicks,** as they should be on a real PC. DOSBox makes
  beeps of them ([sounds](../../systems/sounds.md#against-dosbox)).
- **Square pixels.** The picture is 320x200 with pixels as wide as they're
  high; a screen of the time made them a little taller.
- **One pace on every computer.** What the original does as fast as the PC
  manages (boxes opening, a room appearing, points being counted, the logos and
  pictures of the title) goes at a set one
  ([the loop](../../systems/game-loop.md#in-reluva),
  [the title](../../systems/title.md#in-reluva)).
- **The ending and the scene after room 10** don't fall behind the clock, as the
  original does on a slow PC. The lightning's flashes can always be seen, how
  often Al blinks doesn't depend on the PC, and Esc answers the ending's
  question as N does ([the ending](../../systems/ending.md#in-reluva)).
- **A name for the high scores** is written in the game's own letters, not in
  the PC's ([high scores](../../systems/score-and-lives.md#the-high-scores)).
- **Back to DOS** ends the game at once. The original leaves a screen of text on
  how to order.
- **"Saving" and "Loading"** can be read, for 0.15 seconds.
- **Saved games and high scores** go to Reluva's own folder, in the original's
  format; those in the game's folder are only read
  ([saves](../../formats/saves.md#in-reluva)).
- **The joystick** needn't be held still first for its middle to be found, and
  plays along with the keyboard, not in its place.
- **CGA's name for the high scores** is in the game's own letters too.

## Bugs fixed

- **An amulet at the room's edge** clears nothing outside it. The original goes
  past the edge, into other variables ([Al](../../systems/al.md#in-reluva)).
- **Levers under a message's box** are drawn as they are when it closes. The
  original draws them as they were when the room started.

## Not yet as the original

- **Sound is on** as the game starts, as `PAGA2.EXE`'s questions aren't asked;
  the menu turns it off.

## Additions outside the game

- *Verify Game Files* and the other things the launcher does for each game
  ([README.md](../../README.md#in-the-launcher)).
- A controller works without setting it up, and every key can be changed.
