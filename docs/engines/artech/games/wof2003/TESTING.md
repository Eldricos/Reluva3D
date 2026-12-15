# Wheel of Fortune 2003: testing

## Automated checks

### Unit tests

`tests/engines/artech/unit/`, a file per topic, each a suite
`artech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `artech.unit.detection` | Recognising Wheel of Fortune 2003 by its files' names as an unknown release; importing it from a CD laid out as the English one (an InstallShield 6 header, the program in a cabinet, the rest loose, one movie missing), and recognising the import; refusing a CD without its data and another game's cabinet |

### The basic engine test

`artech.engine` (`tests/engines/artech/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The game itself: nothing of it runs yet.

## A playthrough by hand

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
