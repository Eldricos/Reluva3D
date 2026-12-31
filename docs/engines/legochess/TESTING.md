# LEGO Chess: testing

## Automated checks

### Unit tests

`tests/engines/legochess/unit/`, a file per topic, each a suite
`legochess.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `legochess.unit.detection` | The engine is registered, doesn't take an empty folder for the game, takes the game by its files' names, and says which archives are missing |
| `legochess.unit.import` | The game imported from a copy of the CD, from its image (names in capitals, another disc beside it), from an install and then the CD, and from an install alone; another game's `main.z` refused; what each import leaves is the game with nothing missing; *Verify Game Files* |
| `legochess.unit.play_settings` | The launcher's settings: defaults, choices, the size Glide goes to; the registry values made of them |
| `legochess.unit.input_queue` | A click and a key each last a frame; what's held where the program waits, and in a slow frame; everything let go of as focus is lost |

### The basic engine test

`legochess.engine` (`tests/engines/legochess/engine.cpp`), without the
game's files: a made-up install without the CD's files is taken for the
game; what the launcher says is missing, that the engine won't start
without the archives, and the settings offered, against its record
(`data/engine-record.txt`).

### The game-files test

`tests/engines/legochess/gamedata.cmake`, on an import of the CD
(`RELUVA_LEGOCHESS`, or the launcher's entry):

```bash
RELUVA_LEGOCHESS=<the import's folder> ctest --test-dir build -L gamedata -R legochess
```

| Step | What it checks |
|---|---|
| `release` | The release recognised, and *Verify Game Files* with every film |
| `play` | The program run, DirectX at 640x480, on a clock that repeats exactly: past the films, a new player, a game for two of three moves saved; then, started again, loaded and mated. The saves and a picture every ten seconds are compared. About 45 seconds |

Its records are in `data/gamedata/english/`.

### What the automated checks don't cover

- The game's play beyond the `play` step's: the computer as a player, the
  tutorial, the stories, captures, the other sets and renderers.
- The engine's own part in the app: the window, sound, pausing.
- An import in the launcher's windows.

## A playthrough by hand

### The import

- [ ] *Import Game...* from the folder with the CD's image: everything
  there, and the game in the library with its icon.
- [ ] The same from a copy of the CD, and from an install with the CD.
- [ ] *Add Game...* on an install: added, with *Missing Content*.
- [ ] *Add Game...* on an install without a `.res` archive: *Discs Needed*,
  then the CD added.
- [ ] *Verify Game Files...* on the import.

### The game

In the order a player meets it:

- [ ] The logos and the intro, each skipped and watched through.
- [ ] A new player made; two players made, and each picked again later.
- [ ] The tutorial: every lesson, and the puzzles.
- [ ] A quick game on each set (Pirates, Western, Traditional), at the
  easiest and hardest levels, to a win, a loss and a draw.
- [ ] Each kind of capture's animation, both colours, on Pirates and
  Western; castling, en passant and promotion.
- [ ] The game's own help: possible moves, taking a move back, making the
  computer move.
- [ ] Two people at one computer.
- [ ] Each story to its end, with its movies for winning and losing.
- [ ] A game saved, left, and loaded again.
- [ ] A certificate.
- [ ] A network game.
- [ ] Each renderer, and each screen size it offers.
- [ ] Music, sounds and speech, and their volumes.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English | Linux, `reluva-tool` | Imports from the CD's image, from a copy of the CD, and from the install and the image together: 900 files each, every one the same as the install's or the CD's. *Verify Game Files* on the import, and on a copy with a file gone, one cut short, one changed and a film cut short: each named. Not tried in the launcher's own windows |
| December 2026 | English | Linux, `reluva` on a virtual display, by script | Started as `reluva <game>`, not from the launcher's window. DirectX at 640x480 and Software at 1024x768: a saved game loaded and mated. Glide at 640x480: the films, two skipped, a new player made, the throne room. Losing focus held the picture and the sound, and both went on after. Sound came out, effects and music, measured but not listened to. Not tried: Windows, macOS |
| December 2026 | English | Linux, `reluva-tool legochess run` | A move answered by the computer; the game left by its own exit. Each renderer to the board |
