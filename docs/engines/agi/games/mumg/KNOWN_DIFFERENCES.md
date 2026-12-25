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

## Bugs fixed

None yet.

## Not yet as the original

- **The game can't be played.** Reluva only recognises it, and reads its
  files ([PLAN.md](PLAN.md#phases)).

## Additions outside the game

- **Checking the game's files**, with *Verify Game Files* in the launcher
  and with `reluva-tool agi check`.
- **Looking into its files**, with `reluva-tool agi`
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
