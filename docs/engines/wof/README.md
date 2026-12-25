# The Wheel of Fortune engine

Rebuilds ShareData's *Wheel of Fortune* of 1987 for DOS as a native
program. It's for this one game. Engine id `wof`, in `src/engines/wof/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Wheel of Fortune | `wof` | ShareData, 1987 | DOS | The first edition, English (`MENU.EXE` of 7 May 1987, 61,172 bytes) | Played from its title to leaving, and saved; not yet played through by a person |

A folder with the same six files, but other contents, is taken as *unknown
release*. ShareData's later editions haven't been looked at.

## Where it stands

- The game is recognised, and Verify Game Files checks it.
- All its files are read, and the [data viewer](#the-data-viewer) shows what
  they hold.
- The game can be played: the title, one to three people and the computer in
  the empty seats, three rounds, the bonus round, the champions list, and
  another game. It goes as the original's does, to the tick, and looks the
  same to the pixel but for its letters.
- The champions and the puzzles used are kept from one day to the next, in
  Reluva's own folder for the game (*Open Save Folder*, under *More...*).
- Its controls can be changed in Game Controls, and it can be paused.
- No person has played it through yet, or heard its sounds beside the
  original's.
- How the original works is written up, most of it from its code, in
  [formats/](#this-folder) and [systems/](#this-folder).
- What's left of the [plan](PLAN.md) is that
  [playthrough](TESTING.md#a-playthrough-by-hand).

## Using it

**Add Game…** with the folder holding the game's files. There's nothing to
import: copy them off their floppy disk into any folder.

- **Needed:** `MENU.EXE`, `WHEELS.DAT`, `VALUES.DAT`, `GIRL.DAT`,
  `CHAMPS.DAT` and `ANSWERS.DAT`.
- **`CLIST.DAT`,** the champions, is there only once someone has won.
- **A copy that's been played** is as good as a new one: the game marks its
  puzzles as used in `ANSWERS.DAT`, so that file isn't expected to be as it
  was sold.

### Playing

Everything is on the keyboard, and what can be pressed is on the screen:

- F1, F3 and F5 choose; in a turn they're Spin, Buy a Vowel and Solve.
- Letters are typed. Backspace, Left or Delete takes one back, and Enter
  ends what's typed.
- Up, Down and Enter pick a champion or a prize.
- **End,** while something is being shown, asks whether to leave.

All but the letters can be changed: *Game Settings...*, *Controllers*,
*Configure Game Actions...* ([controls.md](systems/controls.md)).

## The data viewer

`reluva-viewer <game folder>` shows what the files hold, on a screen like the
game's. Tab goes to the next page, Esc leaves.

| Page | What | Keys |
|---|---|---|
| Round | A round of the game, played as it is there | F1, F3, F5, letters, Backspace, Enter: as the game asks; Page Up/Down: the puzzle; Up/Down: which round it's played as; F9: how many people, none to three. The last three start it again |
| Wheel | Each round's wheel, the wedge at its pointer, and the program's list of them | Left/Right: turn it; Up/Down: the round; Space: turn it by itself |
| Hostess | Her 20 pictures, through their masks | Left/Right: the one named; B: what's behind them; M: the masks |
| Tunes | The tunes and effects, a bar for each note | Up/Down: the tune; Space or Enter: play or stop |
| Puzzles | A game's four puzzles, and whether they've been played | Left/Right: the game; Page Up/Down: ten games; Home/End: first/last |
| Champions | The champions list, under its heading | |

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/menu-exe.md](formats/menu-exe.md) | The program: how it's packed, and the tables in it |
| [formats/pictures.md](formats/pictures.md) | The wheel, its wedges, the hostess and a heading |
| [formats/answers.md](formats/answers.md) | The puzzles, and which are used |
| [formats/clist.md](formats/clist.md) | The champions list's file |
| [systems/playing.md](systems/playing.md) | The rules: turns, the wheel, letters, solving, the bonus round; random numbers and keys |
| [systems/controls.md](systems/controls.md) | The keys, changing them, and pausing |
| [systems/computer-players.md](systems/computer-players.md) | How the computer plays |
| [systems/champions.md](systems/champions.md) | Who's kept in the champions list |
| [systems/screen.md](systems/screen.md) | Colours, letters, the board, the hostess, the wheel, the scores and messages |
| [systems/sound.md](systems/sound.md) | The tunes, the effects and the timer |
| [research/](research/README.md) | The program's functions, by address |
| [PLAN.md](PLAN.md) | The phases to build it, and what was decided |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `wof.cpp` | The `MetaEngine`: recognising the game, checking its files, and running it |
| `controls.cpp` | The player's keys, buttons and controllers as the game's own keys |
| `saves.cpp` | The champions and the puzzles used, kept in Reluva's folder |
| `output.cpp` | The game's screen and speaker, for the game and the data viewer |
| `game_data.cpp` | Everything read from the game's folder |
| `formats/` | The readers: the program, the pictures, the puzzles, the champions |
| `game/` | The game: its rules, the computer's players, how it's played by the clock, and its screen ([playing.md](systems/playing.md#in-reluva)) |
| `pages/` | The data viewer's pages |
| `metadata/` | The game's details, for the launcher |
| `tools/` | `reluva-tool wof` commands (`reluva-tool help wof` lists them) |

## Tests

- `reluva-tests wof` runs its unit tests and its engine test
  (`tests/engines/wof/`).
- `ctest -R '^wof\.gamedata'` plays games recorded from the original, with
  `RELUVA_WOF` set to the game's folder.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Game,** in the puzzle file: four puzzles in a row, played together
  ([answers.md](formats/answers.md)).
- **Tick:** a 64th of a second, which the game measures time in
  ([sound.md](systems/sound.md#the-timer)).
- **Wedge:** one of the wheel's 24 parts
  ([playing.md](systems/playing.md#the-wheel)).
