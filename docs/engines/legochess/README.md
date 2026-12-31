# The LEGO Chess engine

For Krisalis Software's LEGO Chess for Windows, whose own program it will
run from the player's copy ([PLAN.md](PLAN.md)). It's for this one game.
Engine id `legochess`, in `src/engines/legochess/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| LEGO Chess | `legochess` | LEGO Media, 1998 | Windows | English (2.05) | Recognised and imported; not yet run |

The CD's installer also names the game in Danish, French, German, Italian,
Norwegian and Spanish. Only the English release has been studied.

## Where it stands

The launcher recognises the game, imports it from its CD, the CD's image
or an install, and verifies its files ([game-files.md](systems/game-files.md)).
Started, it shows an empty screen: the program has been tried in Reluva's
x86 emulator, but outside the engine
([the first survey](research/first-survey.md)). What comes next is in
[PLAN.md](PLAN.md#phases).

## Using it

- **From the CD or its image:** *Import Game...*, and the folder with the
  `.cue` or `.iso` in it, or the CD's own. It has everything the game
  needs; the import takes about 370 MB.
- **From an install:** *Add Game...* takes it as it is, without the films,
  which are only on the CD: the details say so under *Missing Content*. If
  the install left `pirates.res`, `western.res` or `tutorial.res` on the
  CD, the launcher asks for the CD (*Discs Needed*). *Import Game...* with
  the install and the CD puts both in one folder.
- **On the command line:** `reluva-tool import <source folder>
  <destination folder>`, and `reluva-tool legochess verify <game folder>`.

The game can't be played yet.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan: its phases and the decisions taken |
| [systems/game-files.md](systems/game-files.md) | The game's files, the CD's part in it, and how Reluva recognises, imports and verifies it |
| [research/](research/README.md) | Working notes: [the first survey](research/first-survey.md) of the CD, an install and the program |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `legochess.cpp` | The `MetaEngine` (what the launcher asks of the game, making an `Engine`) and the `Engine` |
| `detection.cpp` | The releases, importing, what's missing, and verifying |
| `metadata/` | The game's details for the launcher |
| `tools/` | `reluva-tool legochess` commands (`reluva-tool help legochess` lists them) |

## Tests

- `reluva-tests legochess` runs its unit tests and its engine test
  (`tests/engines/legochess/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Plug-in:** one of the game's three renderers, a `KLIB_*_PlugIn.dll`
  beside its program: Software, Glide (for 3dfx cards) or DirectX.
- **Set:** the pieces and board a game is played with: Pirates, Western or
  Traditional, which the game's files call `staunton`.
- **Advisor:** either of the two characters beside the board in a game, who
  are films (`Advisors/`).
