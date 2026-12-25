# Family Feud: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

None yet.

## Bugs fixed

The original's oddities are kept ([PLAN.md](PLAN.md#decisions)), but for:

- **A champion's name of 16 letters** no longer runs on into its winnings,
  which put bytes that aren't text into `champs.lst`
  ([champs-lst.md](formats/champs-lst.md#behaviour)). The game lets nobody
  type one, so only a file made otherwise shows it.

## Not yet as the original

- **The game can't be played.** Reluva reads its files and shows them;
  starting it says so and returns to the launcher.

## Additions outside the game

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one, and
  doesn't see that a question file is cut short.
