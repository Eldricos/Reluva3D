# Platformer: testing

## Automated checks

### Unit tests

`tests/engines/platformer/unit/`, a file per topic, each a suite
`platformer.unit.<topic>`, on data built in the tests:

| Suite | What it checks |
|---|---|
| `platformer.unit.detection` | A game found by its game.ini, in any case; not one of another engine's; a new game not made over one; Verify Game Files; the saved games the launcher lists, only those whose level is there; the capabilities and options |
| `platformer.unit.formats` | Each file written and read back the same; damaged levels, game.ini and saves refused; resizing; the high-score table; the numbers, colours, file names and quoted words the files take; tiles.ini and sprites.ini against the engine's own art; the sample's levels pass the check and its tunes are MIDI files; the check naming what a game would play around, values a property can't have and goal items on one tile; a UTF-8 byte-order mark skipped; the keys and sections of a level and game.ini that the engine doesn't know written back, whatever lines a section holds; a tiles.ini with a bad line taken not at all, lines for tiles past the picture's end passed over, and no animation of no ticks written; the files a game can't use for their names |
| `platformer.unit.physics` | Standing, walking, held and tapped jumps, walls, slopes, planks jumped up through, planks and platforms (stopped and moving) stood on and dropped through, onto ground less than the drop below, and jumped back onto from under them, poles, grabbing a ledge, the pogo, hazards, solid ones pressed against and bounced on, and falling out |
| `platformer.unit.gameplay` | Every object type: items and extra lives (many at once), values a property can't have, difficulty, keys and doors, gem holders, switches and bridges, platforms and arrows, the player and enemies left under a ceiling a platform goes through, platforms and zappers that start off, platforms kept in the level and their riders' heads in it, platforms ridden by enemies, falling platforms, and one at rest on the ground under the player, enemies stunned and not, the hopper's hops, the flyer's waves, the dropper's drop, its landing on a moving platform, and its climb back, darts, zappers, checkpoints, with a walker or darts beside them and the moment out of reach after, drawn blinking, goal items remembered by their tile, the exit and signs, the pogo over a wall, the map's entrances, gates and teleporters |
| `platformer.unit.editor` | Drawing, boxes, fills and undo; placing objects and their settings, a platform's and a zapper's At First among them; resizing, saving and new levels; trying a level and coming back; leaving with and without changes; a quick drag drawing and erasing every tile on its way; undo pressed in a drag; a tile's animation set in its panel, saved and read back as the game reads it, with tiles.png made smaller and from an editor opened afresh, and a tiles.ini that couldn't be read saved over only once the maker says to; the pickers offering only file names the game can use, and Open and Check naming the others, the rule in full; what the engine doesn't know in a level and game.ini kept by a save |

### The basic engine test

`platformer.engine` (`tests/engines/platformer/engine.cpp`) finds an
empty folder to be no game, makes the sample game in a folder of its
own, finds it, and plays it through the engine with a script of key
presses: the title, a new game, the world map walked to the first
level's entrance, the level played, the status window, the game saved
from the menu; then the saved game gone on with, as the launcher's
Continue Game does, and a save that isn't there refused; then the
editor, started by the launcher's option, a tile drawn, an object
placed, each panel opened, the level saved, the keys shown, and the
level tried. Checksums of the screens at set times, the titles and the
saved games go in its record (`data/engine-record.txt`).

Its other cases try the front end on small games each makes for itself,
stepping the game a frame at a time on a clock of the test's own:

| Case | What it checks |
|---|---|
| `saved map spot` | A map spot saved before the map shrank, or before a wall was drawn there, starts the player at the map's start, free to walk; one still there is gone on with |
| `unreadable next level` | Finishing a level whose `next` level, or whose map, can't be read names it in a message and goes back to the title, with no ending and no high score |
| `blink timing` | Press a Key, the menu's drop and the name's cursor blink the same at 30 frames a second as at 240 |
| `short tap` | A jump pressed and let go within one frame, or between two ticks, jumps, and Esc so pressed opens the menu, at 30 and 240 frames a second |
| `try again` | Dying after a checkpoint, Try Again goes back to it with the level as it was then, a life fewer each time; with the last life lost, the game is over, with no high score for the level's points |
| `unreadable again` | Try Again on a level that can't be read any more goes back to the map, or with no map to the title, and Back to the Map on a map that can't be read to the title, each saying which, with no game over; New Game in a game whose first level is gone leaves the game being played |
| `empty name` | Enter on a high score's or a saved game's empty name does nothing, and the next letter typed doesn't end the name |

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
