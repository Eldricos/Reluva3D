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

The game itself: its program runs only by hand, with
`reluva-tool artech run` (below), and isn't played yet. The shared
stand-ins it needed have their own tests (`common.unit.windows_media`,
`common.unit.indeo`). The readers on the game's own files, which the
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
Tournament, Career Statistics, Contestant Exam.

### The game

Each against a recording of the original, once the game runs:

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
