# Platformer: testing

## Automated checks

### Unit tests

`tests/engines/platformer/unit/`, a file per topic, each a suite
`platformer.unit.<topic>`, on data built in the tests:

| Suite | What it checks |
|---|---|
| `platformer.unit.detection` | A game found by its game.ini, in any case; not one of another engine's; a new game not made over one; Verify Game Files; the saved games the launcher lists, only those whose level is there, each with its place, difficulty and score; the capabilities and options, and Music Instruments as the engine's option; the engine's Screen Shape setting, 320 x 200 first |
| `platformer.unit.formats` | Each file written and read back the same; damaged levels, game.ini and saves refused; resizing; the high-score table; the numbers, colours, file names and quoted words the files take; tiles.ini and sprites.ini against the engine's own art; the sample passes the check, each level and the game as a whole, and its tunes are MIDI files; the check naming what a game would play around, values a property can't have, goal items on one tile, switches, plates and holders with targets they can't switch or doors they'd switch back, doors and holders nothing in their level opens or fills, and doors, bridges and gates with no front tiles to open; the game's check naming music, backdrops and a start that aren't there, more goal items than the levels have, a game with a map that nothing wins, a level of a game without one that leads nowhere, and a gate that needs a map; two maps joined by entrances, passing; the start and a next named in another case than their files, found as the game finds them; a game's folder checked, its levels found with .lvl in any case, one that can't be read named, and a level being edited checked in place of its file, once, though opened by another case of its name; a UTF-8 byte-order mark skipped; the keys and sections of a level and game.ini that the engine doesn't know written back, whatever lines a section holds; a tiles.ini with a bad line taken not at all, lines for tiles past the picture's end passed over, and no animation of no ticks written; the files a game can't use for their names; a saved game's place and help, written, read back and missing, its name and place kept to 40 characters, cut between characters, and the place shortened to fit a slot with its difficulty and score; settings.ini written and read back, the on-or-off `sound` and `music` keys, a volume between the levels and values it can't have; a tune played on the instruments chosen, made once, and on the FM synthesizer without them; the sound and music volumes the mixer's, and set to full again by the next player on the same mixer; game.ini's difficulty sections and bonuses, a level's par, and each tile kind's word, written and read back, values out of range refused; an enemy whose target can't be switched named |
| `platformer.unit.physics` | Standing, walking, held and tapped jumps, and how high they go for each of the numbers [making-a-game.md](systems/making-a-game.md#7-the-jump) gives, jumps just off an edge (and none after a jump, a drop through, the pogo stick, or placed in the air at the start or a respawn) and just before landing, tapped or held, a held jump not jumping again, each off at 0, and down held landing on a plank dropping through it, walls, slopes, planks jumped up through, planks and platforms (stopped and moving) stood on and dropped through, onto ground less than the drop below, and jumped back onto from under them, poles climbed, looked up from at the top and slid down, grabbing a ledge and climbing up, looking down from it and letting go, the pogo, hazards, solid ones pressed against and bounced on, falling out, conveyors carrying the player each way, walking or still, and not on a platform, springs thrown from, walked onto, held for higher and bounced off with the pogo stick, water walked, sunk, swum up and left by a jump, with a splash, breakable tiles broken by a shot, its sound and pieces, and by a pogo landing on their top, the player falling through, and the view: leading where the player faces once they keep to it, still while they turn to and fro or stand, held by the level's edges, and leading down a fast fall |
| `platformer.unit.gameplay` | Every object type: items and extra lives (many at once), values a property can't have, difficulty, keys and doors, gem holders, switches and bridges, switches worked by Up, a shot or either, one out of reach shot from below, timed switches blinking and ticking, worked again, and a timed wall waiting for the player to leave it, a door a timed switch opens staying open, floor plates held by the player and by a stunned enemy, let up at once and after their time, two plates, two timed switches, and a timed and a plain switch on one target, platforms and arrows, the player and enemies left under a ceiling a platform goes through, platforms and zappers that start off, platforms kept in the level and their riders' heads in it, platforms ridden by enemies, falling platforms, and one at rest on the ground under the player, enemies stunned and not, a charger taking two shots and a guard none, landed on with the pogo stick, with Pogo Stuns and without, from above, beside and below, and in a fall fast enough to reach the floor in the tick, the hopper's hops, the flyer's waves, the dropper's drop, its landing on a moving platform, and its climb back, darts, zappers, checkpoints, with a walker or darts beside them and the moment out of reach after, drawn blinking, hazard tiles still fatal in it, goal items remembered by their tile, the exit and signs, the pogo over a wall, the map's entrances, gates and teleporters; each key colour's gem, holder and door told apart by shape in the engine's art, and by the symbol drawn over a game's own, with Key Symbols on and off; a sprite whose picture reaches into the view from outside it, and a beam longer than the view, still drawn; a secret area found once, its front tiles alone taken from both planes, its sound, counted, and fading out as drawn; points for stunning each kind of enemy, set and none; the level's tally, its time, secrets and items bonuses, given once and only at the exit, and none without a par; each difficulty's enemy speeds, dart intervals and shots to stun, by default and set; an enemy's target opened by its stun, an arena of three opened by the last, one falling out counting; a health bar drawn, shrinking with each shot and gone once stunned; enemies carried by a conveyor, standing and stunned |
| `platformer.unit.view` | Backdrop layers: every setting written and read back, the single old `backdrop` key as one layer at half speed, an empty one as none, bad settings and a ninth layer refused; layers drawn at their speeds across and up and down, from the level's top and its foot, moved down, repeated both ways, across only and not at all, the nearer over the farther, a picture that isn't there drawing nothing |
| `platformer.unit.worldmap` | Gates opening on their level and Also Needs together, on a count of levels done (exits' marks not counted) and on goal items, and one needing nothing staying shut, as names and on a map as it starts; marks told from levels' files; the entrance the player stands on, and the player put at an object by its name; the exit gone in at, of two; Check naming a gate that needs nothing, a mark no exit makes, a name that's no level, more levels or goal items than there are, a map, an exit's mark that can't be one, an Arrive At on no map and one on a level; a game without a map whose exits all lead on needing no `next`, what they lead to checked, and a Leads To that isn't there |
| `platformer.unit.editor` | Drawing, boxes, fills and undo; placing objects and their settings, a platform's and a zapper's At First among them; resizing, saving and new levels; trying a level and coming back; leaving with and without changes; a quick drag drawing and erasing every tile on its way; undo pressed in a drag; a tile's animation set in its panel, saved and read back as the game reads it, with tiles.png made smaller and from an editor opened afresh, and a tiles.ini that couldn't be read saved over only once the maker says to; the pickers offering only file names the game can use, and Open and Check naming the others, the rule in full; what the engine doesn't know in a level and game.ini kept by a save; the Game panel's Coyote Ticks and Jump Buffer typed, refused out of their range, and saved; Check on a new game finding nothing, and on the whole game the open level's problems first, its panel scrolled by the wheel, PgDn and PgUp, a problem clicked to go to its object, and one in another level opening it once Don't Save is chosen; a problem with no place not clickable; game.ini's start named in another case than its file, opened by the file's name and each of its problems listed once; a region of both planes and its objects copied and pasted, by the calls and by the keys at the mouse, the copies named afresh, links among them following them and one to an object outside kept, each one step to undo; a paste dragged off tiles and an object already there, giving the tiles back and taking only what was pasted, and dragged on again giving back those it lay over on the way; a region marked with the mouse from the Select button, moved by a drag inside it as a block with its object, deleted, cut and dropped, each one step to undo, and a drag held into a trial of the level over once it's back; the clipboard kept when another level is made and opened, pasted into each, a link kept to an object not pasted not given to a copy there; a paste over the right edge and over the top left cut to fit and said, one wholly outside refused, a second Player Start and a map's object left out and said; objects chosen by a click, Shift+click and a Shift box, a property set on all from the call and the panel, mixed values set alike, dragged together, one clicked alone, copied as objects alone and pasted, deleted together, and two switches linked to one door at once, each one step to undo; the Select tool's paste, move, delete and cut counted one step each; each kind of step undone and redone: a resize to the largest level and back, a fill over its back plane kept in under a thousandth of its tiles' bytes, a fill with a brush of two tiles kept as the planes in full, an object placed among 300 kept alone, a tile drawn keeping no objects, a resize past the exit and the objects undone, Wins Game, a tile's In Front and the Game panel's Lives; the level, the tiles' settings and game.ini each marked changed, or not when back as saved, after undo, redo and save, Ctrl+Z after a tile's setting taking it back and not the tile drawn before it, and save writing what undo left in the level, tiles.ini and game.ini; the history past 1000 steps and past 32 MiB keeping the newest steps, game.ini still as saved across the steps let go; a new level a history of its own, nothing to undo at first, the tiles' settings not saved kept to be saved with it; a tile's Kind stepped to a conveyor, the level's Par, and the Game panel's Easy, Bonuses and Tiles pages set and saved; the Level panel's backdrop layers: the first added by its picture, a copy added, its picture, speed, anchor and repeat set, moved farther and undone, saved and read back the same, and each removed; an optional level offered as None among an object's levels |
| `platformer.unit.editortools` | The editor's zoom from 400% to 25% and a click at 25% drawing its tile; each plane and the objects hidden and shown; the backdrop drawn behind the level and hidden; the minimap moving the view, editing nothing, and hidden; the game's screen in both shapes at the mouse; Reach's paths as high as the physics tests' jumps, held and tapped and for another Jump, each way, falling first from the air, ended by lava and not by an enemy, none on a map; Reach in the editor worked out again when the level changes; the ruler's tiles and status line, editing nothing, put away by Esc; typing with a cursor, by a character, a line and to a line's ends, a line break only in a box, 4096 characters at most; a sign's message typed in the box with a line break, saved and read back the same, and a line of text typed at its start and end; a message wrapped and paged as the game shows it; Check naming a sprite frame the engine never draws, a misnamed sound and one not a `.wav`, a sound and a tune that can't be read, the names meant where they're near, and in the editor's Check panel, and the sample naming none; the Art panel showing a frame chosen, playing a sound, and the music played, stopped and stopped by the panel closing |
| `platformer.unit.levelfiles` | A level's names changed in a level (its next, entrances, gates, Also Needs keeping its commas, exits' Leads To, but not a mark or a sign's words), game.ini and a saved game; a level renamed by the editor, every name of it following, the saved games too, the game still passing Check, and refused over another level or with changes not saved; the open one renamed, game.ini's first level following and the editor in it; a level duplicated as saved, and deleted, the first level refused and what named the deleted one found by Check, the open one opening the first; the Open panel's Rename, Duplicate and Delete for the level right-clicked, each asking first, Cancel doing nothing and changes not saved asked about; an object renamed taking its links in one step, undone together, one of another's name refused, and on a map the exits in other levels arriving at it changed once the maker says to |

### The basic engine test

`platformer.engine` (`tests/engines/platformer/engine.cpp`) finds an
empty folder to be no game, makes the sample game in a folder of its
own, finds it, and plays it through the engine with a script of key
presses: the title, a new game, the world map walked to the first
level's entrance, the level played, the status window, the game saved
from the menu; then the saved game gone on with, as the launcher's
Continue Game does, and a save that isn't there refused; then the
editor, started by the launcher's option, a tile drawn, an object
placed, a region selected, copied and pasted with its start left out,
each panel opened, the level saved, the keys shown, and the level tried. Checksums of the screens at set times, the titles and the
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
| `music instruments` | With Music Instruments empty, or a file that isn't there, the game runs, its music on the FM synthesizer, and says once what's wrong with the file |
| `controls page` | The main menu's Controls lists every action with what it's bound to now, the launcher's bindings or else the defaults, long lists on under them and an action without any "Not Bound", in the title's menu and a game's; Story only in a game with a story.txt |
| `volume options` | Options' Sound and Music stepped with Left and Right and round with Enter, the sound player's volumes following (the mixer's follow them in `platformer.unit.formats`), Key Symbols turned off, all kept in settings.ini and read again as the game starts |
| `game speed` | At each Game Speed the player walks the same way tick by tick, the ticks a second 60, 51 and 42 |
| `endless lives` | With Lives Never Run Out, the last life lost is kept, the game marked helped only then, and the end, with its score, says it isn't put in the high scores, asking no name |
| `skill lives` | A new game at Easy starts with 2 lives and 5 shots more than at Normal |
| `tally` | A level with a par shows its tally at the exit, the time and its bonus, the bonus added to the score, and goes on to the next level after its time or a key |
| `level done` | A level with nothing to tally still shows "Level Done" and its score at the exit, on after two seconds or a key, a key at once not passing it |
| `fades` | Going into a level fades, the same each time, as it is without once over, and a key ends it; Screen Fades kept in settings.ini |
| `exit ways` | Without a map, an exit's Leads To goes there and not to the level's `next`, its mark kept with the levels done; with one, Arrive At puts the player at the object named; standing on an entrance shows its level's own name, and off it nothing |
| `widescreen` | Screen Shape's widescreen sets up a picture 356 x 200, and by default 320 x 200; a level's left is drawn the same in both, and the wider shows more of it |
| `long sign` | A sign's message of 20 lines read a page of 14 at a time: the first page waiting for a key, the level not moving till the last is read |
| `save slots` | Load and Save Game show each slot's name, date, place, difficulty and score, a place too long for the panel shortened so that they fit; saving over a used slot asks, No going back and Yes naming it; loading in a game asks, from the title not |

### The game-files test

None: there are no files but the engine's own, which the tests above make.

### What the automated checks don't cover

- How it feels to play, and whether the sample's levels are fair.
- Sound and music as heard: the tests run without a sound device. The
  volumes are checked as the mixer's, and a SoundFont only as making a
  sound.
- Whether the key symbols read well over a real game's art, of other
  sizes and colours than the tests' plain frames.
- The editor with a real mouse: the tests click at set places.
- Widescreen in a real window on a 16:9 display, and how the fades and
  the backdrop layers look moving: the tests compare screens and pixels.
- [making-a-game.md](systems/making-a-game.md) followed by a person: its commands'
  output and Check's sentences are the tools' own, and its jump heights a
  test's, but its steps in the editor are checked against the code only.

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
   where the player was, the save listed with its place, difficulty and
   score. Save over it from the menu (asked first), and load it while
   playing (asked first).
5. Options: each volume step heard, Music Off silent, Game Speed 70%
   slower but the same jumps, Screen Fades off; Controls listing the keys
   as the launcher has them. The launcher's Screen Shape at Widescreen:
   the map, a level, the menus and the editor's try-out filling a 16:9
   window.
6. Each level, to the end: the ending, then a high score to name.
7. The Level Editor from the main menu: draw, place objects, set a
   switch's target, copy a region with its door and switch into another
   level and move it into place, set a property on several enemies at
   once, try the level (F5), save, and play it from the game.
8. A game made by [making-a-game.md](systems/making-a-game.md), each step as it
   says, then played from its title to its ending.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The sample game | Linux, headless | The automated checks above; screenshots of the title, menus, map, a level and the editor looked at |
