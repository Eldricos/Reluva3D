# Platformer: testing

## Automated checks

### Unit tests

`tests/engines/platformer/unit/`, a file per topic, each a suite
`platformer.unit.<topic>`, on data built in the tests:

| Suite | What it checks |
|---|---|
| `platformer.unit.detection` | A game found by its game.ini, in any case; not one of another engine's; Verify Game Files; the saved games the launcher lists; the capabilities and options |
| `platformer.unit.formats` | Each file written and read back the same; damaged levels, game.ini and saves refused; resizing; the high-score table; tiles.ini and sprites.ini against the engine's own art; the sample's levels pass the check and its tunes are MIDI files |
| `platformer.unit.physics` | Standing, walking, held and tapped jumps, walls, slopes, platforms stood on and dropped through, poles, grabbing a ledge, the pogo, hazards and falling out |
| `platformer.unit.gameplay` | Every object type: items and extra lives, difficulty, keys and doors, switches and bridges, platforms and arrows, enemies stunned and not, darts, zappers, checkpoints, the exit and signs, the map's entrances, gates and teleporters |
| `platformer.unit.editor` | Drawing, boxes, fills and undo; placing objects and their settings; resizing, saving and new levels; trying a level and coming back; leaving with and without changes |

### The basic engine test

`platformer.engine` (`tests/engines/platformer/engine.cpp`) makes the
sample game in a folder of its own and plays it through the engine with a
script of key presses: the title, a new game, the world map walked to the
first level's entrance, the level played, the status window, the game
saved from the menu; then the saved game gone on with, as the launcher's
Continue Game does, and a save that isn't there refused; then the editor,
started by the launcher's option, a tile drawn, an object placed, each
panel opened, the level saved and tried. Checksums of the screens at set
times, the titles and the saved games go in its record
(`data/engine-record.txt`).

### The game-files test

None: there are no files but the engine's own, which the tests above make.

### What the automated checks don't cover

- How it feels to play, and whether the sample's levels are fair.
- Sound and music as heard: the tests run without a sound device.
- The editor with a real mouse: the tests click at set places.

## A playthrough by hand

1. `reluva-tool platformer new-game <folder>`, add the folder to the
   library, and start it: the title screen, with its music.
2. New Game at Normal: the world map. Walk to the first entrance on the
   path and jump: Bramble Meadow.
3. In it: walk, jump (tapped and held), use the pogo stick, climb a pole,
   grab a ledge, shoot a walker, collect points and drops, open a door
   with its key gem, touch the checkpoint, lose a life and come back at
   it, reach the exit.
4. Save on the map, quit, Continue Game from the launcher: on the map
   where the player was.
5. Each level, to the end: the ending, then a high score to name.
6. The Level Editor from the main menu: draw, place objects, set a
   switch's target, try the level (F5), save, and play it from the game.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The sample game | Linux, headless | The automated checks above; screenshots of the title, menus, map, a level and the editor looked at |
