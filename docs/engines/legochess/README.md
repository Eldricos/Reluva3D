# The LEGO Chess engine

For Krisalis Software's LEGO Chess for Windows, whose own program it
runs from the player's copy ([PLAN.md](PLAN.md)). It's for this one game.
Engine id `legochess`, in `src/engines/legochess/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| LEGO Chess | `legochess` | LEGO Media, 1998 | Windows | English (2.05) | Playable to the end, by script; compared in part with a recording of the original |

The CD's installer also names the game in Danish, French, German, Italian,
Norwegian and Spanish. Only the English release has been studied.

## Where it stands

The game plays: its own program runs in Reluva's x86 emulator
([running.md](systems/running.md)). A script has played it through: both
stories won, every session of the tutorial, every capture's scene on both
LEGO boards, and games against the computer won and lost
([TESTING.md](TESTING.md#last-checked)). A recording of the original, of both
stories, has been compared with it: the boards, the scenes and how long
they last agree. Nobody has yet played it by hand, and its sound hasn't
been compared.

Two copies play each other over a network ([network.md](systems/network.md)),
and the certificates are kept as pictures
([certificates.md](systems/certificates.md)).

The launcher recognises the game, imports it from its CD, the CD's image
or an install, and verifies its files ([game-files.md](systems/game-files.md)).
What's left is in [PLAN.md](PLAN.md#phases).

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
- **Skipping the films:** Space, but not for the first logo, which the
  original doesn't let go either.
- **Controls:** the mouse, or a controller's stick in its place; on the
  board also the keyboard. Game Controls lists and changes them
  ([controls.md](systems/controls.md)).
- **Settings:** *Renderer* (DirectX, 3dfx Glide or Software) and
  *Resolution*, in place of the original's configuration program; *Music
  Instruments*, a sound font or DLS file for the music.
- **Network games:** the window in the throne room. The host's firewall has
  to let UDP port 47624 in. Both have to play in Reluva
  ([network.md](systems/network.md)).
- **Certificates:** printing an award in the scrapbook keeps it as a picture,
  in `certificates` in the game's save folder (*Open Save Folder*).
- **The data viewer:** `reluva-viewer <game folder>` shows its pictures,
  films, models, captures, puzzles and opening book, and plays its sounds
  and music.
- **Saves** are the game's own, by player, in its folder in Reluva's data,
  and go into a backup. The game loads them from its own menu.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan: its phases and the decisions taken |
| [systems/game-files.md](systems/game-files.md) | The game's files, the CD's part in it, and how Reluva recognises, imports and verifies it |
| [systems/running.md](systems/running.md) | What the program asks of its PC, and how Reluva runs it |
| [systems/controls.md](systems/controls.md) | Its keys, and how Game Controls changes them |
| [systems/chess-game.md](systems/chess-game.md) | The throne room, the board's buttons, and the game's own rules |
| [systems/tutorial.md](systems/tutorial.md) | The tutorial's books, questions, marks and crowns |
| [systems/network.md](systems/network.md) | Its network games |
| [systems/certificates.md](systems/certificates.md) | Its printed certificates, kept as pictures |
| [formats/res.md](formats/res.md) | The archives |
| [formats/msh.md](formats/msh.md), [fmp.md](formats/fmp.md), [loc.md](formats/loc.md) | The models, their faces' looks, and the textures |
| [formats/ani.md](formats/ani.md), [mod.md](formats/mod.md) | The models' animations, and the faces that change in them |
| [formats/cut.md](formats/cut.md) | The captures: camera, models and sounds |
| [formats/cdf.md](formats/cdf.md), [bok.md](formats/bok.md), [lcs.md](formats/lcs.md) | The tutorial's puzzles, the opening book, and the saved games |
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
| `controls.cpp` | The player's input as the program's own keys |
| `play_settings.cpp` | The launcher's settings, as the program's registry holds them |
| `formats/` | The readers of its files, and `GameData`, which finds each by the program's path for it |
| `host/` | The program's process, the thread it plays on, its input, and the certificates it prints |
| `metadata/` | The game's details for the launcher |
| `pages/` | Its data viewer |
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
