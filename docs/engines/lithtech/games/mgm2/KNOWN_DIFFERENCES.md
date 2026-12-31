# Mini Golf Master 2: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The game's own launcher isn't run,** and its display options aren't
  offered. The game runs with Direct3D at the size its own settings say,
  640 x 480 at first ([running.md](systems/running.md#starting-it)).
- **It draws 60 pictures a second,** as on a 60 Hz display. The original
  goes by the display it's on ([running.md](systems/running.md#in-reluva)).

## Bugs fixed

- **A hole's loading can't stop for good.** The original can lose a request
  between two of its threads and wait forever
  ([running.md](systems/running.md#a-request-lost-between-two-threads)).
- **A ball can't be held at a corner for good.** The original gives up on
  freeing one that rolls straight into a wall's point, and the putt never
  ends ([running.md](systems/running.md#a-ball-held-at-a-corner)).

## Not yet as the original

- **No games over a network.** DirectPlay's calls aren't all stood in for.
  The menus offer none.

## Additions outside the game

- **It's played from one folder without its installer.** The import takes
  the game's files out of the CD's `setup.EXE`
  ([files.md](formats/files.md#importing-it)).
