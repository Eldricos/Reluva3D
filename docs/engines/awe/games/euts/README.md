# Evil Under the Sun

Game id `euts`, on the [AWE engine](../../README.md); its own code is in
`src/engines/awe/euts/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English retail, three CDs (`euts.exe`, 27 September 2007) | `euts.exe` and `Text/itemlist.txt` | its files read; not playable |
| Any other | the same files, whatever their contents | as the English, untried |

## Where it stands

Phase 1 of [PLAN.md](PLAN.md) is done: the game is recognised, imported
from its three CDs, and every file but its scenes is read, as the game's
own DLLs read them: the Granny 2.7 models and animations
([../../formats/gr2.md](../../formats/gr2.md#granny-27-evil-under-the-sun)),
the movies, sounds, pictures and text. Its scenes (`.ac3`) are phase 2.
It's Orient Express's code grown on.

## Using it

Not playable yet. Its files can be looked at: add the installed game to
the launcher, or import it from the CDs (the first, then "Add other
disc..." for each of the other two), and open it in `reluva-viewer`.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands |
| [PLAN.md](PLAN.md) | The survey, the phases, the decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

What the three games share is on the engine's pages
([../../README.md](../../README.md)) and Orient Express's
([../motoe/README.md](../motoe/README.md)), whose code this game's grew
from.

## Terms

- **Hastings, Poirot:** the player is Hastings, in 1940, replaying
  Poirot's case as Poirot ([PLAN.md](PLAN.md#what-the-survey-found)).
