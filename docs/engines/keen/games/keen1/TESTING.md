# Commander Keen 1: Marooned on Mars: testing

## Automated checks

### Unit tests

`tests/engines/keen/unit/`, a file per topic, each a suite
`keen.unit.<topic>`, on data built in the tests (never the games' files).
They cover all five games:

| Suite | What it checks |
|---|---|
| `keen.unit.detection` | Recognising each game, alone and with others; an unknown release; what Verify Game Files says of missing, changed and cut files |
| `keen.unit.import` | Importing each game from the CD's folders, with its own files alone |
| `keen.unit.vorticons` | Episodes 1 to 3's formats, each on small data of its own, then a whole made-up game; every file cut short and changed |
| `keen.unit.galaxy`, `keen.unit.episode4` | The same for episodes 4 and 5, and how they run |
| `keen.unit.episode1` | Episode 1's play, on a small made-up game: random numbers, walls, saves, scores, keys and settings, drawing, windows; walking, jumping, taking things, doors, statues, exits, dying, a creature shot, the border's flash; the map, the title's menu, saving and the game's end |
| `keen.unit.monitor` | The border round the picture |
| `keen.unit.controls` | Every control of the five games with a key, the mouse's buttons, wheel and movement, and a controller's buttons, stick and trigger; losing the focus |

The shared code has its own: unpacking the program in `common.unit.lzexe`,
pictures in `common.unit.ega`, tall pixels in `common.unit.sdl_picture`, sound
in `common.unit.pc_speaker` and `common.unit.adlib`, and choosing one of a CD's
games in `common.unit.files`.

### The basic engine test

`keen.engine` (`tests/engines/keen/engine.cpp`), without the games' files:
a made-up CD of the five, each imported, recognised, verified and started, and
the data viewer taken through every page of a made-up game of each. A made-up
episode 1, 2, 3 and 4 are played: from the title to the map, a saved game and a
level, then on from the saved game to the high scores. What's shown along the
way is held to the record (`data/engine-record.txt`).

### The game-files test, with your own copy of the game

Name a folder with the game in it, alone or with others as on the CD:

```bash
RELUVA_KEEN1=/path/to/the/folder ctest --test-dir build -R keen.keen1.gamedata
```

| Step | What it does |
|---|---|
| `release` | What the game is, and each of its 31 files against the release's |
| `import` | Imports it into a folder of its own, where it's found alone and whole |
| `damaged` | Spoils a copy three ways (a file missing, one changed, the program changed) and checks that Verify Game Files names each |
| `data` | Reads every file to its end: what's in each and a digest of it, a line to a file |
| `play` | Plays each level, the map, and a whole game from its start to its ending, from the lists of keys in `tests/engines/keen/data/keys/keen1/`: how many steps each takes, and a digest of its record. The records were compared with the original's once, so a change here is a change from the original |

Its records are in `tests/engines/keen/data/gamedata/keen1-1.31/`.

### What the automated checks don't cover

The launcher's own windows, the sounds as heard, a real pad, and the CD itself:
its files were at hand as copies.

## A playthrough by hand

1. *Import Game...* on the folder holding the CD's two folders: the window
   lists five games. Choose *Marooned on Mars* and import it.
2. Its details show version 1.31, English. *Verify Game Files* finds nothing
   wrong; with a file taken out of the game's folder, it names that file.
3. Start it. The credits rise, then the title's pages take turns. Any key: the
   menu. Read the story, the help (**F1**) and the high scores.
4. A new game. Walk the map; try the ship and a teleporter.
5. The first level: jump short and high, take points, land on a Yorp, shoot
   one with the raygun, leave by the exit. The level's covered on the map.
6. Save (**F5**), go to the title (**Escape**), and go on with the saved game,
   once from the menu and once by the launcher's *Continue Game*.
7. The pogo stick (level 5), then the four parts (levels 3, 4, 8 and 16); each
   shows in the status (**Space**).
8. The ending, from the ship to the mothership, then the name for the high
   scores.
9. On the way: a pad; **Pause/Break** with a key held; another window in front;
   fullscreen; **Ctrl+F5** back to the launcher.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | The game-files test; in the launcher, listed for import with the other four, and not importable from a folder lacking some of its files |
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | The game-files test with every file read; its map and two screens of help against the original in DOSBox; the data viewer |
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | Every level, the map and a whole game against the original, step by step; its screens against the original's in DOSBox; in its own window: pausing and losing focus with a key held, going on, and leaving while paused. By scripts, not by a person |
| 26 December 2026 | English 1.31 | Linux (x86-64, GCC) | The launcher checklist: imported by `reluva-tool import`; its details and generated icon; its files verified whole, with one missing and with it back; Locate Game after its folder was moved, and refused for another game's; J, the right mouse button and the wheel bound in Game Controls, and one already taken refused; in the game, J jumping, the button raising the raygun and the wheel showing the status; the title with language, version and pictures a second; manual pause; saving, Continue Game, and the time and times played. By scripts, not by a person, and without a controller |
