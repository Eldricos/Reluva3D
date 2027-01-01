# LEGO Chess: testing

## Automated checks

### Unit tests

`tests/engines/legochess/unit/`, a file per topic, each a suite
`legochess.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `legochess.unit.certificates` | A page kept as a picture, the next beside it, a gap in the numbers filled; a folder that can't be made |
| `legochess.unit.chess` | Puzzles, the opening book and saved games read; an answer off its board, a book that isn't a tree, and damaged files refused |
| `legochess.unit.controls` | The player's input as the program's keys: as it comes, bound to others, while a name is typed, from a controller, as focus is lost; what Game Controls lists |
| `legochess.unit.detection` | The engine is registered, doesn't take an empty folder for the game, takes the game by its files' names, and says which archives are missing |
| `legochess.unit.game_data` | An archive read, damaged ones refused; files found loose and in the archives; a texture number's page, with its key colour or its alpha |
| `legochess.unit.import` | The game imported from a copy of the CD, from its image (names in capitals, another disc beside it), from an install and then the CD, and from an install alone; another game's `main.z` refused; what each import leaves is the game with nothing missing; *Verify Game Files* |
| `legochess.unit.models` | Models, their parts' places, faces' looks, animations and changes, damaged files too |
| `legochess.unit.play_settings` | The launcher's settings: defaults, choices, the size Glide goes to; the registry values made of them |
| `legochess.unit.input_queue` | A click and a key each last a frame; what's held where the program waits, and in a slow frame; everything let go of as focus is lost |
| `legochess.unit.scenes` | Texture lists, a capture's camera and sounds, and lists of models |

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
| `data` | Every file of the game read (`legochess check`), with the 18 leftovers that can't be; the puzzles and the opening book as listed |
| `capture` | Another such game on the Western board, a pawn taking a pawn, with a picture every five seconds, the scene's among them. About 30 seconds |
| `play` | The program run, DirectX at 640x480, on a clock that repeats exactly: past the films, a new player, a game for two of three moves saved; then, started again, loaded, the square moved by the arrows, and mated. The saves and a picture every ten seconds are compared. About 45 seconds |

Its records are in `data/gamedata/english/`.

### What the automated checks don't cover

- The game's play beyond the `play` and `capture` steps': the computer as
  a player, the tutorial, the stories, the other captures, sets and
  renderers.
- The engine's own part in the app: the window, sound, pausing.
- A network game, and a certificate printed by the program. What each
  needs of the emulator is in `common.unit.windows` and
  `common.unit.windows_more`.
- The data viewer's pages.
- An import in the launcher's windows.
- A real controller.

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
- [ ] Each certificate won, printed, and its picture looked at.
- [ ] A network game between two computers, one found in the list and one by
  the other's address: chat, swapping sides agreed to and refused,
  resigning, and one of the two leaving in the middle.
- [ ] Each renderer, and each screen size it offers.
- [ ] A game by the keyboard alone, and one with a controller.
- [ ] Pause/Break in a film, a move and a menu; quitting while paused.
- [ ] Music, sounds and speech, and their volumes.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English | Linux, `reluva-tool` | Imports from the CD's image, from a copy of the CD, and from the install and the image together: 900 files each, every one the same as the install's or the CD's. *Verify Game Files* on the import, and on a copy with a file gone, one cut short, one changed and a film cut short: each named. Not tried in the launcher's own windows |
| December 2026 | English | Linux, `reluva` on a virtual display, by script | Started as `reluva <game>`, not from the launcher's window. DirectX at 640x480 and Software at 1024x768: a saved game loaded and mated. Glide at 640x480: the films, two skipped, a new player made, the throne room. Losing focus held the picture and the sound, and both went on after. Sound came out, effects and music, measured but not listened to. Not tried: Windows, macOS |
| December 2026 | English | Linux, `reluva-tool legochess run` | A move answered by the computer; the game left by its own exit. Each renderer to the board. Each key of [controls.md](systems/controls.md#the-games-keys), and a move made by keys alone |
| December 2026 | English | Linux, the launcher's window on a virtual display, by script | *Import Game* from the CD's image and the install, *Verify Game Files*, a backup, the settings and Game Controls pages, the game started, left for the launcher and started again. In the game: a changed key, a name typed while its letters were bound, Pause/Break (picture held, no sound, both on after), a screenshot, a sound font's music, the question on leaving while paused, films skipped by a tap of Space. Not tried: a real controller, a window manager (so neither resizing nor full screen), Windows, macOS, listening to the sound |
| December 2026 | English | Linux, `reluva-viewer` on a virtual display, with a software 3D driver, by script | Each page of the data viewer: a picture and a film; models, one of them moving; captures of both sets, through the game's camera; a puzzle; the opening book after a move. Not tried: listening to the sounds and music, dragging the view, Windows, macOS, a real 3D card |
| December 2026 | English | Linux, two copies on one machine: `reluva-tool legochess run`, and `reluva` on virtual displays, by script | Network games: hosted, found in the list, and by the name `localhost`; played to checkmate; chat each way; resigning; one copy stopped and the other told it won. In `reluva`, a game hosted and joined, and Pause/Break doing nothing in it. Not tried: two computers, swapping sides once answered, losing focus in a network game, a saved game in one, Windows, macOS |
| December 2026 | English | Linux, `reluva-tool` and `reluva`, by script | The three certificates printed, with the awards set by hand in the player's file; the Western one in `reluva` too. Not tried: winning an award |
| December 2026 and January 2027 | English | Linux, `reluva-tool legochess run -control`, by script, the pictures looked at | The game played through with DirectX at 640x480. The films at the start watched through. Both stories to their awards, the Pirates one with its films, the Western one without them; a stage lost, with its film. Every session of the tutorial, in parts by several players, and the King's award at the end of the first book, the others marked done by hand. All 30 captures on the Pirates and Western boards, by each colour; castling, en passant, promotion to each piece. On Traditional, a game lost to the computer at its hardest. On Western, one won at its easiest. Stalemate, repetition, fifty moves, a time limit. The game's help, the pieces arranged, sides swapped, the flat board, settings, credits, a capture played again from the scrapbook, a game saved and loaded. One crash found, in the Pirates board's king taking a queen, and its cause mended. Not tried: any comparison with the original running, or a recording of it; a hand on the mouse; listening; the other two renderers past the board; Windows, macOS |
| January 2027 | English | Linux, `reluva-tool legochess run` | Speed, DirectX at 640x480, from the start to the board: 93 frames a second on four processors, 45 held to one of them. Not tried: a slower computer |
| January 2027 | English, and a recording of another release | Linux, `reluva-tool legochess run` with each renderer, by script, beside a recording of the original made with its software renderer: 45 minutes, both stories without their films | The choice of player, the throne room, both boards, the message at a game's end, and a pawn taking a pawn on each set, picture beside picture. How long 61 captures last, of 35 kinds, against the files'; the Western pawns' played here in real time, 14 seconds to the recording's 13.7. One fault found, the characters beside the board in grey boxes, and mended in all three renderers. The message's box is narrower here, as this release's code has it. Not tried: the sound; the other captures picture beside picture |
