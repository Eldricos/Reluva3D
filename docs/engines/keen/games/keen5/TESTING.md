# Commander Keen 5: The Armageddon Machine: testing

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
| `keen.unit.galaxy` | The same for episodes 4 and 5 |
| `keen.unit.episode4` | How episodes 4 and 5 run, and Keen in episode 4, on a small made-up game: the list of objects, a button, demos, the high scores; walking, walls, jumping, dying; saves cut short and changed, the settings; the keys for testing with developer mode on and off, a demo recorded and played |
| `keen.unit.episode5` | What episode 5 has of its own, on another: Keen walking and pushed, fuses, its saves |
| `keen.unit.controls` | Every control of the five games with a key, the mouse's buttons, wheel and movement, and a controller's buttons, stick and trigger; losing the focus |

The shared code has its own: unpacking the program in `common.unit.lzexe`,
pictures in `common.unit.ega`, sound in `common.unit.pc_speaker` and
`common.unit.adlib`, and choosing one of a CD's games in
`common.unit.files`.

### The basic engine test

`keen.engine` (`tests/engines/keen/engine.cpp`), without the games' files: a
made-up CD of the five, each imported, recognised, verified and started, and
the data viewer taken through every page of a made-up game of each, against its
record (`data/engine-record.txt`). Made-up episodes 4 and 5 are played: from
the opening through the menus to the map, a saved game, the help and a level;
then on from the saved game to a level that kills; then left alone, through its
demos and high scores.

### The game-files test, with your own copy of the game

Name a folder with the game in it, alone or with others as on the CD:

```bash
RELUVA_KEEN5=/path/to/the/folder ctest --test-dir build -R keen.keen5.gamedata
```

| Step | What it does |
|---|---|
| `release` | What the game is, and each of its 4 files against the release's |
| `import` | Imports it into a folder of its own, where it's found alone and whole |
| `damaged` | Spoils a copy three ways (a file missing, one changed, the program changed) and checks that Verify Game Files names each |
| `data` | Reads every file to its end: what's in each and a digest of it, a line to a file |
| `play` | Plays demos 0 to 4, each of the 13 levels, the map, a ride on every elevator and the teleporter, dying, losing the last life, and a whole game from its start to its ending, from the lists of keys in `tests/engines/keen/data/keys/keen5/`: how many steps each takes, and a digest of its record. The records were compared with the original's once, so a change here is a change from the original |

Its records are in `tests/engines/keen/data/gamedata/keen5-1.4/`.

### What the automated checks don't cover

The launcher's own windows, the sounds as heard, a real pad, and the CD itself:
its files were at hand as copies.

## A playthrough by hand

1. *Import Game...* on the folder holding the CD's two folders: the window
   lists five games. Choose *The Armageddon Machine* and import it.
2. Its details show version 1.4, English. *Verify Game Files* finds nothing
   wrong; with a file taken out of the game's folder, it names that file.
3. Start it and leave it alone: the opening, a demo, the story, a demo, the
   high scores, two more demos. Then any key: the menus.
4. Read the help (**F1**), play Paddle War, and go through the settings: sound
   and music off and on, a key chosen anew.
5. A new game. In the Ion Ventilation System: a pole, a ledge, the pogo stick,
   a door, a gem and its holder; look up and down; the status (**Enter**).
6. Save from the menus, leave for the title, and go on with the saved game,
   once from the menus and once by the launcher's *Continue Game*. It starts
   paused.
7. Die, and choose each of the two answers. Lose every life: the galaxy bursts,
   then the high scores.
8. A keycard and its door (Security Center, level 2). Ride the elevator both
   ways.
9. The fuses of levels 4, 6, 8 and 10: walk onto one, then break it on the pogo
   stick. With all four levels done the elevator to the top is open.
10. The second exit of level 11, the moon's level 13 with its people and its
    fuse, and the teleporter back.
11. Level 12: have a mine break the machine; the ending and a name for the high
    scores. With level 13 left out the ending's words are others.
12. On the way: a pad; **P** and **Pause/Break** with a key held; another
    window in front; fullscreen; **Ctrl+F5** back to the launcher.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English 1.4 | Linux (x86-64, GCC) | The game-files test; in the launcher, listed for import with the other four |
| 25 December 2026 | English 1.4 | Linux (x86-64, GCC) | The game-files test with every file read; two pages of help, a song and a sound against the original in DOSBox |
| 25 December 2026 | English 1.4 | Linux (x86-64, GCC) | The demos, every level, the map and a whole game against the original, step by step; its title, menus, help, windows, high scores and both endings against the original in DOSBox; saved games taken from one to the other; in its own window: pausing and losing focus with a key held, saving, going on, and the question on leaving. By scripts, not by a person |
| 26 December 2026 | English 1.4 | Linux (x86-64, GCC) | The launcher checklist: imported by `reluva-tool import`; its details and generated icon; its files verified whole, with one missing and with it back; Locate Game after its folder was moved; J, the right mouse button and the wheel bound in Game Controls, and one already taken refused; in the game, J jumping, the button shooting and the wheel showing the status; the title with language, version and pictures a second; manual pause; saving, Continue Game, and the time and times played. By scripts, not by a person, and without a controller |
