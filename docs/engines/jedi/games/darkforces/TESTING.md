# Dark Forces: testing

## Automated checks

### Unit tests

`tests/engines/jedi/unit/`, a file per topic, each a suite
`jedi.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `jedi.unit.archives` | The `.gob` and `.lfd` archives, whole, cut short at each byte and damaged; the order a file is looked for in; archives left on the CD |
| `jedi.unit.bosses` | The Kell dragon, Boba Fett and the three Dark Troopers: each comes for the player and does harm, dies, and sets the level's own machine going; turrets, welding arms and mouse droids; generators, how many they make and when they don't; what drifts; and what a ceiling crushes |
| `jedi.unit.cheats` | How the cheats are typed; what each does and that it's over when typed again; the level that takes the player's things away and gives them back, the one with a light of its own, and a level's own sounds |
| `jedi.unit.controls` | What the hands do: the keys, the mouse and the joystick by the game's settings, and any input by the launcher's; a joystick's steps and clicks; commands, once each; the launcher's list of controls against what the game starts with; a controller in the menus; and the keys kept in step with `JEDI.CFG`, what it can't take refused |
| `jedi.unit.cut_scenes` | Cuts, every way the picture and the colours change; what stays on the screen; a film's frames, commands and crawling text; sounds, their volumes and the player's, pans, fades and ends; the music's cues; one scene after another, keys, missing archives and lists that go round; a whole scene heard and seen |
| `jedi.unit.detection` | Recognising the game, by names in capitals or small letters, with and without the added opening scene's files; not taking the demo for it; an install that leaves its levels, or its cut scenes, on the CD; importing the CD, and an install with it; its title; Verify Game Files on a whole copy, a damaged one, one with a file missing, and one with an archive cut short |
| `jedi.unit.extras` | What the original can't do: that without a choice all is as in it; larger and wider pictures against the original's size, from anywhere, at each screen size and detail; menus, the mouse, what's behind a menu, and a cut scene on such a screen; how what moves is halfway between two frames, and what isn't; and a mission played with all of it |
| `jedi.unit.films` | Films and music files: each as it should come out, cut short at each byte, and damaged |
| `jedi.unit.fighting` | The chance; each weapon both ways, what it uses and that it's heard, and one that's empty; an enemy woken by a shot, who shoots back, dies and leaves its rifle; each kind that walks or flies against a player who does nothing; barrels, scenery, detonators and mines; items, also those not needed; protection and super charge, and their end; the gear and its battery |
| `jedi.unit.machinery` | The levels' machines, on one made in the test: doors, with a key and without, and what keeps them open; lifts and who they carry; switches, also two on one wall; messages from one to another; walls that slide and turn; conveyors and chutes; and scripts that are damaged, played |
| `jedi.unit.menus` | Each menu on pictures and keys made up for it: agents made, sorted, chosen and removed, by keys and mouse; a briefing's text, how far it scrolls, and its difficulties; the menu in a mission and its questions; every row of the settings, by keys and mouse, and the joystick's steps; how a message's lines break; pictures that are missing |
| `jedi.unit.missions` | The words over a mission, how long each stays and which gives way; how loud a sound is, and on which side; the picture made smaller and larger by its keys; a mission left, given up, won, and lost with all its lives; cheats typed among the keys |
| `jedi.unit.moving` | Walking, at each speed, along walls, over steps and under low ceilings; looking; jumping and falling, and what a fall costs; ice, snow, water, walkways, and floors and walls that do harm; the shields; what's picked up |
| `jedi.unit.music` | The missions' music, on tunes made in the test: when it's a fight and when that's over, the way from each tune to the other, changes of mind on the way, a tune that can't be read, and silence in the menu |
| `jedi.unit.pictures` | Textures, sprites, the cut scenes' pictures, fonts, palettes and sounds: each as it should come out, cut short at each byte, and damaged |
| `jedi.unit.player_files` | The agents' file and the settings': written and read again, cut short at each byte, damaged, and with numbers out of their ranges; where each is read from, that the install's is never written, and a folder that can't be |
| `jedi.unit.texts` | How lines and numbers are read; levels, objects, scripts, goals, models, paths, messages and lists: each as it should come out, wrong in ways the game would stop at, and damaged |
| `jedi.unit.world` | The levels as they're drawn, on one made in the test: the game's numbers and its order of sorting; walls' parts as a floor moves, which sector a place is in, what's there by difficulty, files that are missing; where each wall, floor, sky, sign, fence, sprite and model comes on the screen, how light falls off, and what hides what; pictures from in, on and outside the walls; and each screen size and graphic detail |

### The basic engine test

`jedi.engine` (`tests/engines/jedi/engine.cpp`), without the game's files:
a made-up game is found and started, and plays its opening, made for the
test, to the end, or until the player leaves. The player makes an agent, sees
the first mission's scene and briefing and the mission from its start, changes a
setting and leaves; the next time the agent is there still. Another agent walks
to the mission's end, and comes to the next one's briefing; *Continue Game* then goes there at once.
It's also played with a `CUTSCENE.LST` added beside it; with an instrument
file that isn't there, and a folder that can't be written, which the player is
told of; with a list and a level of the player's own, to the end of that list; and without a file the
menus need. What it showed and how long it took
is compared with its record (`data/engine-record.txt`).

### The game-files test

`tests/engines/jedi/gamedata.cmake`, a ctest test per step, skipped
without the game: `RELUVA_DARKFORCES` names its folder, or the launcher
has it ([DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests)).

| Step | What it checks |
|---|---|
| `jedi.gamedata.release` | Which release it is |
| `jedi.gamedata.formats` | Every file of the kinds Reluva reads, in all the archives, read to its end: how many of each kind, and a checksum of what they hold |
| `jedi.gamedata.frames` | Four places in each level, chosen among those where the picture was the original's to the pixel: a checksum of each |
| `jedi.gamedata.menus` | The menus, with an agent made up for it who has come to the last mission: what each shows, every mission's briefing, at its top and its end, and the data pad's five pages |
| `jedi.gamedata.missions` | Each of the 14 missions finished: the player is put before what matters in turn, and the machines, the lifts and the goals do the rest. What was heard and read, and that it's complete |
| `jedi.gamedata.music` | Every mission's music, from the calm tune to the fight's and back: every note, and the markers passed |
| `jedi.gamedata.play` | The Secret Base won at each difficulty, as it was in the original: where the player was after each part, and what was heard and read. What the player's hands do is in `tests/engines/jedi/data/secret-base-easy.keys`, `-medium.keys` and `-hard.keys` |
| `jedi.gamedata.scenes` | The cut scenes from the opening on, and then every other in the list, played at once without a window: when each came on, how long it took and what it showed |

There's no record in the repository yet. A record is kept for a release,
and the copy at hand is of none: its levels are changed. To keep one of a
copy of your own, outside the repository, name a folder for it in
`RELUVA_GAMEDATA_RECORDS`, and run once with `RELUVA_GAMEDATA_UPDATE=1`.

### Against the original's own code

By hand, with tools outside the repository
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#methods)): the original's code runs in a processor emulator, and
Reluva is given the same hands, time and chance. After each frame everything is compared to the last bit.

- **Random play:** a player who fires, runs and jumps about from random places, 800 frames or more in each of
  the 14 levels, for 29 different runs of each. All the same.
- **Every mission finished:** a player put before each switch, item and lift that its goals need. The way there is
  not walked, but what's worked is the level's own. Both say *Mission objectives complete* in the same frame, in all 14.
  Every frame before it is the same too, but in the Fuel Station and Talay, where the original loses some
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#bugs-fixed)).
- **The Secret Base won** the whole way on foot, enemies and all, at each difficulty.

### What the automated checks don't cover

- **The listed release.** The made-up files can't have its hashes, so only
  the game's own files show that it's recognised by name, and that a file
  of it with changed contents is told.

- **The data viewer's pages.** They're looked at by hand:
  `reluva-viewer`, or `reluva-tool jedi page <install> <page> <out.png>`.

## A playthrough by hand

In the launcher, with a real copy:

- **Add Game...** finds "Star Wars: Dark Forces (1.0, English)", or
  "(unknown release)" for a copy with changed levels; and finds the same
  with `CUTSCENE.LST` and `LFD/GEARUP.LFD` as without them.
- The details panel says *Experimental*, with a generated icon.
- **Import Game...** takes the CD, or an install and then the CD, and the game plays from the new folder. Adding a
  *Standard* install opens *Discs Needed*.
- **Continue Game** lists the agents, and goes to the chosen one's next mission.
- **Verify Game Files** passes; with a file taken out, or cut short, it
  names that file.
- **Play** shows the opening with music and sound: the LucasArts logo, the
  Star Wars logo, the crawling text, the ship over the planet, and the title
  with its credits; with the added files, Kyle arming himself before the
  title. Then comes the agent menu.
- In the opening, Space or the left mouse button goes to the next scene, and
  Esc, Enter or the right mouse button ends it.
- **New Agent** takes a typed name, and the agent is in the list. *Remove
  Agent* asks, and takes one away. The arrows, Tab and the mouse choose.
- **Begin Mission** shows the briefing. Its text scrolls with the arrows, Page
  Up, Page Down, and the two buttons, also held; Easy, Med and Hard light up as
  they're chosen. *Cancel* goes back to the agents.
- *OK* there starts the mission. The keys and the mouse walk, turn, jump and crouch as
  the game's installer has them, Space opens doors and works switches, and Shift
  runs. Doors and lifts sound louder the nearer they are.
- The first mission can be won: the plans, the red key and the ship have their words
  at the upper left, and after *Mission objectives complete* the menu has *Next
  Mission*, which goes on to the second one's briefing.
- Enemies wake as they see the player or hear a shot, and shoot. Ctrl fires; 1 to 0, F9 and
  F10 change weapons; what's left in it is at the lower right, health and shields
  at the lower left. What the dead leave can be taken.
- The music changes in the seconds after a fight begins, and some time after it's over goes
  back, without a break. In the menu and the data pad it's silent, and goes on after them.
- Tab shows the map, with what's been seen so far. F1 opens the data pad: its five
  pages turn with Space, and the goals reached are marked.
- F5 lights the way, and its battery goes down.
- The Secret Base can be won like this at *Easy*, *Med* and *Hard*.
- `LAMAXOUT`, typed in a mission, gives everything, and `LASKIP` ends it: with it every mission can be
  come to, up to the ending after the last.
- With a `.gob` of levels as *Your Own Levels*, the agent menu has their names.
- *Screen size*, the two details and *Gamma correction* change the picture at once; so do Alt+`-` and Alt+`=`.
- *Picture Size* and *Widescreen* make the levels finer and wider, and nothing is stretched; the menus, the briefings and the
  cut scenes are in the middle, and the pointer chooses what it's on. With *Frame Rate* as the display and VSync on,
  walking, turning, doors and shots are smoother, and the game as fast as before.
- A controller moves the pointer in the menus. With *Joystick* on it walks and turns in a mission; and each control
  in *Game Controls* works from a key, a mouse button and a controller, by the Live Action Preview too.
- *Import Native Controls...* takes the keys of `JEDI.CFG`; a key changed in the launcher is there after the next
  start, and the original goes by it.
- With *Manual Pause* on, Pause stops everything, sound too, and nothing's still held after it; the game can be left
  in it. The same goes for another window in front.
- A fall from high enough is the end; Space starts again, three times.
- Esc opens the menu, over the same in greys, and the sounds stop. *Configuration* changes by the arrows and by dragging
  a bar, *Calibrate Joystick* goes through its three steps with Space, and
  *Abort Mission* goes back to the agents.
- **DOS** in the agent menu asks, and goes back to the launcher. Started again,
  the game has the same agents, difficulty and settings; the install's folder
  has nothing new in it.
- The mission's music is as loud as *Configuration* says once the menu closes, and
  the cut scenes' music and sounds from the next scene on.
- With a sound font set as *Music Instruments*, the music plays on it.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English, with levels a fan has changed | Linux, on a virtual screen | The list above but for *Add Game...*'s own window (`reluva --detect` found the copy with the added files and without), by scripted clicks and screenshots |
| 2026-12-25 | A stand-in for the English release: the same copy, its `DARK.GOB` padded to the release's size | The same | Found as "(1.0, English)"; Verify Game Files named `DARK.GOB`, whose contents aren't the release's, and no other of the 50 files |
| 2026-12-25 | English, with levels a fan has changed; and the same without the files added to it | Linux, `reluva-tool` | Every file of the kinds read (`formats`), none refused; each page of the viewer drawn (`page`) and looked at, on some of its files; `reluva-viewer` run on a virtual screen, its pages turned and a sound played; Verify Game Files' own check on a copy with `SOUNDS.GOB` and `JABBA1.LFD` cut short and `PIT.LFD` taken out, which names the three |
| 2026-12-25 | The same two copies | Linux, on a virtual screen, its sound to a file | The opening played from the game's entry, with the added scene in the one and without it in the other: each scene gone on from with Space, the last ended with Esc, then the message, by scripted keys and screenshots; music and sounds in the file. Not tried with a sound font, nor heard through speakers |
| 2026-12-25 | The same two copies, and four lists of our own for the scenes of the missions | Linux, `reluva-tool`, against the original in DOSBox | Every cut scene's pictures, notes and sounds ([how it came out](systems/cut-scenes.md#sources-and-checks)); the viewer's *Films* and *Music* pages looked at, and played on a virtual screen; keys pressed on each file's page, and the scenes played, under the address and undefined-behaviour sanitizers |
| 2026-12-25 | English, with levels a fan has changed; and the stand-in for the English release | Linux, `reluva-tool`, against the original in DOSBox; and the launcher on a virtual screen | Every menu and briefing, pixel by pixel ([how it came out](systems/menus.md#sources-and-checks)), and agents and settings taken from each to the other. In the launcher, by scripted keys, typing and mouse: agents made and removed, a briefing, the message, the settings by keys and by dragging, the joystick's steps with Space, and both files kept in Reluva's folder while the install's stayed as it was. Not tried with a joystick, nor the volumes heard through speakers |
| 2026-12-25 | English, with levels a fan has changed | Linux, `reluva-tool`, against the original's own code and its picture in DOSBox | The 14 levels from 2,193 places, pixel by pixel ([how it came out](systems/drawing.md#sources-and-checks)); every mission's start behind its message and menu; the viewer's *Views* page, gone about in on some levels; all under the address and undefined-behaviour sanitizers too |
| 2026-12-25 | English, with levels a fan has changed | Linux, `reluva-tool`, against the original's own code | The 14 levels walked through at random, and the Secret Base from its landing to its end, frame by frame ([how it came out](systems/moving.md#sources-and-checks)). By way of the menus, with scripted keys and mouse and pictures looked at: a mission begun, walked in, the menu opened, gone back from and given up. Random hands in all the levels under the address and undefined-behaviour sanitizers. Not tried by a person, nor the sounds heard through speakers |
| 2026-12-26 | English, with levels a fan has changed | Linux, `reluva-tool`, against the original's own code; and the game on a virtual screen, its sound to a file | The missions' music in all 14 missions, note by note, and when each fight begins and ends ([how it came out](systems/music.md#sources-and-checks)). From the entry, by scripted keys: a mission begun, a gun fired, the menu and the data pad opened, the mission given up; the music was in the file, silent in both, and ended with the mission. The same runs under the address and undefined-behaviour sanitizers. Not heard through speakers, nor with a sound font |
| 2026-12-26 | English, with levels a fan has changed | Linux, `reluva-tool`, against the original's own code | [As above](#against-the-originals-own-code): the bosses and the other new enemies, the cheats, all 14 missions finished, and the map of 8 levels; and a GOB of our own. The ending comes after the last mission, by its scene's number. Not tried by a person |
| 2026-12-26 | English, with levels a fan has changed | Linux, `reluva-tool`, against the original's own code | Each screen size and detail, the gamma tables, and the joystick ([how it came out](systems/drawing.md#sources-and-checks), [and here](systems/moving.md#sources-and-checks)). In the launcher on a virtual screen, by scripted keys and mouse: a folder laid out as the CD imported, *Continue Game* to the third mission's briefing, a key of *Game Controls* walked with, the picture's size changed by its keys, and *Manual Pause*, a key let go of meanwhile. The keys kept in step and a controller only by the unit tests: not tried with a real CD, a *Standard* install or a controller. **No person has played the game through** |
| 2026-12-26 | English, with levels a fan has changed | Linux, `reluva-tool`; and the game on a virtual screen | *Picture Size*, *Widescreen* and *Frame Rate*: about 3,900 pictures without them the same as before they were there, all levels; larger and wider ones ([how it came out](systems/drawing.md#sources-and-checks)) and those between frames ([here](systems/moving.md#sources-and-checks)). In the game at 3x, 16:9: the opening, the agents, a briefing, the third mission walked in, its map, data pad and menu, a button clicked. About 180 pictures a second there and 250 at the original's size, without a graphics card or VSync; at 6x, 16:9, about 73, on two and a half cores. Not tried with a graphics card, nor by a person |
