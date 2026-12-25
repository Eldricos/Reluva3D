# Family Feud: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Only the sound's key switches the sound.** In the original any key that
  makes no character does, an arrow or F2 too, where it waits for a key
  ([screens.md](systems/screens.md#keys)). In Reluva those count as any other
  key.
- **Keys that make no visible letter aren't typed.** The original takes Tab,
  Esc and a letter with Ctrl into a name or an answer, where they can't be seen.
- **A held key counts once,** but for letters, Backspace and moving through
  the champions. In the original it goes on filling the keyboard's buffer.
- **Where the files are written:** with Reluva's saves, not in the game's
  folder.

## Bugs fixed

The original's oddities are kept ([PLAN.md](PLAN.md#decisions)), but for:

- **A champion's name of 16 letters** no longer runs on into its winnings,
  which put bytes that aren't text into `champs.lst`
  ([champs-lst.md](formats/champs-lst.md#behaviour)). The game lets nobody
  type one, so only a file made otherwise shows it.
- **Every answer starts covered,** in every game. In the original some may
  still count as open from the game before, which can hang it
  ([questions.md](systems/questions.md#marks-left-from-an-earlier-game)).
- **A question file that can't be read** is passed over for the next, as a
  missing one is in both. The original plays with whatever it read of it.

## Not yet as the original

- **There's no Fast Money.** After the fourth round the board stays till a key
  is pressed, and another game begins. So there are no winnings, and nobody
  joins the champions or leaves them.

## Additions outside the game

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one, and
  doesn't see that a question file is cut short.
