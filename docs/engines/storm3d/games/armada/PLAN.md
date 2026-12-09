# Star Trek: Armada: plan

## Goal

The English retail release played natively from the player's own
install: the front end, the four races' campaigns and the finale with
their cut scenes, skirmish against the computer, and network play, each
matching the original. Then the 1.1 and 1.2 patches and other languages,
and Armada II on the same engine.

## Phases

Readers and a data viewer first, then the original run in the emulator
as a reference, then the game rebuilt from the scene outwards: the map,
the front end, the rules, the campaign. What the install holds, which
these phases start from, is in [formats/install.md](formats/install.md).

1. **Start** (done): the engine from the template, detection of the
   English release ([formats/install.md](formats/install.md)), and its
   pages.
2. **Archives and text** (done): the ZFS archives
   ([formats/zfs.md](formats/zfs.md)), the object definitions with their
   includes ([formats/odf.md](formats/odf.md)), the settings in C
   ([formats/config.md](formats/config.md)), `Input.map`
   ([formats/input-map.md](formats/input-map.md)) and the `.ldl` files,
   which are the installer's scripts, not the game's strings
   ([formats/ldl.md](formats/ldl.md)). The archives need no LZO. The
   files left for later phases were read there: `events.odf`, the
   `gui_*.cfg` layouts, `shell.set` and the tech trees. Left:
   `Gamekey.map`.
3. **Data viewer** (done): pages for the pictures and their mipmap levels
   ([formats/textures.md](formats/textures.md)), the models in 3D
   ([formats/sod.md](formats/sod.md)), the sprite tables and fonts
   ([formats/spr.md](formats/spr.md)), the sounds
   ([formats/sounds.md](formats/sounds.md)), the Bink movies
   ([formats/movies.md](formats/movies.md)), and the text files. The
   fonts are sprites: `BZONE.FNT` isn't used. Left for later: which way
   the models' faces wind, and comparing the movies with Armada's own
   `binkw32.dll` (the models' lights and emitters were drawn in phase 5).
4. **The original as a reference** (in progress): `Armada.exe` runs in
   Reluva's x86 emulator through its start-up (its DLLs, the
   configuration, the display mode, the sprite tables and their
   textures, `events.odf`) to its main menu, which shows as it should: a
   modal dialog painted with GDI, its Bink panels playing through
   DirectDraw ([systems/hosting.md](systems/hosting.md)). It traces the
   files it opens and the frames it shows (`reluva-tool storm3d host`).
   Its exports and classes are in [research/](research/README.md).
   Clicks given it (`-input`) take it through the single-player screen
   and the mission panel, past the game's CD check (MCI, with the disc's
   table of contents from its `.mds`), into "Premonitions", the mission
   first on the Federation's panel (its map `bzn\fed1.bzn`), which runs
   in 3D. Its text is drawn in fonts like the ones it asks for
   (`-fonts`). With a silent sound card that keeps time, the mission
   goes past its opening scenes to its interface, and its pointer, which
   hears the mouse's motion (`motion` in the input), closes the
   objectives and plays on. It has since been the reference for phases 5
   to 8: its draws, its memory and its code. Next: where its pointer
   starts; input that waits for what's shown; a way to film what hasn't
   been seen yet, warships fighting warships and the special weapons in
   use.
5. **Maps and the scene** (done): `.bzn` and `.mdf`, the
   starfield and nebulae, planets, moons and asteroids, the camera
   (`RTS_CFG.h`'s limits), the ships. A skirmish map shown and moved
   around, checked against the original in the emulator. Done: the maps
   read, their settings, objects and paths
   ([formats/bzn.md](formats/bzn.md)), and the viewer's Maps page placing
   each object's model over the background, with the sprites the nebulae
   are made of and the asteroid fields, the way round the maps' pictures
   show them (the game's coordinates are left-handed), and the game's
   camera from its memory, so a map drawn from it matches the original's
   frame, and moves in play: on a parabola as it zooms, turning, and
   scrolling ([systems/camera.md](systems/camera.md)), with the planets'
   glows, the emitters' particles, and the maps' own lights as the
   game's draws show them; the original's skirmish runs in the emulator,
   and its frame matches the Maps page's, the players' starting units
   too, made where the game's code puts them
   ([formats/bzn.md](formats/bzn.md#starting-units)), in their team's
   colour; the game's grid and the shroud over what the player's units
   haven't seen; and the models lit as the game's code lights them,
   to within 0.002 of its draws, their highlights too (added in phase
   7), and the fog over what's been seen but isn't now, once ships
   moved (phase 7).
6. **The front end** (done): the shell's screens, the opening movie,
   game setup, options, loading and saving. The game itself starts with
   the opening movie, then the main menu as the original draws it, its
   panels' movies, its labels lit under the pointer, its music and
   sounds ([systems/front-end.md](systems/front-end.md)), the movies'
   colours as the game shows them; the single-player screen and its
   mission panel, the campaigns and missions open as the player's
   progress says (`shell.set`); the loading screen, in 3D, as the
   mission's files are read; the Options screen and its settings
   screens, their values the game's own preferences (`ARMADA.PRF`); the
   credits, in 3D; the Multiplayer Connection, Game Setup and Load Game
   screens. What needs play waits: the mission itself and Instant Action (phase
   7), saved games and the Load Game screen's list (phase 8), the ways
   to play over the network (phase 9). Small points left: where the
   program keeps the main menu's places, how its lists look open, the
   settings controls' sounds, and the Multiplayer Connection screen not
   answering after Esc.
7. **Rules** (done): units from their object definitions:
   skirmish against the computer player (its scheduler, the `.aip`
   personalities). The largest phase, checked against the
   original and recordings, with the manual for the rules. Done: a
   mission shown in play after its loading screen, the map from the
   overview camera, which the keys move
   ([systems/play.md](systems/play.md)); a skirmish launched from the
   Game Setup screen, each player's starting units in their colour; the
   interface over it, its panels, counters and minimap; selecting a
   unit with the game's cursor, its ring and health bar, its display,
   orders and special weapons; selecting with a box, a group's display;
   ships sent with the right button, flying as the original's
   ([systems/movement.md](systems/movement.md)); the crew's growth; the minimap's units and view; the cinematic view's
   close-up of a unit; the build menu, and ships built
   ([systems/building.md](systems/building.md)); stations placed and
   built; mining dilithium ([systems/mining.md](systems/mining.md));
   attacking, shields and hulls ([systems/combat.md](systems/combat.md));
   the computer player building by its build list and sending its ships
   to its scheduler's goals
   ([systems/computer-player.md](systems/computer-player.md)); the
   shields' glow, fires and explosions; sight, the shroud lifting and
   the fog over what isn't seen now
   ([systems/play.md](systems/play.md#sight-and-the-fog)); a skirmish's
   menu, surrendering and its debriefing; attacking with A or a right
   click, and ships chasing their target; research and the special
   weapons; crew and systems hit, misses, debris and shockwaves;
   boarding, capture, repair and recrew
   ([systems/combat.md](systems/combat.md)); ships keeping clear of each
   other and of fields, warp, and groups sent as the original's
   ([systems/movement.md](systems/movement.md)); the models' specular
   highlights as they turn in the light, and their glows unlit
   ([formats/bzn.md](formats/bzn.md#lighting)); from the program's code,
   ships climbing and diving within the combat floor and ceiling, a
   shot's hit chance by how the shooter and target move, crew lost as
   the game takes a hit, critical hits, and debris of single faces,
   checked against a Defiant fighting the computer's starbase
   ([systems/combat.md](systems/combat.md#a-fight-with-the-computer)); the computer player's
   stance, defensive or offensive by its strength, which the program
   decides itself, a skirmish loading none of the AI's DLLs
   ([systems/computer-player.md](systems/computer-player.md#the-ais-dlls));
   from the program's code, a system's share of hits handed on as it
   goes out, the Gravity Mine's slow, the self-destruct's shockwave,
   cloak detection and the shields' glow; ships steering round each other
   by the program's ten ways, warp within 45 degrees, no backing, and
   groups in its grid; the computer player's pacing, threat map, goals
   and matching; and, from the code, its squads, commitment walk, escorts,
   exploring scouts and paced special weapons, the difficulty's damage,
   mines homing, the Ultritium ball, systems back only whole, the white
   glow of a shield whose generator is off, ships flown by
   `fastphys.odf`'s speed, closing at impulse and facing their target,
   Ctrl for a formation move, where stations may go and where ships
   come out, paying as an item starts, cancel's refund, and moons
   running dry; the computer's special weapons scored as the code has
   them, the announcements (`events.odf`), freighters one to a moon and
   a dock, and the tech tree's counts; the turn fitted to a flight
   filmed frame by frame in the original, the game speed, the difficulty
   changed in play, the Director's Cut's centres of combat and their
   parts, the scores that want the AI's map or a black hole, and the
   announcements' text, rings and saved places, with the units' own
   voices. Notes for later, each wanting more from the original than a
   mission's play needs:
   - **movement:** the program's banking and yaw servo worked through,
     rather than the turn fitted to one ship; other ships' flights; the
     Director's Cut's part 8 and its ships' own physics files;
   - **combat:** where a computer's wormhole generator opens its
     conduit; the transwarp drive's score and the retreat's;
   - **announcements:** the voices' priorities, the cloak's voices, and
     the events Reluva doesn't fire yet (transfers, transporters,
     recrewing, the special weapons' warnings);
   - **the camera:** its target's height as a campaign mission starts.
8. **The campaign** (in progress): the functions `Armada.exe` exports for
   the missions, the missions themselves ([Decisions](#decisions)), the
   cut scenes and the bridge scenes, and saved games. Done: the
   missions' DLLs hosted in the emulator and their rule engine
   ([systems/mission-scripts.md](systems/mission-scripts.md)), the game
   functions all 20 missions call, the cut scenes with the bridge and its
   movies, titles, voices and objectives, the campaign's computer players,
   colours, shroud and fog, a mission's end and the next opened, the
   finale's strip and the credits, and saving and loading a mission
   ([systems/saved-games.md](systems/saved-games.md)); Federation 1
   played to its end; the computer's attack firing its special weapons;
   the program's own saved games laid out from its code
   ([formats/saved-game.md](formats/saved-game.md)), their settings and
   objects' headers read, then read whole, checked on saves the program
   made in the emulator, and loaded into play with their orders,
   stations' queues, freighters, repairs and sites; and written in the
   program's form, from its own saves or from Reluva's play, for the
   hosted original to load and play on. Federation 2 won in both
   from one script of inputs, the original's ending about 100 seconds
   sooner (its starbase's crew, Search and Destroy and the units'
   crew from the map fixed on the way). Vendetta won in Reluva, played
   on from checkpoints (its derelicts' shields, Worf's own guns on
   them and the transporter's first party fixed on the way); its run
   in the original is left. Dark Omens won in Reluva at 2814 seconds:
   the waves held, its crewless freighters and two cruisers crewed from
   the Enterprise, the mining station guarded while 22 Defiants were
   built, then the Borg's base taken together (Goto to a missing path,
   enemies by one side's stance, and freighters sent by a right-click
   fixed on the way); its run in the original is left too. The
   Klingons' first, To the Gates of Sto'Vo'Kor, won in Reluva at 6590
   seconds: a shipyard and some 80 Birds of Prey, the Borg's outposts
   and base taken one by one. Its first ten minutes were set beside
   the original's (the officers' limit and count, the map's freighters
   working, and a destroyed yard's queue fixed on the way); its whole
   run in the original is left. The Enemy Within won in Reluva at 893
   seconds: the starbase held untouched till the Avenger came (650
   seconds after the opening, read off its rules), which took Martok
   aboard and ran to the wormhole; its run in the original is left.
   A Good Day to Die won in Reluva at 4137 seconds: Birds of Prey
   built in batches, Toral's stations taken and taken again as he
   rebuilt, his last two turrets gone round; its run in the original
   is left. Gray Eminence wasn't won at first: from no base, a starbase,
   yard and mining station and 31 Birds of Prey took one Romulan base,
   but their Warbirds outfought the rest and took the mining station;
   it wants research for heavier ships and the mining station guarded.
   Its win wants the Romulans' player down to no object at all
   (`CountUnits(2, 0)` under 1). A second try, from the same base of
   31 Birds of Prey at 2030 seconds with the alert's reach counted
   hull to hull, sent every warship from station to station: by 3230
   seconds the Romulans had lost a mining station and a freighter, and
   the Klingons everything but Martok and one Bird of Prey, their base
   taken while the fleet was away; the rally point had been at the
   edge of the Cerulean band (weapons and shields out) that crosses
   the map at z 3500, and the Romulans picked off the ships that
   drifted into it. The band's one gap, x 4930 to 5440, opens onto
   the turret line at z 2460. Rallied north of the gap, the same
   fleet took the south-eastern starbase and its yard in ten minutes,
   with 3 of its 31 left, and the Klingon base and yard were taken
   behind it again. The base wants a guard left by it, and the
   attack heavier ships than Birds of Prey. A third try rebuilt the
   economy from 530 seconds: a second mining station on the moon by
   the base, refused 120 from the moon's middle and built 280 west of
   it, three freighters, and a Weapons Center. The mission is also
   lost when Martok's flagship dies, and Romulan raids of up to six
   ships came every few minutes from east and west, at the freighters
   and at Martok: twice the freighters were wiped out, then the
   construction ship and the Weapons Center, and crew ran down to
   515. Thirteen SuQ'jagh came of it; sent to attack with Martok
   alone in the north-east corner, he was lost within 15 minutes.
   Martok wants keeping with a guard of his own. A fourth, from the
   third's base with nine SuQ'jagh at about 2250 seconds, put heavy
   turrets (`kturret2`, no crew) on the raids' ways in, west and east;
   the base and Martok held, but an attack of three Warbirds, four
   cruisers and four more came up from the south and took the Weapons
   Center again, and the waves after it wore the fleet down. The
   Cerulean band isn't a choke: it stops weapons and shields, not
   flight, and the raids crossed it anywhere. Footage of the original
   played from the start shows none of that early: the first fight
   about 10 minutes in, away from the base, the first raid on the base
   at about 14 minutes with five or six small ships, the mission won at
   about 47 minutes. Reluva's Romulans had sent all 13 of their ships
   at the start: every squad bid for every goal at each plan, where the
   original pairs a squad with a goal only when one of them is new, and
   a ship's squad is new while it's still leaving its yard. Paired so,
   they keep to the defend goals about their base. Replayed so from the
   start with the base built as before: small Romulan ships first by
   Klingon ones at 8 to 9 minutes, then four destroyers at the mining
   station west of the base at 16 to 17 minutes, which took it and a
   construction ship for two of theirs; their fleet kept home till the
   script's second AIP at about 37 minutes. Kept home to 45 minutes,
   34 Birds of Prey lost 27 in ten seconds to two cloaked Raptors'
   artillery: 22 of them stood on one point, the yard's launch point,
   each new ship having come to rest on the last, so every shell
   caught them all at its middle. The original stops a ship leaving
   its yard short of those already there (0x42daad); fixed so. Replayed
   with it, the 31 still stood packed within about 30 of the yard's
   mouth, and lost 28 at 2540 to 2560 seconds the same way: whether the
   original's do the same, or something spreads them, isn't known.
   Moved out in a group about the starbase, 100 apart, 29 of them came
   through that raid; ships standing 300 off didn't join a fight at the
   base, so they were kept about it. A Weapons Center can't go among
   them (each ship's middle blocks a site), and one put east of the
   fleet was shelled down by cloaked Raptors within 100 seconds of
   finishing. With the fleet moved east to cover the next, the
   Romulans took the starbase at about 3530 seconds and Martok at
   3616, and the mission was lost. Won in Reluva on easy at 2097
   seconds, played from the start by an `-orders` script: a starbase
   at 5200,6000, mining stations at 5732,5350 and 3180,5650, two
   yards and eight freighters; Birds of Prey from both yards met the
   Romulan strike group by the base (gone by 1036), took the west's
   yard, base and research station by 1527, then, with about 50 of
   them, went through the band's gap, took its three turrets, the
   south-eastern base and yard, the mining stations and the
   south-western base, and hunted down the ships left. The win's
   scene (`first_win`) played and the mission ended won. On medium
   (the player's units taking full damage, not half) not won in four
   tries: the strike group's Warbird, idle at 5530,4607, took 34 Birds
   of Prey sent at it; the second construction ship was lost on its
   way west; and Vor'cha with a Weapons Center and an Imperial yard
   came too slowly, the mining station, freighters and the yard taken
   by raids while the fleet stayed home.
   Cloak and Dagger won in Reluva at 2270 seconds: Oldan freed by the
   spy on a cloaked Shrike and flown home disguised, then a shipyard
   and five more warships, which took the prison's six facilities from
   the west, out of the turrets' corridor; every player's own sight,
   the perceived player's hostility, cloaks acting at once and map
   ships' starting places no longer blocking sites were fixed on the
   way; its run in the original is left. Call to Power's containment
   vessel comes 1,400 seconds into play, from a timer `begin_mission`
   starts (the rule named for it only replaces a lost one); footage
   has the original won by play. In Reluva the vessel is built at
   1,549 seconds of the scripts' clock, 1,400 after `begin_mission`,
   and is the player's at the starbase by 1,743. Left idle, Sela was
   lost at 1,488, which ends the mission first. Played on: the
   Ferengi deal made at 1,549, two full freighters brought to the
   rendezvous (Reluva's had unloaded wherever they stopped); the
   vessel taken down the corridor at x 4,430, the only way the
   planner finds south, as the footage's player went, and the
   particle towed from 558,309 to 4,431,2,976 before the vessel was
   lost by the Cardassian base; the Cardassians' own vessel, once it
   no longer pulled the particle across the map from its rally point
   (Reluva fired specials from any range), came for it, took it home
   and failed the mission, as did Sela, chasing that vessel into
   their base. Not won so: the junction's turret and the Cardassian
   patrols kill a lone vessel and a few Shrikes, so a win wants a
   larger fleet built before 1,750. Not looked into: the planner's
   106-point way back north from the particle's corner. The
   `kobayashimaru` cheat typed on the chat line, which Reluva takes,
   still wins at once. Won in Reluva on easy at 2605 seconds and on
   medium, played by an `-orders` script: the Ferengi paid with two
   freighters, each moved off the rendezvous as it filled so neither
   unloaded the other's cargo first; the fleet took the junction's
   turrets (48, 5 and 47) and went ahead of the vessel each leg; the
   vessel's tractor (`gtracbmo`) held the particle at 742,482 and
   towed it by 1300,1000, 2500,1850, 3600,1900 and 4430,2600 to
   4808,5932, inside the 200 of the starbase the goal wants. A lone
   vessel sent ahead of its escort on medium was lost by 4458,3863.
   The Gauntlet won in Reluva at about 1100 seconds: Sela,
   the containment vessel and their escort taken north up the
   middle, west of the Cardassian base, a cruiser lost to the
   patrol and a Borg battleship and destroyers fought off on the
   way, then the closing scene; its run in the original is left.
   Unholy Alliances won in Reluva at about 8760 seconds: a base,
   yard and mining station, the Klingon waves held, then the
   Klingons taken station by station with Sela and the cruisers, the
   Borg never struck; then the backstab fleet and 22 more cruisers
   against the Borg, Sela kept home. Its win is every Borg unit gone,
   derelicts not counted: the rule counting those near `undead` never
   runs, its check set off at the start (read in its rules). Cloaked
   ships sent to attack decloaking, a move order ending a chase, the
   stations' taken cells worked out once and the game files read
   once were fixed on the way; its run in the original is left.
   Resurrection (Borg 1) won in Reluva at about 5180 seconds: three
   freighters, a shipyard and some twenty Spheres; the cloning
   facility drained by two Assimilators' Auto-Assimilator and taken
   by Transport once the turrets, yards and destroyers about it were
   gone (taken earlier, the scripted arrivals shot it down, and
   Spheres left near it before it was ours shot it to a wreck, which
   loses); a cube from an Advanced Assembly Matrix brought within 200
   for Locutus; then every Dominion unit not derelict destroyed, the
   last battleship on its patrol loop met at its next point each
   time, as a chase at its own speed never closes. A derelict
   shipyard building ships was fixed on the way; its run in the
   original is left.
   Extermination (borg4.bzn, the Borg menu's third) won in Reluva at
   about 3800 seconds: a starbase, one mining station, a shipyard and
   some fifteen Interceptors (`bdestroy`) took the four Mother Entities
   one by one, the entities they rebuilt to twenty with them, then the
   last of those; the win also wants a Transwarp Gate of the player's
   (CountUnits of `bsuperbl`), so research, an advanced yard and
   research, and the gate's 5000 dilithium and 375 seconds came
   after. Two things were fixed on the way: the entities, whose only
   weapon is the Psychonic Blast, never fired it, Reluva leaving out
   `alwaysUseSpecialWeapons` and `AllowMultipleSpecialWeaponFire`;
   and a Mother Entity could never die, as a downed system took its
   hit share back as soon as its repair began, not once whole. Its
   run in the original is left.
   Assimilation (borg3.bzn) played in Reluva to its end: the eight
   sites taken (the Klingon battleship by Transport, the others
   destroyed or fought out among themselves), then the Romulan
   starbase taken in two passes of Locutus's holding beam, about 2050
   seconds in; then the Romulans' last 33 units destroyed (CountUnits
   of player 4) by Locutus alone, by about 4800 seconds: their fleet
   one ship at a time beside the taken starbase, then the turrets and
   stations one by one from the edges; the closing shots and
   SucceedMission followed. Locutus sent into the whole fleet at once
   was lost, which loses the mission. Fixed on the way: map objects
   for CountUnitsNearObject, a nebula's kills, scripted moves planned
   round the Metreon gas, a transport kept after another order,
   Locutus's beam held back for a pod's research the tech tree
   doesn't ask, a station keeping a target it could never reach, and
   a destroyed station's cells kept from building. Its run in the
   original is left.
   The Twilight Hour (borg5.bzn) wasn't won at first: the Enterprise
   escaped through the rift as its rules have it, Worf died, and the
   Federation went from 95 units to 32 (its western yard, the
   Premonition, its outer turrets and the eastern ones gone), but
   every moon ran dry and the last eight Assimilators fell to the
   eastern starbase's turrets, leaving nothing to build with. It
   wants a fresh start with the yards' output spent on one fleet,
   kept together. Fixed on the way: a unit passing over a crowded
   target when fighting back (that rule is only the next-target
   search's), a unit kept on a target no longer hostile (Locutus had
   chased the Enterprise into the Federation's base and died), and an
   inexhaustible moon (`mmooninf`) run dry like the others. Its rules'
   DLL has the steps in order: Worf dies once the Avenger's shields
   are under 5% (0x10001ca0, its constant at 0x10011020); after that,
   the Enterprise's or the Premonition's under 50% sets off the escape
   (0x10011030); and once ENDCHECK is set the mission is won when
   `CountUnits(2, 0)`, the Federation's player, is under 1
   (0x100021b0) *(from the code)*. Won in Reluva on easy at 3520
   seconds, played from the start by an `-orders` script: a starbase
   at 3250,589, mining stations at 1400,589 and 5573,711, eight
   freighters, a yard, research, an advanced yard and four turrets in
   front of the base, with Locutus kept behind the starbase at
   3250,330 (left at the front, the Federation's waves at about 570,
   920 and 1170 seconds wore him down by 1232, which lost the
   mission). From 2400 seconds 6 Cubes, 25 Assimilators and smaller
   ships were sent at the Avenger: Worf died at 2466, the Enterprise
   escaped at about 2488, and hunting the 76 units left took to 3520.
   The win's scene removed every craft, put the Borg fleet over Earth
   and ended the mission won. On medium not won yet. The waves (5,
   5 and 7 ships at about 570, 930 and 1170 seconds) go for the
   player's starbase nearest them, and to their defence areas when
   there's none (0x1000749d in the scripts' DLL); on medium the three
   took a base with four turrets, so the second try built nothing till
   1180, kept everything in the north-east corner, and built as on
   easy after. By 4400 seconds it had 5 Cubes and 57 Assimilators and
   the northern moons were dry, the freighters going south to the
   Federation's; Worf died at 4469 and the Enterprise escaped, but the
   fleet was worn out against the Federation's ten Sovereigns and its
   turrets with 41 of its 100 units left, hunting ship by ship or all
   together.
   Once and Again (finale4.bzn, the finale's first) won in Reluva at
   808 seconds, by the way its script lays out: the fleet sent west
   along the south into the wormhole at 400, 393, which the script
   marks found once it's seen (`WORMHOLE_5_DISCOVERED`), out of its
   partner at 6000, 6000, then west along the north to the Romulan
   starbase. Spock's ship within 400 of it (`spock_has_arrived`) hands
   the Romulans' base and warbirds to the player; the win waits on
   that and on the Borg's player having fewer than 4 objects
   (`CountUnits(2, 0)`, every game object of the player's, 0x435f60).
   A Cube and cruisers came out of a Borg conduit behind the fleet
   and killed Spock's ship once, when it had stopped 466 short; sent
   to the base itself, it lived, and the fleet and the base killed
   what followed. Once the gate's conduits had shut, the two Cubes and
   the transwarp gate at the map's west were all the Borg had, and
   the mission was won with them standing. The way the path planner
   takes without the wormhole, west along the south, north at x 1900
   past the nebula wall and round the asteroids' east end, has six
   scripted ambushes and Diamonds whose Computer Override fails the
   mission on either ship: `IsCompromised` reads the team the
   override gives it (0x436df0, 0x46e080), in the original too. Fixed
   on the way: a unit in a hiding nebula seen by every one of the
   player's ships in any such nebula, rather than only from as many
   nebulae deep within sight. Still to check: whether the original
   counts a transwarp conduit as one of the Borg's objects for as
   long as Reluva does: it walks every game object *(inferred)*. Its
   run in the original is left.
   Alpha and Omega pt.1 (finale5.bzn) won in Reluva at 7236 seconds:
   the Borg's transwarp gate boarded and taken (`get_warp_gate`) with
   every Borg station near it and both middle yards gone, then held
   its ten minutes against the waves the script sends from the map's
   edges at it, each about two minutes apart: two Cubes, a Diamond or
   two and two cruisers or destroyers, every one ordered at the gate.
   Two Cubes empty its 3000 shields in about 25 seconds, and its crew,
   22 after the boarding, goes with them. Left standing, the 21
   Klingon warships beside it lost it to the third wave, which came
   from the other side; moved each time to the side the next wave came
   from, they killed each wave's Cubes in about 15 seconds, and the
   gate ended with 1205 shields and 6 crew. What turned it was the
   alert's reach counted hull to hull (0x42e591): a Cube's radius
   brings it into the reach of ships that, middle to middle, it was
   past. Ships standing by take up an ally's attacker only within
   their own weapons' reach, in the original too (its stop routine's
   "under attack" test, 0x428a30, gives an attack order with no
   target). Fixed on the way: a weapon's target click on the gate went
   to the transwarp conduit sitting on it. Its run in the original is
   left.
   Alpha and Omega pt.2 (finale6.bzn) is played to its third stage:
   the heroes escape through conduit 160 (the script makes them unable
   to die till then), and the Avenger's group comes in at the map's
   north edge. Of the Borg's two Assemblers (`f6bconst`, 100 crew, each
   with Borg destroyers and turrets near), the east one was taken: the
   group's attack emptied its 700 shields in about 40 seconds, at the
   cost of two destroyers, and its transporters took it in seven more.
   Firing on past the shields lost it to a critical hit once. It built
   the transwarp gate (5000 dilithium, 375 seconds) in the corner, and
   the Enterprise, Sela, Martok and three construction ships came
   through to it, with 11000 dilithium, 6000 crew and 500 officers for
   the base the third stage wants. Fixed on the way: the Borg sent the
   Assemblers off to their own base at 71 seconds, though they build
   only the gate, where the original's save at 51 seconds has them idle
   at their starts; the script's wait for the gate's conduit
   (`OutOfSpecialAttackMode`) never ended; and the heroes, built off
   the map by the conduit's far end, were pulled inside the edge away
   from it. In the third stage, the script's `SetOfficers` 500 had left
   no officers free to build with (the program's counter is of those
   free); with that fixed, the heroes cleared the Borg mining post by
   the moon, the Klingon builder raised a yard, research station and
   yard 2 clear of the Borg stations' 450, and five Negh'Vars and three
   Vor'Chas went up the east edge. The generators' report came on time,
   180 seconds after the fleet arrived, and the Borg alert sent their
   ships at the base. The eastern generator (a Borg starbase, 6000
   shields, eight pulse weapons of 400 reach against our 300) stands
   among four Cubes and ten turrets: one Cube and two turrets fell, but
   Martok, drawn in by the base, lost 1000 shields in 25 seconds, and
   with him the mission. Kept back instead, the heroes lived, but the
   alert's waves took the mining post and the ships left at home, and
   the 6000 crew, spent at 360 a Negh'Var, ran out first. A second try
   raised a starbase first, and turrets and freighters by the mining
   post (a freighter built at a starbase had sat idle: fixed). The
   hunters the alert sends after the Enterprise, a Cube and two
   cruisers, kill it unless all three heroes take the Cube together,
   the Enterprise's Corbomite Reflector on. The waves after, from the
   script's triggers and the Borg's nine yards, brought a Cube about a
   minute; the heroes lived only by falling back to the starbase to
   mend between them. By 2600 seconds the mining post, research
   station, yard and builders were gone, and some sixteen Borg ships
   stood idle just beyond the starbase's reach, as the code has idle
   units fight only what is within their weapons' reach.
   A third try was won, to the closing shots and the credits, at about
   4770 seconds. Its key was the Steamrunner, whose artillery outreaches
   everything Borg (1000 against 300 and 400) and whose shells had done
   nothing in Reluva: they now land as the original's blast (fixed).
   The idle Borg stations and Cubes don't answer shelling from beyond
   their reach, so nine Steamrunners, kept off at 600 to 1000, took the
   outposts, then Cubes one at a time. Kept by the gate with the heroes,
   they killed the hunters' Cubes before they closed, with all three
   heroes ordered onto the Cube. The Avenger has to be kept safe too:
   Worf's loss ends the mission, and a Sphere killed it once. The gate's
   own conduit (`gmastran`, its 5000 special energy, 400 seconds to
   fill) carried the fleet to each generator's edge. Its far end has to
   go on a point seen, so a scout went first for the second. Decommissioning
   the Romulan yard, the construction ships and the old cruisers paid for
   more. With both generators gone, the regeneration stops and Omega
   (no weapons) is won by bringing its shields down. It stands inside a
   ring of Cerulean Nebula, which takes weapons and shields, with
   crew-draining radiation outside that: the Steamrunners crossed it
   into the clear middle, 650 from Omega and beyond the four
   starbases' 400. The alert takes only a target its player sees
   (0x42e09a): here one Steamrunner 550 from Omega, with a scan of 500,
   brings it into sight through the fog's cells of 50, and the run
   played the same with that rule in.
   In the original, hosted, the opening shows two objectives boxes:
   the first after the bridge scene, shut by its OK at about 113
   seconds of the program's clock, and the escape's (fi6ob1) at about
   140, which a standing `whenever pixel` rule shut. Their clicks had
   been lost to the pointer's clip, not to the boxes. Left alone from
   there, the Enterprise is destroyed at about 165 seconds and the
   game goes back to the Single Player screen.
   Still to do: a played run in the original, to set beside Reluva's.
   A Line in the Sand (finale1.bzn, the finale's second) was won: the
   base held three Borg waves untouched; the Enterprise comes only once
   the third wave's eight are all compromised (`start_rally_delay`),
   which wanted its last battleship and cruiser hunted down, and arrives
   alone beside a Borg group that kills it unless that group is cleared
   first. Then the Borg went one group and base at a time, their
   Diamonds first, as an Override on any of the five named ships loses
   the mission, as the Avenger sent in with the fleet did; the yards'
   Sovereigns made good the losses. After the last unit `have_we_won`,
   the closing shots and SucceedMission followed. Units stop picking
   their own targets past their weapons' reach, and the camera stops
   short of the map's edge, so the last pod and mining station were
   reached with the camera turned round. Still to check: during the
   closing shots `attack_force3_target3` fired every pass, its force
   long dead. Its run in the original is left.
   Left: the other missions played
   to their ends and set beside the original's, each wanting a script;
   the saves' shots and effects, read and written (the asteroid belts
   are, and the view isn't in a save); runs set beside each other from
   the same save. Footage of the original played through Federation 1
   to 4 and Klingon 1 to 4, on hard, guides each mission's run: the
   order its objectives come in, what the player builds and sends
   where, how long it takes and how it ends. The numbers set side by
   side still come from the hosted original's saves. Difficulty halves
   or doubles the damage the player's units take and paces the
   computer players' special weapons, and nothing else (combat.md), so
   the runs needn't be at the footage's.
9. **Network play:** on a local network, through `src/common/net.h`.
10. **Other releases and Armada II:** the patches and other languages
    hashed and added; then Armada II's files on the shared code.

## Decisions

| Date | Decision | Why |
|---|---|---|
| November 2026 | An engine for a family of games, `storm3d`, with Armada its first game, `armada` | `Armada.exe` names its renderer Storm3D, and Armada II shares its files' kinds; as `idtech3` and `netimmerse` are laid out |
| November 2026 | Rebuilt natively; the retail executable is run in the emulator only to study and check against | A native engine is the goal. The emulator already has most of what the executable imports (Direct3D 7, DirectInput, `MSVCRT.dll`, `MSVCP60.dll`), so a reference that can be traced costs little |
| November 2026 | Detection keys on `Armada.exe` and the two archives together | Which files a patch changes isn't known yet |
| November 2026 | Published tools are read for layouts only, every field checked against the game's files: stau (MIT) and SomaZ's Blender tools (GPL-2.0) for SOD and ODF, Open76 (GPL-3.0) for ZFS | Public documentation, as CONTRIBUTING.md allows; no code is copied |
| November 2026 | Not used: any source said to be Activision's, a ModDB download described as Battlezone II's source, and Dark Reign 2's source | Whether they may be used isn't clear, or they're other programs; leaving them alone keeps the work clean-room |
| November 2026 | The reference has a sound card that's silent but keeps time (the emulator's DirectSound), not one that fails | With DirectSoundCreate failing, the missions wait for their speech for ever; the reference is for what the program does, so its sounds need to end, not be heard |
| November 2026 | What the reference needs of Windows goes into the shared emulator, each part tested on its own | Any other hosted game can use it, as LEGO Alpha Team's and Need for Speed III's needs went there before |
| November 2026 | The online service (WON) isn't rebuilt | It no longer runs; network play goes through Reluva's own |
| November 2026 | The missions run as the shipped DLLs in the emulator | Faithful by construction; the 213 exports are Reluva's native functions either way |
| November 2026 | Where the program's code and the original's measured flights disagree, the measured rates are kept | The code's banking and inertia give a slower turn and start than the flights showed; a factor is missing, not yet found |

### The missions

The campaign's 26 missions are DLLs calling 213 of the functions and
variables `Armada.exe` exports by name
([formats/install.md](formats/install.md#missions)). Reluva will provide
those under the same names and meanings. They run as the shipped DLLs in the emulator, calling Reluva's native
functions, as Elite Force's single-player DLLs run on `idtech3`:
faithful by construction, and little code. Rewriting each mission
natively, from its code and from playing it, would need no emulator,
but far more work.
