# Mixed-Up Mother Goose: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No original disk.** The original's loader, `sierra.com`, asks for it
  before the game starts. Reluva doesn't run the loader.
- **Every volume in one folder.** The original asks for another disk when a
  resource isn't where it should be. Reluva has them all together, and
  takes it for a damaged file
  ([resources.md](formats/resources.md#behaviour)).

- **The letters.** The original's are the computer's own, from its BIOS.
  Reluva has letters of its own in the same cells
  ([cell-font.md](../../../../common/graphics/cell-font.md)).
- **A message too long for its window** is cut to 19 lines. The original
  shows one of its own that says so. This game has none.

## Bugs fixed

None of these shows in this game.

- **A fill with many corners** stops the original with "Stack blown."
  ([drawing.md](systems/drawing.md#in-reluva)).
- **A `%` kept with `\`** can still be taken for a code
  ([text.md](systems/text.md#in-reluva)).
- **A line broken at a space of the line before it** gives a window of the
  wrong size ([text.md](systems/text.md#in-reluva)).

## Not yet as the original

- **The game can't be played.** Reluva recognises it, reads its files, and
  draws its pictures ([PLAN.md](PLAN.md#phases)).

## Additions outside the game

- **Checking the game's files**, with *Verify Game Files* in the launcher
  and with `reluva-tool agi check`.
- **Looking into its files**, with `reluva-tool agi`
  and in `reluva-viewer`
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
