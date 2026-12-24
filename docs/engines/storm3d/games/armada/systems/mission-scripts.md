# Star Trek: Armada: mission scripts

> **Status:** partial · **Code:** `src/engines/storm3d/play/mission_scripts.cpp` · **Checked against:** Federation 1's scripts started in Reluva's x86 emulator · **Confidence:** seen, not traced unless marked

## Overview

Each campaign mission's events (its cinematics, objectives, waves of
enemies, winning and losing) are compiled code: two Windows DLLs in
`missions/`, named for the mission, `<name>S.dsl` and `<name>R.drl`
(`Federation1S.dsl`, `Federation1R.drl`), 30 pairs. Reluva runs them
in its x86 emulator, as the original program loads them, standing in
for what they take from Armada.exe.

## How it works

- **The pair:** the `S` DLL holds the mission's variables and steps,
  all exported by name (`?Enterprise@@3HA`, a unit's handle;
  `?MISSION_BEGIN@@3Vhot_int@@A`; `?win_mission@@YAXXZ`). The `R` DLL
  imports them from it, so it's loaded second, and holds the rules:
  each a condition and an action, made through the world's rule engine
  (`IIIE::create_rule` on `WORLD`, its engine 0x38 into it) and tied to
  the variables it depends on (`hot_type::add_dependent_rule`)
  *(from the code)*.
- **Start-up:** neither exports a function to call; both do their work
  in their C runtime's start-up, as their global objects are built.
  Federation 1's builds 17 `hot_int`s and 12 `timer_int`s, gives each
  its first value, looks up 12 units by name (`GetHandle`), and makes
  34 rules tied to 52 variables, among them the program's own
  `ALWAYS_EVALUATE`, `isCineractiveDone` and `isCineractiveCancel`.
- **What they import:** Federation 1's pair takes 94 functions and
  variables from Armada.exe: the rule engine's classes (`hot_int`,
  `timer_int`, `dirty_int`, `rule`, `IIIE`, `script`, `character`,
  `linked_list`) and the game's functions (`Goto`, `Attack`,
  `BuildObject`, `CineractiveShot`, `ShowTitle`, `SucceedMission`...);
  all 30 missions, 178 functions besides the engine's. Their own C
  runtime is linked in: from Windows they take KERNEL32 alone.
- **Loading:** the map's `[AiMission]` object names the two DLLs, the
  script's first; the program loads each from the missions folder, else
  the AI folder, and frees them as the game ends, the rules first. All
  their work is done in their start-up and through what they import
  and export: nothing is looked up by name (0x4068a0, 0x406020,
  0x403280) *(from the code)*.
- **Variables** *(from the code)*: a `hot_int` is a value, -1 to start,
  that on a change is marked and put on a list of those changed
  (0x4052d0). A `timer_int` is one counting seconds down from `start`,
  0 to start; run out, it's set to 1 (0x406ad0, 0x406b70); `stop`
  leaves its value. `ALWAYS_EVALUATE` is a `dirty_int`, -1, never taken
  clean (0x404ed0). Each rule depends on some of them.
- **A pass** (0x4032b0), once a frame, with the frame's game seconds
  (its real time, at most 0.2, times the game speed over 3; real time in
  a cineractive) *(from the code)*:
  1. the running timers count down;
  2. each variable changed, newest first, queues the rules depending on
     it and is taken clean; a timer run out reads 2, then 0, so its rules
     see it true for that pass alone (0x406b50);
  3. the queued rules are tested, newest first; one joins the satisfied
     list when its result changes to true and leaves it when it changes
     to false; as the whole result is compared, a change from one true
     value to another adds it again (0x405770);
  4. the world fires every satisfied rule, newest first (0x405ad0).
     Firing doesn't change a rule: it fires every pass until tested
     false, and the missions' actions make their own conditions false;
  5. each script runs its next step, oldest first, and is gone after its
     last (0x403d10). A rule's action starts a script (`WORLD`'s
     `new_script`, `add_step`); Federation 1's are of one step but one.
- **The cineractive's flags,** `isCineractiveDone` and
  `isCineractiveCancel`, are set after each pass, for the next: done
  once the shot's moves are, and each `CineractiveShot` puts done back
  to 0 (0x4ecec0) *(from the code)*.
- **The cut scenes** ("cineractives"), from the program's camera
  manager (0x661588) *(from the code)*:
  - `CineractiveStart` takes the input (mode 2): the interface is
    hidden, but for the fade; the world runs on at real speed, whatever
    the game speed; the music stops. `CineractiveEnd` gives it back and
    puts every unit's speeds back to its definition's.
  - Four controllers: the eye, what it looks at, and an offset to each.
    Each is a fixed point, a unit followed (its origin and heading, each
    frame, without lag), or a curve along a path: a Hermite curve through
    every point, each segment a second at speed 1 whatever its length,
    stopping at the last point (0x4ee520). An offset's path starts at its
    second point and is less its first, a pivot; with its flag, it's
    turned into the eye's own axes (0x4ed930).
  - The camera each frame: the eye plus its offset, looking at the
    target plus its offset; it never rolls, up from the world's (0x5534f0);
    the field of view and the far plane are play's: `ART_CFG.h`'s
    `FAR_CLIPPING_PLANE`, 1400, so nothing whose bounding sphere is wholly
    past 1400 along the view is drawn (0x582570). The background and the
    starfield are drawn out to `STAR_FAR_CLIP_PLANE` (80000), the grid to
    `GRID_FAR_CLIP_PLANE` (10000), and the planets and suns with them: in
    the original's draws of the opening's first shot, Barisa's vertices
    are 1,480 to 1,815 deep under a far plane of about 80,000, as are the
    sun's sprite (2,725) and the planet's glow (1,908); the rest of that
    frame is the background and the title's letters *(confirmed)*. The `DETAIL_<n>_` clipping planes
    of `ART_CFG.h` aren't read. A nebula is its model's sprite nodes,
    drawn added on, as any object's: the map's at 3,000 to 7,000 from the
    opening's camera aren't drawn, as the original's frames show none. A shot cuts at once, and during a cut
    scene puts both offsets back to none, so a script sets the offset
    after it.
  - The shots by their arguments: two units, the eye following the first
    looking at the second; a path's point and a unit; two paths' points;
    along a path at a speed, at a path's point; a path's point, looking
    along a path. Shots along a heading, and a tracking shot, aren't used
    by Federation 1.
  - `isCineractiveDone` is all four controllers done: a fixed or
    followed one at once, a path at its end; `isCineractiveCancel` is
    every human player having pressed Space (`switch_camera_shot`).
  - `FadeOut` and `FadeIn` (seconds, delay, colour): after the delay the
    screen goes to the colour, or from it, over the seconds, straight;
    the colour black, or white if the third isn't 0. A fade out stays
    until a fade in. The fade is drawn only during a cut scene.
- **Titles and subtitles** (`ShowTitle`, `ShowSubtitle`, `RemoveTitle`;
  0x437190, 0x494330, 0x4a5090) *(from the code)*: boxes in one list,
  their ids from one count, drawn only during a cut scene, under its
  fade. A title is blue (0, 0.5, 1) in `title.spr`, the font sheet
  `font256.tga` at twice the size; a subtitle white in the default font.
  The text, lines broken only at `\n`, is centred in the box less a pixel
  each way as the default font measures it, so a title sits right of
  centre: "'PREMONITIONS'" in (0, 0, 200, 70) from x 65 to 185, as the
  original's frames show it. One shown fading comes in over a second,
  one removed fading goes out over a second, darkening; removed without,
  it's gone at once. Their text passes through the strings file, and is
  shown as given if it isn't a key there.
- **Voice messages** (`AudioMessage`; 0x505620, 0x59e730) *(from the
  code)*: the file found by its name wherever the game's index has it
  (the cut scenes' voices in `sounds/voiceover/cineractive`, music in
  `sounds/music`), streamed once at the voice volume, any number at
  once, the music left as it is. Its id reads done
  (`IsAudioMessageDone`) once it has been stopped, at once if it
  couldn't be played, and otherwise when the stream ends and takes it
  out of the voices kept (0x59e880, 0x59e820). That is a second after
  the sound itself ends *(confirmed)*: in Federation 2's opening, timed
  by when the hosted program opens each voice, each of five voices
  waited on is taken as done 1.00 to 1.01 seconds after its length
  (F2WOR1, 18.85 seconds, started at 23.92 and the next shot at 43.77),
  where the script's timers come out exact.
- **The objectives box** (`ObjectivesDisplay_...`; 0x499bf0, 0x49a6b0)
  *(from the code)*: `gui_glob.cfg`'s "Objectives Pop-Up", a panel of 27
  pieces at (128, 32), 384 × 288, its text from a file of `objtxt.zfs`
  (`F1OB1.txt`: plain lines, the title centred by spaces) drawn from the
  top left of its area in orange (1, 0.47, 0) in the default font, and
  an OK button that puts it away. The script shows and hides it; the
  game menu's restate button shows it again. Never drawn during a cut
  scene. While it's up in a campaign the world stands still; the
  interface and sound run on.
- **The music in play** (`JukeBox`, 0x6bb1d0) *(from the code)*: the
  player's race's `track0`, `track1`... at random, never the same twice
  running, at the music volume; a cut scene stops it, and its end starts
  another.
- **The bridge** (0x648180, drawn in a cut scene under its titles and
  fade, 0x48f9b0) *(from the code)*: `SetBridgeSceneRace` picks its race,
  1 to 4 the Federation's, Klingons', Romulans' and Borg's (`f_`, `k_`,
  `r_`, `b_` in `gui_glob.cfg`), another a default (`d_`); each a
  picture over the whole screen, in six tiles, its view screen clear:
  400 × 200 at (220, 10) for the Federation's. Over it seven console
  lights, flipbooks of `TEX_ANIM_gui.SPR` (its frames over its seconds,
  stepped), begun again by `ShowBridgeScene`. While the bridge is up the
  world isn't drawn whole: only into the view screen, unless
  `ShowBridgeOnScreen` gives the screen to the movie.
- **The bridge's movie** (`PlayBridgeMovie`, 0x47a5f0) *(from the
  code)*: a Bink of `animations/`, in the view screen, its own sound at
  the voice volume, at its own rate, played its count of times (0 or
  under, until `StopMovie`); one already open, nothing. Stopped, its last
  frame stays while the bridge and its screen are up. Federation 1 shows
  Deming's call (`F1DEM1.bik`, 9.3 seconds) after the Premonition's cut
  scene, and `F1DEM2.bik` (50 seconds) before the end.
- **Saving:** the script registers a function to write and one to read
  its variables in the program's `save_scripts` and `load_scripts`
  lists; running scripts aren't saved, and loading clears them
  (0x403540, 0x403390) *(from the code)*.
- **Calls:** the names are Visual C++'s decorated ones, which give each
  function's arguments and how it's called: `@@YA`, a function the
  caller pops the arguments of (cdecl); `@@QAE` and `@@UAE`, a member,
  `this` in ECX, popping its own (thiscall); `@@3`, a variable.

## In Reluva

- **`MissionScripts`** loads the pair into an emulated process
  (`Armada.exe`, 64 MB), the `S` DLL first, and runs their start-up.
  Each Armada.exe import is stood in for by what its decorated name
  says of its arguments: a function goes to the `game` callback by its
  plain name (`GetHandle`, `hot_int::set`), its arguments read as the
  script passed them; a variable gets room of its own. Their C
  runtime's thread-local storage is a table of slots: they run on one
  thread.
- **The rule engine** is Reluva's, as above: the variables, timers,
  rules and scripts kept by the address the scripts know them by, their
  values written where the program keeps them too. `tick` runs a pass;
  `setCineractive` sets the flags for the next. A script started during
  a pass waits for the next to run its first step, a choice of Reluva's:
  the program's walk by index would shift.
- **In play** (`MissionView`, the game functions in
  `play/script_calls.cpp`): a campaign mission's objects on a team are
  its units, the player's team 1, and its scripts run a pass a frame,
  before the computer players think. A unit's handle is its place in
  play, from 1; the map's other objects (its planets) have handles past
  0x100000, for their names. Done as the notes on the program's code
  say *(from the code)* unless marked:
  - **names and paths:** `GetHandle` finds the first unit, then map
    object, of the map's name, exactly; paths are the map's, by name;
  - **orders,** only to a unit the script has taken
    (`SetSpecialForcesFlag`), which the computer player then leaves
    alone *(guessed)*: `Goto` a path, from its first point, on to the
    next within `pathLeadDistance` (150) of each, stopped within its
    `tooCloseToTurn` of the last and below half its top speed, or round
    and round on a path of type 2, each point by the path planner's way
    (0x426e78 hands the path to 0x42c4d0, which plans to its point,
    0x42c6b6) *(from the code)*: Assimilation's cubes, sent on from its
    opening, went straight through the Metreon gas in Reluva while it
    flew them to the point, and three came out with a critical on them;
    `Goto` an object, after a ship where
    it is each frame for good, to anything else, through it if it's a
    wormhole ([wormholes.md](wormholes.md)), stopped if it's gone
    (0x426bc0); with no such path or object, no order at all, the unit
    going on as it was (0x435b20, 0x435b80): Dark Omens sends its
    second wave to a "Moonspot" its map hasn't; `Stop`; `Attack` (order 5) and `AI_Attack` (the
    computer's, 7) keep their target while it's a living unit as hostile
    as it was and chase it anywhere, or go to a point, within their
    reach less 50 of it (0x425f2e, 0x42e160): the distance there, in
    three dimensions, less the ship's own radius, against the longer of
    its class's two reaches, so a ship stops its radius further out
    than its middle's reach (0x427fca to 0x428081) *(from the code)*.
    Sto'Vo'Kor's Borg cruisers, of radius 31.4 and reach 300 in the
    program's memory, stopped 274 from the mining station's point
    *(confirmed)*. They go by the path planner's
    way, as Federation 2's Son'a come round the Metreon gas to the base
    in the program's saves *(confirmed)*. Its target gone, or its point
    reached, `Attack` fights what its alert takes, from where it is,
    and stops only once that's nothing (0x427a2c, 0x42e29a) *(from the
    code)*: Federation 2's last Son'a battleship, its target dead at
    601 seconds, fought on at the base until its sensors failed and it
    saw no one, at 613.9, and stopped then *(confirmed)*. Both refuse a
    target that's gone or destroyed, leaving the ship's order as it
    was (0x4351c7, 0x4355e7) *(from the code)*. A rule stays
    satisfied, firing each pass, till its test turns false, and A Line
    in the Sand's `attack_force3_switch_target3` clears
    `CHECK_FORCE1_TARGET3` where it tests `CHECK_FORCE3_TARGET3`: from
    its first firing at 553.5 it sends `attack_force3` at its third
    point with `Attack` each pass, and the program's ships go there
    all the same and fight on the way *(confirmed)*. Reluva leaves a
    ship's order, target and move be for the same order to the same
    point *(inferred)*: set again each pass, Reluva's waited the third
    of a second a ship sent waits before it sets off
    ([movement](movement.md)) for good. `AI_Attack` hunts on, till its
    survey of the square of its `rangeScan` about it finds no enemy,
    for the target the survey gives each update
    ([computer player](computer-player.md)) (0x4278c0, 0x427f10)
    *(from the code)*. That one isn't
    a commanded target: the program's saves have the hunters'
    `CommandedTarget` 0, and their guns are on what their alert holds
    in reach, kept while it's there (0x42e160, 0x42e540). In
    Sto'Vo'Kor two Borg cruisers so stood by the mining station, their
    guns on the cannons firing at them and their assimilators on the
    station's crew, saved every 7.6 seconds *(confirmed)*. `SetPosition` puts
    a unit at a path's first point, `PointAt` turns it, `BuildObject`
    makes one at a path's point for a player, `RemoveObject` takes one
    away without an explosion *(inferred)*;
  - **the unit's state:** `CraftCannotDie` keeps it from being
    destroyed; `DisableWeapons`, `DisableEngines` and
    `DisableShieldGenerator` put the system out until turned on again,
    unrepaired meanwhile (its byte 0x30, 0x464950);
    `DestroyWeapons` and `DestroyLifeSupport` send it a hit of 100000
    on that system, which takes its hit points and its `crewLoss` of
    the crew, and leaves it off until whole (0x4389a0);
    `DestroyCritical` destroys it *(inferred)*; `SetShieldPercent` takes a
    share from 0 to 1, whatever its name; `SetDilithium` sets the
    player's; `DisableAllAITeams` stops the computer players;
  - **questions:** `IsValid` is whether the handle isn't 0, not whether
    the unit lives; `CountUnits` and `CountUnitsNearObject` count living
    units that aren't derelict, by player and definition, within the
    radius across the plane, `CountUnitsNearObject` about a map object
    as well as a unit (0x4360e0 asks the same flag 4 and that it isn't
    dying) *(from the code)*: Assimilation finds its black hole and
    planet survey sites so, and never did in Reluva while it took only
    units; `GetDistance` to a path's point, or
    between two placed objects (0x4363e0: far if either is dying; the
    second form, which Vendetta's rules watch Worf by), and
    `GetNearestEnemy` (in a square of the range, of the units its
    player sees and takes for enemies by the player they look like,
    0x436a4b) *(from the code)* are across the plane too: Cloak and
    Dagger's patrols, asking it, went for a cloaked Shrike when Reluva
    didn't ask the sight; `GetNearestStarbase` measures from any
    object, a map object's too (0x435770 asks only the flag 4 every
    placed object has, *(inferred)*), as Cloak and Dagger's getaway
    finds our base from a dilithium moon; `InAttackMode` is having a target; `InQueue` being in a
    wormhole's queue, going in or coming out; `LinkWormHoles` pairs two
    wormholes; `IsCompromised` gone, derelict or another's;
  - **the end:** `SucceedMission` and `FailMission` end the mission when
    the game time reaches the time they give.

  - **the grid,** shown or not by `GridVisible`, as the player's grid
    key does; `SetWarpSpeed` sets a ship's top speed, its definition's
    `warpSpeed`, and `CineractiveEnd` puts it back;
  - **the cut scenes** as above (`Cineractive`, `play/cineractive.h`),
    run after the rules each frame, their flags for the next; Space
    skips one, and Esc still opens the menu;
  - **titles, subtitles, voices and the objectives box** as above, the
    voices timed by their length, so a run without sound finishes them
    when the original would; clicks on the box go to it alone.

  - **the player's counters** from the map's saved ones
    ([formats/bzn.md](../formats/bzn.md#after-the-objects)): the
    original's "Premonitions" starts its player with 3,500 dilithium
    (then the script's 6,000), 4,000 crew, and 19 of 400 officers, its
    memory showed, and so does Reluva's;
  - **the music in play** as above, the race's tracks from its file
    (`fed.odf`'s `mfed300.wav`, `mfed115.wav`, `mfed100.wav`), on at the
    third frame unless a cut scene is; the shell's music stops as the
    mission starts.

  - **the game menu** a campaign's, as the original builds it
    (0x5374fc-0x537880): Restate Objectives at y 72, which closes it and
    shows the objectives box again, Save Game at 112 (not during a cut
    scene) and Load Game at 152, then the settings, Abort Mission and
    Return to Game, without a skirmish's Surrender; Save Game and Load
    Game as on [saved-games.md](saved-games.md).

  - **the bridge** as above, its world view through `MapScene`'s inset.

  - **a bridge movie** still playing after its cut scene is skipped
    without `StopMovie`, as Federation 1's skip does, is drawn over play
    in its view screen's place until it ends, under the interface, as the
    original's player draws an open movie in every mode (0x47a410).

  - **the minimap's messages** (`MinimapMessage`): a white ring at the
    unit or the path's point, `n` pixels about it, one pixel wider as
    the program draws it, a circle of 20 lines kept to the minimap,
    shrinking a pixel each `f` seconds till it's gone (0x481c90,
    0x483050); its colour, white, set at 0x575240. Federation 1's, (5,
    0.2) every 2 seconds, shows a second of each two. The game's own
    rings for its alerts (`events.odf`'s `Marker`) aren't made yet.
  - **`ObstacleAvoidence(on)`** sets whether ships steer round each
    other, which the program's steering (0x42d570) tests first: off from
    the start of Federation 1's opening and its Premonition scene till
    they end; on unless a script turns it off.

- **The other missions' calls** (`play/campaign_calls.cpp`), from the
  notes on the program's code *(from the code)* unless marked:
  - **players:** `SetTeamCrew`, `AddCrew`, `SetOfficers`, `AddOfficers`
    and `AddDilithium` set or add to a player's counters and give back
    the new value. The officers' counter is of those free, the limit less
    those in use (the player's record read back so, 0x446640), set up to
    the limit (0x437b70): Finale 6's `SetOfficers` 500, as the fleet
    comes through, leaves its player all 500 free; `SetRelation(player, other,
    stance)` sets one side's stance, 0 enemy, 1 neutral, 2 ally. A
    unit takes another for an enemy by its own player's stance alone
    (0x46a2d0, 0x446ae0), and for an ally only if both stances are ally
    (0x446b00); units' choice of targets, the computer players and
    `GetNearestEnemy` follow that. Unset, a player is allied to itself,
    neutral to and from player 0 (no one's), and an enemy of the rest,
    as every save of the original's has them *(confirmed)*: Vendetta's
    team 3 neutral to Worf, his side still taking it for an enemy;
    the stances are read from such a save with the rest;
  - **computer players:** `AI_Team_Load_AIP(team, file)` turns its AI on
    with the `.aip`'s personality; `EnableTeam` and `DisableTeam` turn
    one on and off; `SetIsAITeam` makes a player a computer one, or not;
  - **units:** `GetRealTeam`, `SetRealTeam` (a unit given to another
    player, in its colour) and `SetPerceivedTeam` (the player it looks
    like); `IsAlive`, `Exists`, `DoesNotExist`; `IsDerelict`, true for a
    bad handle; `GetShieldPercent` a share from 0 to 1 and -33 for a bad
    handle, `GetRealShieldPercent` the shields a disruptor holds back
    when they're down; `SetMaxShields` the most and the shields both;
    `SetSpecialEnergy`, `GetCrew` (-1 for a bad handle), `SetCrew`
    (within its most; a unit that can't die keeps 10 when it'd have
    none); `DestroyShieldGenerator`, `DestroyEngines` and
    `DestroySensors`; `SetImpulseSpeed`, and `ResetWarpSpeed` undoing
    `SetWarpSpeed`; `UnderAttack(unit, seconds)`, hit by another
    player's within them (the time less its last hit's, 0x46a670)
    *(from the code)*; `GetDilithiumOnFreighter`;
    `IsThereARomulanSpyOnShip`; `GetAttackLocation`, the attacker's rim
    towards the target, returned in the place the script passes first;
    `InStopMode`, its order 2, a stop (0x434fb0) *(from the code)*:
    here no script's order running, going nowhere and fighting nothing
    *(inferred)*; and `OutOfSpecialAttackMode` false while the ship
    closes on a special weapon's target, else true for one with an
    order or a beam held *(inferred)*: the program reads the unit's
    current order, true while it isn't 6, a special attack (0x434f60)
    *(from the code)*. A station fires its special on the order or not
    at all here, so it's always out of it: Finale 6 waits so on its
    built transwarp gate, which has opened its conduit;
  - **orders:** `RecruitSpecialForces` takes the first idle unit of the
    player's of that definition for the script and writes its handle;
    `StopAllShips` stops those its filters leave; `Patrol` makes the
    path's type 2, so it and any ship sent along it after fly it round
    and round, and sends the unit along it (0x435c20); `Build` puts the item in the unit's
    queue *(inferred)*; `Special_Attack` gives the unit order 6 with its last
    special weapon of that definition, matched on 8 letters, and the
    target (0x435359) *(from the code)*; the ship flies to the target
    and fires when the gap between them, less their sizes, is within
    the weapon's range *(inferred: the order's steps aren't read; the
    player's special buttons and the computer players' specials go the
    same way)*. Reluva had fired at once from anywhere: Call to Power's
    Cardassian containment vessel, at its rally point, pulled the Omega
    particle 4,500 across the map in six seconds;
    `Cloak`, `ImmediateCloak` and `Decloak` press its cloak's button;
    `SearchAndDestroy` gives it the player's Search and Destroy
    ([movement.md](movement.md#search-and-destroy)) *(from the code)*;
    `AttackMainEnemyBase` sends it after the nearest starbase it's at war
    with *(guessed)*; `Mine` sets a freighter working for its nearest mining
    station; `RemoveAllCraft`, `RemoveAllObjects` and `ReplaceObject`
    (the new unit in the old one's place, for its player, nothing else
    kept);
  - **finding and counting:** `CountUnitsNearPoint`, `CountVisibleUnits`
    (the one seeing first), `CountVisibleUnitsNearObject` (seen by the
    unit's own player), `IsVisibleToTeam`, and `GetNearestObjectNear
    Position` and `...NearMe`, across the plane, units and the map's
    objects, a radius under 0 no limit. The original counts against each
    unit's mask of the players seeing it (its +0xb0, 0x435f60) *(from the
    code)*; Reluva works the mask out for each player as it does the
    player's sight: within a sensor reach of its or its allies' units or
    its spies, a cloaked unit only where detected *(inferred)*. Taken to
    see everything, the Klingons of Cloak and Dagger "saw" the fleet at
    0.02 s, 2,000 out, and the mission went to its failure path;
  - **the people aboard ships:** `CreateSpecialFlag` puts a named
    person on a unit and gives its id; `TransferFlag` moves one carried
    to another unit, whatever its restrictions; `RestrictSpecialFlag`
    and `ClearRestrictions` keep its bits and lists; `GetLocationOfFlag`,
    `GetRealTeamOfFlag` and `GetPercievedTeamOfFlag` its carrier, its
    player, or the player it looks like (-1 for none);
  - **attacks** to a point (a `Vector3` passed whole, three words),
    and `AI_Attack` with no target, as above: it hunts at once;
  - **`SetPosition` on a map object** moves it, drawn and on the
    minimap: Federation 5 moves its nebulae about every 3 seconds;
  - **`Special_Attack` at a point** jumps a transwarp there (Finale 6's
    escape); `GetLocation(path, point)` gives a path's point;
  - **the decoration:** a function returning a class by value
    (`GetAttackLocation`'s `Vector3`) is given the place for it ahead of
    its arguments, and gives it back;
    a point passed whole takes three words, and the arguments after it
    are counted on past them;
  - **the world:** `PauseSimulation` holds the world still while the
    scripts and the camera run on, `UnpauseSimulation` lets it go;
    `CenterCamera` on a path's point, or the map's middle without one;
    `SetWormholeTeam` keeps a wormhole for one player's ships;
  - **the rule engine's `hot_float`:** from -1, changed only by a value
    that differs, a NaN never stored; the program's own
    `strength_team_1` to `8`, each player's units' most shields added up
    every 200th pass, from 0.

  - **an ally's attacks:** `GetAllyShipAttacks(p, q)` and
    `GetAllyStationAttacks` count the attack orders player q gave on
    player p's ships, or stations, while p doesn't take q for an enemy,
    at most once a second on ships and each 0.05 seconds on stations
    (0x426092, 0x446210); the computer's own attack order (`AI_Attack`)
    isn't counted;
  - **the transporter's glow:** `AddTransporterEffect` puts
    `xtransport` over the unit till `RemoveBillboardEffect` takes it off:
    `weapon.spr`'s 4 × 4 sheet, 32 frames a second round and round,
    added on, a square facing the camera its radius each side, moved its
    radius towards the camera (0x469be0, 0x5829c0) *(from the code)*.
    A unit sending a boarding party, and the one it's sending to, show it
    too while the transport lasts (0x463630);
  - **the credits:** `StartCredits` shows `Credits2.txt`'s pages over
    play, as the main menu's credits show `Credits.txt`'s, with the same
    font model and timing, round and round till `EndCredits`; drawn
    after the world, before the interface, 150 ahead of the camera as
    the menu's are (0x4391e0, 0x5ac78c) *(from the code)*. Their letters
    are lit as the menu's, where the program's take the map's own light
    *(inferred)*;
  - **a borrowed AI script:** Romulan 1's script imports from
    `AI/Klingon_Medium_Script.dsl`, which is loaded and started first,
    from `missions/` else `AI/`, as Windows' loader would; its start-up
    loads its rules, `Klingon_Medium_Rules.drl`, through `Load_Rules`,
    which binds to the half-started script DLL (0x4068a0). Each player
    the scripts name gets a character of its own; a rule made on its
    rule engine (the character's 0x38) is its, and its condition and
    action are called with it. `Add_Team_To_Group` adds the player's
    character to a group and calls the group's entry functions on it;
    `add_group_entry_function` calls them on the members there are
    (0x4043c0, 0x4047f0). `add_character_param` and `nth_param_ptr`
    give a script its character, and `trash_rule` by name takes the
    newest of the character's of that name. So team 2 gets
    `klingon.aip` through `AI_Team_Load_AIP(character, file)` *(from
    the code)*. No campaign map uses Romulan 1; the scripts tool runs
    it. A debug build's C runtime's `HeapValidate` and `DebugBreak` are
    stood in for;
  - **alert levels:** `SetRedAlert`, `SetYellowAlert` and
    `SetGreenAlert` set the unit's ([combat.md](combat.md));
  - **transwarp gates:** `GetTranswarpExitWormhole(gate)` gives the far
    end of the gate's open conduit, none while it's shut;
    `GetNearestTranswarpGate` the nearest unit whose definition says
    `isTranswarpGate`;
  - **a unit exploding:** Reluva takes a unit away at once when it's
    destroyed, where the program lets it explode first; the scripts see
    it as exploding for 2 seconds after *(guessed)*: `IsExploding` and
    `Exists` hold, `IsAlive` doesn't, and a person aboard is still there,
    lost with it after (0x5597d0). Romulan 2 notices Oldan's death so;
  - **the sky:** `Starfield_Load_Background_Geometry` swaps the model
    drawn behind everything (`MbgBorg.sod`, `Mbgomega.sod`), as Borg 1's
    scenes move from one system to another.

  - **the eye-only shots** (`CineractiveShot(unit, flag)`, `(path,
    speed, flag)`, `(path, point, flag)`): the camera looks along the
    eye's own way, the unit's heading, the path's tangent or +z, or
    along the camera offset's path with the flag (0x4ec400, 0x4ec990,
    0x4ebc50); none of the campaign's missions uses them.

  The program never hands a person aboard to another ship of itself:
  only the script's `TransferFlag` does, or the player's Special
  Transport order, which its own tooltip calls obsolete (0x425a07,
  0x46d8e0) *(from the code)*.

  - **the tracking shot** (`CineractiveShotTrackLeft`, 0x4ec0b0): the
    eye at a path's point, the look at another's till the unit is ahead,
    left of the middle and going left; then after it, at the point of
    the screen's middle it was at, on a spring of strength 1 damped just
    so, matching its velocity, at the speed a look along a path last set,
    always done (0x4ee149) *(from the code)*. No mission uses it.
  - **a script's hold flag** (its 0x18), which stops its steps: nothing
    in the program or the missions sets it (0x4066f0) *(from the code)*,
    so Reluva has none.

  Saving and loading a mission are on [saved-games.md](saved-games.md).

- **Special weapons on the attack** *(from the code)*: a computer's ship
  on the computer's attack order (`AI_Attack`, 7) bids for its side's
  special weapon, each side's every 5 seconds times its difficulty's
  modifier, the side thinking or not (0x4193b0, 0x428530); the best bid
  is fired. A ship given a target, or firing at one, looks round at
  nothing (0x4280fb), so only its weapons needing no target can be
  scored; the scores are as [combat.md](combat.md) has them.
- **`reluva-tool storm3d mission-scripts <game folder> <mission> [-run
  seconds]`** loads a mission's scripts, runs them 30 passes a second
  with each shot taken as done at once, and lists each call they make
  of the game, with its arguments.

### Reading a mission's rules

`reluva-tool storm3d mission-rules <game folder> <map>` loads a
mission's two DLLs with no game behind them, so their start-up makes
the rules, and lists each rule with what its test and its action reach:
the game functions called (a variable's members named by the variable,
`WORF_STAGE.hot_int::operator=`), the text pushed (paths, units' names,
sound files), and the steps of the scripts an action starts, each a
function of the scripts' given by its address. The code is read, not
run: calls through the imports are named, the scripts' own functions
followed four deep. A variable is named whether it's reached through an
import or is the scripts' own, and a function whose address is put in
a register and called through it again and again (Dark Omens' scripts
do this) is named at each call. A float pushed, between a half and 65,536, is
shown as its value: a timer's seconds before its `timer_int::start`
(The Enemy Within's Avenger comes 650 seconds after its opening). So a mission's triggers and what follows them are
known before it's played. Vendetta's `first_wormhole`, once the opening
is over and a distance holds, centres the camera on `W1` and gives
three `Goto`s, Toral's ships sent through after Worf; its
`second_wormhole` waits on `CUE_DEATH_BASE_DEAD`, the radiating base
destroyed first.

Call to Power's containment vessel, which its goal (the Omega particle
captured) waits on, comes 1,400 seconds into play *(confirmed)*:
`begin_mission` starts the timer `containment_timer` for 1,400
(0x10008bc7 in the scripts' DLL), and `build_containment_unit_romulan`,
when it runs out, builds `romega` on `rom_containment_path` and sets
`BUILD` to 0 (0x10009dd0). The rule `containment_timer` only builds
again: its test (0x10002cb0 in the rules' DLL) wants `MISSION_BEGIN`
set, `BUILD` 0 and the vessel dead, and its step (0x10009e90) sets
`BUILD` to 1 and the timer to 500, so a lost vessel is replaced 500
seconds later. `BUILD` starts at 1 (0x10007470), as the original's
memory showed at 58 and 199 seconds. A player's run of the original
(footage) has the vessel at the starbase at about 27 minutes into the
video, and the mission won by play. The goal is met when the particle
and the vessel are both within 200 of the starbase (0x10002d50 in the
rules' DLL) and no Cardassian (player 6), nor Ferengi (player 5) unless
they were bought off, is within 700 of the particle (0x1000a2c0)
*(from the code)*. The particle is a ship on no team (`Momega`, its
class `wingman`, no engines): Reluva makes such an object a unit,
neutral, so the beam can take it; the map's other objects on no team
with a ship's or station's class, Ferengi scavengers and a Jem'Hadar
yard, are left as scenery *(guessed)*.

## Sources and checks

- **Where the facts come from:** the DLLs' import and export tables,
  their disassembly (the `R` DLL's rule set-up at 0x100025a0 in
  `Federation1R.drl`), and Armada.exe's exports.
- **How it was checked:** `mission-scripts` on Federation 1: both
  DLLs start without a fault, the calls listed above; run, the opening
  cineractive's calls (`CineractiveStart`, `FadeIn`, the shot
  `ENTFLYBY`, `AudioMessage("Mfed25.wav")`) follow, and with no units
  (every `GetHandle` 0) the rule for a lost construction ship fires.
  `engine-shot` starting "Premonitions" from the single-player screen:
  the opening's calls in order, the ships flown to and then put at
  their `...START` paths as in the original's first frame of play, the
  title "'PREMONITIONS'" and the Dominion patrols sent off; the
  dilithium 6,000, as the script sets it. The opening runs as long as the
  original's, about 57 seconds of the script's clock: Picard's log
  (`F1PIC1.wav`, 26.8 seconds) over the pan round the Enterprise, which
  the rule ending it waits on, then the fade, the zoom-out and play;
  frame for frame the same shots at the same moments as the original's
  run with DirectSound's position notifications. Before those were made
  in the emulator, the original's voices all ended at once and its
  opening ran 27 seconds.
- **Federation 1 played through** with `engine-shot`, the player's
  clicks given: the starbase and mining station built, the Dominion's
  reinforcements and the second objectives; the Premonition's scene,
  the Premonition and the Borg brought through the temporal gates
  ([wormholes.md](wormholes.md)); Deming's call on the bridge and the
  third objectives. Left alone, the Borg destroy the Premonition and
  the mission is lost ("THE PREMONITION HAS BEEN DESTROYED", then
  `FailMission`); with the Enterprise and its two escorts sent to it,
  the Borg are beaten, the second bridge movie (`F1DEM2.bik`) plays,
  and `SucceedMission` brings up the debriefing.

## Open questions

- When the computer's attack falls back to a shipyard (its race's
  `retreatStrength`, `crewRetreatRatio`), and the special weapons its
  retreat bids for: not made, and a script's units never fall back.
