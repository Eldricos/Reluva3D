# The Family Feud engine

Recognises Family Feud, ShareData's 1987 DOS game of the television show,
and is to play it, written anew. It's for this one game. Engine id
`familyfeud`, in `src/engines/familyfeud/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Family Feud | `familyfeud` | ShareData, 1987 | DOS | One, English; its program gives no version | Recognised, and its files checked; can't be played yet |

Another release for DOS is taken as *unknown release*, by its files' names.
The Apple II and Commodore 64 versions are other programs, and later Family
Feud games are other games: this runs none of them.

## Where it stands

- The launcher finds the game, shows its details and checks its files.
- Starting it only says it can't be played yet. The way there, in phases, is
  in [PLAN.md](PLAN.md).

## Using it

**Add Game…** with the folder holding `menu.exe`. There's no import: the
game came on floppies, and its folder is all of it. Copy the floppies'
files into one folder first, if they aren't in one.

- **A copy that's been played** is found like a new one. The game writes
  only `champs.lst` (its champions) and `flags.ff` (the questions it has
  asked), and neither is needed.
- **Changed questions** are fine: the release is told by the program alone.
- **Verify Game Files** looks for all 90 files. In the release it knows, it
  compares the program, pictures and fonts too, as old floppies lose
  sectors: each one's size, and its first 5,000 bytes. Of a question file it
  only sees that it's there.
- **The icon** is one the launcher draws, as a DOS program has none.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The phases, what each must show, and the decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `familyfeud.cpp` | The `MetaEngine` (detection, checking files) and the `Engine` |
| `metadata/` | The game's details in the launcher |
| `tools/` | `reluva-tool familyfeud` commands (`reluva-tool help familyfeud` lists them) |

## Tests

`reluva-tests familyfeud` runs its unit tests and its engine test
(`tests/engines/familyfeud/`), without the game's files. What they cover,
and what to check by hand: [TESTING.md](TESTING.md).
