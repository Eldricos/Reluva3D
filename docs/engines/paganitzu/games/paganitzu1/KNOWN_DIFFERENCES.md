# Paganitzu Part 1: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Keys are never missed.** The original doesn't look at F1, Esc, P or F6
  while an arrow is held ([menu](../../systems/menu.md#in-reluva)).
- **Short sounds are clicks,** as they should be on a real PC. DOSBox makes
  beeps of them ([sounds](../../systems/sounds.md#against-dosbox)).
- **Square pixels.** The picture is 320x200 with pixels as wide as they're
  high; a screen of the time made them a little taller.
- **One pace on every computer.** What the original does as fast as the PC
  manages (the water, boxes opening, a room appearing, the logos and pictures of
  the title) goes at a set one ([the
  loop](../../systems/game-loop.md#in-reluva), [the
  title](../../systems/title.md#in-reluva)).
- **The ending** doesn't fall behind the clock, as the original does on a slow
  PC. Its flashes and stars can always be seen, and Esc answers its question as
  N does ([the ending](../../systems/ending.md#in-reluva)).
- **A name for the high scores** is written in the game's own letters, not in
  the PC's ([high scores](../../systems/score-and-lives.md#the-high-scores)).
- **Back to DOS** ends the game at once. The original leaves a screen of text on
  how to order.
- **"Saving" and "Loading"** can be read, for 0.15 seconds.
- **Saved games and high scores** go to Reluva's own folder, in the original's
  format; those in the game's folder are only read
  ([saves](../../formats/saves.md#in-reluva)).
- **1.01 plays as 1.02** in the dark room, where a boulder isn't drawn as it's
  pushed. In 1.01 it's seen.
- **1.02 has 1.01's four screens** on how to order. Its own program leaves out
  the second.
- **The joystick** needn't be held still first for its middle to be found, and
  plays along with the keyboard, not in its place.
- **A controller's first button** only selects, closes a message and starts a
  room again. In the original either button of the joystick opens the menu.
- **CGA's name for the high scores** is in the game's own letters too.

## Bugs fixed

- **Spikes right below Al** can't stop the game for good
  ([creatures](../../systems/creatures.md#slips-in-the-original)).
- **Nothing outside the room** is looked at as if it were in it: a wall is all
  round it. A made-up room without walls stops the original with an error.

## Not yet as the original

- **Sound is on** as the game starts, as `PAGA1.EXE`'s questions aren't asked;
  the menu turns it off.

## Additions outside the game

- *Verify Game Files* and the other things the launcher does for each game
  ([README.md](../../README.md#in-the-launcher)).
- A controller works without setting it up, and every key can be changed.
