# Platformer: testing

## Automated checks

### Unit tests

`tests/engines/platformer/unit/`, a file per topic, each a suite
`platformer.unit.<topic>`, on data built in the tests:

| Suite | What it checks |
|---|---|
| `platformer.unit.detection` | A game found by its game.ini, in any case; not one of another engine's; a new game not made over one; Verify Game Files; the saved games the launcher lists, only those whose level is there, each with its place, difficulty and score; the capabilities and options, and Music Instruments as the engine's option; the engine's Screen Shape setting, 320 x 200 first |
| `platformer.unit.formats` | Each file written and read back the same; damaged levels, game.ini and saves refused; resizing; the high-score table; the numbers, colours, file names and quoted words the files take; tiles.ini and sprites.ini against the engine's own art; the sample passes the check, each level and the game as a whole, and its tunes are MIDI files; the check naming what a game would play around, values a property can't have, goal items on one tile, switches, plates and holders with targets they can't switch or doors they'd switch back, doors and holders nothing in their level opens or fills, and doors, bridges and gates with no front tiles to open; the game's check naming music, backdrops and a start that aren't there, more goal items than the levels have, a game with a map that nothing wins, a level of a game without one that leads nowhere, and a gate that needs a map; two maps joined by entrances, passing; the start and a next named in another case than their files, found as the game finds them; a game's folder checked, its levels found with .lvl in any case, one that can't be read named, and a level being edited checked in place of its file, once, though opened by another case of its name; a UTF-8 byte-order mark skipped; the keys and sections of a level and game.ini that the engine doesn't know written back, whatever lines a section holds; a tiles.ini with a bad line taken not at all, lines for tiles past the picture's end passed over, and no animation of no ticks written; the files a game can't use for their names; a saved game's place and help, written, read back and missing, its name and place kept to 40 characters, cut between characters, and the place shortened to fit a slot with its difficulty and score; settings.ini written and read back, the on-or-off `sound` and `music` keys, a volume between the levels and values it can't have; a tune played on the instruments chosen, made once, and on the FM synthesizer without them; the sound and music volumes the mixer's, and set to full again by the next player on the same mixer; game.ini's difficulty sections, `[view]` and bonuses, a level's par, and each tile kind's word, written and read back, values out of range refused; an enemy whose target can't be switched named; a story or an ending read as one page when plain, its `\r\n` read as `\n`, and in pages with pictures by its `[page]` and `[picture]` lines, the wrong ones named by their lines; music files of every kind named so the game can't use them |
| `platformer.unit.physics` | Standing, walking, held and tapped jumps, and how high they go for each of the numbers [making-a-game.md](systems/making-a-game.md#7-the-jump) gives, jumps just off an edge (and none after a jump, a drop through, the pogo stick, or placed in the air at the start or a respawn) and just before landing, tapped or held, a held jump not jumping again, each off at 0, and down held landing on a plank dropping through it, walls, slopes, planks jumped up through, planks and platforms (stopped and moving) stood on and dropped through, onto ground less than the drop below, and jumped back onto from under them, poles climbed, looked up from at the top and slid down, grabbing a ledge and climbing up, looking down from it and letting go, the pogo, hazards, solid ones pressed against and bounced on, falling out, conveyors carrying the player each way, walking or still, and not in the air, springs thrown from, walked onto, held for higher and bounced off with the pogo stick, water walked, sunk, swum up and left by a jump, with a splash, the pogo stick stopping in it and not started there, on its floor or landing, breakable tiles broken by a shot, its sound and pieces, and by a pogo landing on their top, the player falling through, and the view: leading where the player faces once they keep to it, still while they turn to and fro or stand, held by the level's edges, and leading down a fast fall; and `[view]`'s numbers changed, moving it as they say |
| `platformer.unit.gameplay` | Every object type: items and extra lives (many at once), values a property can't have, difficulty, keys and doors, gem holders, switches and bridges, switches worked by Up, a shot or either, one out of reach shot from below, timed switches blinking and ticking, worked again, and a timed wall waiting for the player to leave it, a door a timed switch opens staying open, floor plates held by the player and by a stunned enemy, let up at once and after their time, two plates, two timed switches, and a timed and a plain switch on one target, platforms and arrows, the player and enemies left under a ceiling a platform goes through, platforms and zappers that start off, platforms kept in the level and their riders' heads in it, platforms ridden by enemies, falling platforms, and one at rest on the ground under the player, enemies stunned and not, a charger taking two shots and a guard none, landed on with the pogo stick, with Pogo Stuns and without, from above, beside and below, and in a fall fast enough to reach the floor in the tick, the hopper's hops, the flyer's waves, the dropper's drop, its landing on a moving platform, and its climb back, darts, zappers, checkpoints, with a walker or darts beside them and the moment out of reach after, drawn blinking, hazard tiles still fatal in it, goal items remembered by their tile, the exit and signs, the pogo over a wall, the map's entrances, gates and teleporters; each key colour's gem, holder and door told apart by shape in the engine's art, and by the symbol drawn over a game's own, with Key Symbols on and off; a sprite whose picture reaches into the view from outside it, and a beam longer than the view, still drawn; a secret area found once, its front tiles alone taken from both planes, but not water, its sound, counted, and fading out as drawn; points for stunning each kind of enemy, set and none; the level's tally, its time, secrets and items bonuses, given once and only at the exit, and none without a par; each difficulty's enemy speeds, dart intervals and shots to stun, by default and set; an enemy's target opened by its stun, an arena of three opened by the last, one falling out counting; a health bar drawn, shrinking with each shot and gone once stunned; enemies carried by a conveyor, standing and stunned |
| `platformer.unit.state` | A level's state for a saved game: each of the sample's levels played a while, saved, loaded on a world new from the level and the same, then both played on with the same presses to the same state, which a level started again doesn't reach; a level just begun saved with no tiles or things changed; this level's goal items kept by their tiles, and no other's; a state of another level, another difficulty or a changed level refused, and lines that would do harm (a thing made another, its area made huge, a tile out of the level or the tileset, the player on a thing there isn't, fewer things, the random numbers cut short), the world left as it was; a shot made in play taken, and a line of a kind not known passed over; the level's and the checkpoint's state written in a saved game and read back, none on the map, and an older save read with none |
| `platformer.unit.demo` | A demo's file written as runs and read back the same, from a spot too, and damaged ones refused; the controls and a tick's presses one for one; a recorded demo played twice to the same world as the level ticked by hand, ending with its presses; the engine's own player through the sample's meadow, the same twice, far along in ten seconds, stopping at twenty; F9 in the editor's try recording from the trial's start, saved in demos/ for its level and played back to where the trial got to, and recording again saved over it by Esc, and none recorded with the level changed and not saved |
| `platformer.unit.view` | Backdrop layers: every setting written and read back, the single old `backdrop` key as one layer at half speed, an empty one as none, bad settings and a ninth layer refused; layers drawn at their speeds across and up and down, from the level's top and its foot, moved down, repeated both ways, across only and not at all, the nearer over the farther, a picture that isn't there drawing nothing |
| `platformer.unit.worldmap` | Gates opening on their level and Also Needs together, on a count of levels done (exits' marks not counted) and on goal items, and one needing nothing staying shut, as names and on a map as it starts; marks told from levels' files; the entrance the player stands on, and the player put at an object by its name; the exit gone in at, of two; Check naming a gate that needs nothing, a mark no exit makes, a name that's no level, more levels or goal items than there are, a map, an exit's mark that can't be one, an Arrive At on no map and one on a level, and one passing on the map a level is played from by way of another's Leads To; a game without a map whose exits all lead on needing no `next`, what they lead to checked, and a Leads To that isn't there |
| `platformer.unit.editor` | Drawing, boxes, fills and undo; placing objects and their settings, a platform's and a zapper's At First among them; resizing, saving and new levels; trying a level and coming back; leaving with and without changes; a quick drag drawing and erasing every tile on its way; undo pressed in a drag; a tile's animation set in its panel, saved and read back as the game reads it, with tiles.png made smaller and from an editor opened afresh, and a tiles.ini that couldn't be read saved over only once the maker says to; the pickers offering only file names the game can use, and Open and Check naming the others, the rule in full; what the engine doesn't know in a level and game.ini kept by a save; the Game panel's Coyote Ticks and Jump Buffer typed, refused out of their range, and saved; its Camera page's Look Down and Lead the same, saved in `[view]`; Check on a new game finding nothing, and on the whole game the open level's problems first, its panel scrolled by the wheel, PgDn and PgUp, a problem clicked to go to its object, and one in another level opening it once Don't Save is chosen; a problem with no place not clickable; game.ini's start named in another case than its file, opened by the file's name and each of its problems listed once; a region of both planes and its objects copied and pasted, by the calls and by the keys at the mouse, the copies named afresh, links among them following them and one to an object outside kept, each one step to undo; a paste dragged off tiles and an object already there, giving the tiles back and taking only what was pasted, and dragged on again giving back those it lay over on the way; a region marked with the mouse from the Select button, moved by a drag inside it as a block with its object, deleted, cut and dropped, each one step to undo, and a drag held into a trial of the level over once it's back; the clipboard kept when another level is made and opened, pasted into each, a link kept to an object not pasted not given to a copy there; a paste over the right edge and over the top left cut to fit and said, one wholly outside refused, a second Player Start and a map's object left out and said; objects chosen by a click, Shift+click and a Shift box, a property set on all from the call and the panel, mixed values set alike, dragged together, one clicked alone, copied as objects alone and pasted, deleted together, and two switches linked to one door at once, each one step to undo; the Select tool's paste, move, delete and cut counted one step each; each kind of step undone and redone: a resize to the largest level and back, a fill over its back plane kept in under a thousandth of its tiles' bytes, a fill with a brush of two tiles kept as the planes in full, an object placed among 300 kept alone, a tile drawn keeping no objects, a resize past the exit and the objects undone, Wins Game, a tile's In Front and the Game panel's Lives; the level, the tiles' settings and game.ini each marked changed, or not when back as saved, after undo, redo and save, Ctrl+Z after a tile's setting taking it back and not the tile drawn before it, and save writing what undo left in the level, tiles.ini and game.ini; the history past 1000 steps and past 32 MiB keeping the newest steps, game.ini still as saved across the steps let go; a new level a history of its own, nothing to undo at first, the tiles' settings not saved kept to be saved with it; a tile's Kind stepped to a conveyor, the level's Par, and the Game panel's Easy, Bonuses, Title and Tiles pages set and saved; the Level panel's backdrop layers: the first added by its picture, a copy added, its picture, speed, anchor and repeat set, moved farther and undone, saved and read back the same, and each removed; an optional level offered as None among an object's levels |
| `platformer.unit.editortools` | The editor's zoom from 400% to 25% and a click at 25% drawing its tile; each plane and the objects hidden and shown; the backdrop drawn behind the level and hidden; the minimap moving the view, editing nothing, and hidden; the game's screen in both shapes at the mouse; Reach's paths as high as the physics tests' jumps, held and tapped and for another Jump, each way, falling first from the air, ended by lava and not by an enemy, none on a map; Reach in the editor worked out again when the level changes; the ruler's tiles and status line, editing nothing, put away by Esc; typing with a cursor, by a character, a line and to a line's ends, a line break only in a box, 4096 characters at most; a sign's message typed in the box with a line break, saved and read back the same, and a line of text typed at its start and end; a message wrapped and paged as the game shows it; Check naming a sprite frame the engine never draws, a misnamed sound, one of no kind the engine plays and one passed over for another of its name, a sound and tunes of each kind that can't be read, music of no kind, the names meant where they're near, and in the editor's Check panel, and the sample naming none; a sound found by any of its extensions, the first in order; the Art panel showing a frame chosen, playing a sound, and the music played, stopped and stopped by the panel closing; MIDI, a MOD and a WAV played as music through a mixer, the last two heard, held by a pause and looping, music that can't be read as its kind not played, and a FLAC-named sound played; the texts typed with UTF-8 kept whole by the cursor and a length that can't be passed, a text cut to it between characters; the Texts panel opened by T, the story typed at its end with letters that are tools' keys, its preview's page following the cursor, undone and redone in runs, a missing picture named in the panel and by Check with its line, Check's problem clicked going to that line, Ctrl+S saving the story and not the ending, leaving with the readme changed asking first and saving it, a file of \r\n lines read as not changed, and one over 1 MiB not opened and left as it is; the wheel ending a run of typing, so that what's typed after it undoes alone; a page whose picture can't be shown, with no text, drawn as the window saying which page it is; columns and a message's wrapping counted in characters, not bytes; closing the window naming what isn't saved, a text alone and with the level |
| `platformer.unit.autotile` | Tile groups in tiles.ini: rules of the sides and of the corners, joins and an open edge written and read back, the engine's whole tiles.ini with its groups the same, a file from before groups read with none, tiles past the picture's end left out and a rule left with none dropped, and each bad group line, a second group of one name, an empty name and one too long refusing the whole file; the grass group's tile for each of the 16 ways the sides can be, the corners changing nothing in it, a rule's tiles picked by the place as the sample's dirt and stones, a rule of corners, and the neighbours counted with joins, the level's edge the group's or open; a block of grass painted as the sample's builder makes its ground, and every tile of the sample's levels that's a group's what its group picks there, but under a pole's base; in the editor, the Group Brush row and A choosing a group, Draw putting down grass and picking its neighbours, erasing with the right button picking those round it, a drag one step to undo, Box, a box erased, Fill, the pole and lava groups, and the tile brush again; a group made in the Groups panel with its name typed, names taken or bad refused, its rules and joins set, painted, saved in tiles.ini with the engine's tiles and read back afresh, a change undone back to saved and redone, and deleted and undone, the group brush kept by its name across an undo and a redo that move the groups and put away by one that takes its group |
| `platformer.unit.pixels` | Pixels set, filled (clear ones all alike, not across a corner), turned round, cut and pasted, and a picture's colours by use; frames put into a new sheet, in their place when as big, where there's room when bigger or wider than the sheet, none overlapping, and taken out; the Pixels panel's history, kept to 200 steps; a tile drawn from the tile panel's Draw Pixels with the pencil, a drag one step, undone and redone by Ctrl+Z and Ctrl+Y without the level's history, the right button clear, the fill, the picker and the flip, in the game's art at once; saved as the engine's tiles copied in, read back from tiles.png with tiles.ini's groups, shown in the palette and by an editor opened afresh, and a tiles.ini of the game's own left as it was when only the picture changed; an engine's frame drawn, the game's own at once and saved alone in sprites.png and sprites.ini, read back; sprites.ini left as it was for a frame drawn at its size, and written for one made bigger and its handle moved with the Handle tool, both undone; another frame drawn and undone the engine's again; an editor opened afresh drawing the game's frame, and I in the Art panel opening its frame; an unreadable sprites.png and tiles.png each saved over only once Save Over is chosen |
| `platformer.unit.enemies` | A game's own enemy types: `[enemy]` sections written and read back the same, only the parts that aren't the move's default written, every choice of every part and each number's ends, keys the engine doesn't know kept; bad names, a second section of a name, values out of range and choices that aren't refused with their lines; each of the seven built-ins' numbers as a type of its own moving tick for tick as the built-in does, through stuns and darts; each move and part in a level built for it: walking at a speed and still, falling off or turning at edges, without gravity over a gap, hops and their heights, a walker hopping only near the player, a hopper waiting for it, flying waves, not following with `follow=0`, charging at a player seen, dropping and climbing back, darts fired each way at their interval, at a difficulty's, and only in range; shots to stun, none and pauses, harmless touch, stomps, points, health bars and the object's own values over the type's; parts together (a flyer that shoots, a walker that hops near); an object of a type game.ini hasn't left out; a level saved mid-play with one paused, one in the air and a dart flying, loaded and played on the same, and a save of a game whose types changed refused; Check naming parts that do nothing, contradicting ones, unknown keys and kinds with the nearest, and missing frames; drawn with the game's frames and without them as its look; the editor's Enemies page making a type by its button, its move changed by its row, a part set, each undone and redone, saved and read back, placed from the picker, drawn in the Pixels panel from its look's frame, and deleted |
| `platformer.unit.levelfiles` | A level's names changed in a level (its next, entrances, gates, Also Needs keeping its commas, exits' Leads To, but not a mark or a sign's words), game.ini and a saved game; a level renamed by the editor, every name of it following, the saved games too, the game still passing Check, and refused over another level or with changes not saved; the open one renamed, game.ini's first level following and the editor in it; a level duplicated as saved, and deleted, the first level refused and what named the deleted one found by Check, the open one opening the first; the Open panel's Rename, Duplicate and Delete for the level right-clicked, each asking first, Cancel doing nothing and changes not saved asked about; an object renamed taking its links in one step, undone together, one of another's name refused, and on a map the exits in other levels arriving at it changed once the maker says to |
| `platformer.unit.sample` | The sample game won: each of its five levels played through at Easy, Normal and Hard by presses as a demo has them, to its exit with no life lost and its sky seed taken, the meadow's by the game's own demo and the caves by both their ways out, the second marking its way, a way waiting or shooting where another difficulty's enemy speeds meet it otherwise, and a new game's lives and shots each difficulty's; the map walked with each set of levels and marks done, its gates opening the lands in turn, the grotto only by the caves' second way out; its four sky seeds in its four lands; and the game as written found with nothing wrong by Check, its texts and pictures included, its demo and backdrop pictures read back the same |

### The basic engine test

`platformer.engine` (`tests/engines/platformer/engine.cpp`) finds an
empty folder to be no game, makes the sample game in a folder of its
own, finds it, and plays it through the engine with a script of key
presses: the title, a new game, the world map walked to the first
level's entrance, the level played, the status window, the game saved
from the menu in the level; then the saved game gone on with there, as
the launcher's Continue Game does, and a save that isn't there refused;
then the
editor, started by the launcher's option, a tile drawn, an object
placed, a region selected, copied and pasted with its start left out,
each panel opened, the level saved, the keys shown, and the level tried
(its foot naming F9 for a demo). Checksums of the screens at set times, the titles and the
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
| `save in a level` | Saved part way through a level after its checkpoint, the save holds the level's state and the checkpoint's, and going on gives the same world; a life lost then goes back to the checkpoint with its points; the same save without the states, as an older one, starts the level again, and so does one whose level has changed since, saying so |
| `story pictures` | A story of three pages with pictures above, beside (its text wrapped to the room left) and behind its text, each drawn where it should be, turned by Enter and Right and back by Left, and left by Enter on the last; an ending of two pages, then the game won; Check naming a picture that isn't there and a line it can't follow |
| `texts preview` | The editor's Texts panel's preview of a story of two pages with a picture, and of the ending's words without an ending.txt or with one of blank lines, pixel for pixel the game's own screens |
| `title demo` | After twenty seconds on the title the engine's own demo plays the first level, with its music, the player getting on; a key goes back to the title, not the menu; the game's own demos play in turn, a broken one passed over, each back to the title at its end, the same screens twice; with `demo_wait=0`, none |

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
- A real tracker module, Ogg Vorbis, FLAC or MP3 tune: the tests use a
  MOD and WAVs built in the tests, and the decoders' own tests cover the
  rest.
- Whether the engine's own demo player looks well in the sample's levels,
  and how a story's pictures look at real sizes.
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

### How it feels

The tests say the game can be finished; only a person can say whether
it plays well. What [UNCONFIRMED.md](UNCONFIRMED.md#guessed) lists as
guessed is settled by playing Skyseed Valley at each difficulty with
these questions in mind. Each number is in game.ini, so one that feels
wrong can be tried at once in the editor's Game panel and F5:

1. **Running and jumping** (`[player]` `walk`, `air`, `jump`,
   `jump_hold`, `gravity`, `max_fall`): does the player start, stop and
   turn as quickly as they mean to? Is a tapped jump short enough and a
   held one high enough, and does a fall feel neither floaty nor heavy?
2. **The jump's allowances** (`coyote`, `jump_buffer`): a jump pressed
   just after running off an edge, or just before landing, should work
   without the player noticing; one pressed well after should not.
3. **The pogo stick** (`pogo`, `pogo_high`, `pogo_hold`): are the high
   bounces reachable on purpose, and stomping an enemy easy to aim?
4. **Poles, conveyors, springs and water** (`climb`, `slide`,
   `conveyor`, `spring`, `swim`, `water_walk`, `water_gravity`,
   `water_fall`): each quick enough not to be dull and slow enough to
   steer.
5. **The view** (`[view]`): is what's ahead seen in time to react to it,
   is what's below seen before landing on it, and does the view ever
   move when the player wouldn't want it to (turning back and forth,
   standing on a moving platform, looking up and down)?
6. **The difficulties** (`[easy]`, `[normal]`, `[hard]`): is Easy kind
   enough for a first-time player, Hard a challenge to one who has
   finished Normal, and does any level have a part that is unfair at one
   of them (an enemy that can't be seen in time, a jump that needs luck)?
7. **The levels**: is each feature shown before it's needed, and do the
   signs say enough? Is any secret too hidden or too plain?
8. **Options' steps and the key symbols**: is Game Speed 70% slow enough,
   and can the key colours' shapes be told apart at a glance?

What a playthrough settles goes in UNCONFIRMED.md's Settled section,
with the date, the difficulty, and any number changed and why; a number
changed in the sample is changed in `sample/sample_game.cpp`, its routes
test run again.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The sample game | Linux, headless | The automated checks above; screenshots of the title, menus, map, a level and the editor looked at |
