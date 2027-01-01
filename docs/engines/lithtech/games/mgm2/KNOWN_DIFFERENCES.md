# Mini Golf Master 2: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The game's own launcher isn't run,** and its display options aren't
  offered: they were for faults of the display cards of its day. The game's
  own Settings has the renderer, the size and the sound
  ([running.md](systems/running.md#starting-it)).
- **It draws 60 pictures a second,** as on a 60 Hz display. The original
  goes by the display it's on ([running.md](systems/running.md#in-reluva)).

- **The picture is 1024 x 768 at most.** The original offers what the display
  card does. At 1280 x 1024 it draws the hole's view out of its frame
  ([running.md](systems/running.md#beside-the-original)).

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

- **Any control can be given another key, a mouse button or a controller's,**
  the menus' too. The original has no such setting, and a joystick only
  turned the aim and changed the view ([controls.md](systems/controls.md)).
- **It can be paused,** by Pause/Break or by leaving the window.
- **Every course can be opened** by *Unlock All Courses* in the launcher, with
  a switch the game has but doesn't show ([cfg.md](formats/cfg.md)).
- **It's played from one folder without its installer.** The import takes
  the game's files out of the CD's `setup.EXE`
  ([files.md](formats/files.md#importing-it)).
