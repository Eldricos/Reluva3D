# Battleship: Surface Thunder: testing

## Automated checks

### Unit tests

`tests/engines/surfacethunder/unit/`, a file per topic, each a suite
`surfacethunder.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `surfacethunder.unit.mgf` | Reading made-up MGF archives, with and without padding, and refusing damaged ones |
| `surfacethunder.unit.text` | Reading made-up `.mgText` files, and refusing damaged ones |
| `surfacethunder.unit.script` | A made-up `.gle`'s nodes, with and without labels, and a `.slg`'s node with its place and tail; refusing ones cut short or with bytes over |
| `surfacethunder.unit.sound` | Reading made-up `.mgSnd` sounds of 8 and 16 bits, mono and stereo, and refusing damaged ones |
| `surfacethunder.unit.picture` | The pictures' compression, each kind of block and a copy past the ring's end; a row's padding, an alpha plane and rows stored as they are; a texture's byte a pixel by its palette; an `.m2d`'s list of pictures, refused with bytes over or cut short; refusing damaged pictures |
| `surfacethunder.unit.sprite` | A made-up sprite's rows, alpha and palette, with and without alpha; a font's glyphs; refusing damaged ones, and naming the older fonts' layout |
| `surfacethunder.unit.map` | A made-up map's placements (a ship with a heading and a script, a waypoint, a trigger's box), a library's template, a grid's tiles; refusing damaged maps and grids |
| `surfacethunder.unit.model` | A made-up model's object, faces, vertices and texture corners, and its material's texture; refusing another version, a corner or material out of range, and a texture cut short |
| `surfacethunder.unit.detection` | Recognising the release, and importing a made-up CD (an InstallShield 5 cabinet and its `RESOURCE` folder), an install, and both side by side |

### The basic engine test

`surfacethunder.engine` (`tests/engines/surfacethunder/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
With your own copy, imported (`tests/engines/surfacethunder/gamedata.cmake`,
ctest `surfacethunder.gamedata.<step>`, label `gamedata`): the game's
folder from `RELUVA_SURFACETHUNDER`, or the launcher's entry for it.

```sh
RELUVA_SURFACETHUNDER=/path/to/Surface-Thunder ctest --test-dir build -L gamedata
```

Each run of the game starts from a new save folder in the build, holding
only the `DisplaySettings.ini` the game writes for itself on its first
run, so every run starts alike, and runs on a fixed clock (`run
-fixed-clock 400000`).

| Step | What it runs |
|---|---|
| `release` | What the game is (`detect`) |
| `archives` | Every MGF archive's list of files (`mgf-list`) |
| `readers` | Every file of a kind Reluva reads, read: what each decodes to, its size and a checksum, or why it isn't read (`decode`): 1108 read, the three fonts in the older layout not |
| `menus` | The intro skipped, the main menu, Classic against the computer: the ship-placement board, the fleet placed at random and the battle begun, in Direct3D 6, to frame 1200 |
| `software` | The same with the game's own software renderer (`Type = 1`, device 0) |
| `classic` | A game against the computer won: player 1 firing at each of the computer's 17 cells in turn, "Player 1 wins!" and the results, to frame 4600 |
| `hotseat` | Hotseat: both players' fleets placed, player 1 firing at player 2's cells and player 2 at the lower grid's first rows, to "Player 1 wins!" and the results, to frame 5600 |
| `arcade` | Arcade: an officer, "eld", made; the first mission, "Anchors Away", sailed and fought by set input to its exit; its results ("SUCCESSFUL MISSION", 6 of 12 life rafts, 36500); CONTINUE into the second mission's objective; the officer's file as saved, to frame 5200 |
| `arcade2` | Arcade's second mission, "All Ahead Full", from the officer `arcade`'s route leaves (played again first): its 20 life rafts rescued by set input, the flame turret sunk, the ship sunk twice, through the exit; its results ("SUCCESSFUL MISSION", 20 out of 20), to frame 8100 |
| `arcade3` | Arcade's third mission, "Splashdown", from the main menu with the save `arcade2`'s route leaves (both played again first): the air rockets picked up, the three zeppelins downed with them by set input, through the exit; its results ("SUCCESSFUL MISSION", air units 6, 7500), to frame 4000 |
| `arcade4` | Arcade's fourth mission, "Be Mine", from the main menu with the save `arcade3`'s route leaves (the first three played again first): the minefield threaded, the destroyer sunk, round to the radar station's basin, the station destroyed from about 7.5 out, through the exit; its results ("SUCCESSFUL MISSION", structures 1, 15000), to frame 4800 |
| `arcade5` | Arcade's fifth mission, "No Time to Spare", from the main menu with the save `arcade4`'s route leaves (the first four played again first): nine life rafts rescued by set input, three switches met, through the exit's gate as its 90 seconds run out; its results ("SUCCESSFUL MISSION", 9 out of 14, 45000), to frame 4000 |
| `arcade6` | Arcade's sixth mission, "Dive, Dive, Dive", from the main menu with the save `arcade5`'s route leaves (the first five played again first): five sub-call crates used by set input, each sub stopped on the next crate, under both minefields, the oil rig torpedoed, through the exit; its results ("SUCCESSFUL MISSION", 3:24, one structure, 2000), to frame 7400 |
| `arcade7` | Arcade's seventh mission, "Flying Buzz Saw", from the main menu with the save `arcade6`'s route leaves (the first six played again first): the gates opened in turn by set input (rafts, the dock, the oil rig, the prison), the two gate towers destroyed, the enemy sub sunk by the ship's own, the three carriers sunk, three ships lost, through the exit; its results ("SUCCESSFUL MISSION", 7:46, ships 14, 16 out of 41, 176500), to frame 15300 |
| `arcade8` | Arcade's eighth mission, "Guns-a-Blazing", from the main menu with the save `arcade7`'s route leaves (the first seven played again first): the switch, two shipyards, the radar station, a turret and the gate tower destroyed by set input for the gates they hold shut, the battleship behind them sunk, three ships lost, the shipyard by the exit sunk, through the exit; its results ("SUCCESSFUL MISSION", 7:09, ships 25, 62500), to frame 14100 |
| `arcade9` | Arcade's ninth mission, "Smokescreen", from the main menu with the save `arcade8`'s route leaves (the first eight played again first): its eight gates opened in turn by set input (an oil rig, two switches, three gate towers, the enemy base, the radar station), both extra lives taken, five ships lost, through the exit; its results ("SUCCESSFUL MISSION", 7:26, ships 20, 70500), to frame 14600 |
| `arcade10` | Arcade's tenth mission, "Periscope Up", from the main menu with the save `arcade9`'s route leaves (the first nine played again first): the long way round by set input, the gate tower destroyed, the four oil rigs torpedoed by a chain of subs, two ships lost, through the exit; its results ("SUCCESSFUL MISSION", 6:22, structures 6, 15000), to frame 12800 |
| `arcade11` | Arcade's eleventh mission, "Big Rescue", from the main menu with the save `arcade10`'s route leaves (the first ten played again first): 89 of the 96 life rafts rescued by set input and delivered at the seven ports, stopping or docked at each, two ships lost, through the exit's gate into the whirlpool; its results ("SUCCESSFUL MISSION", 6:48, 89 out of 96, 452000), to frame 13600 |
| `arcade12` | Arcade's twelfth mission, "Nature Call", from the main menu with the save `arcade11`'s route leaves (the first eleven played again first): the west channel's rafts shown and taken, a sub under the iceberg to deliver them and on to the gate at (-94, 38), its two towers sunk, a second sub south to the pen's gate tower, sunk, the nine dolphins led to the port at (-22, 10), two ships lost, through the exit's gate into the whirlpool; its results ("SUCCESSFUL MISSION", 6:25, 16 out of 30, 137000), to frame 13000 |
| `arcade13` | Arcade's thirteenth mission, "Mother Goose", from the main menu with the save `arcade12`'s route leaves (the first twelve played again first): under way from frame 3000, behind the mines a destroyer lays, 8 life rafts round the north half and the extra life to the port at (90, 54), 12 down the west side and along the south to the one at (14, -86), 11 along the south-west to the one at (-78, 30), the 30th opening the gate, three ships lost, through it into the whirlpool; its results ("SUCCESSFUL MISSION", 8:54, 31 out of 36, 165000), to frame 17400 |
| `arcade14` | Arcade's fourteenth mission, "Full of Hot Air", from the main menu with the save `arcade13`'s route leaves (the first thirteen played again first): the raft delivered, the four power generators destroyed in turn by set input, circled or stopped beside, each pocket left by its warp, the inner ring sailed anticlockwise with its battleships, three ships lost, the giant zeppelin downed with air rockets, into the whirlpool; its results ("SUCCESSFUL MISSION", 4:07, ships 5, turrets 8), to frame 8000 |
| `arcade15` | Arcade's fifteenth mission, "Nowhere to Run", from the main menu with the save `arcade14`'s route leaves (the first fourteen played again first): its six transports sunk two by two by set input, each pair's way opened by the last (a gate, two warps there and one back, the triggers that open the gates east and south), past the napalm and the destroyers, one ship lost, into the whirlpool; its results ("SUCCESSFUL MISSION", 3:21, ships 9, turrets 1), to frame 7400 |
| `arcade16` | Arcade's sixteenth mission, "Hide and Seek", from the main menu with the save `arcade15`'s route leaves (the first fifteen played again first): rafts delivered to open the gate west and show crates, the warp east, the triggers that open the gates home and north, astern up the flame turrets' channel, the base hunted through its two hidings, three ships lost, into the whirlpool; its results ("SUCCESSFUL MISSION", 5:07, ships 21, turrets 2), to frame 10400 |
| `arcade17` | Arcade's seventeenth mission, "Blackout", from the main menu with the save `arcade16`'s route leaves (the first sixteen played again first): its six radar stations circled until each falls, south of the dock that stops the ship, the west's three opening the line of gates and the east's three the gate to the whirlpool, three ships lost, into the whirlpool; its results ("SUCCESSFUL MISSION", 3:21, ships 2, turrets 6, structures 7), to frame 7400 |
| `arcade18` | Arcade's eighteenth mission, "Playing with Fire", from the main menu with the save `arcade17`'s route leaves (the first seventeen played again first): the second ship taken down the west column without stopping and round the gate its radar holds, the third with the turbo, invincibility and health crates past the destroyer row, round the moving iceberg by the south bank, three ships lost, the prison sunk from the water by the basin's east pocket, the gate Dalthazar it held shut, into the whirlpool; its results ("SUCCESSFUL MISSION", 10:59, ships 5, turrets 17, structures 4), to frame 20600 |
| `arcade19` | Arcade's nineteenth mission, "Bombs Away", from the main menu with the save `arcade18`'s route leaves (the first eighteen played again first): its transports left to the turrets, up the start's column with each turret in turn 8 off the side, the health crates, the north channel along x 51.6, round the top and down the east channel, stopped beside the gate tower until it falls and its Dalthazar opens, stopped by the rocket until it falls and Gate1 opens, one ship lost there, the next through Gate1 to the whirlpool, the course and guns ended short of it; its results ("SUCCESSFUL MISSION", 2:55, ships 7, turrets 12, structures 1), to frame 6400 |
| `arcade20` | Arcade's twentieth mission, "THE MOTHER LODE", from the main menu with the save `arcade19`'s route leaves (the first nineteen played again first): the main area's eleven docks, a stop held 6.5 off dock 103's bow and backed out, which opens the basin's gates; stopped beside each of the five gate towers until it falls and its gate opens; through each gate to its teleporter and the far area beyond: dock 8, shipyard 53 by the invincibility crates, the sub pen, shipyard 22 from 6.5 off its bow and backed onto its return pad, dock 54, three ships lost on the way; the course ended at a place reached before the win; its results ("SUCCESSFUL MISSION", 13:54, ships 67, turrets 53, structures 22), to frame 26300 |
| `arcadeall` | A new officer, then mission select's hidden band across its top double-clicked with Ctrl, Alt and Shift held: the list then shows all twenty missions, "I." to "XX. THE MOTHER LODE", to frame 720 |
| `arcadelost` | A mission lost: a new officer, every mission opened as `arcadeall` does, "IV. Be Mine" picked; the ship stopped at the head of its western channel, not firing, sunk there by the destroyer with each ship that comes back, "FAILED MISSION" by frame 5500, and YES starting the mission again at its objective, three ships and a score of 0, to frame 5900 |
| `network` | Two copies at once over this machine's network: "host" hosts Classic on TCP/IP, "join" joins it by a `localhost` entry on its TCP/IP screen, the host starts a game for two, both place their fleets at random and fire at the other's ships, every shot a hit, to "host wins!", 17 hits to 16; the fleets at the end, the same on both copies; each copy ends 300 frames after a fleet is sunk |

Each run's record holds a checksum of its output, a frame every 100 to
500 and every file in its save folder. The records, in
`tests/engines/surfacethunder/data/gamedata/english-1.0/`, hold only
checksums, counts and summary lines. The fleets the game places at
random come from its clock, so the cells `classic` and `hotseat` fire at
are where this route's clock places them, read from the game's memory
([running.md](systems/running.md#classics-fleets-in-memory)); a change
that moves the clock before the fleets are placed moves them, and those
steps then miss. The same goes for the first mission, whose enemies'
moves come from the date (`time`) as it loads: there the ship's route
no longer meets them. The clock follows the instructions run, the date
follows the clock from noon on 1 June 2000 (UTC), and the threads take
turns by the instructions, so a run repeats exactly on one machine (every step run twice
the same, under other runs' load too); on another system the maths
library's last bit can make a run differ with nothing broken, so keep a
baseline of your own (`RELUVA_GAMEDATA_RECORDS`,
[DEVELOPMENT.md](../../DEVELOPMENT.md)). If a change is meant, run again
with `RELUVA_GAMEDATA_UPDATE=1` and review the records' diff.

`network` is the exception. Its two copies run side by side, each at a
speed of its own, so where their frames meet varies from run to run.
Where one needs the other, it holds its program at a frame until the
other's output shows it is there (`run -hold`): the joiner before its
OK until the host is hosting, the host before starting the game until
the joiner has joined, and the joiner before placing its fleet until
the host has started the game. Its record keeps no frames, only the
players each copy made and how many cells were hit in each fleet at
the end. It
passed beside two other steps and two busy loops, on four cores. It
needs UDP port 47624 free on the machine, and no firewall between the
machine and itself; ctest runs it alone of anything taking that port
(`RESOURCE_LOCK`).

### What the automated checks don't cover

<!-- What only a person playing can check. -->
- The sound and music, by ear: the runs check only the pictures and the
  save files.
- The engine in Reluva's window: the runs are the run command's, without
  a window, its input set by frame.
- Arcade's missions by any other way than the steps' own: each step
  plays one route, and a run that strays from it can go differently.
- Network play between two machines: the `network` step's copies are on
  one, and find each other on it.

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->
1. Start it: the Meyer/Glass logo and the opening movie play, with
   their sound; Escape skips them.
2. The main menu answers the mouse; its music plays.
3. Classic Battleship, Single / Hotseat, OK: the board, and placing the
   ships (the "?" button places them at random, the check button
   starts the battle).
4. A shot at the target grid lands as a hit or a miss, and the computer
   fires back; ships sink.
5. When one fleet is lost, the results; Yes starts a new game at the
   ship-placement board, No goes back to Classic's first menu.
6. Hotseat (player 2 set to Human): both place their ships, then take
   turns, player 2 firing at the lower grid; play to a win.
7. Escape in the battle pauses; Exit To Menu goes back to Classic's
   first menu, Resume Game back to the battle.
8. Exit from the main menu returns to the launcher.
9. With no `DisplaySettings.ini` in the save folder, the game picks
   Direct3D 6 (`Type = 2`): the sea is textured and its water scrolls,
   the ships are lit and textured. With `Type = 1` it draws with its own
   software renderer.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux | `reluva-tool import` from a copy of the CD: the 15 installed files byte for byte as setup installed them, and the `RESOURCE` archives |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run` on the import: the intro movies, Escape skipping them, the main menu, and Classic's menus to the ship-placement board, by clicks at set frames; the frames looked at ([running.md](systems/running.md)) |
| December 2026 | English 1.0 | Linux, a virtual display | The engine started from a target: the intro in the window, Escape skipping it, a click on Classic Battleship opening its menu; not listened to |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run`: Classic against the computer played to its end (lost, the results shown), Yes to a new game's board, No and the pause menu's Exit To Menu each back to Classic's first menu; F6 doing nothing ([running.md](systems/running.md#how-far-it-gets)) |
| December 2026 | English 1.0 | Linux, a virtual display | The engine: Classic's menus to the battle, a shot answered, Escape pausing |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run -fixed-clock`: Hotseat and a game against the computer each played to "Player 1 wins!", player 1 firing at the fleet an earlier run of the same clock showed |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run -fixed-clock` with a new save folder: the game picking Direct3D 6, and a game against the computer in it played to its end ("Player 2 wins!", the results); with `Type = 1`, the software renderer still |
| December 2026 | English 1.0 | Linux, a virtual display | The engine in Direct3D 6: Classic's menus to the battle, a shot answered, Escape pausing |
| December 2026 | English 1.0 | Linux | The game-files test (`ctest -L gamedata`): its seven steps recorded, their last frames looked at (the wins, the results, the second mission's objective), then all run again, three at once, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade2` step: Arcade's second mission played to its results (20 out of 20 life rafts), recorded, its last frame looked at, then run again with `arcade` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade3` step: Arcade's third mission played to its results (the three zeppelins downed), recorded, its last frame looked at, then run again, the same as its record; `arcade` and `arcade2` run again with the run command's `-sail` following 0xbb41e8, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade4` step: Arcade's fourth mission played to its results (the radar station destroyed), recorded, its last frame looked at, then run again with `arcade3` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade5` step: Arcade's fifth mission played to its results (out in time, 9 out of 14 life rafts), recorded, its last frame looked at, then run again with `arcade4` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade6` step: Arcade's sixth mission played to its results (the oil rig torpedoed, no ship lost), recorded, its last frame looked at, then run again with `arcade5` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade7` step: Arcade's seventh mission played to its results (the three carriers sunk), recorded, its last frame looked at, then run again with `arcade6` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade8` step: Arcade's eighth mission played to its results (the shipyard by the exit sunk), recorded, its last frame looked at, then run again with `arcade7` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade9` step: Arcade's ninth mission played to its results (out through the exit), recorded, its last frame looked at, then run again with `arcade8` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade10` step: Arcade's tenth mission played to its results (the four oil rigs torpedoed), recorded, its last frame looked at, then run again with `arcade9` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade11` step: Arcade's eleventh mission played to its results (89 out of 96 life rafts), recorded, its last frame looked at, then run again with `arcade10` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade12` step: Arcade's twelfth mission played to its results (all nine dolphins brought to the port), recorded, its last frame looked at, then run again with `arcade11` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade13` step: Arcade's thirteenth mission played to its results (31 life rafts delivered), recorded, its last frame looked at, then run again with `arcade12` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade14` step: Arcade's fourteenth mission played to its results (the generators and the zeppelin destroyed), recorded, its last frame looked at, then run again with `arcade13` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade15` step: Arcade's fifteenth mission played to its results (all six transports sunk), recorded, its last frame looked at, then run again with `arcade14` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade16` step: Arcade's sixteenth mission played to its results (the cloaking base destroyed), recorded, its last frame looked at, then run again with `arcade15` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade17` step: Arcade's seventeenth mission played to its results (all six radar stations destroyed), recorded, its last frame looked at, then run again with `arcade16` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade18` step: Arcade's eighteenth mission played to its results (the prison destroyed), recorded, its last frame looked at, then run again with `arcade17` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade19` step: Arcade's nineteenth mission played to its results (the gate tower and the rocket destroyed), recorded, its last frame looked at, then run again with `arcade18` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcade20` step: Arcade's twentieth mission played to its results (all its docks, shipyards and sub pen destroyed), recorded, its last frame looked at, then run again with `arcade19` beside it, each the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcadeall` step: mission select's hidden way to open every mission, recorded, its last frame looked at (all twenty listed, none past them), then run again, the same as its record |
| December 2026 | English 1.0 | Linux | The data viewer, by `reluva-tool surfacethunder page`: the pictures, sprites, fonts, text, sounds, music, movies, models, maps and scripts pages drawn and looked at, the movies stepped through frames, ships, aircraft, buildings and the sky among the models; the game-files test's `readers` step recorded and run again, the same as its record |
| December 2026 | English 1.0 | Linux | The game-files test's `arcadelost` step: the fourth mission opened for a new officer and lost, "FAILED MISSION", YES starting it again, recorded, its last frames looked at, then run again, the same as its record; NO, in a run of its own, back to mission select |
| December 2026 | English 1.0 | Linux | The `classic`, `software` and `arcade` steps run with the run command's `-lookups`, each the same as its record: what files the game asks its archives for |
| December 2026 | English 1.0 | Linux | The fourth mission played from the save before it, with the steering held as the whirlpool takes the ship, stopped 3 billion instructions on with `-limit-from`: the game in its wait for every action to be let go (0x41b90d), drawing nothing |
| December 2026 | English 1.0 | Linux | The fourth mission's ship sunk and come back, Up pressed after the comeback with Left held, and Up held across it: the throttle rose at once both times |
| December 2026 | English 1.0 | Linux | The processor's speed the game finds (0xb377a4, read with `-dump`), with `-fixed-clock` and without: 1000 MHz both times, so it plays `IntroHD.bik` |
| December 2026 | English 1.0 | Linux | The game-files test's `readers` step recorded again once the models' face normals were read from +0x18 and the grids' tiles split into kind, turn and mirror: only the 422 models and 32 grids changed; the models page drawn and looked at |
