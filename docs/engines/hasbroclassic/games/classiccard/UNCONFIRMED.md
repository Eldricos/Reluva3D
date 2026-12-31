# Parker Brothers Classic Card Games: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The movies the card games play:** twelve of the CD's twenty, by the
  program's table and the code that picks from it
  ([systems/game-files.md](systems/game-files.md#the-movies-it-plays)). Only
  these are imported. A playthrough should see that it asks for no other.

- **The animations' speed:** they move on every 26 ms, the fastest the
  program's code allows. A PC of 1999 may have been slower
  ([systems/running.md](systems/running.md#the-main-loop-and-its-clock)).

## Seen running, not traced in the code

- **Pasting a name** with Ctrl+V does nothing in the box for a player's
  name ([research/trial.md](research/trial.md#again-with-the-stand-ins)).

## Inferred

- **What some of a player's record is for:** their settings, their last
  opponents and their scores ([formats/dat.md](formats/dat.md#layout)).
- **That the original quits cleanly on Windows,** in spite of the slip
  Reluva puts right ([systems/running.md](systems/running.md#quitting)).
- **That the original doesn't stop in Mille Bornes** either, as a card is
  carried
  ([systems/running.md](systems/running.md#carrying-a-card-in-mille-bornes)).

## Guessed

None yet.

## Settled

- **The numbers on the command line** (31 December 2026) start a game
  across the network, and no saved game: read from the code
  ([research/program.md](research/program.md#its-developers-ways-in)).
- **The game plays on without its movies and music** (31 December 2026):
  an install alone went through the menus and all nine deals.
