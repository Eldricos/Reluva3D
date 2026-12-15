# Wheel of Fortune 2003: testing

## Automated checks

### Unit tests

`tests/engines/artech/unit/`, a file per topic, each a suite
`artech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `artech.unit.detection` | Recognising Wheel of Fortune 2003 by its files' names as an unknown release; importing it from a CD laid out as the English one (an InstallShield 6 header, the program in a cabinet, the rest loose, one movie missing), and recognising the import; refusing a CD without its data and another game's cabinet |
| `artech.unit.formats` | Data archives: the header and table, entries unpacked from a file, other names and versions and cut tables refused; UAP sprites of kinds 6 and 5, their colours and alpha, and bad ones refused; puzzles: the board's rows, the solution, the category and the Bonus Question's answers |

### The basic engine test

`artech.engine` (`tests/engines/artech/engine.cpp`), without the
game's files: a small install of its own (two archives with a
background, sprites and a sound, and a puzzle file) recognised as an
unknown release, then the data viewer taken through its pages, a sound
played: its screens and sound against its record
(`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The game itself: its program runs only by hand, in Reluva or with
`reluva-tool artech run` (below). The engine test starts the game on an
install whose program can't run, and records that it says why. The shared
stand-ins it needed have their own tests (`common.unit.windows_media`,
`common.unit.gsm610`, `common.unit.windows`, `common.unit.indeo`). The readers on the game's own files, which the
tests can't hold: checked by hand with `reluva-tool artech` (below).

## A playthrough by hand

### The readers, on the game's files

On an imported game:

```bash
reluva-tool artech dat-extract <game>/Data/wheel.dat <output folder>
reluva-tool artech puzzles <game>/Regular.bin
reluva-tool artech movies <game>/Video
reluva-viewer <game>
```

Every entry of the three archives should come out without an error,
2,499 and 500 puzzles be listed, and all 225 movies decode with no
problems. In the viewer, the sprites should sit right over the
backgrounds they belong to.

### Its program, run

```bash
reluva-tool artech run <game> <save folder> -seconds 60 -frames <frames folder> -calls 20
```

It should run the 60 seconds without stopping, and the frames show the
copyright screen, then the Infogrames and Artech Studios movies, then
the main menu from about 14 seconds: Normal Game, Solo Game,
Tournament, Career Statistics, Contestant Exam. How soon depends on the
computer's load (up to 30 seconds), so the times below may need moving.

Into a game, with its sound:

```bash
reluva-tool artech run <game> <save folder> -seconds 130 -frames <frames folder> -sound <file.wav> -click 32 400 230 -click 42 232 337 -click 52 400 430 -key 62 t -key 63 o -key 64 m -key 66 enter -click 74 400 430
```

Normal Game, one player, the standard 15-minute game, "tom" as Player
1's name (drawn in Arial, or Liberation Sans), Hawaii; then the frames
should show the opening movie, Vanna, and the first puzzle's board with
its category and the player's name. The sound file should have the
menu's music and sound through the opening; her voice, listened for.

### The game

In Reluva, each against a recording of the original:

- [ ] The intro movies (Infogrames, Artech, the opening), each skipped
  with a click.
- [ ] The main menu and its screens; the high scores.
- [ ] Setting up players: people and computer players.
- [ ] A normal game: spinning, calling consonants, buying vowels,
  solving; Bankrupt, Lose a Turn, Free Spin, the Prize and $10,000
  wedges, the Jackpot.
- [ ] A Bonus Question after a puzzle of its categories.
- [ ] The Bonus Round, won and lost, and the prize's movie.
- [ ] Solo play, and a tournament.
- [ ] Vanna's voice, the sound effects and the music.
- [ ] The high scores kept after quitting and starting again.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English CD | Linux | `reluva-tests artech` passes; `reluva-tool import` of a copy of the CD: 233 files, recognised as the English release, the program byte for byte the installed one; the install recognised as it too |
| December 2026 | English CD, imported | Linux | The readers, as above: 14,964 archive entries, 7,084 sprites, 2,999 puzzles; the 225 movies' 20,023 frames decoded the same as FFmpeg's, byte for byte; the viewer's pages looked at |
| December 2026 | English CD, imported | Linux | `reluva-tool artech run` for 60 seconds: the copyright screen, the two intro movies and the main menu in its frames, the menu at 14 seconds; `reluva-tests` passes |
| December 2026 | English CD, imported | Linux | `reluva-tool artech run` into a game, as above: its set-up, the name in Liberation Sans, the opening, Vanna and the board in its frames; music and sound in its sound file, not listened to; every GSM sound of `Vanna.dat` decoded as libgsm does; `reluva-tests` passes |
| December 2026 | English CD, imported | Linux | The engine, its input given at times: the set-up, the first puzzle, a spin to $600 and T called; not by hand |
