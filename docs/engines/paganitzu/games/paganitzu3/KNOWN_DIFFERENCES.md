# Paganitzu Part 3: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Keys are never missed.** The original doesn't look at F1, Esc or P while an
  arrow is held ([menu](../../systems/menu.md#in-reluva)).
- **Short sounds are clicks,** as they should be on a real PC. DOSBox makes
  beeps of them ([sounds](../../systems/sounds.md#against-dosbox)).
- **Square pixels.** The picture is 320x200 with pixels as wide as they're
  high; a screen of the time made them a little taller.
- **One pace on every computer.** What the original does as fast as the PC
  manages (boxes opening, a room appearing, points being counted, the logos and
  pictures of the title, a speaking statue's glint) goes at a set one
  ([the loop](../../systems/game-loop.md#in-reluva),
  [the title](../../systems/title.md#in-reluva)).
- **The ending** doesn't fall behind the clock, as the original does on a slow
  PC ([the ending](../../systems/ending.md#in-reluva)).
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

- **Room 20 doesn't hang.** The original can stop for good while it looks for a
  place for a wall above Al ([rooms'
  events](../../systems/room-events.md#in-reluva)).
- **The curse takes no turn from Al** as it strikes him half way through a step
  ([Al](../../systems/al.md#in-reluva)).
- **No stray ooze** is drawn where a boulder lies on a cell it was taken from
  ([Al](../../systems/al.md#in-reluva)).
- **A dead Al** isn't taken to the other world or the next room
  ([Al](../../systems/al.md#in-reluva)).
- **A loaded game** is drawn with its own world's tiles
  ([saves](../../formats/saves.md#behaviour)).
- **A speaking statue that isn't there** any more puts no glint at the top left
  of the screen.

## Not yet as the original

- **Sound is on** as the game starts, as `PAGA3.EXE`'s questions aren't asked;
  the menu turns it off.

## Additions outside the game

- *Verify Game Files* and the other things the launcher does for each game
  ([README.md](../../README.md#in-the-launcher)).
- A controller works without setting it up, and every key can be changed.
