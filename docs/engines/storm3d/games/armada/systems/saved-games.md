# Star Trek: Armada: saving and loading a game

> **Status:** partial · **Code:** `src/engines/storm3d/play/saving.cpp`, `src/engines/storm3d/shell/saved_games_screen.cpp` · **Checked against:** Federation 1 saved and loaded in Reluva, carried on to its end · **Confidence:** the screens and the scripts' part from the code; what Reluva keeps of a mission Reluva's own

## Overview

A campaign mission can be saved from its game menu, outside a cut
scene, and loaded again from that menu or from the single-player
screen's Load Game. The screens are the program's; the file's head is
its own ([formats/saved-game.md](../formats/saved-game.md)), but what
follows is Reluva's: the program's form wants every kind of object's
fields, and there was no saved game of the program's to check one on.

## How it works

*(from the code)*:

- **The game menu** has Save Game only outside a cut scene (0x537020).
  A skirmish's has none: Surrender, the settings, Abort Mission and
  Return to Game *(confirmed: the original's, three minutes into one, in
  Reluva's emulator)*.
  Save Game opens the Save Game screen; Load Game the Load Game screen,
  whose Previous Menu goes back to the menu.
- **Save Game** (0x53eac0): `bitmaps\misc\loadbg.bmp`, "SAVE GAME"
  (`label.map`'s `save_game`) at (64, 6), ten rows of the saves there
  from (100, 61), 394 by 32 each, each showing its description; the
  scroll bar at x 614; the description's box, `wonlogin\wlstext.bmp`, at
  (100, 385), its text from (107, 392), 40 characters at most, at first
  the mission's name; Previous Menu, Save Game and Delete Game on the
  bottom bar. Save Game with a row chosen asks "Overwrite game?"
  (`save_over`) and, on Yes, saves over it; with none, it saves a new
  `s<n>.sav`. The screen stays, its list read again. Delete Game takes
  the save away, and the `.bmp` and `.trk` of its name if there are any.
- **Load Game** (0x53b8b0): the same screen with eleven rows and Load
  Game in the middle; from the single-player screen and from play
  alike. Load Game loads the save chosen as a mission is started, its
  loading screen first.
- **Loading** starts the mission's scripts afresh, then gives their
  variables back through their own load functions; the rules and the
  scripts that were running aren't saved, and every variable given back
  is marked changed, so all its rules are tested again (0x5431d0). The
  campaign's and mission's numbers are kept, so a mission loaded and
  won goes on to the next.

## In Reluva

- **The screens** as above (`SavedGamesScreen`). The saves are in
  Reluva's save folder for the game, `save\`, beside its `shell.set`;
  the install's own `save` folder isn't read.
- **What a save keeps**, Reluva's own choice: the map and the player's
  slot; each unit as it was made, in its order (its definition, player,
  colour and place), so that each is made again with the same handle;
  then everything that changes in play: the ships' moves and orders,
  every unit's shields, hull, systems, crew, weapons and special
  weapons, targets, cloaks, effects, holds and boarding parties, the
  builders' queues and sites, the freighters, the players' counters,
  tallies and research, the computer players, the relations, the
  wormholes and conduits, the asteroid belts' fields and their times,
  the people aboard, the markers, titles and objectives, the shots in flight, the explosions, whose shockwaves can
  do damage, the computer players' count of updates, the clock, and the
  scripts' variables as their own save functions write them. The camera
  and the selection are kept too. Not kept: what's only drawn (debris,
  shields' glows), a voice part way through, and anything in a cut
  scene, which can't be saved in.
- **Loading** starts the mission on its map, makes again the units made
  since, puts all that back, then gives the scripts their variables, as
  above; the clock goes on from where it was saved.
- **The program's own saves** list too, put in Reluva's save folder, and
  load (`ProgramSave`, `MissionView::loadProgram`): the campaign's
  mission by its numbers in the save, which name it by its place in the
  campaigns' list (so that list is read first, as the single-player
  screen reads it), started on its map, then each of
  its craft by the handle it was saved under, which a map's objects keep
  in a save: those the map made where they were saved, with their side,
  shields, crew, special energy and systems, and whether a script holds
  it (its `SpecialForces`, which the computer player won't send); those
  made since, made
  again, and so is a wormhole a script made (Assimilation's two, which
  aren't craft); the map's craft not in the save, gone, the crewless
  turrets and sensors among them (of the `sensor` class): without them,
  A Line in the Sand's 14 turrets at 750.5 came back 39 *(confirmed)*.
  A research pod goes back on its station's pod node, the one the
  station's own record names it at (the station keeps a pointer each
  of its `podHardpoints`, the pod its station's), and gives its side
  its research; A Line in the Sand's eight Borg pods at 1078.1 came
  back on their stations and were written again *(confirmed)*.
  Reluva writes its pods the same way, each an object of its own after
  its station, with an idle `StarbaseProcess`, as the program's are,
  so a pod counts as a unit in both games' saves.
  Without its research, the
  Romulan special ship loaded from the program's Assimilation save at
  886 had only its cloak to fire *(confirmed)*. The players'
  wormhole leave (`EnableWormholeTravel`) isn't among the record's
  fields the save holds, so a save loads without it *(inferred)*. Then the players'
  dilithium, crew and officers' limits, the computer players' files and
  whether they're on (a file's build list too, if it has one, as
  `AI_Team_Load_AIP` takes it *(inferred)*), the difficulty and the objectives, and the
  scripts' values given to their load functions, each the program's
  handle of a unit or object made Reluva's *(inferred: a value with the
  top bit set that's a saved handle)*. Each unit's AI process gives its
  alert, and where it was going (its order 3, or a wormhole's leg) or
  whom it was attacking (5, 7); the player's team's bit of the shroud
  marks seen each of Reluva's cells whose middle falls in a seen cell of
  the program's grid. An asteroid field on a belt goes on from its
  saved time and offset. Not read into play: the other orders (mining,
  building, repair, docking), the shots, explosions and effects, and
  the computer players' plans and maps. The program keeps no view;
  after loading, both games show the same one *(confirmed)*.

## Sources and checks

- The program's screens and its saving and loading, read in the
  disassembly at the addresses given.
- **Checked:** Federation 1 played to 107 seconds of its clock, saved,
  and loaded in another run: from the pass after loading, the scripts'
  every call, 224,000 of them, many counting units by where they are,
  was the same as in the run that went on unsaved. Saved again in the
  fight with the Borg at 503 seconds and loaded, it played on the same,
  77,000 calls, to the same win at 635.39.

- **The program's save loaded:** one the program made 61 seconds into
  Federation 1, in Reluva's emulator, loaded from Reluva's Load Game: the
  mission on, its counters and ships as saved, and its rules at once
  where the program's were, waiting for a starbase and watching the
  Enterprise and the Dominion's ships by their handles made Reluva's.
  That load showed Reluva had read the scripts' arrays' sizes as counts,
  four times too many bytes; now as bytes, Reluva's own saves of
  before can't be loaded.
- **Checked again after that:** Federation 1 saved in Reluva at 110.87
  seconds of its clock and loaded in another run: from the pass after
  loading, the scripts' every call to 168.8 seconds, 58,196 of them, was
  the same as in the run that went on unsaved (the first pass after
  loading tests its rules in another order, every variable marked
  changed); and Federation 1 played on unsaved to the same win at
  652.61.

- **The program's later saves loaded:** its stations' queues are taken
  up paid for, the time built so far from the save's `buildDoneTime`,
  which is the seconds still to go, not a time on the clock: A Line in
  the Sand's `byard219` had 129.85 to go on its Scimitar at 695.9,
  75.23 at 750.5 and 20.62 at 805.1 *(confirmed)*;
  freighters keep their station, cargo and round, ships at a station
  for repair or docked stay there, and a construction ship building a
  station goes on with it at its site.

- **Saved by Reluva for the program:** Federation 1, loaded in Reluva
  from the program's save at 237.9 seconds and saved 5 seconds on in the
  program's form, loaded in the hosted original from its Load Game and
  played on 65 seconds, the fight going on as in the run from the
  program's own save; loaded back in Reluva, at 242.9 seconds of its
  clock, too.

- **Both games run on from one save:** the program's second save of
  Federation 1 (237.9 seconds) loaded in the hosted original and in
  Reluva, each saved again in the program's form 56 and 116 seconds on,
  the two set side by side unit by unit (by handle, else by kind and
  nearest place). At 294 seconds the stations, the construction ship
  and the Federation's ships stood where each other's did, and their
  crews, systems and shields matched but for the fight's; the two
  Jem'Hadar sent at the base were there in both, once Reluva's chase
  went by the path planner ([combat](combat.md#in-reluva)).
  Left different:
  - The original's other four Jem'Hadar (Dom3 to Dom6), sent each to a
    point 400 to 650 away, were still on their way 56 seconds on,
    further from it than they'd started, each on a short planned way;
    Reluva's were there in 10 seconds. Nothing marks the terrain at
    those points. By 354 seconds both games had them attacking.
  - Reluva's Jem'Hadar fired a polaron torpedo at the Enterprise, which
    took its life support out and 254 of its crew over 20 seconds; the
    original's had their special energy whole at 294 seconds and the
    Enterprise lost 3 crew in all. Which system a torpedo takes is
    rolled, so this may be chance.
  - The freighter's round, and so the dilithium: 3200 against 3278 at
    354 seconds.

- **Federation 1 to its end, in both games:** the program played from
  the start with its four saves (237.9, 279.2, 343.8, 488.5 seconds),
  Reluva the same clicks, each save set beside Reluva's nearest. To
  344 seconds the stations, ships, crews, systems and dilithium matched
  but for the Jem'Hadar's wander and a freighter's round. The
  program's saves showed its orders as Reluva didn't write them: a
  freighter docking (8) near its station, and the Borg sent
  by `AI_Attack` are on the computer's attack (7); Reluva writes and
  reads both now ([the format](../formats/saved-game.md)). From 344
  seconds both games, the player giving no orders, had the script
  turn the Premonition's weapons off and destroy them, its life
  support too: in both its weapons stayed at nothing (the program's
  `RepairTimeLeft` never moved), its sensors mended at 4.5 seconds a
  point ([combat](combat.md)), the Borg cruisers were never hurt, and
  the Premonition was destroyed and the mission lost, at about 623
  seconds in the program and 620.6 in Reluva. Its crew came to 221 at
  579 seconds in the program and 238 in Reluva. Reluva had mended
  every system 2.25 times too fast and the switched-off weapons too,
  and so won.
- **The program's own load isn't play:** loaded from its save at
  488.5 seconds, the program's Premonition had its weapons whole 24
  seconds later (not by its repair, which would have taken 90) and won
  by about 561 seconds; the save holds nothing of a script's switching
  a system off, and loading drops it. Reluva's load has nothing to turn
  off either, so runs to compare start before such a call. What mends
  the weapons so fast after the program's load isn't known.
- **Federation 2 to its end, in both games:** the program played from
  the start, the player giving no orders, with eleven saves (99.1 to
  644.4 seconds), and again from its 317-second save with eight more,
  a save every 12.6 seconds; Reluva from the same saves. From each
  save the fights matched: from 99.1 seconds the same Son'a left at
  153 seconds. The hidden six of the second half didn't: in the
  program they roamed their paths for three minutes mostly clear of
  the Metreon gas, at worst grazing it (82 from a cloud's middle at
  382 seconds; none below 103 of 120 shields), where Reluva's
  path planner sent them through the gas, which burnt them (25 a
  second) to nothing by 545 seconds. The planner now takes a dear part
  only as dear, as the program's search does
  ([movement](movement.md#the-path-planner)), and a script's `Attack`
  on a point goes by its way: from the 317-second save Reluva's six
  follow the program's tracks (its Son'a battleship at 3977, 6073 at
  369.6 seconds, Reluva's at 3940, 6021 at 371.2) at full shields to
  their last attack. From the start, the program's last Son'a was
  still alive at 644.4 seconds and its win's scene had begun by about
  700; Reluva's last died between 602.3 and 617 seconds (617.6 before
  the standalone asteroid fields were made impassable), where it had
  been about 545 before. The last battleship
  *(confirmed)*: from the program's 589.8-second save, its script's
  attack (`sona6_attack`) took the nearest enemy at 596.1, a scout
  dead by 601.1; the program's ship fought on at the base from where
  it was, on what its alert took, until its sensors failed and it saw
  no one (at 613.9), when its attack stopped. The script then sent it
  roaming (`sona6_stop`, `Goto` ROAM4), and its attack rule fired
  again on the next hit (the cue values in the saves went back), but
  `GetNearestEnemy` found no enemy it could see, so `Attack` was given
  0 and refused it. The ship flew off, at 87 of 400 crew, and came
  back with the last attack at 631.5. Reluva ended the attack when the
  scout died, its stop test read stopped in the gap, and the script
  sent the ship at a cruiser, kept to its death; and its `Attack` with
  no target dropped the ship's order. Now the attack runs on, on its
  alert's pick ([mission scripts](mission-scripts.md)), `InStopMode`
  isn't true while a script's order runs, and `Attack` leaves the
  order as it was. The pace of the damage after *(inferred: from the
  hits logged in both games)*: the program's starbase hit first at
  596.09, its eight shots landing one by one to 597.07,
  and the ship stopped 310 from the turret (reach 300), which didn't
  hit it before 615. Reluva's starbase let the ship go each time it
  took it (its let-go measured from the middles, its pick between
  edges), its weapons reloaded only with a target, and its ship, loaded
  at 0 speed, came 45 behind; it stopped 274 from the turret, took a
  turret hit a second, and later went after the cruiser into the
  turret's reach. Each weapon now reloads all the time, fires from its
  hardpoint ([combat](combat.md)), a ship loads at its saved speed, and
  an attack without its target fights from where it is: from the
  589.8-second save Reluva's starbase hits from 596.5 to 597.5, the
  ship stops at 3614 (the program's 3618), its shields go at 606.5
  (the program's about 606), and at 608.8 it has 354 crew and only
  its weapons out (the program's 349 at 608.7). After that the rolls
  part: the program's volleys at 610 left it its engines, and Reluva's
  took engines, life support and sensors, so it couldn't leave for
  ROAM4 and a critical destroyed it at about 614.4 (with the turret
  the program had lost by 589.8 left gone, 346 crew at 608.8 and
  destroyed by 614.8 *(confirmed)*), with all its
  systems out and so its 29.5 percent of hits gone to critical.
  Since ships sent at a point stop their radius further out
  ([mission scripts](mission-scripts.md)), a Son'a battleship and a
  destroyer are still alive at 602.4, where the run ends, and the
  player still has both scouts *(confirmed)*. With the program's
  quadtree planner, a Son'a battleship and two destroyers are alive at
  the end, and the player keeps both scouts *(confirmed)*. The first
  wave sets off as the opening ends, which waits on five voices in
  turn. Each reads done a second after its sound in the program
  ([mission scripts](mission-scripts.md)), so the program's wave set
  off about 5 seconds after Reluva's (`Attack` at 92.1 seconds). Now
  Reluva's sets off at 97.2 seconds, its opening's first `Goto` at
  44.3 where the program's comes 43.8 after the mission starts
  *(confirmed)*.
- **Vendetta, in both games:** the program played from the start, the
  player giving no orders, with saves at 54.8 and 79.4 seconds;
  Reluva the same, saving every 5 seconds after the opening. The
  game's clock stood still through the bridge talk (`PauseSimulation`
  skips its step, 0x43db04) in both, and the opening ended at 46.4
  seconds in Reluva. At 54.8 seconds the program's Worf had 403 of 700
  shields and 92 crew, Reluva's 324 and 95 at 54.6; with its shields
  gone Worf was down to 16 crew at 79.4 seconds in the program, 11 at
  74.9 in Reluva, and lost. Before, Toral fired his launcher at Worf
  in the talk ([combat](combat.md)), which the program doesn't. With each weapon fired from its hardpoint nearest the target
  ([combat](combat.md#reloading-and-range)), Worf has 38 crew at 69.8
  and is lost by 72, where he had 17 at 74.7 before; the program's had
  16 at 79.4 *(confirmed)*.
  Played on from the program's 54.8 save, Reluva's Worf had his
  shields gone at 63.3 and was lost about 77; the program's had his
  until about 66.7, and 47.7 crew at 72.6. The program's Toral and
  destroyers missed Worf about three times in ten with their photons
  and pulses, Reluva's never: Reluva counted the stopped Worf as
  stopped for the shot's chance, and pulse.odf's 0.5 for a stopped
  target took it past 1. The program's speed state for a ship fighting
  in place is the slow one, which adds nothing
  ([combat](combat.md#hit-chance)). With it, Reluva's Worf keeps his
  shields to 68.7, then loses 34 crew in 6 seconds, the program's 35.
  He's left 29 at 79.7, where the program's had 17.6. The two
  seconds' gap is the rolls: in the program 14 hits past the
  ordnance's threshold cost crew while his shields held, in Reluva 9
  *(inferred)*.
- **Dark Omens, in both games:** played from the start with no orders,
  saved each 55 seconds in the program to 1125.6 and each 30 in Reluva
  to 1319.0.
  Its starbase starts at the map's 2875 shields
  ([bzn](../formats/bzn.md)) and both have it 3546 to 3567 at 135
  seconds; the crewless fleet has no order in both saves. The first
  wave's two Borg, sent at the Enterprise, shoot a crewless scout on
  their way in both ([combat](combat.md)) and die near the base about
  394 seconds; the third, three cruisers, reaches the base about 735 and
  is beaten; the five captured ships, after 760, fall with the derelicts
  they pass. At the end both had 17 of their 23, the program a
  `fcruise1` more and Reluva a `fspecial`, and the Borg the same ships
  and stations; one of the third wave's
  Borg cruisers was left the program's wreck, crew gone, where Reluva's
  was destroyed. With computer ships firing specials on their way
  ([combat](combat.md)) Reluva's saves part from 778.1 to 908.4, a
  `fdestroy` and the `fscout` lost sooner, and come back the same by
  938.1 *(confirmed)*. The Enterprise and the base were never in danger in
  either.
- **To the Gates of Sto'Vo'Kor, in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 451.9 and
  each 30 in Reluva. The crew grows 4.37 a second in both, the base's
  planet's ([play](play.md#the-crew)); the miner's order turns from
  mining to docking near its station and back
  ([the format](../formats/saved-game.md)). The Borg's first raids
  wear on a disruptor cannon by the mining station in both. Played on
  from the program's save at 288.1 seconds, saved each 7.6, the wave
  of four cruisers lost its two `bcruise1` to the cannons; the
  two others stood by the station, guns on the cannons firing at them
  and assimilators on its crew, 218 to none by 312.8, when it fell
  derelict, shields gone, and was shot apart by 335.6. Reluva's hunters
  chased the miner past the cannons and never assimilated, the pod
  that gives it never built; with the hunt fighting what's in reach
  ([mission scripts](mission-scripts.md)) and the pods built
  ([computer player](computer-player.md)) they take on the cannons and
  drain the station's crew too, but only one cruiser lived to, and the
  cannons destroyed it with the station's crew at 112. The script's
  four "killer" cruisers, sent at the base when its 600-second timer
  runs, are destroyed by the base's defences by about 720 seconds in
  both, the program's by an eastern way, Reluva's more directly. To
  843.6 seconds, where the program's run was stopped, the Borg had
  the same ships and stations, type for type, in both in an earlier
  Reluva run; the program counts its four pods as units, Reluva its
  research only. Played again from the start in Reluva, saved each 25
  seconds or so to 1359.8 with units placed by their models' middles
  ([computer player](computer-player.md)) and the standalone asteroid
  fields impassable ([movement](movement.md#the-path-planner)), the
  player's side lost a cannon by 306 and a sensor by 537, the first
  raid's cruisers all destroyed by 387, and the mining station only by
  1359.8, the freighter not at all. The program's Borg had
  destroyed the station by 342.7 and the freighter by 397.3, for one
  cannon, by 451.9. The rules for taking a unit are the same in both:
  an assimilator takes crew only, leaving a unit without any derelict,
  and only a party that lands takes it over ([combat](combat.md));
  it's the Cube, with its holding beam, that boards. The program's
  first Cube, built by 178.9, left by 233.5 and was shot apart by the
  cannons at (3340, 770), some 2,400 from the station, by 320.4,
  before any party could go over *(confirmed)*. With an escort goal
  keeping its pairings as its ship moves
  ([computer player](computer-player.md)), Reluva's, built by 182.9,
  leaves by 286, goes round by the east to the same cannons and is
  shot apart there by 487 *(confirmed)*. With a beam that is on left
  on ([combat](combat.md)), Reluva's cruisers drain the station from
  250 crew at 256.1 to 46.8 at 306.3, and it is destroyed by 336.3, as
  the program's by 342.7; the Cube, that run, reaches the cannons by
  563.2 and is shot apart by 637.8 *(confirmed)*. The freighter,
  drained to 31 crew and docked where the station was, is still the
  player's at 1359.8, where the program's Borg destroyed it by 397.3.
  It's the cruisers that differ. An assimilator costs its ship its 40
  energy a second in both, and stops when the energy is gone (0x4d3be0)
  *(from the code)*. Sent by the script at the station's point, the
  program's pair stopped by 288.1 at (1218, 563) and (1237, 499), about
  273 from it, then went round its north to (946, 362) and (838, 370) by
  about 308, draining the freighter out of the cannons' reach, their
  shields whole (memory read each 5 seconds) *(confirmed)*. Reluva's
  stop at (1117, 633) and (1180, 561), 231 and 237 from it, on the
  straight way in, under the cannons: one is destroyed by 306.3, the
  other drains the station, then the freighter a second at a time as
  its energy comes back, and is destroyed by 386.6 *(confirmed)*. The
  program goes Reluva's way too: played on from its own save at 288.1,
  its pair went in to (1033, 606) and (960, 551), lost their shields by
  320.4 and were destroyed by 335.6, and the freighter was the player's
  at 373.6 with 57.6 crew *(confirmed)*. A ship sent at a point stops
  its own radius further out in the program
  ([mission scripts](mission-scripts.md)); so stopped, Reluva's pair
  still come in under the cannons, one destroyed by 306.3 and the other
  by 386.6, the station left 5 crew and the freighter untouched
  *(confirmed)*. The way in differed: the program's planned way, read
  in its memory, goes by (2000, 2000), (1500, 1150), (1300, 700) and
  (1100, 500) to the station, east of the straight line. With the
  program's planner, and its stations and cheap nebula marked in the
  terrain as the program marks them
  ([movement](movement.md#the-path-planner)), Reluva's cruisers come
  that way: by 286.1 they stand at (1195, 587) and (1287, 585), east of
  the station, as the program's by 288.1. The station is destroyed by
  336.3, as the program's by 342.7; the freighter, drained to no crew
  by 306.3, is the player's still at 1359.8, its crew grown back, where
  the program's Borg destroyed it by 397.3 *(confirmed)*. Neither
  side's base is in danger, and without the player's orders the Borg
  are never all destroyed, so the mission doesn't end.
- **Enemy Within, in both games:** played from the start with no
  orders, saved each 55 seconds in the program to 838.3 and each 30 in
  Reluva. The two clocks agree: the program's save at 131.1 seconds
  has the rebels' ships where Reluva's script clock puts them at
  131.3. The crew grows 3.5 a second in both; the rebels' raids take
  the same sensors (16 to 15 to 8, then none by 350 seconds),
  and the Avenger comes 650 seconds after the opening, at about 731 in
  both. The third wave, sent at Martok's base, lost a battleship and
  two cruisers in the program, a battleship and one in Reluva; the
  program's fired on the base (6000 to 4367 shields by 567.9), Reluva's on a construction
  ship beside it. From where Reluva's battleship took its target the
  ship's edge was 182 away and the base's 188, both measured with
  half their models' boxes' diagonals; the program's radius, its
  +0x60, is the model's sphere through its farthest vertex, larger for
  the base, which would have it taken *(inferred)*. Five destroyers then wear the
  Avenger down by Martok's base while two battleships fire on the
  base; the Avenger's crew is gone by about 841 seconds and the
  mission is lost with it, at about 854 seconds, in both
  *(confirmed)*. With weapons reloading idle and fired from their nearest
  hardpoints ([combat](combat.md#reloading-and-range)), Reluva's third
  wave fires on the base, as the program's does: 6,000 down to 5,298 at
  597.6, 958 at 728.1 and 163 at 748.1. The base is destroyed soon
  after, and the mission is lost at about 760, before the Avenger falls
  *(confirmed)*. With explore goals tested at the plan
  ([computer player](computer-player.md)) the saves part by 115.3,
  and the player keeps the base, the Avenger and both
  construction ships to 828.3, as the program does to 838.3; there
  the rebels have nine battleships, eight cruisers, two of the other
  cruisers and five destroyers, the program's nine, six, two and four
  *(confirmed)*.
- **A Good Day to Die, in both games:** played from the start with no
  orders, saved each 55 seconds in the program to 1116.0 and each 30
  to 60 in Reluva to 1189.9. The crew grows 3.5 a second in both, and the
  rebels build to the same list (`k4d.aip`, then `k4o.aip`), the
  program counting its research pods as units, Reluva its research
  only. The script's three attacks match: their destroyers are lost by
  the player's base between 460 and 570 seconds in both, and the
  third, three destroyers, a Vor'cha and two Suqqa sent at
  about 700 seconds, is destroyed by 780 in both, loading `k4o.aip`
  by 730. After that the rebels sit at home in both, building: by
  1116 in the program seven destroyers, two of each cruiser, two
  battleships and the special ship, and by 1189.9 in Reluva the same
  with eight destroyers *(confirmed)*. The player loses nothing in the
  program. In Reluva the player's freighter had mined from the start,
  where the program's stands idle by the base all game
  ([mining](mining.md)); the rebels went after it and the ships near
  its moon, taking the freighter by 316 and the mining station by 396.
  With it idle, and an escort goal keeping its pairings as its ship
  moves ([computer player](computer-player.md)), Reluva's player loses
  nothing either, in a run saved each 30 seconds to 1249.8, and the
  rebels' scout stays at (2156, 2398) all game, as the program's does
  *(confirmed)*. Taking each new cell of an escorted ship as a new goal,
  Reluva's rebels had their cruisers and scout, paired with the attack
  on the yard's cell at (2600, 1000), take a destroyer and the yard by
  953.2. With the program's path planner
  ([movement](movement.md#the-path-planner)), in a run saved each 30
  seconds to 1189.9, Reluva's rebels take the yard by 928.8 and then
  reach the moon: the mining station by 1059.3, the freighter by
  1079.5 and the sensor by 1159.8 *(confirmed)*, where the program's
  player loses nothing to 1116. Letting go of a derelict target (below)
  keeps the sensor to 1249.7, the run's end; nothing else changes
  *(confirmed)*. The runs part at about 300 seconds.
  In both, two rebel destroyers go through the wormhole by their home
  and on to the player's base. The program's first is left there with
  no crew at 351.7 (`8001001d`, at 2264, 870) and its partner
  destroyed. Reluva's both die, the first with 24 of its 40 crew left
  *(confirmed)*. Which of a hull's hits and its crew's runs out first
  is down to the rolls. Left as the program's, crewless and no longer
  hit (a change made only for the test), in a run saved each 60
  seconds to 1129.8, Reluva's player keeps every station: two rebel
  cruisers come at about 928 and die, and nothing more comes
  *(confirmed)*. That run let go of derelict targets as below; in a
  first try without that, the player's base and destroyers fired at the
  derelict from then on, where the program's go idle. The alert tests
  the target it holds as it tests one it picks (0x42e070), and that
  test passes over a derelict for a player not taken for a computer
  ([combat](combat.md)), so Reluva now lets go of one too. Without the
  derelict, the rebels' scheduler sends five ships at about 851 to the
  attack on the player's lone sensor array at (3400, 600) (3,625, its
  value, no strength wanted), and they take the yard on the way,
  then the moon's stations *(confirmed)*. Reluva's first raider is
  destroyed in one volley from the base: eight shots of about 21, the
  last two of its shields, five on its hull at about 3 crew each, then a
  roll of 0.990, past the systems' 29.5 and the hull's 55, a critical
  *(confirmed)*. The program's `Bop2T` came out with its five systems
  out and no crew, which life support's drain does once it's out, at 2%
  of the crew a second and one more ([combat](combat.md)). Reluva took
  only the 2%, so its ships were never drained to none. With the
  program's drain the first raider still dies to that roll, but a
  destroyer of the second attack (`8001001c`) is left crewless by the
  base by 547.1 and stays there, and the rebels never take the yard:
  in a run saved each 30 seconds to 1249.7 the player keeps all it
  had, the program's list at 1116 *(confirmed)*. With weapons reloading idle and fired from their nearest
  hardpoints ([combat](combat.md#reloading-and-range)), the saves part
  from 390. By 878.6 five rebel ships, at about (2600, 1100), fire on
  the player's yard from out of the base's reach, and it's gone by
  928.8; the rest the player keeps to 1249.7 *(confirmed)*. With shots
  rolled by the program's speed states ([combat](combat.md#hit-chance)),
  the rebels reach the moon again: the yard by 928.8, the mining station
  and freighter by 1059.3 and a destroyer by 1129.8, in a run saved each
  30 seconds to 1320 *(confirmed)*. The moon is lost because the first
  raid's destroyers both die, where the program's first run left one
  crewless by the base. Played with four other seeds for the shots'
  rolls, Reluva destroys both raiders by 416.6 every time, within about
  four seconds of their shields going, with 34 to 39 of their 40 crew,
  and the rebels take the yard by 928.8 and then the moon's stations
  *(confirmed)*. The program's raiders go otherwise from one run to
  the next: a second run, saved each 6.5 seconds from 248.6, had
  `Bop2T` destroyed by 335.9 and `Bop1T`, its shields at -8.45, down
  from 40 crew to 16.5 by 342.4, and played on, destroyed by 348.9,
  both raiders gone as in Reluva *(confirmed)*. So whether one is left
  crewless, and the moon kept, is down to the rolls in the program too;
  one run of two left one. With a hunt picking its target by the program's survey
  ([computer player](computer-player.md)), in a run saved each 30
  seconds to 1249.7, the rebels' late ships go for the lone sensor
  array, gone by 953.1, and leave the yard, the moon's stations and the
  freighter, which the player keeps to the end *(confirmed)*.
- **Gray Eminence, in both games:** played from the start with no
  orders, saved each 55 seconds in the program to 1113.9 and each 30
  in Reluva to 1309.7. The player has no starbase, so the crew stays
  at 4000 in both. The Romulans build to the same list in the same
  order: four scouts by about 300 seconds, destroyers and cruisers by
  350 to 370, a battleship by 450, the special ship by 520 in Reluva
  and by 568 in the program, their crew back at its 10000 after each;
  the program counts its research pods as units, Reluva its research
  only. Nothing attacks the player's ships in either by the end, and
  without orders the mission doesn't end *(confirmed)*.
- **Cloak and Dagger (`rom2`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 983.2, where
  its run's time ran out, and each 30 in Reluva to 1285.5. The
  Klingons' crew grows 3.5 a second in both (2692 at 55.0 in the
  program, 2725 at 50.1 in Reluva); they build the same list, two
  Vor'cha between 549 and 653 seconds and the special ship by 710 in
  the program and by 754 in Reluva, the program counting its research
  pods as units, Reluva its research only. The player's ships stay
  where they started, with the same shields and crew, in both; the
  script waits on a spy pod the player builds, so without orders the
  mission doesn't go on *(confirmed)*.
- **Call to Power (`rom4`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 1070.1 and
  each 30 in Reluva to 1259.3. The crew grows 3.5 a second in both;
  the Cardassians' first three destroyers are out by 305.6 seconds in
  both, and their and the Ferengi's fleets grow alike (three
  battleships, five to seven destroyers, eight to ten Ferengi ships).
  The program's Cardassians raid the player's base from about 470
  seconds, a battleship and destroyers at a time: the Suqqa is lost by
  524, a cannon by 688, the other by 742, the Vor'cha by 797, three of the
  four scouts by 906 and the mining station between 1015 and 1070; the
  base holds *(confirmed)*. Reluva's raided alike while the player's
  freighter mined, but with it idle, as the program's is
  ([mining](mining.md)), they don't: its Cardassians explore no further
  south than about 2,500, and the player loses one destroyer, by
  1119.1, in a run to 1318.5 *(confirmed)*. Their goals on the
  player's base match the program's in priority and the strength each
  wants (240 for the mining station's cell), once units are placed by
  their models' middles ([computer player](computer-player.md)); but
  only their four destroyers bid for them, too weak for any, and the
  battleships built after, paired with nothing as they left their
  yards, explore. In the program's memory loaded from its save at
  360.25, a battleship and two destroyers took the mining station's
  cell; loaded from 251.1, its battleships built after weren't paired
  with the base's goals either, and nothing was sent by about 460
  *(confirmed)*. What sends it in its own run is a battleship's explore
  goal found done at a plan ([computer player](computer-player.md)).
  With a hunt picking its target by the program's survey
  ([computer player](computer-player.md)) the saves part from 476.5,
  only in the Ferengi's numbers, and the player keeps every unit to
  1331.6, where the run before had lost the mining station by 1089.2,
  as the program's is lost by 1070 *(confirmed)*. The Ferengi come one
  or two at a time from the west along the base's south side, hunting
  as they reach it. In the program the Cardassian raids have by then
  destroyed both turrets (the one by the mining station, at (5388,
  6050), between 742 and 797), the cruiser by 797 and the freighter's
  crew by 906; from 960 a Ferengi and a Cardassian destroyer, on order
  7, stand east of the mining station, out of the base's reach, and
  wear it down, the only enemy their survey finds there. Reluva's
  Cardassians don't come south, so its player keeps the turrets and
  cruisers; the survey sends the Ferengi at those, a turret and the
  cruisers in reach and the turret by the station first met in the
  grid's rows, and they die by the base. The run before had held a
  Ferengi on the mining station from 749, the turret beside it alive,
  which the program's survey doesn't. The station is lost or kept by
  the Cardassian raids *(confirmed)*. With explore goals tested at the
  plan as the program does, Reluva's Cardassians raid from about 448,
  where the program's go at about 440: the first three die at the
  base by about 531, and the raids after take a cannon by 607.0, the
  mining station by 657.2, the other cannon by 808.0, the Vor'cha by
  858.2 and the Suqqa by 888.2, where the program's take the Suqqa by
  579, the cannons by 742, the Vor'cha by 797 and the station by 1070.
  Reluva's four scouts live *(confirmed)*. In the 20 missions' reruns
  with it the saves change in eleven: here, Enemy Within, Unholy
  Alliances, Assimilation and A Line in the Sand (each above or
  below), and a little in To the Gates of Sto'Vo'Kor, A Good Day to
  Die, Resurrection, Dark Omens, Federation 2 and Once and Again
  *(confirmed)*.
  With a hunt keeping a ship's move and the jammer's and Myotron's
  scores as the program's ([computer player](computer-player.md),
  [combat](combat.md)), the saves part here at 528.3, a Cardassian
  destroyer lost sooner, and the player keeps its two cruisers and a
  turret to 1331.6. In the 20 missions' reruns with them the saves
  change in seven: here, To the Gates of Sto'Vo'Kor, A Good Day to Die,
  Resurrection, Unholy Alliances, Assimilation and A Line in the Sand.
  Counted against the program's saves, the units the two games differ
  by go from 32 to 22 in To the Gates of Sto'Vo'Kor, 117 to 96 in
  Unholy Alliances and 1 to 0 in Resurrection, and from 73 to 88 here,
  254 to 277 in A Line in the Sand and 277 to 286 in Assimilation,
  whose Locutus lives *(confirmed)*.
  With a hunter that has a target dropping its move, unless a weapon
  of its is aimed at places ([computer player](computer-player.md)),
  the saves change again in four: the units off go from 22 to 33 in To
  the Gates of Sto'Vo'Kor, 88 to 84 here, 96 to 117 in Unholy Alliances
  and 277 to 278 in A Line in the Sand, where the player now keeps its
  mining stations (below). Assimilation keeps its Raptor's flight and
  Locutus's crew, 1,457 at 1069.8 *(confirmed)*.
  With freighters turning by their own files and ships kept out of
  moons ([movement](movement.md)), Reluva's runs of the 20 missions
  from the start to 1327, set beside the same runs without it, part in
  each mission with freighters, and in five in what's lost: here, A Good
  Day to Die (a Klingon scout and destroyer more, by 928), Unholy
  Alliances, Assimilation and A Line in the Sand (below). The
  freighters bring fewer loads: 104 to 95 in Gray Eminence, 63 to 54 in
  The Gauntlet, 81 to 72 in Unholy Alliances. Here the raids take
  what the program's take: the cruisers by 569 and 1016, the turrets by
  578 and 625, the freighter by 599, the four scouts by 615 (three by
  906 in the program) and the mining station by 801 (1015 to 1070 in
  the program), where without it the scouts and a cruiser live
  *(confirmed)*.
  In the program's run remade with the current host, saved each 44.3
  seconds from 598.2 to 1085.5, the first raid, a battleship and two
  destroyers sent at (5800, 6200), takes the Suqqa between 512.7 and
  518.7 and the west cannon between 584.7 and 590.7; the cannon by the
  mining station goes between 864 and 908 and the station between 908
  and 952, and the freighter, the four scouts and the Vor'cha live to
  1085.5 *(confirmed)*. Reluva's raids, with ships pushed apart by
  their shields' ellipsoids ([movement](movement.md)), take those and
  the freighter, the scouts and the Vor'cha too. The two part at the
  first raid's hunt. Both walks give the battleship order 7 once it is
  within its rangeScan, 500, of the goal's point (0x4108e0): the
  program's at (5432, 5917), 464 off, at 503.9, Reluva's at (5477,
  5863), 467 off *(confirmed)*. From the program's place the Suqqa,
  with 8 shields left, is 496 west, inside the survey's square: the
  most dangerous there and the first surveyed, its row of cells first,
  so Reluva's pick, given the program's memory at that moment, would
  take it too *(inferred)*. Reluva's battleship comes in 45 further
  east, the Suqqa out of its square, and fights the cannon by the
  station, which the program's raids leave to the last. So the losses
  turn on where the raid comes in, not on a rule of the walk or the
  hunt. Sending a computer's formations again at each walk, as the
  program does (0x47cb10), moves this run's battleship but not the
  losses (31 units off the program's saves, against 33), and puts A
  Line in the Sand further off (176 against 128), so Reluva leaves a
  ship already on its way *(confirmed)*.
  Followed in the program's memory each second, by the scripts' clock
  (the one 0x6629c4 holds, 12.8 seconds behind Reluva's mission clock
  in its log), the raid's ships are the same in both: the battleship
  built at the south yard and the destroyers from it and the far yard.
  They're built when Reluva's are, the battleships out at 370 to 375
  against 371.2, each yard starting the next the moment its last is
  out, the Cardassians' 50,000 dilithium never short *(confirmed)*. The
  battleship explores (5400, 3000) from about 411 (414 in Reluva) and
  is sent at (5000, 1800) at 421 (425); given the walk's hunt there, 461
  from the goal's middle, the program's stops at once at (5160, 1382),
  where Reluva's flew on to (5095, 1564), stopping within its reach less
  50 of its way's end. Stopped as the program's (A Line in the Sand, below), Reluva's stops
  at (5149, 1427) at 428 and is sent on at 440, as the program's at
  434; the games part again after, Reluva's taking one more explore
  goal. Its saves come 27 units off the program's, against 33; A Good
  Day to Die's rebels lose 21 units, not 32; and A Line in the Sand
  goes from 128 to 151, its Borg taking the player's cannons sooner (4
  left at 788.2 against 9) *(confirmed)*. That comes of their raid on
  the player's west start, through the transwarp gate at 396.9 where
  the program's is through at 402.9: the program's hunt there, its
  most dangerous cannon (1015, 5174) out of its weapons' reach less
  50, goes for the first surveyed, the cannon at (1223, 4691) *(inferred:
  it heads that way and stops 244 from it, and that cannon falls to
  155)*, where Reluva's, that cannon already dead, took one at
  (1229, 5177) and the next *(confirmed)*. Through the gate at the ships' impulse speed, as the program's
  go ([wormholes](wormholes.md)), the raid comes 2 seconds from the
  program's and A Line in the Sand's saves 115 units off *(confirmed)*. The program runs its
  computers about 134 updates a second in this mission, 121 to 153
  between dumps, where Reluva counts 86, the skirmish's
  ([computer player](computer-player.md)) *(confirmed)*.
- **The Gauntlet (`rom3`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 1050.8,
  where its run's time ran out, and each 30 in Reluva to 1300.0. The
  script sends Borg ships from one point east of the player's fleet,
  three destroyers first and then a wave each 230 to 300 seconds; each
  goes for the Omega ship and the player's ships around it destroy it.
  The first three were out by 68.0 seconds in the program and by 75.3
  in Reluva, the third wave's cruisers at 559.4 in the program and by
  563.1 in Reluva; between waves no Borg ship lives to the next save in
  either. The script puts
  every ship it builds on the path's one point, and the program's
  three were apart by about 60 at 68.0 while Reluva's were still on
  top of each other at 75.3. Nobody else attacks: the Klingons build
  and research only, the player loses no ship, and the Omega ship's
  hull is whole in both by the end (its shields 235 in the program,
  341 in Reluva, from the last wave's timing). Without orders the
  mission doesn't end *(confirmed)*.
- **Unholy Alliances (`rom5`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program and each 30 in
  Reluva. The Klingons and the Borg fight each other from the start in
  both, with like losses (the Klingons' cruisers down from ten to six
  or seven by about 236 seconds in both) and the Klingons' crew alike
  (7754 at 72.7 in the program, 7984 at 78.4 in Reluva). The script's
  timer, started as the opening ends, sends five Klingon cruisers and
  two destroyers for Sela's warbird 300 seconds on; in both they are
  on it by about 495 seconds (1218 of 1500 shields left at 492.4 in
  the program, 870 at 496.0 in Reluva, none at 520.4), the warbird is
  destroyed, the script shows "SELA'S WARBIRD HAS BEEN DESTROYED" and
  the mission is lost, at about 525 seconds in Reluva, as before the Klingons' and
  the Borg's walks tested their explore goals on each other's steps
  ([computer player](computer-player.md)) *(confirmed)*. Before that the
  program's player cruisers and the warbird had moved a little and one
  cruiser had lost half its shields by 454.9, while Reluva's stayed
  where they started, whole; what they answered isn't followed here.
  In the runs since, the attack keeps to the program's times: the five
  cruisers and the destroyer are built by 345.7 in the program and by
  336.4 in Reluva, gathered by (300, 900) and sent at the warbird, its
  shields at 1,218 at 492.4 in the program and 1,006 at 496.0 in
  Reluva, none at 520.4, and the mission is lost before the next save
  *(confirmed)*. A run whose last save is at 470 of the mission's
  clock, as the reruns' are, ends before they reach it. The program's
  Klingon special ship goes with two cruisers for the player's start
  at (1000, 200) as the opening ends, while Reluva's went for the Borg
  base and died there by 185.6: in the program the Klingons' walks
  find every attack on a base done, by the grid the Borg's plan left
  ([computer player](computer-player.md)) *(confirmed)*. The three
  are the program's because of the bids' order: `kcruise28`'s bid tied
  with a destroyer's, and its list keeps ties as they were
  ([computer player](computer-player.md)). And the two cruisers, behind
  the special ship as they set off, close on it at their own speed, 80,
  as the program's do, so `kcruise28`'s bid stays ahead of a third
  cruiser's ([movement](movement.md)) *(confirmed)*. With both, in
  Reluva the three go for the start together, at 45, as in the program,
  where before `kcruise28` went alone and was lost. There the
  program's cruisers, read in its memory every half second from 110
  of the scripts' clock, were on order 7 at `rcruise1257` from 400
  out, their alerts on Sela only till it came in reach, and stopped
  in reach of it: the first enemy their survey found, the map's grid
  going by rows of z, its cell before the scouts', `rcruise1258`'s
  and Sela's ([computer player](computer-player.md)) *(confirmed)*.
  Reluva's hunt took the first by unit number, `rcruise1258`, then
  Sela in reach, who lost 771 shields by 225.9. Surveying as the
  program does, Reluva's three go for `rcruise1257`, down to no
  shields and 103 crew by 183.6, where the program's had 11 and 103
  by 181.9; Sela is untouched till the late attack. Reluva's lose
  the special ship by 171.6, `kcruise28` by 180.6 and `kcruise10` by
  193.9; the program's special ship leaves at 50 with 88 crew and
  lasts past 291.1, where Reluva's turns for home at 157 and goes
  back to its hunt, which isn't followed here. Sela is destroyed by
  522.9 and the mission lost, as in the program by 520.9.
  With explore goals tested at the plan
  ([computer player](computer-player.md)) the saves part by 132.7, in
  the Klingons' and Borg's numbers away from the start; the fight
  there comes out a little otherwise, and `rcruise1257` and a scout
  are lost by 185.6, where the program's cruiser, with 101 crew,
  lives past 236.5 *(confirmed)*. With hunters dropping their move
  on a target the cruiser and both scouts are lost by 185.6, by
  plain weapons, the special ship firing no special. In Reluva Sela
  chases the special ship from 148.6 and crosses z 400 into the next
  cell a second on: the Klingons' attack on the player's start, by
  the cell's ships and threat, drops from 7350 to 5350 (needing 300,
  not 428), and the three, bidding 6450 for the attack at
  (5000, 1400), turn for home, then back to hunts when the goals
  shift again; on those hunts, standing, they kill all three. The
  program's Sela crossed too, to (1230, 414) by 181.9, with its
  raiders still on order 7 by the start then: whether its plan let
  the attack go is not known, the attack at (5000, 1400) being 4550 or
  6450 from plan to plan as the Borg fight there. Played again in
  the host as it is now, four runs, the program comes out the same
  in each, but not as the saves above, made with an earlier build of
  the host: its special ship is at (922, 1697) at 181.9, not
  (970, 1508) by 127.3, and reaches the start some 60 seconds after
  Reluva's. Read in its memory each 2 or 3 seconds from 127 to 264
  of the mission's clock, the special ship stops at (943, 428) by
  211, 240 from `rcruise1257`, and is lost by 243.6; Sela, moving
  from 206.9 as it closes, stops at (1169, 397) by 209, 3 short of the
  cell's edge, and the attack on the start keeps 7350 throughout, the
  attack at (5000, 1400) at 4550 or 6450 *(confirmed)*. Reluva's Sela
  stops at (1181, 400), its target further north as it set off, and
  so crosses. The rule is the program's; which side of the edge Sela
  ends on is a matter of a few units.
- **Resurrection (`borg1`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 898.8, where
  its run's time ran out, and each 30 in Reluva to 1308.3. The
  Dominion has twelve destroyers out by about 135 seconds in both and
  three more battleships, six in all, between 462 and 517 in the
  program and between 466 and 496 in Reluva. Its crew grows 3.5 to 3.6
  a second in both to the 99999 it can hold, by 407 in the program and
  by 345 in Reluva, which had about 250 more at 135 seconds. Both lose
  a destroyer or two near 550 seconds and build them again by about
  600. Nothing attacks the player's Borg ships, which stay as they
  started, and without orders the mission doesn't end *(confirmed)*.
- **Assimilation (`borg3`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 1104.5 and
  each 30 in Reluva to 1069.7. The Romulans build up alike. Their first
  raid is the script's wave of two cruisers and two destroyers
  (`send_attack_wave_1`), let go at the wormhole and sent with
  `AI_Attack`. Their computer pairs the ships with the goals around
  them, exploring among them, but its walks find those done, by the
  grid of steps from cells seen that another computer's plan left
  ([computer player](computer-player.md)), and give the ships new
  squads. Those take up the attack on the Klingons at (9000, 9000),
  whose way passes the player's Borg fleet. In the program the wave
  reaches the fleet between 231 and 285 seconds and is gone by 340, at
  the cost of a Borg cruiser. In Reluva it's there by 236 and gone by
  286, and the cruiser lives. The Romulan ships at home find no way out of
  their ring of asteroid fields ([movement](movement.md#the-path-planner))
  until the script's sixth wave lets them through the wormhole, 1720
  seconds after the opening ([wormholes](wormholes.md#in-reluva)), and
  stay there in both. In the program the second raid is the script's
  second wave, at the fleet by about 558; the program loses its other
  cruiser between 886 and 941 and keeps its construction ship and
  destroyer to 1104.5. In both, the second wave, let go by the
  wormhole's far mouth, goes on when the attack its ships were sent to
  is found done at a plan and they're made a squad of their own
  ([computer player](computer-player.md)). In Reluva it's at the fleet
  by 563.1 and gone by 667.7, and the third, at the mouth from 838.7,
  is at the fleet by 918.9 and gone by 943.2. A Borg cruiser falls to
  145 of 375 there but lives, so the fleet is whole at 1069.7
  *(confirmed)*. With weapons reloading idle and fired from their
  hardpoints ([combat](combat.md#reloading-and-range)), Locutus, 300
  from a Romulan cruiser's middle, never fired while each weapon fired
  from the first hardpoint listed: the third wave was untouched, and
  Locutus was destroyed by about 970 and the mission lost. Fired from
  the hardpoint nearest, the fleet is whole to 1260, but the Romulan
  special ship's Psychonic Blast (`gpsyblst`) took Locutus's crew
  from 1,449 at 889.1 to 356 at 943.4, where the program's lost 13 by
  995.3. Reluva's ship, on its way to the fleet, bid for nothing till
  it stood or hunted, so had all its energy for two blasts. The
  program's bids on its way, once within 750 of where it's going
  ([combat](combat.md)), and spent its 1000 on the Holo Emitter; from
  its save at 886 in both, the program's blast took Locutus's crew to
  727 by 943.8, Reluva's to 731 by 941, on its 400 recharged. With the
  Romulan yards' builds loaded as the seconds still to go (they had
  finished at once, a warbird and a cruiser more), Reluva's Locutus has
  728 crew and 503 shields at 943.8, the program's 727 and 406
  *(confirmed)*.
  Bidding so, and over the square of its `rangeScan`, Reluva's ship
  fires before it's there, and Locutus has 1,424 at 1260
  *(confirmed)*.
  Played on from its save at
  1104.5, the program loses the mission before the leave comes. The
  fifth wave comes out of the wormhole's far end, by (6200, 1100), at
  about 1490 and goes for Locutus by (8000, 1750). Locutus, its shields
  whole at 1542.5, loses its crew to it, 176 left at 1597.1 and none at
  1760.9, and is destroyed straight after, so the mission is lost and
  the run doesn't reach the leave *(confirmed)*. Played again from the
  program's save at 1433.3 in both, with Locutus alone sent to (5000,
  5000) (selected by its box and sent by the minimap in the program,
  by `-orders` in Reluva), the fifth wave goes out of the far end at
  about 1500 in both and Locutus lives, its crew 1,452 at 2155.7 in
  the program and 1,449 at 2123.3 in Reluva. The Romulan home ships
  stay home to the leave and then all go: in the program they're at
  the near mouth, (651, 7509), by 1828.1 and the home is empty by
  1882.7; in Reluva they set off between 1763 and 1793, come out by
  (6160, 1112) from about 1853, and the home is empty by 1912.9. Out,
  both send them on to the Federation and the Klingons: seven by the
  Federation's base, about (4200, 6400), from 1991.8 in the program;
  in Reluva two there and two by (2600, 5200), the rest by the
  Klingons in the north-east. Locutus is let be in both *(confirmed)*.
  From that save Reluva's home ships at first went round the end of
  their wall off the map, until the planner was made to shut such
  cells as the program's graph does ([movement](movement.md#the-path-planner)).
  With explore goals tested at the plan
  ([computer player](computer-player.md)) a Raptor of the second wave
  lived while its hunt stopped its move: it stood about 400 from a
  Borg cruiser, inside its artillery's 1000 and out of the Borg's
  reach, and stayed there unhurt, where the program's closes to about
  150, is worn to 29 shields and draws off to (9049, 2526) by 667.6.
  With it there, Locutus's crew went to 67 by 997.7 and Locutus was
  destroyed at about 1037. With the move kept on the hunt
  ([computer player](computer-player.md)), Reluva's Raptor flies in,
  is worn to 38 shields by 587.7 and is destroyed by 617.6; Locutus
  has 1,492 crew at 868.9 and lives to the run's end at 1069.8. The
  third wave's special ship took his crew to 369 at 919.1 with two
  Psychonic Blasts while its cruiser's Positron Jammer outbid its Holo
  Emitter on the way; with the jammer's score as the program's
  ([combat](combat.md)) it spends its 1000 on the Holo Emitter by
  919.1, as the program's by 940.7, and Locutus has 1,476 crew at
  919.1 and 1,451 at 1069.8, the program's 1,469 at 940.7 and 1,456 at
  1104.5. The program loses a Borg cruiser in that fight, Reluva none
  *(confirmed)*.
  With freighters turning by their own files and ships kept out of
  moons ([movement](movement.md)), Locutus lives to 1327, where without
  it he's destroyed at 1302.7; the program's lives to its save at
  1104.5, and played on from it falls to the fifth wave by 1760.9
  *(confirmed)*.
  The first wave sets off when the Klingon freighter leaves its
  station, and the program's was at full shields at 257.3, flying to
  (8270.8, 1629.4). Reluva's freighter, steered straight in to its
  dock, ran 3 to 4 seconds a round ahead of the program's, and its
  wave left the far mouth by 215, its destroyers dying at 250 and 252,
  its cruisers at 265 and 280. With the way in as two moves
  ([mining](mining.md)) they die at 262 and 270, and 286 and 298, and
  the score against the program's saves is 27, from 29
  *(confirmed)*. The program's freighter seemed to wait 12 seconds by
  its line-up point in its fourth round, but that was the host saving:
  the game's clock stood at 212.985, its save's `start_time`, in
  memory read six host seconds apart, with the freighter at stage 1
  of its way in, still. On the game's clock its fourth round docks at
  about 215.0 and takes 53 seconds, as Reluva's does *(confirmed)*,
  and its wave sets off at about 223, not the 235 the host's clock
  gives *(inferred)*. Reluva's freighter docks 4.4, 8.7, 12 and 12
  seconds before the program's in the first four rounds: 2.7 of that
  is the program's first unloading's stop, the rest its second and
  third rounds being 2 to 3 seconds longer. Of that, 0.2 seconds a
  round is the freighter's height: flown at the moon's and the dock's
  heights, as the program's is ([mining](mining.md)), the score is 21,
  Call to Power's 22, from 27, and A Line in the Sand's 224, still 6
  before 422.8 *(confirmed)*; on the way back to the moon, the
  slide out of the dock takes 1.55 seconds by the program's rule
  ([mining](mining.md)), and the program's first shot comes as it's
  within 132 of the moon in three dimensions, not 120 across the plane
  *(confirmed)*. With both as the program's, the score is 16, Call to
  Power's 24 and A Line in the Sand's 175, still 6 before 422.8
  *(confirmed)*. Leaving its way 400 from its line-up point, as the
  program's move does ([mining](mining.md)), its track home is the
  program's: the score is 24, one Borg cruiser of the player's lost
  in the Romulan raid at 301.6 and missing after, Call to Power's 22
  and A Line in the Sand's 137, still 6 before 422.8 *(confirmed)*.
  Turning by the program's bank ([movement](movement.md)), the score is
  20, Call to Power's 26 and A Line in the Sand's 185, still 6 before
  422.8 *(confirmed)*. With the freighter's way's corners at 38.5 and its
  avoidance from positions ([mining](mining.md)), the score is 25, no
  unit apart from 345.9 to 567.4 where one Borg cruiser was, Call to
  Power's 30 and A Line in the Sand's 139, 5 before 422.8
  *(confirmed)*. From 611.7 they part over the third Romulan wave, out
  of the wormhole at (6240, 1060) by about 528 in both. Each of its
  ships waits there till a goal comes it hasn't been paired with, and
  which ships are out then, and where the Klingon freighter is, decide
  which go for the Borg fleet. The program loaded from its own save at
  478.8 sent a cruiser and the destroyer at it by 528.6, and left the
  other cruiser and the special ship idle at the mouth, while its own
  run sent the special ship and both cruisers, and left the destroyer.
  Reluva sent the destroyer and an earlier wave's cruiser at 536.2,
  then the other three *(confirmed)*. So that part isn't the same
  even from one save in the program itself. Ships in a wormhole's
  queue counted as held there ([computer
  player](computer-player.md)), as the program does, the score is the
  same 25, Call to Power's the same 30, and A Line in the Sand's 142,
  still 5 before 422.8; of the 20 missions only A Line in the Sand
  plays out otherwise *(confirmed)*.
  In the program the third wave's fight takes a Borg cruiser between
  611.7 and 656.0, as the special ship's Holo Emitter turns the Borg
  ships. Reluva's emitter and its cruiser's Positron Jammer, fired at
  about 600 and 593, took one target each, the first of the units'
  list, a unit far off. Taken as the program takes them, up to 20 in
  the square of the range about the firer, the emitter reaches the
  Borg, but the turned ships only stop. With a turned ship taking its
  own side for enemies ([combat](combat.md)), Reluva's two Borg
  cruisers turn on Locutus and each other, one is destroyed by 613,
  and the Borg fleet is the program's at every save to 966.1. The
  score is 12, from 25, the rest the Romulans' destroyers, one fewer
  in Reluva from 611.7; the other 19 missions lose the same units at
  the same times, Call to Power's score the same 23 and A Line in the
  Sand's 191 *(confirmed)*.
  That destroyer, in the program, stands at the wormhole's far mouth
  from about 557: it was following the special ship when the special
  was sent on without it ([movement](movement.md#group-moves)). With
  a follower stopping so in Reluva, Assimilation's score is the same
  12: Reluva's computer sends its destroyer for the Borg fleet with
  the home battleship, not after the special
  ([computer player](computer-player.md)). A Line in the Sand's score
  is 135, from 191, nearer the program's at every save from 478.1 on
  (8 units off at 743.9, from 15), and Call to Power's the same 23.
  To the Gates of Sto'Vo'Kor loses its Borg ships a few seconds apart
  from before, and one battleship more, at 317. In Unholy Alliances
  Sela's warbird is destroyed at 541.9, 12 seconds later, and the
  mission lost then; the other 16 lose the same units at the same
  times *(confirmed)*.
  The rest is on the way to the station, a second a round: the
  program's rounding the moon wider, and slowing to 29 as it goes
  round its station ([mining](mining.md)) (open).
- **Extermination (`borg4`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 836.3 and
  each 30 in Reluva to 1300.0. Species 8472's attacks wait on the
  player having a starbase (`bbase`), and without orders it builds
  none, so nothing attacks. Its twenty ships and four mothers stay
  where the opening leaves them, in the same places in both, one ship
  about 20 apart. The player's six Borg units stay whole, and the
  mission doesn't end *(confirmed)*.
- **The Twilight Hour (`borg5`), in both games:** played from the
  start with no orders, saved each 55 seconds in the program to 1117.5
  and each 30 in Reluva to 1109.4. No unit is lost: the Federation's
  three waves are built and sent to the defence areas as the script
  says, and the fleets match at each save.
  The Federation's computer builds its construction ship, then the
  research pods on `b5feda.aip`'s list: the program had `fedpod1` by
  298.5 and `fedpod2` by 407.7, Reluva its first two by 340. The
  program's saves count the pods as units, Reluva's leave them out.
  Loaded from one of Reluva's saves, its computer had no build list,
  the saved file's not taken, and built nothing more; now it takes it.
  Without orders the mission doesn't end *(confirmed)*.
- **Once and Again (`finale4`), in both games:** played from the start
  with no orders, saved each 55 seconds in the program to 1102.2 and
  each 30 in Reluva to 1299.9. No unit is lost or built on any side,
  and the fleets match at each save. The Romulan starbase's player's
  crew grows 3.5 a second in both. The Borg player's grows by 31 in
  the program and not at all in Reluva. Without orders the mission
  doesn't end *(confirmed)*.
- **A Line in the Sand (`finale1`), in both games:** played from the
  start with no orders, saved each 55 seconds in the program to 1078.2
  and each 20 to 30 in Reluva to 1120.6, with units placed by their
  models' middles ([computer player](computer-player.md)) and the
  standalone asteroid fields impassable
  ([movement](movement.md#the-path-planner)), and ships sent at a
  point stopping their radius further out
  ([mission scripts](mission-scripts.md)). The Borg wear down the
  player's sensor arrays and turrets alike: 8 sensors down to 1 by
  about 590 in the program and by 809.5 in Reluva, and 39 turrets down
  to 12 in the program by 914, to 16 in Reluva by 968. The program
  lost a battleship, two cruisers, a destroyer and a special ship by
  860; Reluva only a special ship, by 427.8 *(confirmed)*. Both
  players kept their three freighters. The program's kept its three
  mining stations; Reluva's lost `fmining1`, shot to pieces with all
  its crew between 508.0 and 533.8, before its planner took the
  program's quadtree and stations
  ([movement](movement.md#the-path-planner)). With them Reluva's
  player keeps all three mining stations and freighters to 1120.6, and
  loses the special ship by 427.8, a cruiser by 658.7, a destroyer by
  688.7, seven of its twelve `fturret2`s and all but one sensor by
  839.4 *(confirmed)*. Both computers built
  six Diamonds, the program's by 860 and Reluva's by 689, and the
  program pods one to nine (Reluva builds them too but leaves them out
  of its saves).
  The shipyards end differently. In the program, `fyard2`'s shields
  fell from 1,596 to none and its crew from 247 to 0.8, and it was the
  Borg's by 805: a boarding party's fight leaves such a remnant
  *(inferred)*. Which Borg weapon took it isn't known: an Assimilator
  was beside it, and the Cubes carry holding beams, which board. In
  Reluva the Borg destroy two yards: `Shipyard2`, at full crew and
  shields at 738.9, by 789.2, and `Shipyard1` (the `fyard2`), its crew
  down to 310 at 859.7, by 914 *(confirmed)*. With the program's
  life-support drain ([combat](combat.md)) the saves are the same to
  859.7. By 914 a Borg cruiser (`80400130`), its shields gone, is
  drained to no crew at (4271, 4298) and stays there, where the slower
  drain had left it to be shot to pieces, and the Assimilators with
  life support out have lost a few crew more. The fight by (3200, 3400)
  then goes the other way: by 990.2 the Borg have taken the battleship
  `8001809a` and destroyed the cruiser `80020091`, which they had taken
  at 990.2 and lost again by 1120.6. These are the two the program loses
  there, by 805, the battleship left crewless at (3137, 3389) at 750.5,
  and the program keeps a crewless Borg cruiser (`80070036`) at the
  map's edge from 532.1 to the end. With them the player's warships at
  the end are the program's: one `fbattle`, two `fcruise1` (`80008050`
  and `80008063`, the program's two), two `fdestroy` and two `fgalaxy`
  *(confirmed)*. With weapons reloading idle and fired from their
  nearest hardpoints ([combat](combat.md#reloading-and-range)), the
  saves part from 180 and the player loses more: 33 turrets down to 16
  by 889.7, nearer the program's 12 by 914, and a shipyard by 588.2
  *(confirmed)*. With computer ships firing specials on their way
  ([combat](combat.md)) the saves part from 658.7, a destroyer and a
  turret lost a little sooner, and end with the same player ships but
  a sensor kept; the Borg keep one `bcruise1`, three `bcruise2` and two
  `bspecial` more *(confirmed)*. Played on from the program's own save
  at 750.5 in both games, saved each 10 to 30 seconds, the two agree to
  860: both have 10 turrets, 15 Borg cruisers and 16 Diamonds, and the
  same player warships (one `fbattle`, two `fcruise1`, two `fdestroy`).
  Only the special ship (lost by 780 in the program, 830 in Reluva) and
  the last sensor (Reluva's lost by 860) differ. In neither does the
  Borg take `fyard2`: the Cube, two cruisers and a destroyer beside it
  stand idle, its crew 247 to 870.8 in the program. The program's own
  unbroken run had taken it by 805 and kept 11 cruisers at 859.7, so
  the program itself goes otherwise from its save, and the late Borg
  ships in the runs from the start are not a rule Reluva lacks
  *(confirmed)*. Without
  orders the mission doesn't end in either game *(confirmed)*. With
  shots rolled by the program's speed states
  ([combat](combat.md#hit-chance)), Reluva's player keeps more than the
  program's to 1120.6: two `fbattle`, four `fcruise1`, three `fdestroy`
  and 19 turrets, against one, two, two and 12. It loses a freighter, a
  mining station, `fresear2` and a yard the program keeps. Counting its
  idle ships stopped, as the program does, changes no save's units
  *(confirmed)*. Its Diamonds fired their Ultritium Bursts with no
  target, a moment before they picked one, and Reluva had spent the
  energy and placed no ball. Holding the trigger till they have a
  target ([combat](combat.md)), the Diamonds wear down the group by
  (3200, 3400): Reluva loses a battleship, two cruisers and a destroyer
  between 638.5 and 709.0, the program between 750.5 and 805.1, and
  the player's warships at 1120.6 are the program's at 1078.2 (one
  `fbattle`, two `fcruise1`, two `fdestroy`), with 16 turrets against
  12. The other 18 missions' saves don't change with it *(confirmed)*.
  With a hunt picking its target by the program's survey
  ([computer player](computer-player.md)) the saves part from 457.7:
  the Borg take a mining station and `fyard2` by 479.5, where the
  program's take the yard by 805, and leave `fresear2` and a
  freighter, which the program keeps too. At 1120.6 the player has the
  program's warships, its three freighters and 14 turrets against 12
  *(confirmed)*. In the 20 missions' reruns with it the saves change
  only in these three, Unholy Alliances (above) and, for a few saves,
  Dark Omens (two of the captured ships lasting longer, 1020 to 1050
  seconds) and Assimilation (256 to 969) *(confirmed)*.
  With explore goals tested at the plan
  ([computer player](computer-player.md)) the saves part by 126.2, a
  Borg special ship lost early, and the Borg take neither the mining
  station nor `fyard2`: at 1120.6 the player has the program's three
  mining stations and its warships, and keeps `fyard2`, which the
  program's lose by 805 *(confirmed)*.
  With every hunt keeping its ship's move the saves part by 457.7: a
  Borg battleship hunting a turret by the mining station at (1132,
  5387) flew on to its goal by the station and took it with its
  holding beam, where the program's, its save at 422.8 shows, has no
  goal of its own, only the turret, and dies there with its group by
  477.4. A hunter with a target dropping its move, as the program's
  ([computer player](computer-player.md)), the player keeps its three
  mining stations and `fyard2` to 1120.6, which the program's lose by
  805 *(confirmed)*.
  With freighters turning by their own files and ships kept out of
  moons ([movement](movement.md)), the player has at 1120.6 two mining
  stations, two freighters, one `fdestroy` and eight turrets: its
  first turrets go by 440.9 and a mining station by 672.8. Without it
  the player keeps the program's three mining stations, three
  freighters and two `fdestroy`, and ten turrets against the program's
  12 *(confirmed)*. What sends the Borg at them sooner is open.
  The second wave's way in differs from the wormhole on: the
  program's ships are in it from about 396 to 407 to 410, Reluva's,
  crossing at top speed ([wormholes](wormholes.md)), out by 401 to
  403. Still held by the script, the program's stop at their curves'
  ends and hunt the turrets by the far mouth
  ([combat](combat.md)); Reluva's stand, paired only with far explore
  goals, until they are let go at 411.6 *(confirmed)*. Its first
  cruiser out dies by 416.9, where the program's, its shields gone by
  410, still has 118 crew at 421.0: one ship's criticals, not a rule
  *(inferred)*. Made to hunt as the program's, Reluva's wave fights
  where it stood, its saves part only from 750, and the player ends
  with three units fewer. With a hunter firing at something bidding
  over an empty survey too ([combat](combat.md)), the saves part from
  450, and at 1078 the player has the program's three mining stations,
  three freighters, `fbattle`, two `fcruise1` and two `fdestroy`, and
  9 turrets against its 12. In the other 19 missions' reruns the
  units left change only in Unholy Alliances, still lost by 533 with
  three Klingon and two Borg ships more; Sto'Vo'Kor, Assimilation and
  Once and Again part from the run before but end with the same units
  *(confirmed)*.

  The turrets part where the program's `attack_force3` (two
  battleships and a special ship, sent at defense area 3) stops by the
  turret at (5715, 3484): the program's stands on its move till 453.2,
  hunts by 456.7 as a friend near it is hit, kills the turret, and is
  sent on by the script past Sensor5 at 522, taking the turrets on its
  way; Reluva's stood ([combat](combat.md)) *(confirmed)*. Played on
  from the program's 434.6 save, the player keeps 25 turrets to 793
  without that hunt, and with it 21 at 567, 16 at 700 and 12 at 788,
  against the program's 19, 16 and 13; at 788 three differ, (1408,
  4578) and (1629, 4690) the program's, (3589, 4669) Reluva's
  *(confirmed)*. From the start the runs part sooner: a Borg
  battleship on its way east, at (1192, 5101) by 464, held to the
  speed of its formation's leader, a cruiser that stopped as it died at
  463.9, crept on at 0.001 a second for good
  ([movement](movement.md)) and killed the mining station by (1132,
  5387) by 525.8, which the program's keeps *(confirmed)*. With that
  speed dropped with its leader, and `attack_force3` let go on its
  third point though the script sends it there each pass
  ([mission scripts](mission-scripts.md)), Reluva's force 3 dies by
  575 as the program's `attack_force3_1` does by 567, and played on
  from the 434.6 save the player keeps 15 turrets at 700, 14 at 744
  and 11 at 788, against the program's 16, 14 and 13 *(confirmed)*.
  From the start it keeps the program's three mining stations, but
  loses the turrets at (1015, 5174) and (1228, 5177) by 478 to the
  second wave out of the wormhole, as above, and has 4 turrets at 965
  against 13 *(confirmed)*. In both games the wave's west four go at
  the turrets by the far mouth. By 434 the program's has the one at
  (927, 5396) dead and (1015, 5174) at 382 shields, and its battleship
  goes on for (1415, 4501), firing as it passes. By 478 the battleship
  and a cruiser follow `bcruise218`, a cruiser new from the yard, on
  its way to (1400, 4600), the player's yard's cell *(confirmed)*.
  Reluva's computer lets the wave go at about 407 and sends the four at
  (1000, 5800), the player's freighter's cell: a goal new after their
  release, as a squad held when a goal appears takes only goals bare
  after ([computer player](computer-player.md)). Its cruiser is lost at
  418. The three left are short of `finale2_borgo.aip`'s
  `min_attack_force` of 4, so that goal is let go and each is sent
  exploring alone, given another goal at almost every walk. Standing by
  the far mouth, they hunt the turrets till those are dead
  *(confirmed)*. Read each second in the program's memory, with no
  saves, its west four are four squads of one, freed by 407 and
  bidding only for explore goals and the attack on (3400, 5400). By
  418 its cruiser is lost too. At 421 the freighter's cell is (1400,
  5800), and its attack, at 2900, takes the three left: short of 4,
  but tied with the east three's attack on (3400, 5400), the one the
  walk lets go. At 423 the freighter is out of that cell, the attack is
  done, and its three make one squad. By 425 that squad has been paired
  with every goal and goes in formation for (5800, 5000), at 12000
  *(confirmed)*. Reluva's take the freighter's attack in (1000, 5800),
  at 1900, the least of the goals started and short, which its walk
  lets go: the same rules, with the freighter one cell further west
  when the wave takes it *(confirmed)*. The program's saves, 44.3
  seconds apart, fall at nearly the same point of each freighter's
  round, which lasts about as long. Saved each 8.5 seconds from 279,
  its west freighter docks at 296, 347 and 390 *(confirmed)*. With the
  freighter slid off its dock and ships steering for a point moved
  along their ways ([mining](mining.md)), Reluva's west freighter
  unloads within a second of the program's from 343 to 390, and the
  wave's west three go for the yards as the program's do. Its east
  freighter, flown in at its moon at full speed, came 14.5 seconds
  ahead of the program's by 410: mining by 417 in (5400, 5800), not
  unloading at its station as the program's is from 413.7 to 423.7, so
  the wave's east four took that cell's attack, at 2900, and flew
  straight on past `Shipyard1` (4901, 4712), whose turrets were dead by
  500, and the yard by 541. Slowed nearing its moon ([mining](mining.md)),
  it's within 3.3 seconds; the east four go north for the attack on
  (3400, 5400), as the program's three do from 408, at (3625, 4926) by
  429 against the program's (3584, 5024), and they're dead by 499,
  the program's by 522. The yard's turrets `fturret16` and `fturret26`
  fall at about 642, `fturret28` at 786 and the yard at 844; the
  program's saves lose the first two between 744 and 788 and keep the
  others to 965 *(confirmed)*. Its battleship dies at 443 by (3541,
  5012), where the program's goes on east and is by the yard at 478.
  The yard's loss at 844 is the next wave's, four built at 747.7 by
  (6480, 640 to 964) in both, sent through `borg_gate1` (6086, 866) to
  the gate at (4354, 4695). The program's, read every 2 seconds from
  752 to 764, fly in a line west, the cruiser `bcruise158` at 754
  at (6369, 781) and 756 at (6225, 828) already in the gate, and all
  four go in heading west (−1.2 to −1.9), and come out west of the far
  gate, at least 545 from `fturret28` (4772, 4537); they stand there to
  965, still, the battleship at full health, having fired at nothing. Reluva's
  cruisers are pushed apart: the one from (6483, 747), 76 south of the
  battleship and flying at it, steers 36° south of its queue point by
  755 and is 66 south of the program's by 756, so it passes the point,
  turns back north-east into the gate and comes out heading north-east;
  so do the other cruiser and the destroyer. Those three come out 360
  to 410 from that turret, take it as their target at 767.7, then the
  yard. Where the program's join the queue, on their way or once
  stopped, the dumps 2 seconds apart don't tell; Reluva's never come
  within its 50 of their points before they turn *(confirmed)*. They
  steered round each other and round the wormhole, which the program's
  don't, as the wormhole is the object each was sent to
  ([wormholes](wormholes.md)); with that, Reluva's four go in heading
  west and stand west of the far gate, taking nothing, and Reluva's
  two Borg special ships take the turrets at about 653 and the yard at
  776: on the computer's attacks on (5700, 5000) and (5800, 5000), they
  fight turrets and yard from 647 on their way, where the program's two,
  `bspecial30` and `bspecial31`, stand 640 to 660 from the yard from
  699 to 965 *(confirmed)*. They don't stand off: the program's
  `bspecial30` went on to the (5800, 5000) attack and was left with no
  crew and no hull by the player's starbase `moonbase` (5736, 5127) by
  675, and its turret `fturret27` (5732, 4933), last hit at 605, its
  hull at 0.91 at 655, fell after the two came at 655. Reluva's turret
  there, 24, fell at 637.8 to a Borg cruiser, 181, there from 617; at
  the plan at 638.35 the attack's priority fell from 12000 to 8500, and
  all three squads on it, the specials' with them, still 900 out, went
  for (5000, 4600) and (1400, 4600), so the specials took the yard on
  their way. That cruiser is one more than the program's: on its way to
  (4200, 1800) it stopped at (4472, 1446) at 478.9, from 72 to 6.5 in a
  second with a leg of its way left, stood there to 569.8, and was then
  sent at (5994, 4951) *(confirmed)*. It was hunting, the order the
  computer gives a ship near its goal's middle, and found nothing, and
  the program's hunt stops there too: an order taken up with no point
  or target has 0x42e160 give the ship's own place (0x42600f), and a
  survey that finds nothing posts a stop (0x428337) *(from the code)*,
  as Call to Power's battleship shows (above) *(confirmed)*. Sent on to
  its way's end instead, within its reach less 50 of it, Reluva's
  cruiser stops at
  (4306, 1567) at 486, is sent on at 504 and is by the turret at 552,
  so turret 24 falls at 613.8 and the yard at 752.7 *(confirmed)*. The
  program's cruiser there, `bcruise120`, stands off the turret as
  Reluva's does: with `RTS_CFG.h`'s morass limits of 1 every fight
  without the Director's Cut is the one that stops within the weapon's
  300 (0x42a950, 0x42b240) *(from the code)*. Its remade save at 522.4,
  played again with dumps each second, has it fighting `fturret27` on
  the hunt; at 524.6 the computer sends it and `bcruise221` on in
  formation (order 9, 0x427340), and at 566.7 it is alive with no
  shields and 195 crew, bound for (1647, 4915) by the west yard
  *(confirmed)*. From that save Reluva's stood and was destroyed at
  533: its loader made the computer's attack a script's order, which
  the computer never sends on. Loaded as the computer's, the squad
  bids for the moon's (5800, 5000) attack at 12000, over the west
  yard's (1400, 4600) at 11000, and stays *(confirmed)*. The program's
  plan read from memory at 523.6 to 524.8 has the same goals,
  priorities and bids: five ships, each a squad of its own, on the moon's attack,
  committed 1406 of strength against the 1200 it wants. `bcruise117`
  dies by 523.96; the four left are 1125, short, and at the next plan
  all four are committed to the west yard's, which wants 300
  *(confirmed)*. From the save Reluva's moon has three bidders more,
  the ships its yards had just put out: the program's squads for those
  were made while the yards held them and bid for nothing, and its
  saves keep no pairings, so Reluva's loader pairs them afresh. Played
  from the start, Reluva's force comes later, 182 by the turret at
  527.8. It too falls short, at 500.9, four ships at 1125, but a cruiser
  alone on a 2900 attack, the least of the goals short, is let go and
  makes it five at the next plan; the program has no ship spare
  *(confirmed)*. The lateness starts at the player's base. The
  program's east group, `bbattle9`, `bcruise210`, `bdestroy11` and
  `bdestroy12`, flies through it in formation, and `bdestroy11`, at the
  formation's front left, is dead by 424.6; the moon's attack is then
  short a ship, and `bcruise117`, standing at (2151, 1383) since 412, is
  sent there at 424.6 *(confirmed)*. Reluva's group, the same four in
  the same slots at 415, is fighting the turret at (3589, 4669) by
  420.9, and its destroyer, on a route of three points, swings east to
  (3709, 4521) by 424.9; the battleship is left nearest the player's
  ships and turrets, all take it as their nearest, and the destroyer,
  untouched till 437, is dead at 442.9. Its moon attack has four ships
  meanwhile, so its `bcruise117`, alone on the (5000, 4600) attack,
  waits there till 436.9 *(confirmed)*. The destroyer's slot turns it:
  the four go through the Borg's transwarp gate to (3829, 3581) just
  before, and the move's grid gives each slot to the ship nearest it
  (0x47c420, as Reluva's). Reluva's come out at its top speed, all
  stopped 100 out by 400, the battleship 9 east of the destroyer, so
  the battleship takes the front row's west slot and the destroyer,
  given the east one, crosses over to it at its route's first point.
  The program's go at their impulse speed: when the move is given, at
  408.6, `bbattle9` is still on its way out, 92 from the gate's middle,
  and `bdestroy11`, out first, has slid on to 122, 38 west of it, so
  the destroyer keeps the west *(confirmed)*. At the impulse speed
  Reluva's four are still all at their curves' ends before the move,
  and the battleship takes the west slot as at the top speed: what
  turns it is the destroyer pushed on past its curve's end by the
  battleship and cruiser still coming out behind it, which Reluva's
  ships don't do ([wormholes](wormholes.md)) *(confirmed)*. The other
  missions' reruns with it, cut short at 829 to 1239 seconds where
  they ran 14 at once on four processors, part from the run before
  within 30 to 120 seconds, mostly by their freighters; Federation 2
  loses its scout at 589, Dark Omens a destroyer and its special ship
  by 952, Unholy Alliances, to its end at 538, one player unit against
  four, and Call to Power, A Good Day to Die and Assimilation lose
  fewer computer ships, a few late builds left unbuilt where the logs
  end. With the freighters slowed by their moons too, all 20 ran to
  their ends four at once; against the run before both, the 11 with
  freighters part within 30 seconds, mostly by them, and five missions
  end with the same units. Federation 2's scout dies at 589 and Dark
  Omens' destroyer and special ship by 952, as above; Cloak and Dagger's
  freighters make 23 loads against 29 and The Gauntlet's 60 against
  54; in A Good Day to Die the player's sensor array falls at 895; in
  Unholy Alliances, to its end at 542, the Klingons lose 30 and the
  Borg 13 against 34 and 15; in Assimilation the player keeps a Borg
  cruiser that died at 278; and in A Line in the Sand three turrets
  stand that fell from 436 to 687, while a scout, a cruiser and the
  yard that stood fall at 425, 441 and 844 *(confirmed)*. With the friend's hunt alone, three of the other 19 missions' reruns part from the run before: Call to
  Power from 570, the player with one ship more at the end; Unholy
  Alliances from 90, still lost by 534, with six player units left
  against three; Once and Again from 30, with the same units at the
  end. With the leader's speed and the repeated `Attack` too, three
  part from that: Federation 2 from 570, the player losing a unit
  fewer; Unholy Alliances from 180, lost by 543 with three player
  units left; Assimilation from 270, with the same units at the end
  *(confirmed)*.

  The program's saves hold the Borg's four transwarp gates
  (`wborgate`, open for 20 seconds from 387.9 in Reluva) among their
  wormholes, not their units; counted as units, they made 4 of the 5
  differences before 422.8. Without them the score is 138, and the one
  left is `attack_force1_3`, a battleship of `frontal_assault`'s first
  force, the program's dead by 389.4 and Reluva's alive. Read in the
  hosted original's memory and its position watched each frame, the
  program's three ships of force 1 stop at defense area 1 by 99, about
  288 from its point, the battleship 53 from the cruiser
  `attack_force1_2` and 2 to its east, 10 high where the cruiser is at
  43; they're sent on at 136.5, and at Sensor1 the battleship stops at
  (923, 3371), 166 from the turret at (1011, 3512), which is gone by
  193. With no unit of the player's left within 400 of
  `attack_force1_target2`, the script sends it on to Sensor3 between
  223 and 233, and it's dead by 389.4. Reluva's swings 125 east of the
  cruiser at defense area 1, no pitched way allowed past the two
  turrets ahead, and sets off from (1340, 2582) 2.5 seconds early; at
  Sensor1 its partner stops first, across its way, and it goes round
  it to (714, 3363), where its nearest hardpoint is just past 300 from
  the turret, which is just as far from it: neither hits the other,
  and with the turret still within 400 of the point the script never
  sends it on *(confirmed)*. Sizing every ship by its sphere from its
  position, as Reluva does freighters, it stops in the same place, and
  A Line in the Sand scores 168, Call to Power 62 and Assimilation 26
  *(confirmed)*.

  The program's battleship isn't steered down: from 94.4 to 96.0 its
  steering, watched on the stack, takes the straight way, a little
  upwards, both turrets barring the pitched ones from 94.67. It's the
  push between overlapping ships ([movement](movement.md)) that takes
  it down, 0.15 a frame from 94.38, its partner `attack_force1_1`
  closing from 106 to its west: that one's point (+0x8c) was 38.210
  high at 93.3 and its own 38.160, so it was the lower and went down,
  the other up. It started with that point on the map's 38.5 and its
  model's middle (+0x12c) 0.504 above, as the turrets and sensor have
  their points on the map's, and its middle drifted by its
  route's heights, from 39.004 to 38.59 by 92.5 and then up towards a
  route point at 39.4 *(confirmed)*.
  Reluva's steer their models' middles as the program's
  ([movement](movement.md#in-reluva)), so `attack_force1_3` sinks to
  38.565 by 92.4, meets its partner the lower and goes down. After
  that the two games part at the Sensor1 turrets:
  - In the program the two battleships fly side by side 89 apart at
    80. From 94.4 the push takes `attack_force1_3` from 38.9 to 29.8
    by 95.1 and its partner up to 48.6, where it levels at 52.
  - By 95.5 all three ships fire at `fturret3`. The cruiser
    `attack_force1_2` slows to 15 there, and to 1.7 by 97.0, stopping
    at (1197, 42, 2582). Still moving faster than 1, it gives way by
    its smaller `avoidanceClass` (5 to the battleship's 9), so
    `attack_force1_3` keeps straight on under it. The push takes it to
    the floor, 10, by 97.5, and it stops at (1242, 10, 2552).
  - It's the partner that turns away, west from 95.6, and it stops at
    (1124, 48, 2579).
  - The program's frames there are 12 ms apart, with 0.15 of the push
    each, so it sinks about 12 a second.

  Kept to its way to the last, Reluva's `attack_force1_3` is the one
  that turns, east round its partner from 95.65. Sized by their boxes,
  the two need 103 clear and are 93 apart; the program's spheres, 44.46 each, need 97.8. Braking for its
  end while its partner keeps at 80, it's out of the push at 28.5 by
  95.9, and it stops at (1342, 32, 2584). From there it goes to
  (732, 3358), not (923, 3371). At about 222 s it leaves for
  (1920, 3997), where it kills Federation turrets the program's keep.
  So over the program's saves from 389 to 965, its units alive by kind
  and side are 170 off the program's in all, against 138 with ships on
  the map's height *(confirmed)*.

  Pushing between the models' middles, as the program does (0x460f49),
  and steering round others from the spheres' middles doesn't change
  that turn: Call to Power, Assimilation and A Line in the Sand score
  44, 19 and 175, against 26, 24 and 170. Sizing them by their spheres
  too, it turns less, to 1303, but still turns, and they score 60, 16
  and 196 *(confirmed)*. What decides it is where each steers: within
  400 of its end a ship flies straight at it
  ([movement](movement.md)), and so does Reluva's, whose
  `attack_force1_3` then stops at (1248, 2557). Call to Power,
  Assimilation and A Line in the Sand score 23, 25 and 191
  *(confirmed)*.

  A Line in the Sand's later saves part by the third force,
  `attack_force3_1` and `_2` (battleships) and `attack_force3_3` (a
  special ship). In both games it's sent at (5523, 40, 3596) when the
  sensor at (5008, 2933) dies: at 135.75 in the program, a second
  sooner in Reluva. The fight up to then goes at the same pace: the
  turrets before it die at 107.67 and 118.76 in the program, 107.9 and
  118.9 in Reluva, and the sensor's health (+0x46c) is first hit at
  120.5 and brought to 0 at 132.94, Reluva's at about 133.2. It's
  destroyed only by a hit that rolls critical, its
  `criticalHitPercent` 5 ([combat](combat.md)). Till then each hit
  takes its health below 0 and it's set back to 0 (0x461ff0). The
  program's came on the eighth hit after, at 135.738, setting the
  exploding byte +0x1bf (0x464f01). Only then do the script's counts
  (0x435f60) and `IsAlive` (0x436d50) leave it out. So the second
  between the two games is the roll *(confirmed)*. The special ship reaches its battleships, stopping
  either side of its way, about 1.4 seconds sooner than the program's.
  The program's have stopped by 152.5. It turns left between them and
  stops at (5262, 3567), 461 from `fturret17` at (5716, 3484), whose
  reach is 300. Scored by Reluva's avoidance from the program's memory
  at 152.5, the program's turn is Reluva's best way too. Reluva's
  battleship 100 is still moving north-east at 54, so Reluva's turns
  right, behind it. It stops at (5450, 3356), 294 from the turret,
  which fires at it from 159. So the script sends the force to hunt
  the turret at 181 and on to (4283, 4158) at 200. The program's
  force stands to 478, when it's hunting `fturret17`, and is at that
  point by 522. So Reluva's force comes at the player's guards about
  500, the program's from 566. Reluva's kills `guard4`, where the
  program's never touches it. The program's Borg take the player's
  cruisers by crew: `mobile_defense2` is derelict by 788, and
  `mobile_defense3` is theirs by 965 *(confirmed)*.
- **The Alpha and the Omega, Part I (`finale5`), in both games:** played
  from the start with no orders, saved each 55 seconds in the program
  to 1106.9 and each 60 in Reluva to 617.5. The script's two early
  sends (`scout_borg`, `attack_first`) go for the player's nearest
  starbase. The player has none, so in both games they go to the map's
  corner. When `fin5o.aip` replaces `fin5d.aip` at 402, the computer
  escorts its freighters and construction ships and never comes for
  the player's group by (5446, 1236): the Avenger is whole at the last
  save, and the mission doesn't end *(confirmed)*. Reluva's computer
  had sent its ships at the group, killing the Avenger by 488. It put
  the Enterprise in the cell above the program's, so the goal asked
  for less strength, and it gave ships new squads that then took up
  the attack, where the program gives one only from a walk
  ([computer player](computer-player.md)) *(confirmed)*.
- **The Alpha and the Omega, Part II (`finale6`), in both games:**
  played from the start with no orders. Locutus and the heroes come to
  blows by the gate. The program's last save, at 104.2, has the
  Enterprise down to 19 of 1,500 shields, and it is out of the mission
  after. Reluva's Enterprise is destroyed at about 86, and the mission
  fails at 98. Both lose without orders *(confirmed)*.
- **The program's runs played again:** all 20 missions played again
  from the start in the program, in the host as it is now, with the
  same play scripts, and saved as before. 11 missions play 1309 s,
  as their saves show; their run logs had been cut short at 4 or 8 KB,
  losing the last line. Saves matched by clock, the units differ from
  the earlier runs' as follows *(confirmed)*:
  - **None:** Premonitions, Vendetta, Cloak and Dagger, Call to Power,
    The Gauntlet, Gray Eminence, Resurrection, Extermination, The
    Twilight Hour and both parts of The Alpha and the Omega.
  - **One ship, lost a save earlier or later:** Paradise Revisited, To
    the Gates of Sto'Vo'Kor, Enemy Within, A Good Day to Die and Once
    and Again.
  - **More:** Dark Omens differs by 6 units, and each run skips one
    save at a different point, the earlier between 734.9 and 853.1, the
    new between 789.5 and 897.8. Assimilation differs by 18, a Borg
    cruiser lost earlier and the Romulans' late losses. Unholy Alliances
    differs by 51, its raid later, as above. A Line in the Sand differs
    by 101 from 422.8 on.

  Reluva's runs, scored against the new saves in place of the earlier
  ones, move by 12 units at most: Assimilation from 347 to 359 off,
  Unholy Alliances from 117 to 106, Dark Omens from 17 to 25, A Good
  Day to Die from 95 to 90, and the rest by 3 or less.

  A Line in the Sand parts where the program's own runs do. When the
  wave's west three are let go at about 423, the run read in memory
  paired them with (5800, 5000), and the run saved sends its
  battleship for (1415, 4501), the player's yard's cell, firing at
  the turret at (1015, 5174) only as it passes and leaving it at 238.
  Reluva's go for (5891, 4822), as the run in memory did, and take
  the turrets along z 5260 on their way. Its run comes 96 units off
  the saves, 6 of them before 422.8 and 90 after, against the 101 by
  which the program's two runs differ from there *(confirmed)*. The
  turrets Reluva loses that the program's saves keep, (1408, 4578),
  (4772, 4537), (3426, 3953) and (3310, 3729) between 748 and 776, go
  to Borg waves already made up and placed apart from the program's.
  Over ten Reluva runs, each with a small change elsewhere, the 6
  before 422.8 stayed and the rest went from 90 to 210. With the
  freighters' way in as two moves ([mining](mining.md)) it is 210, the
  Borg taking a Federation yard by 566.7 that the program's saves never
  show *(confirmed)*. So after 422.8 the score is mostly that spread.

## Open questions

- How the program decides a weapon is in range, and where its shot
  lands: Reluva's hardpoint to middle, landing at the box, fits the
  starbase's, cruiser's and turret's hits on Federation 2's last Son'a
  to a few tenths of a second, but isn't read from the code.

- Its saves' shots, explosions and effects, read into play and written:
  their records are the program's projectiles', which Reluva's shots
  aren't made as ([the format](../formats/saved-game.md)).
- Whether the program keeps a voice or a fade going on across a save.
- Why the original's Jem'Hadar, loaded from its save on their way
  somewhere, took a minute over 400 to 650: whether loading drops their
  way, or its planner sends them round.
