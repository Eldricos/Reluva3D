# Wheel of Fortune 2003

Game id `wof2003`, on the [Artech engine](../../README.md). It's the
game show for Windows, developed by Artech Studios and published by
Infogrames in 2002: three players spin the wheel and solve puzzles, with
Vanna White turning the letters. Its code is in `src/engines/artech/`
(`detection.cpp`, recognising and importing it).

## Releases

| Release | Recognised by | State |
|---|---|---|
| English CD (Windows), imported; `Wheel3.exe` built 25 August 2002 | `Wheel3.exe` and `Data/wheel.dat`, by their signatures ([game-files.md](systems/game-files.md#telling-the-release-apart)) | Recognised and imported; doesn't run yet |
| Other releases | `Wheel3.exe`, `Data/wheel.dat` and `Data/menus.dat` by their names: "unknown release" | Not checked |

## Where it stands

Phases 1 and 2 of [PLAN.md](PLAN.md): the English CD is recognised and
imported, its setup's InstallShield 6 cabinet read, into one folder the
game can run from without the CD
([systems/game-files.md](systems/game-files.md)). The game doesn't run
yet: the engine shows an empty screen.

## Using it

Not playable yet. Choose **Import Game...** and the CD, or a copy of it
(the folder with `data1.hdr`): Reluva takes the program out of the CD's
setup and copies the puzzles, the `Data` folder and the movies beside
it, 564 MB, and adds the game to the launcher. The folder the game was
installed to isn't enough on its own, as its setup leaves the data and
the movies on the CD; **Add Game...** takes a folder imported before.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [systems/](systems/) | How the game behaves: [game-files.md](systems/game-files.md), its files, recognising and importing them |
| [research/](research/README.md) | Working notes: the first survey of the retail files |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

`formats/` is made with its first page.

## Terms

- **Vanna:** Vanna White, the show's letter-turner; `Vanna.dat` holds
  her voice.
- **Bonus Round:** the last puzzle, played by the winner alone, from
  `Bonus.bin`; the main game's puzzles are in `Regular.bin`.
- **Bonus Question:** not the Bonus Round: a $3,000 question after a
  puzzle of certain categories, as the game's `ReadMe.txt` describes it.
