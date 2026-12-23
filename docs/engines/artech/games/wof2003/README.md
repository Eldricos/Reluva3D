# Wheel of Fortune 2003

Game id `wof2003`, on the [Artech engine](../../README.md). It's the
game show for Windows, developed by Artech Studios and published by
Infogrames in 2002: three players spin the wheel and solve puzzles, with
Vanna White turning the letters. Its code is in `src/engines/artech/`:
`detection.cpp`, recognising and importing it; `formats/`, reading its
files; `pages/`, its data viewer; `host/`, running its program in the
x86 emulator.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English CD (Windows), imported, or an install from it; `Wheel3.exe` built 25 August 2002 | `Wheel3.exe` and `Data/wheel.dat`, by their signatures ([game-files.md](systems/game-files.md#telling-the-release-apart)) | Recognised and imported; its files read and shown in the data viewer; played by running its own program; played through a 5-round game and the Bonus Round, by input given at set times; not yet checked against the original |
| Other releases | `Wheel3.exe`, `Data/wheel.dat` and `Data/menus.dat` by their names: "unknown release" | Not checked |

## Where it stands

Phases 1 to 6 of [PLAN.md](PLAN.md), and part of 7: the English CD is recognised and
imported, its setup's InstallShield 6 cabinet read, into one folder the
game can run from without the CD
([systems/game-files.md](systems/game-files.md)); its data archives,
sprites and puzzles are read, and the data viewer shows them with its
sounds and movies ([formats/](#this-folder)). Its own program runs in
Reluva's x86 emulator, with no window, through its intro movies to the
main menu, and given clicks and keys through a game's set-up to the
first puzzle's board, with its music, Vanna's voice and its text in
TrueType fonts ([systems/hosting.md](systems/hosting.md)). The engine
plays it so: its frames in Reluva's window, the mouse and keys passed
on, its sound on the mixer. On a clock that follows the instructions
run, so that a run repeats exactly, a 5-round game has been played
through to the Bonus Round and the records the game keeps
([systems/play.md](systems/play.md)); the game-files test does the
same. Not yet compared with recordings of the original
([TESTING.md](TESTING.md)).

## Using it

Choose **Import Game...** in the launcher and the CD, or a copy of it
(the folder with `data1.hdr`): Reluva takes the program out of the CD's
setup and copies the puzzles, the `Data` folder and the movies beside
it, 604 MB, and adds the game to the launcher. **Add Game...** on the
folder the game was installed to asks for the CD too (*Discs Needed*):
its setup leaves the movies on the CD, and without them a game can't be
finished. *Add Disc...* then imports the install with the CD's movies. Then start it: the
window holds the mouse, as the game reads its movement and draws its
own pointer; Ctrl+F5 goes back to the launcher. What the game writes
(its settings and players) goes to the game's save folder.
`reluva-viewer` shows its files.

## In the launcher

What the launcher offers for it, item by item from the
[checklist](../../../../launcher-integration.md#checklist):

| Item | For this game |
|---|---|
| Game details | `src/engines/artech/metadata/wof2003.ini`, each fact with its source; the release year is left blank, as listings say 2003 and the program was built in August 2002 |
| Icon | `Wheel3.exe`'s 256-colour wheel, at the top of an install and an import; its 16-colour icon, first, is blank, and the launcher passes it over |
| Name and window title | "Wheel of Fortune 2003": one release is known, so no version, and it has no expansion |
| Verify Game Files | The program, puzzles, archives and movies ([game-files.md](systems/game-files.md#in-reluva)) |
| Saves and backups | `wheel.ini` and all else the program writes go to the save folder; it keeps nothing elsewhere ([game-files.md](systems/game-files.md#in-reluva)) |
| Remapping controls | Game Controls: the pointer, Click, Skip or Pause, Enter and Roll Credits Faster; letters, digits, Space and Backspace are typing, and aren't listed ([hosting.md](systems/hosting.md#in-reluva)) |
| The game's own controls | Launcher only: its Options have the turn's time and the sound, no keys |
| Several games | Yes: the engine is meant for Artech's family of games |
| Discs Needed | An install has no movies, and without them a game never gets past its WINNER screen: Add Game asks for the CD, and imports the install with it ([game-files.md](systems/game-files.md#in-reluva)) |
| Import, patches and expansions | Imported from its CD, or from an install with its CD added; no patch, expansion or other language is known |
| Options | None: the game's own Options screen has its choices |
| Documents | `ReadMe.txt` and `License.txt` |
| Players and driving devices | One set of controls: up to three people take turns with the mouse and keyboard |
| Joystick events | Raw: Game Controls takes SDL's joystick events as they come, and polls the pads |
| Continue Game | Not offered: the game has no saved games, and a game left before its end is lost |
| Manual pause | Not offered yet; Escape opens the game's own PAUSED screen during a turn. Losing focus holds the program ([hosting.md](systems/hosting.md#in-reluva)) |
| Frame rate | Not offered: the program paces itself, on a timer every 16 ms (`timeSetEvent` at 0x4379a9) |

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [systems/](systems/) | How the game behaves: [game-files.md](systems/game-files.md), its files, recognising and importing them; [hosting.md](systems/hosting.md), its program run in the emulator; [play.md](systems/play.md), a game as it plays |
| [formats/](formats/) | Its files' layouts: [dat.md](formats/dat.md), the data archives; [uap.md](formats/uap.md), the sprites; [puzzles.md](formats/puzzles.md), the puzzles; [sequences.md](formats/sequences.md), the sequences |
| [research/](research/README.md) | Working notes: the first survey of the retail files |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Vanna:** Vanna White, the show's letter-turner; `Vanna.dat` holds
  her voice.
- **Bonus Round:** the last puzzle, played by the winner alone, from
  `Bonus.bin`; the main game's puzzles are in `Regular.bin`.
- **Bonus Question:** not the Bonus Round: a $3,000 question after a
  puzzle of certain categories, as the game's `ReadMe.txt` describes it.
