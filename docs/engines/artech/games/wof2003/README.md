# Wheel of Fortune 2003

Game id `wof2003`, on the [Artech engine](../../README.md). It's the
game show for Windows, developed by Artech Studios and published by
Infogrames in 2002: three players spin the wheel and solve puzzles, with
Vanna White turning the letters. Its own code will be in
`src/engines/artech/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English CD (Windows), and an install from it; `Wheel3.exe` built 25 August 2002 | Not yet: the files to recognise it by are in [research/first-survey.md](research/first-survey.md#files-to-recognise-it-by) | Not yet recognised |

## Where it stands

Phase 1 of [PLAN.md](PLAN.md): the engine is started from the template,
and the retail files have been surveyed
([research/first-survey.md](research/first-survey.md)). It recognises
nothing yet.

## Using it

Not playable yet. The plan is to add an install folder with
**Add Game...**, or the CD with **Import Game...**, which will take the
files out of the CD's InstallShield cabinets and copy its `Data` and
`Video` folders, so the game runs without the CD
([PLAN.md](PLAN.md#phases)).

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [research/](research/README.md) | Working notes: the first survey of the retail files |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

`formats/` and `systems/` are made with their first pages.

## Terms

- **Vanna:** Vanna White, the show's letter-turner; `Vanna.dat` holds
  her voice.
- **Bonus Round:** the last puzzle, played by the winner alone, from
  `Bonus.bin`; the main game's puzzles are in `Regular.bin`.
- **Bonus Question:** not the Bonus Round: a $3,000 question after a
  puzzle of certain categories, as the game's `ReadMe.txt` describes it.
