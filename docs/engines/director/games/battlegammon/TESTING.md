# Battlegammon: testing

## Automated checks

### Unit tests

`tests/engines/director/unit/`, a file per topic, each a suite
`director.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `director.unit.backgammon` | The moves allowed, with one die and more, from the bar and off the board; pieces hit; the computer's choices and doubles |
| `director.unit.battlegammon` | The pieces' places read; turns, doubling, undo and the points of each kind of victory, as the scripts are told them; a whole game between two computers; saved games written, opened, cut short and damaged |
| `director.unit.detection` | Recognising the game, an unknown release of it, and no game in an empty folder |
| `director.unit.import` | Importing from the CD, its image and an install; what is asked for; what is left behind; Verify Game Files |
| `director.unit.lingo` | Values compared, joined and read from text; parts of a text; every instruction and function run; scripts that ask for what they can't have |
| `director.unit.members` | The members of a cast and what belongs to each; pictures of 1, 8, 16 and 32 bits, packed and plain; the two palettes; sounds; fields and fonts; each whole, cut short and damaged |
| `director.unit.movie_file` | The map of a movie's or a cast's file, whole, cut short and damaged |
| `director.unit.player` | Movies played with their scripts: the order of events, the mouse's, `go` in a handler and to another movie, sprites moved and hidden, commands; the boxes to open, save and answer |
| `director.unit.score` | A score's frames, tempos, waits, spans, behaviours and labels; a movie with the casts it links, and with one missing |
| `director.unit.script` | Scripts as their instructions, and that one naming what isn't there is refused |
| `director.unit.stage` | Each ink, blending, stretching and film loops drawn; the dissolve; a score played, with the time of each frame and each kind of wait |

The CD they import is made up in `tests/engines/director/install.h`, and
its movies and casts by `tests/engines/director/movie_writer.h`.
Reading the installer's archive is tested with the shared code, in
`common.unit.archives`.

### The basic engine test

`director.engine` (`tests/engines/director/engine.cpp`), without the game's
files. It plays a small movie on a made-up CD to its frame `Start`, clicks
the button there, which goes to the last frame, then goes through the data
viewer: every member of the movie, a film loop, the frames of its score and
its scripts. Counts and checksums of the screens are compared with its
record (`data/engine-record.txt`).

### The game-files test

With the game as Reluva imports it:

```bash
RELUVA_BATTLEGAMMON=<the game's folder> ctest --test-dir build -L gamedata -R director
```

| Step | What it checks |
|---|---|
| `release` | The release is recognised |
| `files` | Every member, frame and script of the 15 movies and casts read to its end (`reluva-tool director check`), with a checksum of what each file holds |
| `opening` | The logos and the opening film played to the menu (`reluva-tool director play`): when each frame comes, and a checksum of all it shows |
| `menus` | Every button of the menu and the options, the help, the box to open a saved game, one opened, and the way out by the credits (`reluva-tool director run`): the frame after each click, and a checksum of the stage |
| `boards` | The same for each of the three boards: opened, shown in 2-D and 3-D from both sides, and left |
| `play` | The same on the castle's board: a piece moved, taken back, put where it can't go, then moved again; the computer's turn, the next throw; the game saved, left and opened. Then the same saved game opened as Continue Game does, and played to its end at 30 frames a second |
| `gothic` | A whole game on the castle's board in each of its four views, one after the other, against the computer at its first level: pieces dragged, dice and the doubling cube clicked, moves undone, to the victory and the next game. After each move every piece has to be where the rules have it. In the last game the view and the home zone are changed in play |
| `desert` | The same on the spaceship's board, at the second level |
| `canyon` | The same on the canyon's, by two people |
| `rules` | 32 runs of two games by our rules and by the game's own library, in the x86 emulator, compared (`reluva-tool director rules`, [rules.md](systems/rules.md#sources-and-checks)) |

The records are in `tests/engines/director/data/gamedata/english/`:
checksums and counts, nothing of the game's. The files name one thing that
isn't there, which the record counts: a script of frame 36
([movies.md](systems/movies.md#open-questions)).

`reluva-tool director run` plays such a game with the step
`game:<seed>[,<folder>]`, or `tour:` to change the view in play. With a
folder it writes a picture of each piece's film there:

```bash
build/reluva-tool director run <the game's folder> <a folder for saves> \
    to:Start click:119,117 to:2dGothic wait:1000 game:5,<a folder>
```

### What the automated checks don't cover

Importing the real CD, and whether what is read looks and sounds right:
a checksum only says it hasn't changed. Those checks, made by hand, are
below and on the pages of what they checked. The opening's sound isn't
checked at all: only when it starts and ends.

The menus' and the boards' checksums are of what Reluva draws, looked at
and compared with a recording of the original by hand
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-recording)).

## A playthrough by hand

With the game imported, sound on, and the original or a recording of it
beside it if there is one. It takes three games, about half an hour. No
person has done it yet; the game counts as *complete* only once one has.

1. *Start*, and let the logos and the film play to the menu. Sound and
   picture stay together.
2. *options*: change the opponent, the level, the sound and the effects,
   each once round. Open *help*, follow a link, and close it. Leave the
   opponent as the computer.
3. The castle: play a game to its end with the mouse. In it, undo a move,
   drop a piece where it can't go, offer a double, and answer the
   computer's if it offers one. A piece hit dies, comes back on the bar, and can enter from
   there. A victory has its film, its points, and another game after it.
4. In that next game open *game setup*, change to 3-D and the home zone
   to the other side, and play on. Save it from there, and go to the main
   menu.
5. The spaceship: a game to its end in 3-D, at the third level.
6. The canyon: a game to its end between two people.
7. Leave with Ctrl+F5 while a piece is being moved by the computer, then
   *Continue Game*: the game saved in step 4 is there.
8. In play: another window over it and back, Pause/Break with *Manual
   Pause* on, Alt+Enter, F12, and a controller if there is one. Nothing
   jumps ahead, and no sound is left playing.
9. *options*, *exit*, *no*; then *exit*, *yes*: the credits, and the
   launcher again with the time played.

Write down what was seen, with the system it was on, in the table below.
What the [recording](REVERSE_ENGINEERING.md#the-recording) of the original
lacks is among the plan's [risks](PLAN.md#risks).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English | Linux | Imported from the CD's image and from a copy of it, every file compared with the CD's; Verify Game Files on the import, then with files missing, cut short and overwritten, each named; the icon, details and *Start*'s message in the launcher |
| 31 December 2026 | English | Linux | All 15 movies and casts read, from an import of the CD's image and one of a copy, with the same checksums; every picture looked at, small; the viewer's three pages on the game |
| 31 December 2026 | English | Linux | The opening played in a window from *Start* to the menu, without sound: both logos dissolving in and out, the film, the menu; the boards and film loops in the viewer |
| 31 December 2026 | English | Linux | The menu, the options and the box to open a saved game used in a window, without sound; the castle's board opened from the saved game, a throw asked for, and back by its film. All 12 views of the boards looked at, drawn without a window |
| 31 December 2026 | English | Linux | 910 runs of two games compared with the library's, by `reluva-tool director rules`; a turn each played on the castle's board, undone, saved and opened again, looked at in pictures drawn without a window |
| 31 December 2026 | English | Linux | Whole games played by `reluva-tool` to their victory on each board in each view, by two people and against the computer at its three levels, up to a stake of 64; the deaths, returns and victories of both sides, the credits and the way out looked at in pictures drawn without a window |
| 31 December 2026 | English | Linux | The launcher's checklist, in a window, without sound: *Continue Game* and *Game Settings*; a piece dragged by keys put on the pointer's actions; the film held still while the window had no focus and while paused, and going on after; full screen, a screenshot, back to the launcher. A game's length by `reluva-tool` at 30, 60 and 144 frames a second within 2% of the one without a limit. A controller only as the unit test makes one up |
| 1 January 2027 | English | Linux | Compared with a recording of the original, from films of `reluva-tool`'s runs: the opening's times, all seven films frame by frame, the menu and options, the three boards, the bar under them, the throws, slides, deaths and returns, leaving a game, the credits. The throws' sounds found in the recording by the game's own, and timed; the other sounds not |
