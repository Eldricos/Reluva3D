# Galaxy Angel: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The font:** BIZ UDGothic, as MS Gothic can't be given away
  ([PLAN.md](PLAN.md#decisions)). Its letters take the same room, but are
  heavier and have shapes of their own.
- **Frames a second:** at most 60, whatever the screen's rate.
- **A movie's file stays as it is:** the game rewrites it to play it, and
  again after. Reluva tells it that the file can't be written, and restores
  the movie as it's read ([movies.md](formats/movies.md#in-reluva)).
- **The smaller movies** are made twice as large by doubling each pixel. A
  graphics card's own scaling, which the original had, was likely smoother
  *(inferred)*.

## Bugs fixed

None yet.

## Not yet as the original

None known.

## Additions outside the game

- **Import:** the game's files are taken from its CDs without its
  installer, on a PC set to any language
  ([files.md](formats/files.md#in-reluva)).
- **Controls of the player's choice, and a controller:** the original has
  fixed keys and the mouse ([controls.md](systems/controls.md#in-reluva)).
- **Continue Game** starts from a saved game, past the logo and the title
  screen ([running.md](systems/running.md#in-reluva)).
- **Pause:** Reluva's *Manual Pause* stops it anywhere, in a conversation or a
  movie too.
