# Star Wars Battlefront: testing

## Automated checks

### Unit tests

`tests/engines/zero/unit/`, a file per topic, each a suite
`zero.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `zero.unit.battle` | At every frame rate from 30 to 240, a soldier moves and an automatic weapon shoots the same. A soldier runs, jumps, crouches, falls and flies; a weapon's rounds, heat and strength; shots, grenades, mines and shields in a battle; what classes say |
| `zero.unit.catalog` | What files hold, listed by kind and name, and which of two with one name is found |
| `zero.unit.collision` | Collision meshes and shapes read; what lines and balls meet; which shapes stop what |
| `zero.unit.computers` | The computer's soldiers find their way round walls, barriers and slopes too steep for them, and out of dead ends; how good they are |
| `zero.unit.conquest` | Posts taken and lost, soldiers coming and running out, who wins; Galactic Conquest's bonuses; what's counted of each soldier |
| `zero.unit.controls` | Keys held, by a profile's own; Game Controls shows at first what those do, and what's set there takes their place: keys, sticks, the wheel, the mouse's movement, and the menus' pointer |
| `zero.unit.detection` | The engine is registered, and takes no empty folder for a game |
| `zero.unit.effects` | Effects read; their particles given off, moved, changed and over; shields and lightning; what bodies sound like on which ground; poses mixed |
| `zero.unit.hud` | What a battle's screens are given: colours, soldiers' names, the map's posts under the mouse, the statistics, one soldier's list and the awards |
| `zero.unit.import` | Import from copies and images of three made-up CDs, all at once or one by one, and from an install; what's missing; Verify Game Files |
| `zero.unit.interface` | The menus' objects: a text's lines and place, orders, where the mouse is on a turned one, flashy texts; screens, popups and what's called of them |
| `zero.unit.maps` | Settings, skies, classes, worlds, what grows, patches of grass and leaves, how water looks, and ground with its textures' shares, holes, water, heights and coarse copy; what's in the air, and when a storm's lightning strikes |
| `zero.unit.models` | Models that bend and that don't, skeletons, animations and their hash |
| `zero.unit.names` | Each property name is there once and found by its hash, with its source |
| `zero.unit.packs` | Banks and streams read and decoded, one sample under two names, and a sound played by name |
| `zero.unit.script` | What goes between Lua and the program, calls, errors |
| `zero.unit.shell` | Profiles written and read, no password in them, saved files' names; the loading screen's settings and movement; the rules, side and bonuses the scripts set for a battle, and who won it |
| `zero.unit.sounds` | What sounds are said to be and inherit, graphs; loudness by distance and side, movement; delays, chances, too many at once, one stream's turns, buses that quieten others; music by importance; a map's own sounds |
| `zero.unit.textures` | A pixel of every format, cubes and volumes, texts, fonts |
| `zero.unit.ucfb` | The container: chunks, nested levels, an animation's, broken files; hashes and tags |
| `zero.unit.vehicles` | At every frame rate from 30 to 240, a tank drives and a flyer flies the same. Getting in, driving, shooting and out; breaking; take-off and how high a map lets it go; recharge droids; which vehicle comes for whom; posts that move |

### The basic engine test

`zero.engine` (`tests/engines/zero/engine.cpp`), without the game's
files: an empty install isn't taken for a game, and a script made there
builds a menu and takes a player through it with the mouse, against its
record (`data/engine-record.txt`).

### The game-files test

`zero.gamedata.<step>` (`tests/engines/zero/gamedata.cmake`), with the
game's folder in `RELUVA_SWBF`, or added in the launcher:

```bash
RELUVA_SWBF=<install> RELUVA_SWBF_CDS=<folder of the CDs> ctest --test-dir build -L gamedata -R zero
```

| Step | What it checks |
|---|---|
| `release` | What the game is taken for |
| `files` | Every data file is the original's, and every chunk reads: 141 files, 890,423 chunks |
| `open` | Every texture, font, text, model, animation, sky, effect and map opens; every effect goes on till it's over; what they name that isn't there: 14 textures |
| `sounds` | Every sample (1,560) and piece of a stream (1,270) decodes, as long as it should be; what the settings and maps name is looked up, and every sound a map has by itself, or for soldiers on its ground, is there |
| `scripts` | Lua reads all 151 scripts, and all 44 missions' set their battles up |
| `battles-<planet>` | Every one of the 44 missions, by planet, fought to its end between the computer's soldiers, vehicles and guns, twice: each side wins when its soldiers are the good ones and mend as they go, with what they ride, and the others' vehicles wear out. The Gungans on `nab1c_h` win only some of the time, so theirs is fought with another seed |
| `won`, `lost` | `nab1c` played through the game's own screens without a window, by a player who chooses a soldier each time and stands still: won with the side that's helped and lost with the other, up to leaving the statistics, with no error in a script |
| `fight` | Every class of soldier put on `nab1`, moved every way it can with its animations, and each of its weapons used on an enemy, a wound or whoever else it's for |
| `drive` | Every class of vehicle and fixed gun on a plain: driven, turned, flown up and landed, and each gun shot; that each does what its settings say |
| `campaign-cw`, `campaign-gcw` | A campaign played from the menus to its end without a window: its first mission left, then lost, then every one won, by a player who stands still in a side that's helped, up to the last film and the menu |
| `conquest-won`, `conquest-lost` | Galactic Conquest the same way: a planet attacked, the game saved after it and loaded again, and each battle won until the galaxy is; and in another, each lost until it's gone |
| `menus` | The menus walked without a window: a player made; Instant Action, a campaign and Galactic Conquest up to the map they start; the options; multiplayer; and 400 clicks and keys by chance. No script may stop with an error |
| `together-battle` | Two games in one process, on a network in memory: one hosts from the menus, the other finds it and joins. A battle fought to its end, the statistics and the next battle; the guest leaving; the host leaving, and the guest told. The two battles are the same throughout |
| `together-people` | The same with a dedicated host with a password, joined by its address, first with the wrong one; and four people, three of whom come late, one voted out |
| `import` | The game imported from the CDs (`RELUVA_SWBF_CDS`: their images, or a folder each), every file compared with the install's |

The records are in `tests/engines/zero/data/gamedata/english-1.0/`.

### What the automated checks don't cover

How anything looks and sounds: the menus, their films, the loading screen,
a battle and the data viewer's pictures have to be judged by eye and ear.

## A playthrough by hand

For soldiers of every class, there's the data viewer's
[Battle page](README.md#the-data-viewer): each class moves, shoots with each
weapon and is shot at (H), in the first and the third person (V), with sound.

For the menus:

1. Start it: the logos, the legal text, then the profiles over a film.
2. *Create*, type a name, Enter, and choose a difficulty: the main menu.
3. *Options*: change the sound's volumes and hear them change.
4. *Singleplayer*, *Instant Action*: click a map twice, choose the time,
   *Launch*, a side: the loading screen, some 13 seconds, with its sounds.
5. Leave with *Exit to Windows*, start again: the profile is there.

For a battle, *Instant Action* on *Naboo: Plains*:

1. Choose a class and a post, and click *Spawn*: it counts down, then
   you're there.
2. Move, shoot, change weapons and the view. The rounds, heat and health
   follow. Kills show at the bottom right.
3. Stand at an enemy's post: its symbol goes, then yours comes, with sounds
   and a voice, and both maps (M) change with it.
4. Escape: *Respawn*, *Options* and *Quit*. Everything stands still.
5. Fight to the end: the result, its music, the statistics, the menus.

For the rest of the single-player game:

1. *Singleplayer*, a campaign: its film, the planet, the briefing, *Launch*.
   Win it: the film after it, and the next mission's briefing. Lose or leave
   one: the same mission again.
2. Leave the program and start again: *Singleplayer*, the campaign, and the
   missions so far are there to choose.
3. *Galactic Conquest*: choose a planet and a bonus, watch the other side
   choose, and fight. In the battle a voice tells of each side's bonus.
4. After it, *Save*, leave, and go on with *Load Game*.
5. After any battle, *Details* and *Awards*.

For playing with others, on two computers on one network (or two copies of
Reluva on one, with different save folders):

1. On one, *Multiplayer*, *LAN*, *Create*: choose a map twice, its time,
   and *Launch*.
2. On the other, *Multiplayer*, *LAN*, *Join*: the game's in the list, with
   its map and rules. *Launch*.
3. Walk, shoot each other, ride together. Neither jerks, and both see the
   same.
4. T and Y say something to all and to one's side; Tab lists the players.
5. Leave with the one who joined, and join again: the battle's been caught
   up with. Leave with the host: the other is told.
6. Over the Internet: set the option *Meeting Server* of the game in the
   launcher on both, and choose *Internet*. Or join by the host's address.

For what other maps have:

1. `hot1`, for the Rebels: into a snowspeeder (E), shoot the cable at an
   AT-AT and fly round its legs until it falls.
2. `hot1`, for the Empire: drive an AT-AT to the shield generator.
3. `end1`: a speeder bike, an AT-ST, and the Ewoks' log traps.
4. `kam1`: rain, thunder, and lightning in the sky.
5. `bes1`: an X-wing up, round and landed again.
6. `tat2`: a hero, on whichever side has one, not to be killed by shots.

For the launcher:

1. *Import Game* from the CDs, and *Verify Game Files*.
2. *Game Controls*: give *Forward* another key, and *Fire* a controller's
   trigger. In a battle both work, the old key for *Forward* does nothing,
   and the rest is as before.
3. With a controller alone: set the pointer, *Select* and *Back* under
   *Menus*, and go from the start into a battle and out again.
4. Turn Pause/Break on. In a battle with W held: the picture and the sound
   stop, W let go of meanwhile doesn't stay held, and everything goes on.
   Then the same by going to another window.
5. In a game with others, neither stops it.
6. *Frame rate limit* at 30 and at 240, VSync on and off: as fast to walk
   and shoot.

**A whole playthrough** is both campaigns and one Galactic Conquest won, by
a person in Reluva, beside the original where there is one. None has been
recorded yet. Note for each mission whether it could be won, and what
looked, sounded or felt unlike the original.

For the sounds, in the data viewer: the *Sounds* page plays every sample
and stream, and on *Maps* a map's own sounds are heard as you fly about, on
`yav1` a waterfall, streams and control panels, on `kas1` the water's edge.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 24 December 2026 | English 1.0 | Linux | Import from the three CD images: 193 files, all byte for byte the install's |
| 24 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU) | The data viewer: every map, the fonts, English texts, and some of the textures, models and animations; `nab1` flown through |
| 25 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it | The menus from the logos to the loading screen for `bes2` and back, the game options, Galactic Conquest's maps |
| 25 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it | The data viewer's Sounds page and `bes1`'s wind, their output recorded and not silent |
| 25 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it | The data viewer's Battle page: the 26 classes that fight on `nab1` or are its heroes, each moving and shooting in both views |
| 25 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it | From the menus into a battle on `nab1`, both sides: choosing, walking, both views, both maps, pausing, quitting to the menus. The result and statistics were seen in a test program that draws the same battle |
| 25 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it | In a test program that draws the same battle: vehicles of every kind driven on their maps, an AT-AT brought down with a cable, rain, snow, dust, rays of light, lightning, torches and smoke |
| 25 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it | In a test program that draws the same game: a campaign's planet, briefing and first battle; Galactic Conquest's galaxies, planets and bonuses; a battle's statistics and awards |
| 26 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU), without hearing it, by sent keys | From the menus into a battle on `nab1` in Reluva's window. Pause/Break in it with a key held, and losing the focus: the picture stays the same to the last pixel, the title says so, and the key let go of meanwhile doesn't stay held. Closing the window while paused leaves cleanly. In a battle hosted on the LAN, neither Pause/Break nor losing the focus stops it. With *Forward* on J in Game Controls, J walks and W doesn't. Not checked: a controller |
