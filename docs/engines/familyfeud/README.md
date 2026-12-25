# The Family Feud engine

Plays Family Feud, ShareData's 1987 DOS game of the television show, written
anew, from the credits to the champions. It's for this one game. Engine id
`familyfeud`, in `src/engines/familyfeud/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Family Feud | `familyfeud` | ShareData, 1987 | DOS | One, English; its program gives no version | The whole game can be played; no person has yet played one through |

Another release for DOS is taken as *unknown release*, by its files' names.
The Apple II and Commodore 64 versions are other programs, and later Family
Feud games are other games: this runs none of them.

## Where it stands

- The launcher finds the game, shows its details and checks its files.
- **Every file is read:** questions, pictures, fonts, champions, the
  questions asked, and the tunes and tables in the program. The data viewer
  shows them.
- **The whole game can be played,** against the computer's family or by two
  families: the credits and title, names and returning champions, the four
  rounds with their face-offs, strikes and steals, Fast Money, the winnings,
  the champions, and another game.
- **It's the original's, picture for picture:** every picture, wait and tune
  of whole games, and every rule in them, was compared with what the
  original's own program does
  ([TESTING.md](TESTING.md#against-the-originals-own-code)).
- **Still to come** are whole games played by a person
  ([PLAN.md](PLAN.md#phases)).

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
  sectors: each one's size, and its first 5,000 bytes. The question files
  are read through, whatever they ask.
- **The data viewer** (`reluva-viewer <folder>`) shows the pictures,
  questions, fonts, tunes and words, a page each: Tab goes to the next.
- **The icon** is one the launcher draws, as a DOS program has none.

**In the game,** names and answers are typed, and Return ends them. The other
keys can be changed in Game Controls:

| Keys | What they do |
|---|---|
| Space | Rings in, against the computer |
| A, L | Family 1, or family 2, rings in |
| 1, 2 | One family or two; play or pass |
| Y, N | Whether a family is a returning champion, and whether to play again |
| Up, Down, Return, Esc | Go through the champions, pick one, or none |
| F1 | Turns the sound on or off |

**Settings** has two options for it: its sound, and drawing it for a
monochrome screen. What it keeps, the champions and the questions asked, is
with Reluva's saves; the first time, it's taken from the game's folder, which
is never written to.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The phases, what each must show, and the decisions |
| [formats/](formats/) | A page for each kind of file: [questions](formats/ff.md), [pictures](formats/cut.md), [the program's data](formats/menu-exe.md), [the champions](formats/champs-lst.md) and [the questions asked](formats/flags-ff.md). The fonts are [a shared format](../../common/graphics/esi-fonts.md) |
| [systems/](systems/) | How it plays: [the four rounds](systems/rounds.md), [whether an answer counts](systems/answers.md), [Fast Money](systems/fast-money.md), [names and champions](systems/champions.md), [which questions are asked](systems/questions.md), [time and sound](systems/time-and-sound.md), [the screens](systems/screens.md) |
| [research/](research/README.md) | Working notes: the addresses of the game's routines and variables |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `familyfeud.cpp` | The `MetaEngine` (detection, checking files, options) and the `Engine` |
| `platform.h` | `Platform`: the game's clock, keys, picture and tunes on Reluva's window and mixer |
| `record_files.h` | `RecordFiles`: where the champions and the questions asked are kept |
| `formats/` | A reader for each kind of file, and for the tables and tunes in `menu.exe` |
| `game_data.h` | `GameData`: a game's folder opened, with everything the engine draws from |
| `game/` | The rules, without a screen: `Game` is a whole game, `Round` and `FastMoney` its parts, `Matcher` whether an answer counts |
| `render/` | `Screen`: everything drawn, at its place |
| `ui/` | What the player goes through: `Show`, the names, the rounds, the families' moves, and the controls |
| `pages/` | The data viewer's pages |
| `metadata/` | The game's details in the launcher |
| `tools/` | `reluva-tool familyfeud` commands (`reluva-tool help familyfeud` lists them) |

## Tests

`reluva-tests familyfeud` runs its unit tests and its engine test
(`tests/engines/familyfeud/`), without the game's files. With them,
`RELUVA_FAMILYFEUD=<the game's folder> ctest -L gamedata` plays 92 whole games.
What they cover, and what to check by hand: [TESTING.md](TESTING.md).
