# Commander Keen 2: The Earth Explodes: testing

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
| `keen.unit.episode1` | What episodes 1 to 3 share, and episode 1's own, on a small made-up game: random numbers, walls, saves, scores, keys and settings, drawing, windows; walking, jumping, taking things, doors, statues, exits, dying, a creature shot, the border's flash; the map, the title's menu, saving and the game's end |
| `keen.unit.monitor` | The border round the picture |
| `keen.unit.episode2` | What episode 2 adds: the cities in a saved game and the scores; a weapon's spark and what's left of it, a city lost by dying; its creatures; the earth's end; the ending |
| `keen.unit.controls` | Every control of the five games with a key, the mouse's buttons, wheel and movement, and a controller's buttons, stick and trigger; losing the focus |

The shared code has its own: unpacking the program in `common.unit.lzexe`,
pictures in `common.unit.ega`, tall pixels in `common.unit.sdl_picture`, sound
in `common.unit.pc_speaker` and
`common.unit.adlib`, and choosing one of a CD's games in
`common.unit.files`.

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
RELUVA_KEEN2=/path/to/the/folder ctest --test-dir build -R keen.keen2.gamedata
```

| Step | What it does |
|---|---|
| `release` | What the game is, and each of its 24 files against the release's |
| `import` | Imports it into a folder of its own, where it's found alone and whole |
| `damaged` | Spoils a copy three ways (a file missing, one changed, the program changed) and checks that Verify Game Files names each |
| `data` | Reads every file to its end: what's in each and a digest of it, a line to a file |
| `play` | Plays levels 1, 3, 6, 8, 12 and 13, the map, and a whole game from its start to its ending, from the lists of keys in `tests/engines/keen/data/keys/keen2/`: how many steps each takes, and a digest of its record. The records were compared with the original's once, so a change here is a change from the original |

Its records are in `tests/engines/keen/data/gamedata/keen2-1.31/`.

### What the automated checks don't cover

The launcher's own windows, the sounds as heard, a real pad, and the CD itself:
its files were at hand as copies.

## A playthrough by hand

1. *Import Game...* on the folder holding the CD's two folders: the window
   lists five games. Choose *The Earth Explodes* and import it.
2. Its details show version 1.31, English. *Verify Game Files* finds nothing
   wrong; with a file taken out of the game's folder, it names that file.
3. Start it. The credits rise, then the title's pages take turns. Any key: the
   menu. Read the story, the help (**F1**), the previews and the high scores.
4. A new game. Walk the map; Keen has the pogo stick and 3 shots.
5. The first levels: ride a scrub, be stunned by a youth, turn a light off and
   a bridge on by the pogo button (levels 4 and 5).
6. Save (**F5**), go to the title (**Escape**), and go on with the saved game,
   once from the menu and once by the launcher's *Continue Game*.
7. Shoot a weapon's spark (level 4 is the first with one): the weapon breaks
   up, and the city's name is in the status (**Space**).
8. From the saved game again, work a weapon's button instead: the earth
   explodes, and the game is over.
9. All eight cities (levels 4, 6, 7, 9, 11, 13, 15 and 16), then the ending,
   and the name for the high scores, which count the cities.
10. On the way: a pad; **Pause/Break** with a key held; another window in
    front; fullscreen; **Ctrl+F5** back to the launcher.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | The game-files test; in the launcher, listed for import with the other four |
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | The game-files test with every file read; its map, two screens of help and three sounds against the original in DOSBox |
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | Every level, the map and a whole game against the original, step by step; what it shows that episode 1 doesn't against the original in DOSBox; in its own window: pausing and losing focus with a key held, saving, going on, and leaving. By scripts, not by a person |
| 26 December 2026 | English 1.31 | Linux (x86-64, GCC) | The launcher checklist: imported by `reluva-tool import`; its details and generated icon; its files verified whole, with one missing and with it back; Locate Game after its folder was moved; J, the right mouse button and the wheel bound in Game Controls, and one already taken refused; in the game, J choosing from the menu and the wheel showing the status; the title with language, version and pictures a second; manual pause; saving, Continue Game, and the time and times played. By scripts, not by a person, and without a controller |
