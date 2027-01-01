# Game++: testing

## Automated checks

### Unit tests

`tests/engines/gamepp/unit/`, a file per topic, each a suite
`gamepp.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `gamepp.unit.commands` | A saved player's values written and read, and damaged ones; a game between players set up, asked of, started and ended; two PCs that find each other, talk and play, by the commands alone; an arcsine |
| `gamepp.unit.detection` | An install recognised as an unknown release, neither CD taken for one, Verify Game Files, an archive cut short |
| `gamepp.unit.host` | What the hosted program is given to start with; its script commands named, and their calls told of, on a made-up program |
| `gamepp.unit.import` | The game imported from copies of its CDs in either order, from their images, and from an install; what each lacks; the 1.1 update put over it, and damaged ones refused |
| `gamepp.unit.input` | The mouse's event, which key does what, and both turned off by a script; a saved game not loaded with other files |
| `gamepp.unit.landscape` | The ground's height and kind anywhere, past its edges too; lines against it; the sky's dome |
| `gamepp.unit.machine` | The script machine on made-up objects: branches, loops, arguments, threads and how they end, inheritance, objects made and stopped, events, operators, chance; what every PC of a game has, on two machines; damaged scripts run |
| `gamepp.unit.maps` | A landscape's four maps read, and damaged ones |
| `gamepp.unit.model` | Models of every version and animations read; poses, weights, levels of detail; damaged ones |
| `gamepp.unit.movies` | Cut scenes: when one is over, one that isn't there, the black above and below, the picture waiting for the sound |
| `gamepp.unit.net_game` | Games between up to four PCs on a network that loses datagrams: found, joined, played in step, the host quitting and vanishing; damaged messages |
| `gamepp.unit.particles` | Particles: how many come and where, how they move and go from stage to stage, what's drawn of them, and the scripts' commands |
| `gamepp.unit.radar` | The radar: where places are on it, its layers, its units, and points between two stages |
| `gamepp.unit.rpk` | Archives read, one laid over another, and damaged ones refused |
| `gamepp.unit.scene` | Text laid out, wrapped and clipped; stages and flat objects in order, painted, and as they're given to the 3D renderer |
| `gamepp.unit.script` | A script read and listed as text, with names and without; damaged ones |
| `gamepp.unit.shadows` | The shadows under units: their corners on the ground, how they fade with height, and how long they last |
| `gamepp.unit.sounds` | Which sounds are chosen, how loud and from which side; what waits and what's dropped; lines of speech one after another |
| `gamepp.unit.text` | Fonts, texts and properties read, and damaged ones |
| `gamepp.unit.units` | Units registered and found by team and marks, what's seen and jammed; ways round a wall, walking them, stopped by it, going round another unit, a group's places; the scripts' commands for it |

`gui.unit.library_maintenance` checks the game's details, name, icon,
documents and the reasons it gives for what isn't offered.

### The basic engine test

`gamepp.engine` (`tests/engines/gamepp/engine.cpp`), without the game's
files: a small install of its own, recognised and started, whose one menu,
a script made for it, is clicked until it ends; then every page of the
data viewer, with made-up files of each kind. Its record is `data/engine-record.txt`.

### The game-files test

`gamepp.gamedata.<step>` (`tests/engines/gamepp/gamedata.cmake`), with
`RELUVA_FORCECOMMANDER` naming the game's folder, or the launcher's entry
for it; skipped without either. The records are in
`tests/engines/gamepp/data/gamedata/`, for `english-1.0`
and `english-1.1`.

| Step | What it records |
|---|---|
| `release` | What the game is |
| `archives` | Every file in its archives read: how many, and a checksum of each kind's |
| `contents` | Every file whose contents are known read, and what they hold counted; every script listed, with its commands' names and without |
| `media` | Every cut scene and all the music decoded: their lengths and a checksum of each. It needs the cut scenes, which an import has |
| `viewer` | A checksum of the data viewer's pages |
| `menus` | The game's own menus run from its scripts: what the opening's fourth movie, the main menu, a player made and a skirmish's settings show, what they came to that isn't done, and the player's file |
| `players` | Two PCs through the game's own screens into a battle, each giving an order: what both show, and that they're in step |
| `host` | The retail program run for 10 seconds: the script commands it registers, and the first its scripts call |

### What the automated checks don't cover

Missions: the tests run only a skirmish's start, between two PCs. Two PCs
on a real network. How the game looks in the launcher, the viewer in a window and what it
plays, and the hosted program past its first
seconds.

## A playthrough by hand

- *Add Game...* with the install's folder: the game is listed as Star
  Wars: Force Commander, version 1.0, English, with its icon.
- *Verify Game Files* passes; *Manual and Documents* opens all three.
- Started, it shows four movies with their sound in step, and then the main
  menu; Space passes over one of them, Esc over all. *View Introduction*
  plays them again.
- It shows the main menu. A player can be made with the keyboard,
  chosen and deleted; every screen opens and goes back; *Campaign*
  shows the first tutorial's orders. The player is still there the next time.
- The first tutorial: each thing the captain asks for, done with the mouse
  and keys he names, brings his next; the raiders are fought off, and the
  troopers sent to the escape pod bring *Mission success*. Esc then shows
  the score.
- *Import Game...* with a CD, a copy of it or its image's folder asks for
  the other CD; with both, it imports the game, which *Verify Game Files*
  then passes, and there's no *Missing Content*. *Add Game...* with a CD
  offers the same.
- *Import Game...* with *Add 1.1 Update...*, and *Apply Patch...* on an
  imported 1.0, each given `FocomUpdate1_1.exe`: the game is then version
  1.1, and still plays. A saved game of 1.0 isn't loaded, and says so in
  the log.
- `reluva-tool gamepp host <the import> -seconds 200 -follow <file>`, with
  actions added to the file as it runs (`click 300x182`, a key, `shot
  <file>`): the menus, a new player, and Campaign, into Desert Training. A
  point is 1.25 times the picture's
  ([systems/hosting.md](systems/hosting.md#the-mouse)).
- `reluva-viewer <the game's folder>`: every page, with its keys
  ([systems/data-viewer.md](systems/data-viewer.md)); a model turned with
  the mouse and animated, a sound and a line of speech played; a cut scene
  played with its sound in step, and a piece of music past its loop.
- An install added with *Add Game...* shows its cut scenes under *Missing
  Content*, until the second CD's are copied into it.

- The second and third tutorials, in the same way. In the third, Dellis
  goes into the house by Shift and a right-click on it; a right-click
  alone fires at it. Dellis's death ends it with *Mission failure*.
- Both campaigns, from a new player to the credits, each mission won, with
  its cut scene before it where it has one. Nobody has done this. In the
  Rebels' first, Brenn takes the Empire's transport by Shift and a right-click on it.
- In a mission: Esc's menu, its four screens of options, help,
  objectives, and a game saved and loaded.
- A skirmish against the computer, to a win or a defeat and the score.
- On two PCs in one network: *Multiplayer*, TCP/IP; *Host Game* on one,
  *Join Game* and *Search For IP* on the other. Both are in the list, what
  one says the other reads, and the host can start once the other is
  ready. Units go where either sends them, on both. One PC's Reluva
  closed: the other goes on. Then by *Enter IP*. Nobody has tried this.
- With a controller, with the window out of focus, and with the launcher's
  own pause: nobody has tried these.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-31 | English 1.0, an install made from the CDs | Linux, under Xvfb | Recognised, and neither CD taken for an install; listed in the launcher with its icon and details; started, it says it can't be played yet. Verify Game Files run on its own, not from the launcher: the install passes, and a speech archive missing or cut short is named. Its documents not opened |
| 2026-12-31 | English 1.0, both CDs' images, their copies, and an install | Linux | Imported from the images with `reluva-tool gamepp import`, not from the launcher's window: 96 files, those of the install the same byte for byte, the 18 cut scenes the second CD's. The import recognised, whole, and with nothing missing; the install shown in the launcher (under Xvfb) as without its cut scenes. The game-files test passes |
| 2026-12-31 | English 1.0, an import | Linux, without a graphics card | The retail program with `reluva-tool gamepp host`, twice from an empty save folder: opening movies, menus, a player made, the campaign's first cut scene, and Desert Training as far as the tutorial's second task. Seen in pictures, not listened to |
| 2026-12-31 | English 1.0, an import | Linux, without a graphics card or a window | Every file of the kinds known read, with none refused. The data viewer's pages looked at in pictures, saved with `reluva-tool gamepp view`; not used in a window, and no sound listened to |
| 2026-12-31 | English 1.0, an import | Linux, without a graphics card or a window | All 18 cut scenes decoded, the same pixels and samples as the game's `Smush.dll` run in an emulator gives, and all 30 pieces of music unpacked. Frames of three cut scenes and both new viewer pages looked at in pictures; nothing listened to |
| 2026-12-31 | English 1.0, an import | Linux, under Xvfb, without a graphics card (Vulkan in software) | The menus in Reluva's own window, with a mouse and keyboard given by a program: a player made and chosen, single player and its lists, a skirmish's settings, the credits, the exit question; Campaign ends with the message. Eight screens compared with the hosted game's by measure, the others by eye ([systems/scene.md](systems/scene.md#sources-and-checks)). The saved player the same byte for byte. Not tried on a real graphics card, nor by a person |
| 2027-01-01 | English 1.0, an import | Linux, without a graphics card or a window | The first tutorial in Reluva, from the menus through its orders and all its lessons to *Mission success* and the score, with the mouse and keys given by a program; seen in pictures. The menus' music plays, by its loudness; nothing listened to |
| 2027-01-01 | English 1.0, an import | Linux, without a graphics card or a window | The second and third tutorials in Reluva to *Mission success*, and the third to *Mission failure*, with the mouse and keys given by a program. All 24 missions started and ran; the campaigns led from one to the next as far as the credits with each win called for, not earned. The options' screens, help, objectives, saving and loading from a mission's menu. Dust, the land and the Empire's briefing room beside the hosted game's, by eye. Not by a person, nothing listened to, no controller, no real graphics card |
| 2027-01-01 | English 1.0, an import | Linux, without a graphics card or a window | The seven skirmish maps against the computer with an idle player for 7,000 frames or more: lost on three of them, with the computer still at it on the others. One won with the makers' own message that destroys a team, and followed to the score and the menus. One saved and loaded, which went on the same. Two to four copies of Reluva through the game's own screens, on all 23 maps between people, on a network in memory and over UDP on one PC, found by searching and by address ([systems/multiplayer.md](systems/multiplayer.md#sources-and-checks)). The mouse and keys given by a program. Not between two PCs, and not by a person |
| 2027-01-01 | English 1.0, an import | Linux, without a graphics card or a window | 18 of the campaigns' 21 missions won through their own scripts by a program giving their units orders through the scripts' own messages: all but the Empire's second and ninth and the Rebels' first, which weren't won. With help: no unit of the player's could be killed in any, and the enemy's could by a single hit in 13 (all but the Empire's first, sixth and seventh, and the Rebels' eighth and eleventh). The opening's movies, *View Introduction* and the first campaign's first movie looked at in pictures. Not by a person, nothing listened to |
| 2027-01-01 | English 1.1: an import of 1.0 with the 1.1 update | Linux, without a graphics card or a window | The update put over an import with `reluva-tool gamepp import`, not from the launcher, its files the same byte for byte as another program unpacks. 15 of the missions won on 1.0 won again in the same way (not tried: the Empire's third and fifth, the Rebels' sixth), and the three not won started. The retail 1.1 program hosted for 10 seconds. Not by a person, and not between two PCs |
