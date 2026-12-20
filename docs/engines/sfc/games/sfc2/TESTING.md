# Star Trek: Starfleet Command II: testing

## Automated checks

### Unit tests

`tests/engines/sfc/unit/`, a file per topic, each a suite
`sfc.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `sfc.unit.detection` | The engine is registered; an empty folder isn't a game; the game's files with other contents are an unknown release, whatever their names' case |
| `sfc.unit.battle` | A battle laid out in memory as the game keeps it: the player, a neutral and an enemy read with their sides, targets, range, health, speed and phasers' charge; the pilot's first inputs (red alert, speed, the nearest enemy, the helm's follow, the shield facing it, a shot); no shot at an enemy astern; photons fired once a tube is armed, not before; a capture's tractor beam engaged within range 3, not before; a tow turned by ROTATE toward the map's nearest side; no battle, no input |
| `sfc.unit.formats` | sprites.q3's images (16- and 8-bit, each kind of run, a name from the objects) and a run past a row's end; a .bft font, measured and drawn; a .mod model, and a triangle with a material that isn't there; a tab table with quotes and comments; a ship list read as the game reads it (a heading ending in a space never matched, names in any case, shields halved to two facings, a mount from its three cells, rows left out for an unknown race or class type, no End heading failing); a string table with continuation lines and a heading; the objects' records found, and each kind's fields read (a group, a button with its label, a text field, a scroll bar, a record a byte too long left bare), and a script's handler decoded by its event (an unknown code and a cut-off string failing); a settings file (comments, quotes, sections by path, a quote not closed, errors); a campaign map built in the test, and one cut short |

### The basic engine test

`sfc.engine` (`tests/engines/sfc/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`): it isn't taken for
the game, starting the game without `StarFleet2.exe` says so, and a
registry value the program writes is kept in its save folder's
`registry.txt` and read back, and two CDs laid out as the game's
(InstallShield 5, the setup's groups) are imported: nothing planned from
the first alone, all of it once the second is added, the result
recognised. `common.unit.installshield 5` checks version 5's cabinets
themselves.

### The game-files test

With your own copy: `RELUVA_SFC2=<the game's folder> ctest -L gamedata
-R sfc`, and `RELUVA_SFC2_CDS=<a folder holding the two CDs, each in a
folder of its own>` for the import step.
`tests/engines/sfc/gamedata.cmake` runs `reluva-tool` on the game, a
step each:

| Step | What it checks |
|---|---|
| `sfc.gamedata.release` | What the game is (`detect`) |
| `sfc.gamedata.files` | Every file by name, size and MD5, as one checksum |
| `sfc.gamedata.formats` | Every picture in `sprites.q3` decoded and every one of its objects read to its end, every font, model, sound, settings file and campaign map read, and `shiplist.txt` read as the game reads it (`sfc sprites`, `fonts`, `models`, `sounds`, `settings`, `maps`, `ships`) |
| `sfc.gamedata.intro` | The opening movie decoded out of `SFC2Intro.exe`, and its 1000th frame |
| `sfc.gamedata.host` | `StarFleet2.exe` run on a fixed clock to its CD key dialog, a made-up key typed and refused: the frames shown, where it stopped, and the dialog before and after (no key is needed or kept) |
| `sfc.gamedata.import` | The game imported from its two CDs, each file compared with the install's |

The records, in `tests/engines/sfc/data/gamedata/<release>/`, hold only
counts and checksums; a step passes when its record is the same.
Records so far: `english-1.0`, an install by the CDs' own setup (3,357
files), its import the same file for file (3,356, all but setup's
`sfc2.isu`), made on Linux. The whole test takes about two minutes.

### Reading every retail file

With your own copy, these read every file of a kind and say what fails:

- `reluva-tool sfc sprites <game folder> -q`
- `reluva-tool sfc fonts <game folder>`
- `reluva-tool sfc models <game folder>`
- `reluva-tool sfc sounds <game folder>`
- `reluva-tool sfc ships <game folder>`
- `reluva-tool sfc table <file>`, for each table

### What the automated checks don't cover

Whether the data viewer shows the pictures, fonts and models as the game
does: by putting it beside the running game.

## A playthrough by hand

Each item says what to do and what should happen. How each was played
headless, and what was seen, is in
[systems/hosting.md](systems/hosting.md) (and the patch's in
[systems/patching.md](systems/patching.md)); when, in [Last
checked](#last-checked). When something differs from the original,
note the release, the screen or mission, and what each does.

### Getting the game in

1. *Import Game...* with the first CD, *Add other disc...* with the
   second: English retail 1.0, 3,356 files.
2. The same with *Add patch...* and `sfc2patch20022036.exe`: 2.0.3.6.
3. *Add Game...* with an install made on Windows: recognised as its
   release.

### Starting

1. Start it: the opening movie, which a key or click skips, then
   "Loading..." and the title screen with its CD key dialog. A wrong key
   gets "ERROR! ... incorrect"; the copy's own key (typed with Shift for
   capitals, and `-`) closes the dialog, the music starts and the main
   menu shows. Started again, it asks for no key.
2. Ctrl+F5 or closing the window asks before stopping it; Return to
   launcher.

### The main menu's screens

1. Film Room: after a mission, its recordings (`Auto1.rec`...); PLAY
   replays one to its end.
2. Credits roll and return; Hot Keys lists the keys by group; the Vessel
   Library shows each empire's ships.

### Single player

1. **Tutorials:** the six courses, each passed by following its orders
   (Command 190 and 290, Science 310, Weapons 380, Weapons Advanced
   480, Command 590): "You have passed course..." on the debriefing.
2. **Skirmish:** PLAY GAME's "Hostile Skirmish", or an Advanced Custom
   Skirmish against one frigate; S to speed up, R red alert, the
   backquote or Y to target an enemy, the keypad's * to follow it, Z to
   fire: "You are the winner!"
3. **Campaign:** NEW GAME, Federation vs ISC at CAPTAIN; the
   introduction, then the Dynaverse map. A hex clicked moves the ship;
   MISSIONS lists what's offered; ACCEPT, READY, the mission, its
   debriefing and DONE. The campaign played so far:

   | # | Mission | Outcome | Prestige after |
   |---|---|---|---|
   | 1 | Convoy Escort | Astounding Victory | 350 |
   | 2 | Convoy Escort | Astounding Victory | 650 |
   | 3 | Convoy Escort | Astounding Victory | 950 |
   | 4 | Peace In Our Times (`Uni_1Peace`, the first story mission, offered from 800) | Defeat: the diplomat beamed down, the ship lost after | 1,025 |
   | 5 | Convoy Escort | Astounding Victory | 1,325 |
   | 6 | Promises to Keep (`Uni_2Promises`) | Devastating Defeat: the ship lost in the minefield (won later the peaceful way, the pilot escorting in a battleship) | 1,250 |
   | 7 | Nor Iron Bars A Cage (`Uni_3IronCage`) | Devastating Defeat (won later by the pilot towing the prison freighter out, with the battleship alone or a fleet) | 1,175 |
   | 8 | Convoy Escort | Draw | 1,325 |
   | 9 | Convoy Escort | Victory | 1,550 |
   | 10 | A Thief In The Night (`Uni_X4M1AThief`), with the prestige raised to 30,000 and three battleships bought | Victory: three ISC transports boarded, their guard and platforms destroyed | 8,606 |
   | 11 | Cuckoo's Egg (`Uni_X4M2ACuckoo`), the wingmen traded in, the battleship alone | Victory: the intrusion team beamed to the ISC freighter and back unseen, the system left | 15,526 |
   | 12 | All Doors Must Open (`Uni_X4M3ADoors`) | Defeat: the system left, the ISC cruiser never come to the planet (won later from Operation Tyr's save) | 15,526 |
   | 13 | The Grim Resolve (`Uni_4Resolve`) | Astounding Victory: the freighter's destruct and the pilot took the shipyards; the base found with the deep scanners, the infiltration team beamed down and the data banks raided | 15,826 |
   | 14 | Smuggler's Blues (`Uni_X1M1ASmuggler`) | Astounding Victory: the freighters deep-scanned, the drug smuggler boarded and taken, the artifacts smuggler destroyed | 16,126 |
   | 15 | Trial Run (`Uni_X1M2Trial`) | Astounding Victory: the prison transport escorted to the penal colony, an Orion driven off | 16,426 |
   | 16 | Poison (`Uni_X1M3Poison`) | Astounding Victory: the drug factory destroyed, the asteroids passed to the south | 16,726 |
   | 17 | J'Accuse (`Uni_5Accuse`) | Astounding Victory: the jamming platforms destroyed, Organia reached and hailed, the alliance kept | 17,876 |
   | 18 | Diplomatic Immunity (`Uni_6Immunity`) | Astounding Victory: the starbase's shields dropped by hail, the rescue team and engineers beamed over and back, the autodestruct sent, the system left | 18,476 |
   | 19 | Orion Moon (`Uni_X5M1AMoon`) | Astounding Victory: Prigger and the weapons platforms destroyed, the base orbited, the ship it launched destroyed with overloaded photons and the base hit at once | 18,776 |
   | 20 | The Pyre (`Uni_X5M1FPyre`) | Astounding Victory: the planet followed and orbited, scanned from range 4.7, the detonation device beamed into the weapons dump | 19,076 |
   | 21 | For Enyl's Sake (`Uni_X5M2Sake`) | Astounding Victory: the Orion flagship followed and scanned, hailed, and its sick let through | 19,376 |
   | 22 | Battle At The Grave Of Thoughts (`Uni_7BattleGrave`) | Astounding Victory: marines loaded at the transponder, the ISC fleet left to requested Gorn cruisers, the three camps boarded, and a transport called to each | 19,976 |
   | 23 | Dropping The Hammer (`Uni_8Hammer`) | Astounding Victory: the ISC cruisers left to the two allies, the last destroyed by the pilot, and the planet's bases bombed from range 23, out of its guns' reach | 20,276 |
   | 24 | Operation Tyr (`Uni_9A1Tyr`) | Won ("The ISC base has been destroyed"): the battleship stopped, METRO and Eternal Peace destroyed beside two Gorn allies, then the starbase bombarded from range 35 | 20,576 |
   | 25 | The War Criminals (`Uni_10Criminals`) | Won ("Congratulations on your success in Organia"): the battleship sent round the fight by the south at once, Organia hailed with the neutrino pulse from range 13 once the freighter was there; then the campaign's closing picture | 20,876 |
   | 26 | Where You're Not Welcome (`Uni_9C1Welcome`), from Dropping The Hammer lost | Not won: the battleship, at health 0.39, alone against the starbase, two DefSats, two dreadnoughts and two battleships; destroyed held at its start and when sent round by the south. Tried again from All Doors Must Open's save with an F-BB bought: LOWER SHIELDS on the starbase's comms worked, but it reached only 0.99. With three ships (F-SCS, F-BB, F-DNG) fought away from the base: one dreadnought destroyed, the F-SCS lost. With two F-BBs and an F-DNG, the player's ship made a battleship by changing the save: one dreadnought destroyed fighting away from the base and again sent at the base, the fleet lost both times | 19,901 before, 75 lost |
   | 27 | Insurrection (`Uni_X1M1FInsurrection`), from Smuggler's Blues lost after The Grim Resolve | Astounding Victory: the troop transport held with the tractor beam and towed to the station past the rebels; the flagship left alone | 75 lost on Smuggler's Blues, 300 gained |
   | 28 | Temple In The Sky (`Uni_X3M1ATemple`), from Promises to Keep lost in the battleship (a roll of 1 to 5 names it) | Astounding Victory: Dr. Sevrin made to surrender and boarded before the ISC came near, the ISC cruiser and destroyer destroyed with overloaded photons, the pulsar hailed from within range 5 | 12,372 before, 300 gained |
   | 29 | All Doors Must Open (`Uni_X4M3ADoors`), named in a copy of Operation Tyr's save | Victory: the planet reached and the ship stopped by hand, put in orbit till it passed within 20 of the cruiser, hailed, and the offer rejected; the ship lost to the seven cruisers after. Accepting was a Devastating Defeat | 20,801 |

   A ship lost, the next mission starts in a new frigate. The story
   missions came in their order whatever the outcome; winning them needs
   their own orders followed (Peace In Our Times: target the planet
   with T, beam the diplomat down from the transporters (N) at range
   5, turn about at once (the keypad's +) and speed away from the
   blast that follows; then fight the ISC ships that come). Replayed
   from the save before it, with the prestige raised to 20,000 to buy
   an F-NCL and an F-CAR, Peace In Our Times was won ("Victory", 4:41,
   225 prestige, no ship lost); an F-DD+ alone lived through the blast
   and lost the fight
   ([hosting.md](systems/hosting.md#its-missions)).
4. **Saving and loading:** the auto-save after each mission, listed by
   the Campaign Selector and loaded with LOAD GAME, the campaign going on
   from it; SAVED GAMES on the map, a save by name made and deleted.
5. **The map's other screens:** SHIPYARD at a base (a ship bought),
   SUPPLY and MEDALS.
6. **What's left, by what it would test:** every mission above was
   played as the Federation, so no other empire's weapons or systems
   have been in the player's hands. Twelve campaigns share the 104
   scripts; the Uni_ story missions the Federation won are the same
   scripts for the other ISC-war empires, each with its own briefing
   (`reluva-tool sfc missions` lists them). Rather than play them all,
   these are chosen for what nothing so far has tested, in this order:

   | Campaign (first mission) | Missions to play | What they'd test |
   |---|---|---|
   | Hydran vs Mirak (`Uni_1Desecration`) | Dilithium Dance, Tug of War, Massacre, The Battle of Claw's Edge | Fighters launched and recovered, hellbores; Mirak drones against the player; a pulsing anomaly, a freighter towed, a station held beside allies, a planet taken with a strike force |
   | Klingon vs the ISC (`Uni_1Peace`) | Interceptor, Reclamation, Bleeding the Apes (the X2 chain, not offered to the Federation) | Disruptors; a black hole and couriers stopped, a station boarded to take a commander back, an escort cut off |
   | ISC War of Pacification (`ISC_1Peace`) | The Firm Hand Of Diplomacy, Homeworld Bound I to III, Bomber Men, Foxtrot | PPDs; the ISC's own story: a diplomat taken to an enemy capital, a freighter's stops at two hidden bases, defectors stopped |
   | Mirak Campaign (`Mir_1Desecration`) | Desecration, Dilithium Dance, Tug of War, Playtime, What's So Funny I and II, The Wheel of Pain, The Gates of Hell, Massacre, The Battle of Claw's Edge, In Search of..., White Wedding | Drones in the player's hands, and the defence against them |
   | Romulan vs the ISC (`Uni_1Peace`) | Peace In Our Times, Dropping The Hammer | The cloak and plasma torpedoes, in two missions already won another way |
   | Any campaign, on the map | Base Assault, Shipyard Assault, Planetary Assault, Homeworld Assault, Ambush the Enemy!, Data Recovery, Deep Space Encounter, Starbase Construction | The generic missions not yet played: bases and planets attacked, an ambush both ways, data held, a starbase built |

   Lyran ESGs and Gorn plasma are left to skirmishes: each campaign
   they're in is one of the above with another empire's ships. A story
   mission is reached by naming it in the save
   ([sds.md](formats/sds.md#changing-it)), as long as the player's
   empire is one its first side takes; a generic one by moving to a hex
   that holds what its *where* line asks
   ([scr.md](formats/scr.md#where-it-may-be-played)).

   Hydran vs Mirak so far ([hosting.md](systems/hosting.md#its-missions)):

   | Mission | Outcome |
   |---|---|
   | Desecration (`Uni_1Desecration`), offered first though Dance was named | Defeat: the Mirak, neutral at first, turned on the frigate at Asteroid 4 and destroyed its two wingmen with it |
   | Desecration again, the H-FSML HMS Ascendent alone | Won: the four asteroids scanned from 8.5 (the script wants range 7), Asteroid 3 last, which held the object; the phaser cut it free and the Alien Artifact was beamed aboard: "Astounding Victory!" at 16:19, 300 prestige. The Mirak never turned |
   | Dilithium Dance (`Uni_2Dance`), the first move after | Not won: the cargo scanned, the dilithium beamed aboard and over to Ally Ship #3, which repaired and moved off; the anomaly's pulse at 2:24 destroyed every ship |
   | Dilithium Dance again, HMS Hurtle alone, the game at its own speed | Not won: the pulse came 28,770 frames in (16:15), not at 2:18; two boxes beamed aboard and Ally Ships #3 and #2 supplied; #3 warped out at the map's east edge ("warped safely out", watched in the script), #2 didn't before the pulse, and the pulse took HMS Hurtle, the last of the player's side, which alone loses it: "Your forces were destroyed" at 16:28 |
   | Dilithium Dance a third time, the boxes taken first | Not won: all three allies supplied (#2 by ENERGIZE as the Hurtle passed at speed 17), #3 and #2 warped out, but the pulse took HMS Hurtle: "Your forces were destroyed" at 16:28. The Hurtle has to leave the map after two escapes and before the pulse, and couldn't reach the edge in that window |
   | Dilithium Dance from the start, the legs run tighter | Won: the boxes aboard by 24,200, #2 and #1 supplied as the Hurtle passed them, all three allies warped out, and the Hurtle, escorting the last, left by the north edge: "Astounding Victory!" at 14:43, 300 prestige. Leaving with the second-last gave "Victory!", two saved |
   | Tug of War (`Uni_3Tug`), named in a save with 1,000, the first move | Won with a bought H-MNV battleship: the four guards destroyed first, then the freighter towed out, "Victory!" at 4:23, 225 prestige; not scanned, no logs |
   | Massacre (`Uni_8Massacre`), the same way | Not won: the Mirak reach the Science Station about 600 frames in and destroy it about 600 frames later, "Devastating Defeat" at 0:47 to 1:09, with the heavy cruiser or the battleship, the pilot fighting or held off; the script wins only if all three Mirak go first, and the battleship sent at them in three orders destroyed one at most |
   | Massacre again, the H-FSML HMS Ascendent alone | Won: the smallest fleet drew only Foil and the slow Cargo IV, and the station's fighters destroyed both: "The Mirak forces have been stopped", "Astounding Victory!" at 5:05, 300 prestige |
   | The Battle of Claw's Edge (`Uni_9Edge`), the same way | Not won: beside five allies, ten Mirak wore the battleship from 0.99 to 0.08 in about 1,000 frames, the battle over at frame 19,890. The script wants both Mirak groups destroyed; the relay's REINFORCEMENTS (communications, then HAIL), clicked by the pilot (`-hail '#1043'`) with the relay targeted at range 43, reached the script with no ship as sender, as the game's panel always sends it, so no second task force came |
   | The Battle of Claw's Edge again, an H-MNV alone, held back to frame 30,000 | Won: the five allies met the Mirak first and the battleship fought those that turned for it; "Astounding Victory!" at 17:41, 300 prestige, none of ours lost, the battleship at 0.04. The H-FSML alone drew the same ten, and two came back for it |
   | Playtime (`Uni_4Playtime`), the same way | Won: the survey team beamed to the class M planet from 10 out (the pilot's hail with `-reach 10.5`), "Victory!" at 14:00, 225 prestige; the asteroids not looked at. From `-reach 3` the ships flew into the planet |
   | What's So Funny, Part I (`Uni_5AFunny1`), the same way | Not won: the three Mirak destroyed the battleship and frigate, barely touched; circling the Base Station, the fleet out of range, the base fell (Devastating Defeat, 5:39) |
   | What's So Funny, Part I again, the H-FSML alone | Won: the base's defences destroyed the small escort, the planet hailed from 19.5 and held, and the ambassador beamed up; "Astounding Victory!" at 9:14, 300 prestige |
   | What's So Funny, Part II (`Uni_5BFunny2`), the same way | Won: the Lyran planet hailed from 15 of its middle and the ambassador beamed down; Astounding Victory at 13:49, 300 prestige |
   | The Wheel of Pain (`Uni_6Wheel`), the same way | Not won: freighter, Mirak and planet hailed, the Mirak made allies, the planet's lifeforms found; marines sent one at a time, 19 against 0 down to 16, and the battle ran to frame 99,891 without ending |
   | The Wheel of Pain again, HMS Zenith and HMS Dependable | Won: the freighter hailed for its recording, then Bloodsport, whose YES made the Mirak allies; the Cult Ships destroyed by them; the planet reached by the helm's follow, fired on, then one send of marines: "Astounding Victory!" at 21:40, 300 prestige |
   | The Gates of Hell (`Uni_7Gates`), the same way | Not won: the planet scanned, the landing party beamed down and back ("embrace peace at all costs"); WE SURRENDER to the Mirak from 50 out went unanswered, and HMS Zenith was later destroyed (Defeat, 28:41, -75) |
   | The Gates of Hell again, HMS Hurtle alone | Won: Lu-Ese (1031 with the smaller fleet) hailed from 19.5 and held, the landing party down and back, then Horn Trophy's comms opened by the pilot's hail and WE SURRENDER clicked from about 30 out: the warp field, "Astounding Victory!" at 5:49, 300 prestige |
   | In Search of... (`Uni_10Search`), the same way | Won: the Paladin of Thought destroyed, Planet #1 (the U-Ianna homeworld) scanned from 19.5 of its middle and the survey team beamed down; Astounding Victory at 19:09, 300 prestige |
   | White Wedding (`Uni_11Wedding`), the same way | Not won: the Admiral's flagship boarded and taken; fighting on ended in Devastating Defeat at 11:48; held off and flown to the planetoid, the one item beamed down drew no answer to frame 78,244 |
   | White Wedding again, an H-MNV alone, as the Mirak's was won | Not won: the flagship taken at 32,790 and "the Mirak Admiral has been transported aboard"; the Admiral (the BEAM OUT figure) beamed to the planetoid from 19.5 of its middle, but the game sent the script no message for it, and nothing followed: Zenith's marines, sent earlier, had used its one-shot transport notice |
   | White Wedding a third time, Zenith held so it beamed nothing before the Admiral | Won: the allies took the flagship; Zenith stopped 20.5 from the planetoid's middle and beamed the Admiral down: "Astounding Victory!" at 14:25, 300 prestige, no losses |
   | Desecration as the Mirak (`Mir_1Desecration`), the Mirak Campaign's save with the Z-BB Talon bought | Not won: one Lyran L-INT destroyed Talon at 6:32, kept at 0.98 health; the disruptors showed 0-0 throughout. Surveyed, they arm (2 a shot) but drained at the pilot's full speed; with the pilot holding a quarter speed while one is short they fired, and Talon still lost near frame 34,000. Overloaded (`AllWeaponsOverload` bound to 9) and held to range 9: lost near 35,700, the L-INT worn to 0.62. Turning faster at close range or by the helm's 180 degree turn: lost each time, the L-INT at 0.62 to 0.92 |
   | Desecration as the Mirak (`Mir_1Desecration`) with the Z-NCA Skin Cape bought too | Won: "Victory!" at 10:10, 225 prestige. The player began in the cruiser (the fleet is listed smallest first) against two Lyrans; it was lost and the game moved the player to Talon, which the pilot flew to destroy both. The Coffins were lost |
   | Massacre as the Mirak (`Mir_8Massacre`), after Desecration's win, with the heavy cruiser Skin of Sea bought | Not won in six runs: Talon lost each time (near frames 26,400 to 31,500), the Lyran station at 0.90 to 0.97. Attacking the nearest enemy, the station, or boarding the station (one party of marines, the station kept); waiting for the Lyrans and fighting them first, overloaded or not |
   | Massacre as the Mirak with only the Z-DN bought | The Z-DN was paid for but not in the fleet; Talon alone against one Lyran, Jungle King: "Devastating Defeat" at 6:27, −75 prestige, twice |
   | Massacre as the Mirak with a Z-FF bought, to be lost, then a Z-BB | The first ship bought from that save is lost, whatever its class; the Z-BB Blood Urn joined Talon. Both lost, Red Claw Sword left at 0.95. Held off from range 15 and from 10 (`-standoff`): lost at 7:58 and 9:32, the Lyrans at 0.95 to 0.98 |
   | The same, the transport attacked, then the station boarded | The transport stopped near frame 32,400 once the pilot followed it with the helm (steered by clicks, Talon circled it): "Defeat" at 8:43, the station still Lyran. Talon lost before reaching the station; boarded first, the station kept its marines out and the transport escaped |
   | The same, the station boarded first, Talon and Blood Urn | Captured once the pilot held off between sends (frame 32,158), the station the player's; the transport escaped, "Devastating Defeat" at 9:34, −75. Without holding off, the capture went to Talon, already lost, and the station stayed Lyran. Blood Urn alone: lost at 4:33 |
   | Massacre as the Mirak with one smaller ship (a Z-CC or a Z-FF, Talon traded in) | Not won: the escort grew with the ship (an L-BCPP against the Z-CC, a light cruiser against the Z-FF); the Z-CC lost near frame 28,000 closing, held still or held off |
   | Massacre as the Mirak, Talon alone, as a recording of the mission showed (the transport boarded) | Not won: held off, Talon lasted but the transport left at 9:37, "Devastating Defeat"; boarded with its shield down (`-unshield 3`), the transport was gone by 32,514 and the battle went on, but the station stayed Lyran: "Defeat" at 12:46 and 12:28, 0 prestige |
   | Massacre as the Mirak, Talon (72 marines) and a second Z-BB, Blood Urn, bought before the mission | Won: "Astounding Victory!" at 9:59, 300 prestige. The transport boarded and gone by frame 30,412; Talon lost, Blood Urn's marines took the station by 36,852 |
   | The Battle of Claw's Edge as the Mirak (`Mir_9Edge`), Talon and Blood Urn | Won: "Astounding Victory!" at 7:23, 300 prestige, beside five allied Mirak ships; four Lyrans and two invasion ships destroyed, Talon untouched |
   | Dilithium Dance as the Mirak (`Mir_2Dance`), named in the save after Claw's Edge, Talon and Blood Urn | Won: three dilithium boxes scanned and beamed aboard, each ally supplied with the second BEAM OUT icon and leaving; the pulse near frame 48,570 caught Talon and the last ally: "Victory!" at 17:35, 225 prestige, two of the cruisers saved |
   | Tug of War as the Mirak (`Mir_3Tug`), the same way | Won: the Tiburon Freighter taken in tow first, with the Mirak's tractor panel (`-mirak`), and towed east off the map: "Victory!" at 8:19, 225 prestige, none lost. With the guards fought first, the tow circled and Talon left without it (Devastating Defeat, 23:32) |
   | Playtime as the Mirak (`Mir_4Playtime`), the same way | Won: the planet hailed from 10.5, the ship stopped, the survey team beamed down: "Victory!" at 14:50, 225 prestige, none lost |
   | What's So Funny, Part I as the Mirak (`Mir_5AFunny1`), the same way | Won: both Lyrans destroyed by the pilot, the planet hailed from 19.5 and the ambassador beamed aboard with BEAM IN (160, 435): "Astounding Victory!" at 12:54, 300 prestige |
   | What's So Funny, Part II as the Mirak (`Mir_5BFunny2`), the same way | Won: the ambassador beamed to the third delegation's planet from 15: "Astounding Victory!" at 17:06, 300 prestige |
   | The Wheel of Pain as the Mirak (`Mir_6Wheel`), with a third Z-BB, Hunt King, bought | Won: the Klingon hailed and answered YES, so the three Klingons were allies; held still while the freighter reached the planet and the allies destroyed the Cult Ships; the planet scanned from 19.3 and taken by five sends of marines: "Astounding Victory!" at 20:47, 300 prestige. With two ships, no YES was offered and the freighter or Talon was lost |
   | The Gates of Hell as the Mirak (`Mir_7Gates`), the same way | Won: Talon stopped at 18.9 from Lu-Ese with A pressed 35 times, the landing party beamed down and back ("embrace peace at all costs"), and WE SURRENDER to IKV Invincible from about 22 out: "Surrender? I...", the warp field, "Astounding Victory!" at 8:35, 300 prestige |
   | In Search of... as the Mirak (`Mir_10Search`), Talon and Blood Urn | Won: the Paladin of Thought destroyed and the survey team beamed to the U-Ianna Homeworld from range 1.93: "Astounding Victory!" at 17:35, 300 prestige, none lost. The Mirak's Transporter panel has its own layout: the team is the second BEAM OUT icon (37, 435), ENERGIZE the blade at (60, 395) |
   | White Wedding as the Mirak (`Mir_11Wedding`), Talon and Blood Urn | Won: the Lyran Admiral's Flagship boarded and taken, the Admiral beamed to the planetoid (the second BEAM OUT icon), and the script's three timers ran: "Astounding Victory!" at 24:35, 300 prestige. A first boarding (`-unshield 6`) stopped the game at 0x4220f5: an allied ship's transporter held the ID of an object already gone, and the game's check doesn't test the lookup for null; with `-unshield 8` it didn't happen |

   The X2 chain, played in Gorn vs the ISC since its missions take Gorn
   or Mirak players, not Klingons:

   | Mission | Outcome |
   |---|---|
   | Interceptor (`Uni_X2M1Interceptor`), named in the save at the start | Won with a bought G-CA+: the pilot unshielded and boarded the courier, the plans taken and the courier into the black hole, 2:36, 300 prestige; Reclamation offered next |
   | Reclamation (`Uni_X2M2Reclamation`), the first move after | Not won: the relay scanned, a science team beamed to it, the access code sent to the base; the commander comes only with the base captured (its hold has no 0x12 cargo, and no beam passes its shield), and the light cruiser fired on it was destroyed within 500 frames; flown straight in, the same |
   | Reclamation again, a G-BB bought, the light cruiser traded in | Won, Astounding Victory at 6:33, 300 prestige: the quiet way to the base (relay scanned, science team, access code), then red alert and every 60 frames a volley and ALL MARINES on CAPTURE; the base taken by 26,400 and Selot Rex brought back. The pilot's `-unshield 6 -board` the same way lost the battleship (Devastating Defeat, 6:26) |
   | Bleeding the Apes (`Uni_X2M3Apes`), named in a copy of that save | Lost seven ways: the light cruiser, a bought G-CA+ and the G-CA+ sent at the Invasion Ship were each destroyed; the G-CA+ again, leading a bought G-BB battleship; then the G-BB leading alone, fighting, bombarding and sent at the Invasion Ship, lost by 2:55 each time |
   | Bleeding the Apes again, a G-BB, a G-DN and a second G-BB bought | Won, Victory at 3:31, 225 prestige: the pilot's `-attack` at the Invasion Ships beside the wingmen destroyed both by 20,500; then the system left by hand (a high-energy turn and S) before the escort wore the fleet down. With the G-BB alone the invasion ships reached the planet at 1:45 and it was lost |

   The ISC War of Pacification, begun with New Campaign:

   | Mission | Outcome |
   |---|---|
   | The Firm Hand Of Diplomacy (`ISC_8Diplomacy`), named in the save with 1,000, offered on a move west | Not won: the attackers destroyed with two I-CCs, the lead lost; the transport, left alone, leaves the map ("We lost the quad"). Followed, it stays; told to DROP SHIELDS ("Of course, Lieutenant"), its diplomats didn't beam across, and the script's transporter-range line never came |
   | The Firm Hand Of Diplomacy again, with three ships | Not won: the three attackers destroyed by 20,500 with no loss, a deep scan found the hidden base under the planet, shielded against weapons; the diplomats never came across, and the Joinder was lost near the planet |
   | The Firm Hand Of Diplomacy, the transfer traced | Won, Astounding Victory at 4:05, 300 prestige: Salic stopped beside the transport, DROP SHIELDS clicked just before the figure under BEAM IN and ENERGIZE; the diplomats beamed across in one transport |
   | Homeworld Bound, Part I (`ISC_9B1Homeworld`), named in a copy of that save | Won: the Romulan homeworld hailed from transporter range with the pilot's `-hail` and `-reach`, the diplomat beamed down before the ISC's troop transports landed; 2:13, 300 prestige |
   | Homeworld Bound, Part II (`ISC_9B2Homeworld`), named in another copy | Not won: two I-CCs lost to the starbase; with a third ship the mission script faulted, reading from a null object when an event named an id outside its team lists (a starbase fighter's, the time it was watched) |
   | Homeworld Bound, Part II, the cruisers only | Won at 2:41, 300 prestige: the pilot sent at the three cruisers and never the starbase, the fight stayed far from it and the script didn't fault; two transports reached the planet by themselves |
   | Homeworld Bound, Part III (`ISC_9B4Homeworld`), the same way | Won with three ships (two I-CCs and an I-CV), the pilot fighting while the troop transports landed; 2:44, 300 prestige |
   | Temple In The Sky (`ISC_X3M1BTemple`), the same way | Not won: Sevrin hailed and the secret had, but the Federation beamed a team over at the same time and its two ships fled north off the map (USS Ryan at 0.54); the pulsar hailed from 4.5 with the pilot's hails in turn only moaned; "Mission incomplete" at 6:10, 75 bonus |
   | Temple In The Sky again | Mixed outcome at 4:50, 75 prestige and 75 bonus: Sevrin reached first with S presses, the transport destroyed once the secret came, USS Clark destroyed and USS Ryan gone west; then the pulsar answered ("Primary mission objective accomplished") |
   | Temple In The Sky, USS Ryan tractored | Not won outright: the secret came by 18,165; Ryan held from 19,024 and fought while held fell only to 0.84 and recovered, phasers only; USS Clark left by the north edge at about 20,100; with the transport destroyed first, both left by 19,700 |
   | A Thief In The Night (`ISC_X4M1BThief`), the same way | Won at 2:15 ("The enemy captured no transports"), the pilot fighting both Hydran ships in turn; 300 prestige and 150 bonus, no ships lost |
   | Bomber Men (`ISC_X4M2BBomber`), the same way | Won at 3:35: the freighter ordered to orbit Asteroid A from its comms menu, the Romulans fought, and from frame 18,700, its bomb off, ordered on to Asteroid B ("Mission accomplished"); 300 prestige. Escorted only, it went past and off the map |
   | Foxtrot (`ISC_X4M3BFoxtrot`), the same way | Not won: the traitor Vidkun, 129 off at the start, escaped at about 2:00 both times, chased by clicks (`-attack`) and by the helm's follow (`-hail -reach 8`, at 45 when it went); Defeat at 2:09, 0 prestige |
   | Foxtrot again | Not won: followed with S presses the ship came within 22 at 18,100 but ran past; sent with `-attack` the Joinder was lost by the system's centre; the Salic fought Vidkun from 19,000, which held him to about 19,900, but brought his health only to 0.73 |
   | Foxtrot, the traitor held in the tractor beam | Won, Victory at 4:24, 225 prestige: met head-on round the star and held by the tractor beam from 18,912 (`-capture Vidkun`), then fought from 21,500 with `-attack Vidkun` while still held; destroyed at about 24,700, no losses |
   | Promises to keep (`ISC_2Promises`), the same way | Won (Victory) at 1:40: the freighter destroyed first, the mines taking the cruisers; 225 prestige, the scan not made |
   | Nor Iron Bars A Cage (`ISC_3IronCage`), the same way | Won (Astounding Victory) at 2:46, the Prison Ship escorted to the planet; 300 prestige and 60 bonus. Fighting the cruisers instead, the ship left the system and lost |
   | The Grim Resolve (`ISC_4Resolve`), the same way | Not won: the bomb freighter, counted as the player's, not fired on and gone off in the yards; scanned (I), the yards held but the four Federation ships destroyed the fleet; Devastating Defeat each time |
   | The Grim Resolve again | Won (Victory) at 5:52: the bomb freighter scanned and destroyed, then the fleet circled a spacedock and fought the Federation ships at the yards; one spacedock lost, no ships; 225 prestige |
   | J'Accuse (`ISC_5Accuse`), the same way | Not won: six ships against three; circling Organia the platforms fell (3:50), meeting them the fleet was lost (3:08) |
   | J'Accuse (`ISC_5Accuse`), again | Not won: the agent's orders given from the communications panel (`-move` to the row first), two ships crippled, one sabotaged, two turned; the platforms fell with the fleet held back (2:52) and the fleet was lost fighting (4:17) |
   | J'Accuse (`ISC_5Accuse`), a third time | Not won: after the agent's orders, War Sword destroyed first kept the northern platform to about 24,500, but the southern one fell at 22,000 and the fleet was lost; Devastating Defeat at 4:29, -75 prestige and 25 bonus |
   | J'Accuse (`ISC_5Accuse`), a fourth time | Not won: the southern platform fell by 20,800; met at (60,-160), the fleet destroyed four of the six, but Broadsword and Grochenko together destroyed the three ships by 24,400; Devastating Defeat at 4:29, -75 prestige and 100 bonus |
   | J'Accuse (`ISC_5Accuse`), a fifth time | Not won: the agent's orders chained, shields dropped on Broadsword and Sergei; Sergei destroyed, but both platforms were down by 21,460 (Devastating Defeat at 2:49); two more orders and fights lost by 22,000 |
   | J'Accuse (`ISC_5Accuse`), with I-DNs put in the save | Not won: two I-DNs and an I-CC destroyed three attackers by 22,500 but lost the northern platform about 24,000; with three I-DNs, two were lost by 21,500 (one flew into Organia) and the platform fell by 22,500 |
   | Diplomatic Immunity (`ISC_6Immunity`), the same way | Not won: the Starbase boarded and taken after flying out to it (`-via`), but the reinforcements destroyed the fleet; Defeat at 3:35, the capture not counted. Boarded without `-via`, the pilot never reached it (5:17) |
   | Diplomatic Immunity (`ISC_6Immunity`), again | Won (Astounding Victory) at 3:35: the Starbase boarded, the fleet held by it till the three cruisers came and the pilot fighting only them; 300 prestige and 150 bonus, none of the three ships lost |
   | Battle At The Grave Of Thoughts (`ISC_7BattleGrave`), the same way | Not won: the four ships fought first, five more came and took the fleet; the Transponder, on the map's west edge, destroyed, but the ship went on over the edge ("We have left the system"); Devastating Defeat at 8:21 |
   | Battle At The Grave Of Thoughts (`ISC_7BattleGrave`), again | Won (Victory) at 7:51: parked by the camps to 22,000, then the Transponder destroyed at 24,500 from beside it, stopped short of the edge with A, the fleet taken home with S ahead of the wave and the pilot fighting it by camp 1029; 225 prestige and 200 bonus, two camps standing, none of the player's ships lost |
   | The War Criminals (`ISC_10Criminals`), the same way | Not won: the freighter chased with `-attack`, the escort of eight destroyed two of the three ships and the freighter took no damage; waited for at Organia, it arrived untouched; the Organians ended it at 1:20 to 1:32 ("The enemy were able to get to Organia"), -75 prestige |
   | The War Criminals again | Not won: sent straight, the Joinder flew into Organia; routed round it, the freighter was reached at 33, but the weapons weren't armed before the Organians stepped in at about 1:19; towed, the freighter still arrived |
   | The War Criminals, the freighter tractored | Not won: met past the escorts the Joinder was lost; the Prosecutor held the freighter only at 18,790, 32 from Organia, and the battle ended at 1:32, -75 prestige; from its rear or flank the ship turned too wide to tractor it |
   | The War Criminals with two I-DNs | Not won: a High Energy Turn away from Organia, then Joinder flown to the freighter's flank and lost to the escorts; the I-DN after it, held to 14 to 18 so its phasers charged, brought the freighter to 0.38 before it reached the planet |
   | The War Criminals, slower | Won (6:54, "You successfully kept the enemy from capturing the Organians", 300 prestige, no ship lost): Joinder held to speed 20 from the start, west of Organia, the freighter brought to 0.44 by its PPD and plasmas; from frame 31,910 at speed 8, the freighter tractored and Z pressed every 45 frames, it was destroyed at 32,755 |
   | The War Criminals, the pilot firing while it tows | Won (7:13, the same debriefing, 300 prestige, no ship lost): from the same frame, `-capture` with `-tow-fire` in place of Z pressed by hand; the plasmas fired on the beam's first frames, the freighter gone at 33,379 |

   The campaign didn't reach a battle with fighters, so they were tried
   in a skirmish (Advanced Custom Skirmish, the Hydrans against one
   Mirak): launched from the Shuttlecraft panel (`,`), on ATTACK beside
   the pilot until "You are the winner!", and one sent back with RETURN
   docked again ([hosting.md](systems/hosting.md#its-mouse-and-keys)).
   The pilot doesn't use the shuttle bay itself. Hellbores, in a DG
   against the same Mirak, armed at red alert and fired with Z, hitting
   at range 1.7. The pilot at full speed never let them arm and lost;
   kept to a quarter of its speed while they charge, it won.

### Multiplayer

1. Two copies on a network (or on one machine): Multiplayer, TCP/IP;
   one HOSTs and ANNOUNCEs, the other CONNECTs and JOINs from Select
   Game; chat in the lobby; ships chosen, READY, START: the same mission
   in both, played to "You are the winner!" and "Defeat!".
2. The host leaving mid-game: the other copy takes the session over.
3. IPX: the search runs. Dynaverse II's LOG IN: "Failed to locate the
   directory servers" ([systems/online.md](systems/online.md));
   MPlayer's starts its site and ends the game.

### The 2.0.3.6 patch

1. The patched game to its main menu; its Sulu skirmishes, a skirmish
   at ADMIRAL, a campaign's Scan mission, multiplayer between two
   patched copies; a 1.0 campaign's save loaded.

### Headless

`reluva-tool sfc host <game folder> -save <folder> -fixed-clock` with
`-click`, `-type`, `-key` and `-shot` at frames, as the runs in
[systems/hosting.md](systems/hosting.md) give them: the same input plays
the same way each time. The CD key dialog: `-click 600 395 370 -type
620 <key> -click 700 395 405 -shot 900 out.png`. The campaign above was
played a mission a run, each from the last's auto-save: Single Player
(240,232), Campaign (620,190), the save (150,177), LOAD GAME (262,445),
a hex beside the ship, MISSIONS (53,277), ACCEPT (544,203), READY
(598,501); in the battle the game's speed raised (`]`), red alert, full
speed, and every 60 frames the backquote, the keypad's * and Z; DONE
(653,490) once the debriefing shows.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 7 December 2026 | English retail 1.0 | Linux | The War Criminals won with the battleship alone, headless with `-fixed-clock` and snapshots, from Operation Tyr's save: the first move offered it; flown round the ISC fleet by the south while the allies held it, Organia hailed with the neutrino pulse from range 13: "Congratulations on your success in Organia", 300 prestige, no damage taken; after it the campaign's closing picture (Return or Esc), the stardate stopped |
| 9 December 2026 | English retail 1.0 | Linux | Hydran vs Mirak begun, headless with `-fixed-clock`: its Auto Save written at the start, ships bought, Desecration lost to the Mirak, Dilithium Dance offered next in the same run and played from a snapshot: cargo scanned, beamed aboard and to a cruiser, the anomaly's pulse ending it at 2:24; Hot Keys' pages read for the fighters' keys |
| 9 December 2026 | English retail 1.0 | Linux | Hydran fighters in a skirmish, headless with `-fixed-clock` from a snapshot: an H-LC against one Mirak Z-DF+ at COMMODORE; three fighters launched from the Shuttlecraft panel on ATTACK, the pilot flying the ship; the Mirak destroyed at 5:26, "You are the winner!" (256 damage scored, 1 taken), the same frame on a second run; one fighter sent back with RETURN, seen docking |
| 9 December 2026 | English retail 1.0 | Linux | The pilot with hellbores, headless with `-fixed-clock` from a snapshot: the DG against one Mirak Z-DF+, its one fighter launched; kept to a quarter of its speed while they charged and holding them to range 9, it won at 3:44 ("You are the winner!", 184 damage scored, 214 taken); at a third and a half of its speed it lost |
| 11 December 2026 | English retail 1.0 | Linux | The ISC War of Pacification begun, headless with `-fixed-clock` and snapshots: The Firm Hand Of Diplomacy offered after a move west and fought with two I-CCs; the transport followed with `-escort` and `-hail`, its shields dropped from the comms panel, its diplomats not beamed across by BEAM IN and ENERGIZE; the script's lines found to be played by number; not won |
| 11 December 2026 | English retail 1.0 | Linux | The ISC's story on: Diplomatic Immunity's Starbase boarded and taken but the fleet lost (Defeat); Battle At The Grave Of Thoughts lost three ways |
| 11 December 2026 | English retail 1.0 | Linux | The ISC's story, Promises to keep to J'Accuse, headless with `-fixed-clock` and snapshots: Promises won (the freighter first), Nor Iron Bars A Cage won escorting the Prison Ship; The Grim Resolve and J'Accuse lost three and two ways |
| 11 December 2026 | English retail 1.0 | Linux | Foxtrot as the ISC, headless with `-fixed-clock` and snapshots: the traitor chased with `-attack`, then with the helm's follow; it escaped at about 2:00 both times; not won |
| 13 December 2026 | English retail 1.0 | Linux | Massacre as the Mirak, its station boarded first: how a capture is decided traced with `-watch` (it goes to the first ship to board, and failed for one destroyed); with the pilot holding off between sends the station was captured, but the transport escaped; not won |
| 13 December 2026 | English retail 1.0 | Linux | Massacre as the Mirak again, headless with `-fixed-clock` and snapshots: its script's timers and reinforcements read and watched with `-survey`; the pilot's attack now follows with the helm within T's reach, and Talon stopped the transport, but the station stayed Lyran; not won |
| 14 December 2026 | English retail 1.0 | Linux | The Mirak's story missions from Dilithium Dance to The Gates of Hell, headless with `-fixed-clock` and snapshots: Dance, Tug of War, Playtime, both parts of What's So Funny and The Gates of Hell won; the pilot given the Mirak's tractor panel, a nearer slowing for hails, small objects followed by the helm, and its usual start before a later hail; The Wheel of Pain not won with two ships |
| 14 December 2026 | English retail 1.0 | Linux | The Wheel of Pain as the Mirak with a third battleship bought before the first move, headless with `-fixed-clock` and snapshots: the Klingons made allies with YES, the Cult Ships destroyed, the planet taken by marines; won |
| 14 December 2026 | English retail 1.0 | Linux | Massacre as the Mirak, from a recording of the mission played by hand, headless with `-fixed-clock` and chained snapshots: the transport boarded, not chased (the pilot now waits for a ship to board that hasn't come); won with two battleships, "Astounding Victory!" at 9:59 |
| 14 December 2026 | English retail 1.0 | Linux | The Hydrans' unwon story missions retried from what the Mirak's taught, headless with `-fixed-clock` and snapshots: The Gates of Hell won with a surrender from about 30 out; Massacre won with the smallest ship, whose small escort the station's fighters destroyed, and What's So Funny I the same way; The Wheel of Pain won by firing on the planet before the marines went; Desecration won by scanning the asteroids from closer in and beaming the object aboard; White Wedding not won, the Admiral's beam to the planetoid never reaching the script; The Battle of Claw's Edge won with a battleship held back while the allies engaged; Dilithium Dance not won, two allies supplied and one out before the pulse |
| 17 December 2026 | English retail 1.0 | Linux | White Wedding and Dilithium Dance as the Hydrans, retried from the traced causes, headless with `-fixed-clock` and chained snapshots: White Wedding won with Zenith held so it beamed nothing before the Admiral; Dilithium Dance not won, all three allies supplied and two out, but the pulse taking HMS Hurtle, whose loss alone decides it |
| 20 December 2026 | English retail 1.0 | Linux | The War Criminals as the ISC, headless with `-fixed-clock` and snapshots: Joinder held to speed 20 so its phasers kept charge, then tractoring the freighter at speed 8 with Z pressed by hand; won, 300 prestige; won again with the pilot's new `-tow-fire` firing while it towed |
| 19 December 2026 | English retail 1.0 | Linux | The War Criminals as the ISC with two I-DNs bought, headless with `-fixed-clock` and snapshots: a High Energy Turn from the helm panel, the pilot's new `-speed` cap, tractor and attack; the freighter brought to 0.38; not won |
| 19 December 2026 | English retail 1.0 | Linux | Where You're Not Welcome as the Federation with two F-BBs and an F-DNG, the player's F-SCS made an F-BB by changing the save, headless with `-fixed-clock` and snapshots: the warships fought away from the base, then the base approached directly; one dreadnought destroyed each time; not won |
| 19 December 2026 | English retail 1.0 | Linux | J'Accuse as the ISC with I-DNs put in the shipyard's stock and the player's ship by changing the save, headless with `-fixed-clock` and snapshots: bought, then fought with the agent's orders in five ways; not won |
| 19 December 2026 | English retail 1.0 | Linux | J'Accuse as the ISC, headless with `-fixed-clock` and chained snapshots: the agent's orders chained 300 frames apart, DROP SHIELDS tried on two attackers, three fights from them; not won |
| 19 December 2026 | English retail 1.0 | Linux | Where You're Not Welcome as the Federation with a bought F-BB, headless with `-fixed-clock` and snapshots: the starbase's shield code read from its script and used (LOWER SHIELDS); the starbase not destroyed; with three ships, one ISC dreadnought destroyed away from the base, and a script fault at frame 57,380 when the pilot was released then |
| 19 December 2026 | English retail 1.0 | Linux | All Doors Must Open as the Federation, headless with `-fixed-clock` and chained snapshots: the planet reached by the helm and the ship stopped at range 17.2, orbited round to the ISC cruiser, the script's hail menu read and followed by hand, the offer rejected; won, Victory at 10:45 |
| 19 December 2026 | English retail 1.0 | Linux | Bleeding the Apes as the Gorn with three bought ships, headless with `-fixed-clock` and snapshots: the script's lines and destroyed handler read, the Invasion Ships destroyed by the pilot and wingmen, then the system left; won |
| 19 December 2026 | English retail 1.0 | Linux | Reclamation as the Gorn with a bought G-BB, headless with `-fixed-clock` and snapshots: the access code sent the quiet way, then the Base Station fired on and boarded by hand every 60 frames until taken; won |
| 19 December 2026 | English retail 1.0 | Linux | Temple In The Sky as the ISC, headless with `-fixed-clock` and snapshots: the secret taken first, then USS Ryan held in the tractor beam and fought; USS Clark escaped; not won outright |
| 19 December 2026 | English retail 1.0 | Linux | The War Criminals as the ISC, headless with `-fixed-clock` and snapshots: the freighter tractored from ahead, behind and its flank; held once, too late; not won |
| 19 December 2026 | English retail 1.0 | Linux | Homeworld Bound, Part II as the ISC with three ships, headless with `-fixed-clock` and snapshots: the cruisers fought away from the starbase; the script didn't fault; won |
| 19 December 2026 | English retail 1.0 | Linux | Foxtrot as the ISC, headless with `-fixed-clock` and snapshots: the script's states for the traitor and escorts read from its code; the traitor met head-on, held by the tractor beam and fought while held; won |
| 18 December 2026 | English retail 1.0 | Linux | J'Accuse retried as the ISC, headless with `-fixed-clock` and chained snapshots: the script's win and defeat rules and the agent's orders read from its code; orders given early wore off and later ones weren't offered; the fleet sent through (60,-160) destroyed four of the six attackers and held the northern platform, but was lost to the last two; not won |
| 18 December 2026 | English retail 1.0 | Linux | The Firm Hand Of Diplomacy's transfer traced and the mission won as the ISC, headless with `-fixed-clock` and snapshots: the beam's shield check watched with `-watch`, the transport's shields dropped just before ENERGIZE; won |
| 18 December 2026 | English retail 1.0 | Linux | The Firm Hand Of Diplomacy as the ISC with three ships, headless with `-fixed-clock` and snapshots: the attackers destroyed, the hidden base found by a deep scan, the script's transfer count read from its code; not won |
| 18 December 2026 | English retail 1.0 | Linux | J'Accuse as the ISC again, headless with `-fixed-clock` and snapshots: the agent's four orders, then a platform circled and the attackers fought in three orders; not won |
| 18 December 2026 | English retail 1.0 | Linux | The War Criminals as the ISC, headless with `-fixed-clock` and snapshots: the freighter reached round the planet, attacked and towed; the weapons not armed in time; not won |
| 18 December 2026 | English retail 1.0 | Linux | Temple In The Sky as the ISC, headless with `-fixed-clock` and snapshots: Sevrin reached first, the transport destroyed after the secret, a Federation ship destroyed, the pulsar contacted; a mixed outcome, not won outright |
| 18 December 2026 | English retail 1.0 | Linux | The Grim Resolve as the ISC, headless with `-fixed-clock` and snapshots: the bomb freighter scanned and destroyed, the yards defended from a spacedock's orbit; won |
| 18 December 2026 | English retail 1.0 | Linux | Foxtrot as the ISC, headless with `-fixed-clock` and snapshots: the traitor followed with speed presses, then attacked and boarded; not won |
| 18 December 2026 | English retail 1.0 | Linux | Dilithium Dance as the Hydrans from its start, headless with `-fixed-clock` and chained snapshots, each leg probed first: all three allies supplied by 31,520 and warped out, the Hurtle escorting the last to the map's edge: Astounding Victory |
| 18 December 2026 | English retail 1.0 | Linux | Battle At The Grave Of Thoughts as the ISC, headless with `-fixed-clock` and chained snapshots: the Transponder destroyed after the first four fell by the camps, the fleet stopped short of the map's edge and turned back, the next four fought by the camps: Victory |
| 18 December 2026 | English retail 1.0 | Linux | Diplomatic Immunity as the ISC, headless with `-fixed-clock` and snapshots: the Starbase boarded, the fleet held by it and the three cruisers fought there: Astounding Victory |
| 18 December 2026 | English retail 1.0 | Linux | J'Accuse as the ISC, headless with `-fixed-clock` and snapshots: the agent's four orders found and given with `-move` before each click; not won, both platforms lost |
| 11 December 2026 | English retail 1.0 | Linux | A Thief In The Night and Bomber Men as the ISC, headless with `-fixed-clock` and snapshots: Thief won fighting the two Hydrans in turn; Bomber Men won with the freighter's comms menu, ORBIT ASTEROID A by `-hail` and ORBIT ASTEROID B by the new `-hail-at 18700` |
| 11 December 2026 | English retail 1.0 | Linux | Temple In The Sky as the ISC, headless with `-fixed-clock` and snapshots: Sevrin's transport and then the pulsar hailed with two `-hail`s, the helm following the pulsar once it had followed the transport; the Federation had the secret too and fled, the pulsar only moaned; not won |
| 11 December 2026 | English retail 1.0 | Linux | The War Criminals as the ISC, headless with `-fixed-clock` and snapshots: the freighter chased with `-attack`, then waited for at Organia with `-orbit` and `-attack`; the Alliance's escort destroyed two of the three ships, and the freighter reached Organia undamaged both times; not won |
| 11 December 2026 | English retail 1.0 | Linux | Homeworld Bound, Parts II and III, headless with `-fixed-clock` and snapshots: Part II lost or stopped by its script's fault (traced with `-modules` and `-watch` to an id it couldn't find), and a battle station in the fleet seen to bring Starbase Construction instead; Part III won with three ships, the transports landing during the fight |
| 11 December 2026 | English retail 1.0 | Linux | Homeworld Bound, Part I won, headless with `-fixed-clock` and snapshots: hailed from 47 the Romulans asked for transporter range, and the troop transports' landing failed the mission; with the pilot's new `-reach`, hailed from 21, the shields lowered and the diplomat beamed down, 2:13, 300 prestige |
| 10 December 2026 | English retail 1.0 | Linux | Bleeding the Apes with a bought G-BB battleship, headless with `-fixed-clock`: the shipyard's list reached the G-BB after a trade-in and re-entry; the player flew the fleet's first ship, so the G-CA+ and frigate were traded in; the battleship lost fighting, with `-bombard` and with `-attack`, at 2:19 to 2:55; not won |
| 10 December 2026 | English retail 1.0 | Linux | Reclamation from a snapshot under the base after the access code: the transporters' shield check and the base's cargo read with `-watch` (every beam refused, the base holding only type 2), the ship's shields lowered, marines sent, and a volley at red alert, the light cruiser destroyed; not won |
| 10 December 2026 | English retail 1.0 | Linux | Gorn vs the ISC begun for the X2 chain, headless with `-fixed-clock`: Interceptor won after the pilot's boarding clicks were spaced (given in one frame, the marines went as a hit and run); Reclamation's script read and followed step by step with `-watch` (deep scan, science team to the relay, access code to the base), not won; Bleeding the Apes lost |
| 10 December 2026 | English retail 1.0 | Linux | Massacre's and Claw's Edge's scripts read for their wins (disassembled, the hail handler watched with `-watch`): Massacre's three Mirak attacked in three orders, the station gone near frame 18,000 each time; Claw's Edge's relay reached by the pilot (`-approach '#1043'`, frame 19,127), its REINFORCEMENTS button found, the handler called with no hailed object when the relay wasn't targeted in range; with the pilot's `-hail`, targeted and called, but with no sender, which the game's panel never gives (traced back through its DirectPlay loop with `-watch` and `-writes`); neither won |
| 9 December 2026 | English retail 1.0 | Linux | Hydran hellbores in a skirmish, headless with `-fixed-clock` from a snapshot: a DG chosen on Choose Vessel against one Mirak Z-DF+; the hellbores armed at red alert and fired with Z at range 1.7, hitting the Mirak's shield; the DG lost left still ("Defeat" at 3:00) and twice flown by the pilot at full speed, its hellbores never armed; their reach, 41, read from the program |
| 9 December 2026 | English retail 1.0 | Linux | How a story mission is offered, traced in the matcher with `-watch`: the number written with its name is a chance in 1,000 each move (rand 11,462 drew 462 against 350); written as 1,000, Tug of War, Massacre and Claw's Edge each offered on the first move. Tug of War won with the battleship, the pilot fighting the guards named with `-attack` before its capture; Massacre and Claw's Edge lost |
| 9 December 2026 | English retail 1.0 | Linux | Hydran vs Mirak's later story missions, headless with `-fixed-clock` from snapshots of saves naming them: Tug of War offered on no move tried; Massacre offered on the second move after a won Patrol and lost three ways at 0:47 to 0:49; an H-MNV battleship bought and traded up to, Shipyard Defense won with it, then lost in a Patrol against six hostiles; four Esc forfeits in a row ended in an access violation at 0x55518a |
| 9 December 2026 | English retail 1.0 | Linux | Every mission script's spec read (`reluva-tool sfc missions`): all 104 of 1.0's scripts loaded on their own and `MissionSpecEntry` called, 2.8 s in all; the hosted game seen calling it 103 times as a campaign loads. Every story mission's location is any hex; Interceptor's player side can't be the Federation; the Federation's story order from the scripts each names, matching the campaign played |
| 8 December 2026 | English retail 1.0 | Linux | A story mission jumped to by editing the save (`reluva-tool sfc campaign -mission`): from the battleship's save at Promises to Keep, Nor Iron Bars A Cage, J'Accuse and The Grim Resolve each offered on the second move with FORFEIT and ACCEPT; Temple In The Sky and Thief not offered on the moves tried; Interceptor, not in the Federation campaign, a Patrol. All 400 databases from the campaigns played read, one player each |
| 8 December 2026 | English retail 1.0 | Linux | Where You're Not Welcome reached: Dropping The Hammer lost by leaving the system ("Devastating Defeat"); Monster, which then blocked every move, won by the allies, but its DONE ended the program (0xC0000005: the game gives a ship to a character with no ID and reads the first of no characters found), so its auto-save was loaded; Welcome offered on the third move. Lost twice with the battleship at health 0.39 |
| 8 December 2026 | English retail 1.0 | Linux | Temple In The Sky won with the battleship alone, headless with `-fixed-clock` and snapshots, from its save at Promises to Keep: Promises lost with a roll of 4, Temple offered on the fourth move after; snapshot requests no longer keep the targets of the run they came from (Promises' unreached DefSat had T pressed every 8 frames in Temple). Sevrin made to surrender, two waves of 5 marines sent by hand after volleys, taken by 66,600 before the secret went; the pilot destroyed the ISC cruiser and destroyer with the photons at OVERLOAD; the pulsar hailed from within range 5: "Talking with stars? And yet you did it", 300 prestige at 20:43 |
| 8 December 2026 | English retail 1.0 | Linux | Insurrection won with the battleship alone, headless with `-fixed-clock` and snapshots, from The Grim Resolve's save: Smuggler's Blues lost by leaving the system, Insurrection offered on the second move after; escorting the transport, attacking the rebels and boarding the flagship each lost it, but the pilot capturing it and towing it to the station (`-capture "Troop Transport" -deliver "Science Station"`) won: "Astounding Victory! ... The troops arrived safely on the station", 300 prestige at 5:33, no losses |
| 7 December 2026 | English retail 1.0 | Linux | Operation Tyr won with the battleship alone, at health 0.39, headless with `-fixed-clock` and snapshots, from Dropping The Hammer's save: the second move offered it; the battleship stopped, flown to the Gorn allies and fought METRO and Eternal Peace beside them, then the starbase bombarded from range 35 (`-bombard`), unharmed: "Well done. The ISC base has been destroyed", 300 prestige |
| 7 December 2026 | English retail 1.0 | Linux | Dropping The Hammer won with the battleship alone, at health 0.39, headless with `-fixed-clock` and snapshots, from Battle At The Grave Of Thoughts' save: the fifth move offered it; the allies destroyed the DefSats and five cruisers, the pilot the sixth, and then the planet's bases from range 23 to 24: "Astounding Victory", 300 prestige, no internal damage taken |
| 7 December 2026 | English retail 1.0 | Linux | Battle At The Grave Of Thoughts won with the battleship alone, at health 0.35, headless with `-fixed-clock` and snapshots, from For Enyl's Sake's save: the first move offered it; 32 marines loaded at the transponder, the ISC ships destroyed by Gorn cruisers (two lost, two more requested), the camps boarded with the pilot and their prisoners carried out by three transports in turn: "Astounding Victory", 600 prestige, no damage taken |
| 7 December 2026 | English retail 1.0 | Linux | For Enyl's Sake won with the battleship alone, headless with `-fixed-clock` and snapshots, from The Pyre's save: the second move offered it; the Orion flagship followed without red alert, scanned within range 15, hailed and answered YES: "Astounding Victory", 300 prestige, no damage done or taken |
| 7 December 2026 | English retail 1.0 | Linux | The Pyre won with the battleship alone, headless with `-fixed-clock` and snapshots, after Orion Moon's win saved by hand (a copy of the folder 6,000 frames after DONE held the campaign before it): the planet targeted and followed, the orbit pressed at range 8.9, the scanners turned off and on there, and the transporters' second BEAM OUT icon energized: "Astounding Victory", 300 prestige, none lost. Scanned from range 50 the dump was never found, and the first icon beamed something the script lets be |
| 7 December 2026 | English retail 1.0 | Linux | Orion Moon won with the damaged battleship alone, headless with `-fixed-clock` and snapshots: weapons first in the energy panel, the pilot attacking Prigger, the platforms and the base while orbiting it (the keypad's .), then photons overloaded and `-orbit Moon -attack Bandit`: Bandit destroyed at 108,962 and the base hit at once, open as the script's launch leaves it: "Astounding Victory", 300 prestige, none lost. Following the base, or chasing Bandit past it, lost the ship; at NORMAL the photons and phasers never wore Bandit down |
| 6 December 2026 | English retail 1.0 | Linux | Poison won with the battleship alone, headless with `-fixed-clock` and snapshots: three moves after Trial Run, then the deep scanners on (I) and the pilot approaching the Drug Factory by (100, -350) (`-approach`, `-via`) and fighting it: "Astounding Victory", 300 prestige, none lost. The straight way lost the ship in the asteroids, and one party of marines didn't take the factory |
| 6 December 2026 | English retail 1.0 | Linux | J'Accuse won with the battleship alone, headless with `-fixed-clock` and snapshots: offered a move after Poison, which needed VirtualFree's decommits kept for VirtualQuery (the map ran out of memory after Poison without them); the pilot attacking both ISC defense platforms by (-900, -900) and approaching Organia (`-attack`, `-via`, `-approach`), then Organia targeted and hailed: "Astounding Victory", 300 prestige, none lost, promoted to Captain. Fighting on after the platforms, or escorting Organia (rammed it), lost |
| 6 December 2026 | English retail 1.0 | Linux | Diplomatic Immunity won with the battleship alone, headless with `-fixed-clock` and snapshots: the pilot to the starbase, the helm following it, DROP SHIELDS from the communications panel before each transport, the rescue team and the engineers beamed over and back, SEND DESTRUCT CODE once clear, and the pilot out past the map's west side: "Astounding Victory", 300 prestige and 300 bonus, none lost. Without dropping the shields nothing beamed |
| 6 December 2026 | English retail 1.0 | Linux | Trial Run won with the battleship alone, headless with `-fixed-clock` and snapshots: three moves after Smuggler's Blues, then the pilot escorting the Prison Transport (`-escort`) the length of the map: "Astounding Victory", 300 prestige, none lost |
| 6 December 2026 | English retail 1.0 | Linux | Smuggler's Blues won with the battleship alone, headless with `-fixed-clock` and snapshots from the auto-save after The Grim Resolve, loaded: the deep scanners on (I) and the pilot boarding `#1027` then `#1028` (the three freighters share a name) with `-unshield 6`: the drug smuggler taken, the artifacts smuggler destroyed by the volleys, "Astounding Victory", 300 prestige |
| 6 December 2026 | English retail 1.0 | Linux | The Grim Resolve won with the battleship alone, headless with `-fixed-clock` and snapshots: the pilot escorting the freighter to the yards, then held while the battleship ran out and Destruct was chosen from the comms menu; a fresh pilot finished the last docks; then held, the planet followed and the ship stopped 6.4 from it without firing, the deep scanners on (I), the team beamed down from 4.4 and Raid Data Banks chosen: "Astounding Victory", 300 prestige. The pilot fighting on for the planet lost the ship at its surface |
| 5 December 2026 | English retail 1.0 | Linux | Cuckoo's Egg won with the battleship alone, headless with `-fixed-clock` and snapshots, from the map after A Thief In The Night: the pilot passing (-400, 1600) unseen and bringing the freighter's facing down with one bank of three Phaser-1 (`-unshield 6`); then held, the intrusion team beamed over with BEAM OUT and back with BEAM IN after another volley, the target dropped and the system left south: "Congratulations", 300 prestige, none lost. Volleys with every weapon chosen launched the drones that destroyed the freighter, and the freighter taken by marines aborted the mission |
| 5 December 2026 | English retail 1.0 | Linux | A Thief In The Night won with three battleships, headless with `-fixed-clock` and snapshots: the campaign after mission 9, prestige raised to 30,000, two F-BBs bought and a third for the frigate traded in, a hex moved and the story's next mission offered (not Resolve, which the campaign files list next); the pilot boarding three of the ISC transports from the security officer's panel and fighting the rest: "Congratulations", 225 prestige and 360 bonus, none lost. The transporters' BEAM OUT sent no marines; with the snapshots each try was played from the battle's start or from after the boarding, several at once |
| 5 December 2026 | English retail 1.0 | Linux | Promises to Keep's win from a snapshot: the run kept at frame 13,000, just before the battle (78 s in), and the winning input given as two requests at once; each child played the battle out to the same 1,500 frame lines, the same debriefing picture and the same 44,582,922,018 instructions as the whole run, in 163 s against its 236 s. The game's threads on fibers gave the same as on host threads, to the instruction |
| 5 December 2026 | English retail 1.0 | Linux | Promises to Keep won the peaceful way with a battleship (F-BB), headless with `-fixed-clock`, `-escort "Large Freighter"` and `-hold`: the freighter hailed and sent to the ISC defense platform, peace offered to the police ship CC-2, the helm following the platform and the alert box's green light clicked there; "Astounding Victory" at 10:30, 300 prestige, no damage done or taken, twice the same. Offering peace after the platform was destroyed crashed the game in the mission's script. R pressed from NORMAL raised red alert and pressed again left it |
| 5 December 2026 | English retail 1.0 | Linux | Nor Iron Bars A Cage's capture with a battleship (F-BB), headless with `-fixed-clock`, `-capture`: boarding a freighter lost each time at 3:33, the prison freighter destroyed; the tractor beam held it, the helm following, and towed it to 83 from the map's side before the cruisers wore the battleship down (9:47); maneuvering let the beam go. The script's handlers read in its DLL, and its lines watched with `-watch` at the address the host loaded it (0xcc0000) |
| 5 December 2026 | English retail 1.0 | Linux | Nor Iron Bars A Cage won with the battleship alone, headless with `-fixed-clock`, `-capture FSPh-126 -via 0 -400`, not stopping to fight the cruisers: the prison freighter towed out of the east side, "Victory" at 6:57, 225 prestige, no losses. The fleet's win played again the same, frame for frame |
| 5 December 2026 | English retail 1.0 | Linux | Nor Iron Bars A Cage won with the fleet, headless with `-fixed-clock`, `-capture FSPh-120 -via 0 -400`: the prison freighter held in the tractor beam and the tow turned east by the panel's ROTATE, out of the map's east side at frame 25,850; "Primary objective accomplished", "Victory" at 7:01, 225 prestige. ROTATE held either way from a fixed frame went round in circles |
| 5 December 2026 | English retail 1.0 | Linux | Nor Iron Bars A Cage with a fleet, headless with `-fixed-clock`: the save's prestige raised to 30,000, the battleship moved onto the Federation base beside it and two cruisers bought (F-GSC+, F-GSC), the game saved by hand; the mission offered after one move. The pilot by `-via 0 -400` to the prison freighter, held it in the beam and towed it 1,440 west before it was lost in the asteroids (7:37) |
| 5 December 2026 | English retail 1.0 | Linux | The same, fighting the two ISC cruisers (I-CA) before the capture, five runs: lost each time in about 6,000 frames, the battleship 0.82 to nothing and the cruisers at 0.96 to 1.00 (90 damage done to 747 taken, the debriefing said). A survey of the battleship's photon tubes showed them arming and two held armed for 3,000 frames, the cruisers astern |
| 4 December 2026 | English retail 1.0 | Linux | The same repair run read again for the engineering officer's work: a phaser bank repaired at 1 and at 3 points a second; damage types seen only 0 (138 hits) and 8 (5) |
| 4 December 2026 | English retail 1.0 | Linux | Repair in a battle, headless with `-fixed-clock`, from a campaign save through some fire to frame 20,720: 8,792 grants of repair points; damaged shield facings given 0.5 points a second and engines 3.2, against a box's cost of 1 for a shield, 4 APR, 5 impulse, 10 warp and 3 or 4 a phaser |
| 4 December 2026 | English retail 1.0 | Linux | A ship's systems in a battle, headless with `-fixed-clock`, from a campaign save through some fire: the damage method hit 77 times for 1 to 9 points, 29 passing the shields; POWER 15.0 on an F-FF, its engines' boxes; each shield facing drawn as seven dots whatever its boxes |
| 4 December 2026 | English retail 1.0 | Linux | `shiplist.txt` in play, headless with `-fixed-clock`, from a campaign save to its first battle: as the list loads, the HET Breakdown column's setter runs 1,333 times and Stealth (+ECM)'s never; as the battle's ships are made, an F-FF's shields (18 in the file) arrive as 9 × 128 a facing and an enemy's as 7, 6, 4, 4, 4, 6 |
| 4 December 2026 | English retail 1.0 | Linux | The pilot steering by clicks on the view, and Promises to Keep with a battleship, headless with `-fixed-clock`: Nor Iron Bars A Cage with `-approach FSPh-115`, the frigate out of the ring of asteroids and to the freighters at speed 31, health 0.98, then lost to the police there; Promises to Keep from a save with the forfeited mission's name written back into the player's record, an F-BB escorting: lost at ease at 9:01 (red alert pressed off), lost at 37:57 with red alert pressed again (the freighter circled, the escort never ran in), lost at 7:36 running in from outside the circle. Convoy Escort with the frigate won again at the same time |
| 4 December 2026 | English retail 1.0 | Linux | The pilot reading the ship's shields and weapons, headless with `-fixed-clock`: Convoy Escort with the frigate alone won at 2:39 ("Astounding Victory", 219 damage done, 33 taken); Promises to Keep with `-escort` and `-deliver`, the freighter kept at range 4 through the minefield, the ship then lost to the police ships and the mines at the colony before the delivery. The shield facings and weapon mounts read from four surveys |
| 4 December 2026 | English retail 1.0 and 2.0.3.6 | Linux | `shiplist.txt` read as the program reads it (`sfc ships`): 1,333 ships kept of 1.0's 2,290 rows and 1,390 of 2.0.3.6's 2,347, the same as a separate count; three headings not read (Stealth (+ECM), Shield Total, Balance); 1.0's file has 40 mounts with arcs 1.0 doesn't know. The game-files test's formats step re-recorded, with `sfc ships` and the two summary lines `sfc sprites` gained with the scripts |
| 4 December 2026 | English retail 1.0 and 2.0.3.6 | Linux | `sprites.q3`'s scripts: all 165 handlers in each version decode to their end by the twelve codes traced (`sfc sprites`) |
| 4 December 2026 | English retail 1.0 and 2.0.3.6 | Linux | Every field of `sprites.q3`'s objects, by the program's reader for each kind: all 32,789 records of 1.0 and 33,056 of 2.0.3.6 read to exactly their ends (`sfc sprites`), the groups', buttons' and pictures' counts unchanged (3,681 groups, 35,260 children; 15,659 states, 597 pressed, 1,367 disabled in 1.0) |
| 4 December 2026 | English retail 1.0 | Linux | Earlier runs again after the key-state and DLL-unloading fixes, headless with `-fixed-clock`, the same inputs: the skirmish against one Klingon frigate still won ("You are the winner!", at 4:09 now, 111 damage done and 57 taken, no losses), and Command 190 still passed ("You have passed course: Command 190", the containers' 2,997 lost), its debriefing's clock at 12:23 against 12:48 in the first run, whose screenshot had been misread as 2:48 (76 damage scored against 75). Patrol, which stopped as it loaded before the unloading fix, loads and plays (25 November) |
| 4 December 2026 | English retail 1.0 | Linux | The next two story missions from the campaign's auto-saves, headless with `-fixed-clock`: Promises to Keep, the minefield crossed beside the freighter at its speed and the medicine beamed to the colony ("Medical Supplies have been transferred"), the ship lost to the mines on the way back each time; Nor Iron Bars A Cage, the frigate lost among the asteroids and the planet at its start before it reached the freighters. `-target` given more than once, `-follow`, names in `-survey` |
| 4 December 2026 | English retail 1.0 | Linux | Peace In Our Times won, headless with `-fixed-clock`: the save before it, its prestige raised to 20,000, an F-NCL and an F-CAR bought and the frigate traded in; Organia followed, the diplomat beamed at range 5, the keypad's + at once, the pilot after: the blast missed, the ISC destroyed with a delegate's help, "Victory" (4:41, enemy losses 465, none of the player's). An F-DD+ the same way: through the blast, lost at 3:47 |
| 29 November 2026 | English retail 1.0 | Linux | Typing with Shift held, headless: the CD key dialog's made-up key typed in capitals ("AAAA-BBBB-CCCC-DDDD"; before, "aaaa-bbbb-cccc-dddd" reached it, and the game-files test's record had it so, now re-recorded) and a saved game named "PeaceInOurTimes" as typed. A save made by name loaded into an empty save folder; a renamed save's folder failing to load; the story's first mission not offered at 219 prestige |
| 28 November 2026 | English retail 1.0 | Linux | The pilot (`-pilot`), headless with `-fixed-clock`: a ship's health, speed and phasers' charge read; Convoy Escort with the frigate alone lost at 18:19 (605 damage done, the convoy unharmed), the fixed inputs winning it; the campaign replayed to buy a light cruiser before the story, Peace In Our Times lost with it at 5:23 |
| 28 November 2026 | English retail 1.0 | Linux | A campaign played on through eight more missions, headless with `-fixed-clock`, each run from the last's auto-save, from the first win's: Convoy Escort won twice (950 prestige), then the first story mission, Peace In Our Times (the diplomat beamed down to Organia, then "Defeat"), Convoy Escort won, Promises to Keep and Nor Iron Bars A Cage lost, Convoy Escort drawn and won (1,550). The game-files test, all six steps the same |
| 27 November 2026 | English retail 1.0 and 2.0.3.6 | Linux | Every import stood in for: 1.0's last 9 and the 60 more 2.0.3.6 imports, the program loaded with none left; the game-files test the same |
| 27 November 2026 | English retail 1.0 | Linux | The maps' values in a campaign: the hexes of new and played campaigns' databases compared with the Middle map's cells (economic, strength and impedence copied as base and current economic, victory and speed points); each empire's economic sum the news's total; strength dropped in 28 and 47 hexes after missions |
| 27 November 2026 | English retail 1.0 and 2.0.3.6 | Linux | `sprites.q3`'s objects: every group's children (3,681 groups, 35,260 children in 1.0) and every button and picture's three image lists (6,792) read; the Film Room drawn from them and compared with the game's own screen, 96.3% of its pixels the same; the data viewer's Screens, Settings and Maps pages shown on a virtual X display; the game-files test's formats step re-recorded |
| 27 November 2026 | English retail 1.0 | Linux | A ship bought, headless with `-fixed-clock`: the first win's save loaded, the frigate moved to a Federation planet, SHIPYARD's F-POL+ (228 prestige) bought; the fleet two ships, prestige 122, both in SUPPLY with their trade-in values |
| 27 November 2026 | English retail 1.0 | Linux | Speed in the launcher's window, on a virtual X display driven by `xdotool`: a skirmish's battle at 54 to 62 frames a second, 50 to 52 with the game's speed raised to 11; headless, untraced, the same battle at 91 frames and 148.5 million instructions a second. The host tool had traced every run (48.1 million); the game-files host step the same untraced, in a tenth of the time |
| 27 November 2026 | 2.0.3.6 | Linux | The patched game, headless with `-fixed-clock`: a 1.0 campaign's save loaded (two access violations raised and caught on the way); the four Sulu skirmishes played to their debriefings, none won (Sulu 1 left, "Defeat"; 2 and 4 lost; 3 still fighting at 42 minutes) |
| 27 November 2026 | English retail 1.0 | Linux | The Film Room, headless with `-fixed-clock`: a campaign's two recordings listed from the save folder (Auto1, `Met_13Monster`, 34,474 bytes) and Auto1 played to its end, back to the Film Room |
| 27 November 2026 | English retail 1.0 | Linux | Science 310 passed, headless with `-fixed-clock`: probe, deep scan, the spare part beamed aboard, a transporter mine, and a cargo box pushed into an asteroid with the tractor beam (18:01). All six tutorials now passed |
| 27 November 2026 | English retail 1.0 | Linux | Four more tutorials passed, headless with `-fixed-clock`: Command 290 (20 asteroids destroyed), Weapons 380 (the freighter destroyed with overloaded photons, a mine laid, 13:10), Weapons Advanced 480 (the mock battle with the Daystrom to its ten minutes) and Command 590 (the captured Klingons fought with the fleet, 6:59); Science 310 played to its transporter, three of its runs ending against asteroids |
| 26 November 2026 | English retail 1.0 | Linux | A loaded campaign starting missions again, headless with `-fixed-clock`: a new campaign, Convoy Escort won and Monster played, the auto-save loaded in a second run (the clock going on from the first) and Patrol accepted, READY: the mission started. Before, the same save stuck at READY; with the tick count moved on by 0.5 to 36 million ms it started, the date left as it was |
| 26 November 2026 | English retail 1.0 | Linux | Online play: Dynaverse II's login on the shared Winsock, its directory servers not found and said so; MPlayer's button starting its site and ending the game; IPX searching; two copies joining over TCP/IP as before |
| 26 November 2026 | English retail 1.0 | Linux | Multiplayer between two copies, headless with `-fixed-clock -net`: chat typed in the joining copy's lobby shown in both; the host forfeiting, the joining copy taking the session over and winning (`DPSESSION_MIGRATEHOST`) |
| 26 November 2026 | English retail 1.0 and 2.0.3.6 | Linux | The settings files (40 and 48, none failing), the campaign maps (4 and 9) and `sprites.q3`'s objects (32,789 and 33,056 records, ten kinds) read; the game-files test's formats step re-recorded |
| 26 November 2026 | English retail 1.0 | Linux | A mission's speed: a skirmish's battle on the real clock, 48.1 million instructions and 38.6 frames a second (`-rate`); its work and Convoy Escort's, 31 and 36 million a second, by the share of their instructions not waiting for the next frame (`-profile` on the fixed clock) |
| 26 November 2026 | English retail 1.0 | Linux | The main menu's other screens, headless with `-fixed-clock`: Film Room (its list empty), Credits, Hot Keys, Vessel Library and its Choose Vessel; the Windows stand-ins moved from the engine to the shared layer, the game-files test and the skirmish's frames the same after |
| 26 November 2026 | English retail 1.0 | Linux | A multiplayer game won in battle between two copies, headless with `-fixed-clock -net`: the host following and firing on the joining player's ship, "You are the winner!" and the other "Defeat!"; the Klingons' campaign begun, Monster won (300 prestige), Shipyard Defense started and lost |
| 26 November 2026 | 2.0.3.6 | Linux | The patched game played, headless with `-fixed-clock`: a skirmish won at ADMIRAL; a new campaign's Scan mission won ("Victory", 200 prestige) with red alert, the deep scanners and fire; a multiplayer battle won between two copies |
| 25 November 2026 | English retail 1.0 | Linux | The Command 190 tutorial passed, headless with `-fixed-clock`: red alert, a click on the 3D view, the containers targeted (T) and followed (keypad *), fired on (Z); "You have passed course: Command 190 Basic Controls" at 12:48 |
| 25 November 2026 | English retail 1.0 | Linux | The game-files test (`ctest -L gamedata -R sfc`), its six steps recorded from an install by setup and run again the same: 3,357 files; 19,353 pictures, 126 fonts, 317 models and the sounds read, none failing; 2,721 frames of the opening movie; the CD key dialog and a made-up key refused; the import from the CDs the same as the install, 3,356 of 3,356 files |
| 25 November 2026 | English retail 1.0 | Linux | The skirmish won again, headless with `-fixed-clock`, firing every 120 frames (at 4:22) and every 60 (8:02): "You are the winner!" |
| 25 November 2026 | English retail 1.0 | Linux | A loaded campaign: from the second win's auto-save, Base Defense accepted hangs as Patrol does, the same without the JIT; from the first win's, Convoy Escort won, then no missions offered in the same run |
| 25 November 2026 | English retail 1.0 | Linux | Further into a campaign, headless with `-fixed-clock`: Convoy Escort won firing every 60 frames ("Astounding Victory", 350 prestige; every 120 now loses the frigate); Monster lost, then forfeited (prestige 350 to 250, a new frigate); Patrol loaded and played, lost outnumbered; the auto-save loaded and Convoy Escort won again (650); MEDALS, SUPPLY and SHIPYARD shown. Each input repeats exactly, also with other runs loading the machine. The second win's auto-save loaded, a hex moved, Patrol alone offered and accepted: it never starts (`-profile` finding the program busy each frame from the click) |
| 25 November 2026 | English retail 1.0 | Linux | Multiplayer as between two machines: host and joiner, headless with `-fixed-clock -net`, each in a network namespace of its own (10.9.0.1 and 10.9.0.2, a veth link between them); the session found by broadcast and joined, a ping of 31, Free For All started in both, the joining player forfeiting and the host winning |
| 25 November 2026 | 2.0.3.6 | Linux | The 2.0.3.6 patch applied as it's imported (`reluva-tool import` with both CDs and `sfc2patch20022036.exe`): `Patch.exe` run in the emulator, 309 patches applied, every changed file verified by it; recognised as 2.0.3.6, 76 seconds in all; the same files as `reluva-tool sfc patch` gives but for `API\`. The patched game to its main menu, 5 billion instructions without a stop |
| 24 November 2026 | English retail 1.0 | Linux | A campaign mission won, headless with `-fixed-clock`: a new Federation campaign, Convoy Escort, game speed raised, the nearest enemy targeted and fired on; "Astounding Victory", 300 prestige, the Dynaverse at 350 after; then Monster, a "Devastating Defeat". Before DLLs were unloaded the same input ended in a draw, and Patrol stopped as it loaded |
| 24 November 2026 | English retail 1.0 | Linux | A skirmish won, headless with `-fixed-clock`: Advanced Custom Skirmish set to one Klingon frigate, LOW, CAPTAIN; red alert, Y and Z every 120 frames; the Klingon destroyed at 4:21 and "You are the winner!", its battle report; 60 billion instructions |
| 24 November 2026 | English retail 1.0 | Linux | A multiplayer game played to its end between two copies on one machine, headless with `-fixed-clock -net`: Free For All hosted and joined, started, the joining player forfeiting a minute in (its debriefing: disconnected early), the host told the player left and winning ("Congratulations! You are the winner!"), both sessions closed; Base Assault the same way, the host playing on against the starbase |
| 23 November 2026 | English retail 1.0 | Linux | Multiplayer between two copies on one machine, headless with `-fixed-clock -net`: one hosting Base Assault, the other finding it on Select Game and joining; both listing the two players with their pings, ships chosen, READY, START: the mission in both, their messages passing for five minutes |
| 23 November 2026 | English retail 1.0 | Linux | A multiplayer game started, headless with `-fixed-clock`: hosted, an AI player given a ship from its fleet and readied, the player's ship chosen and readied, START: the DirectPlay session closed and Base Assault started, both ships in space; 30 billion instructions |
| 23 November 2026 | English retail 1.0 | Linux | Multiplayer, headless with `-fixed-clock`: the Game Connections screen, HOST, the eleven multiplayer scenarios listed, ANNOUNCE GAME opening a DirectPlay session, Multiplayer Startup with the player, an AI player added, a ship chosen, READY; START not yet starting it |
| 23 November 2026 | English retail 1.0 | Linux | The opening movie: `reluva-tool sfc intro` decoding all 2,721 frames and its 181.4 s of sound; in the window, played with its sound before the game, a click skipping it to the title screen |
| 23 November 2026 | English retail 1.0 | Linux | Saving by hand and deleting: on the map, SAVED GAMES, "Reluva Test" typed and saved (its folder and files made), then deleted (its files and folder removed, `-calls` showing the paths); Auto Save deleted too, and made again by the game at once |
| 23 November 2026 | English retail 1.0 | Linux | A campaign saved and loaded: its auto-save on finishing Convoy Escort (`Sfc2Spd.sds` and `db.info` under `saves/Auto Save`), listed by the Campaign Selector, loaded with LOAD GAME back to the Dynaverse as saved (commander, ship, prestige, the stardate going on) |
| 23 November 2026 | English retail 1.0 | Linux | A campaign's mission finished: Convoy Escort forfeited from Esc's menu, its debriefing, DONE, back on the Dynaverse map, the ship moved again and missions offered again; 38 billion instructions |
| 23 November 2026 | English retail 1.0 | Linux | A campaign, headless with `-fixed-clock` (the same frames each run, the date fixed too): Federation vs ISC begun, its introduction clicked through, the Dynaverse map shown, the ship moved a hex, MISSIONS opened, Convoy Escort accepted, its briefing and READY, the mission loaded and fought, a freighter lost; 36 billion instructions |
| 23 November 2026 | English retail 1.0 | Linux | The tutorials, headless with `-fixed-clock`: all six started from their screen and run; Command 190 followed (T targets a container, the next order comes) and, its containers not destroyed, ended "incomplete" with its debriefing; Command 290 to its debriefing; the voice-over captured with `-sound` |
| 23 November 2026 | English retail 1.0 | Linux | A skirmish played: headless with `-fixed-clock` (the same frames each run) and in the window with `xdotool`, the game imported from the CDs: S for speed, Y to target, R red alert, the helm's turn arrow, Z and the FIRE button hitting the Klingon, keypad 5's high-energy turn |
| 23 November 2026 | English retail 1.0 | Linux | Importing from the two CDs (`reluva-tool import`): 3,356 files in 20 seconds, every MD5 the header's, byte for byte the owner's install by setup but for `sfc2.isu`; recognised as 1.0. Every reader over it: 126 fonts, 317 models (6 with 4-cornered polygons), the sounds and `sprites.q3`, none failing |
| 23 November 2026 | English retail 1.0 | Linux | A skirmish: with a copy of the install short of files, "No missions available"; with the CD's program files added (taken with `unshield`), "Hostile Skirmish" listed and started, the Klingon coming in, 35 billion instructions without failing |
| 23 November 2026 | English retail 1.0 | Linux | DirectPlay's lobby: `reluva-tool sfc host` past the title screen to the main menu ("Select Game"), its lobby asked each frame; Single Player clicked, its Tutorials, Skirmish and Campaign screen shown; 6 billion instructions without failing |
| 23 November 2026 | English retail 1.0 | Linux | Miles: `reluva-tool sfc host -sound` past the title screen, the music captured byte for byte `MNU_A1.WAV` then `MNU_A2.WAV`; in the launcher's window (SDL's dummy audio driver) to the same point, stopping for want of DirectPlay's lobby |
| 23 November 2026 | English retail 1.0 | Linux | `reluva-tool sfc host`, headless: the owner's CD key typed and taken, the full title screen, `registry.txt` written with the `WON\CDKeys` value; a second run with the same save folder went past the dialog with no input, both stopping at `AIL_set_redist_directory` |
| 22 November 2026 | English retail 1.0 | Linux | In the launcher's window (a virtual X display, the mouse and keys sent by `xdotool`): the title screen and CD key dialog, text typed with capitals and `-`, ENTER answered "incorrect" for a made-up key, the pointer drawn without its background, Ctrl+F5 stopping it. The same headless with `-click`, `-type` and `-shot` |
| 22 November 2026 | English retail 1.0 | Linux | `reluva --detect` on the install's `StarFleet2.exe` and `sprites.q3`: recognised as 1.0 |
| 22 November 2026 | English retail 1.0 | Linux | `reluva-tool sfc host` with exceptions dispatched: four raised and caught, the title screen and its CD key dialog between 0.6 and 1 billion instructions; 2 billion run without failing (1,086 frames) |
| 22 November 2026 | English retail 1.0 | Linux | `reluva-tool sfc host` with Direct3D 6: the 3D test passed, an 800x600 mode, the first frame ("Loading...") after 45.08 million instructions; stops at a C++ exception it expects to catch, after 48.12 million |
| 22 November 2026 | English retail 1.0 | Linux | `reluva-tool sfc host`: start-up to the 3D test, 44,063,247 instructions, stopping for want of Direct3D 3 |
| 22 November 2026 | English retail 1.0 | Linux | Every image, font, model, table and sound read by the commands above, none failing; the data viewer's pages seen in screenshots (Xvfb, Mesa's software Vulkan), a model with its textures |
