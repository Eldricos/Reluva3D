# Star Trek: Armada: combat

> **Status:** partial · **Code:** `src/engines/storm3d/play/combat.cpp`, `src/engines/storm3d/play/mission_view.cpp` · **Checked against:** the original running a skirmish in Reluva's x86 emulator, its draws every second as its starbase fought one of its own construction ships · **Confidence:** seen, not traced, but a hit's course and the special weapons from the code

## Overview

A unit with weapons attacks what it's told to: its attack button, then
a click on the target. Each weapon fires on its own `shotDelay` while
the target is in its `range`; each shot flies at its ordnance's
`shotSpeed` and does its `damageBase`, give or take its
`damageVariance`. Damage comes off the shields, a unit's `maxHealth`,
which come back at its `shieldRate`; what they can't take lands on a
system, on the hull, costing crew, or critically, destroying the unit.
There's no hull of points: a unit is destroyed only by a critical hit,
and one without crew is left derelict.

## How it works

### Watching the original

The skirmish's sides start far apart, but the original lets a unit
attack its own: its starbase (`fbase`) was told to attack a
construction ship (`fconst`) 60 from it, and the host wrote its draws
every second from then to 140 seconds.

- **The starbase's weapons:** eight `fbpulse` (`weapon1` to `weapon8`):
  range 400, a shot each 4.5 seconds, its ordnance `fbpulseo` 22 give or
  take 2, at 300 a second, its sprite `pphaser` (50 long, 8 across).
  All eight fired together, from the order on.
- **The shields' bar over the target** (`large_shield_bar`, as the
  selection's health bar, 20 across over this ship) fell 4.94 at each
  volley, a quarter, and came back 0.1 a second between them. Eight 22s
  are 176, a quarter of 700, the ship's `maxHealth`; 0.1 of 20 a second
  of 700 is 3.5, its `shieldRate`: its shields are its `maxHealth`.
- **The bar's colour** went with it from (0, 128, 0) full to (128, 0, 0)
  empty: (31, 96, 0) at three quarters. On the info panel the selected
  unit's shield bar went the same way from (0, 255, 0) to (255, 0, 0).
- **The hull:** the shields were gone at the fifth volley, 18 seconds in;
  the ship lasted the sixth and not the seventh, 27 seconds in, which
  the code below doesn't account for: it has no hull of points.
- **Destroyed,** it left debris and its officers went back to the count
  (4 to 2 of 120); the selection lost it.

### Crew and systems

The construction ship's crew, on the info panel once it was selected at
67 seconds: 390 of 500 after five volleys, 235 after the sixth, the
first all on its hull (155 at once), then 229, 224, 218 and 213 a
second apart, about 5.5 a second between volleys. All five of its
system icons were red from then, and it burned.

From the definitions: a shot's ordnance has `shieldCrewModifier` (0.2
for the starbase's) and `hullCrewModifier` (0.3); a unit has five
systems, each with `<system>HitPoints` (10 each for a construction
ship), `<system>HitPercent` (the share of the hits it takes: shields
7.5, engines 2, weapons 10, life support 2.5, sensors 7.5; the hull 70,
critical 0.5), `<system>RepairTime` and `<system>CrewLoss`, and
`lifeSupportLoss` (2). `ART_CFG.h` has the debris: the "chunk manager",
`ST3D_CHUNK_DENSITY` 0.8, pieces flying at up to 70 and turning at up
to 4 a second, for up to 2.75 seconds, as the original's shards were
gone within two.

From the code *(from the code)*:

- **A hit** (0x461c60): all its damage on the shields (`RTS_CFG.h`'s
  `SHIELD_DAMAGE_PROTECTION`, 1, the share; the program's own 0.8 if it
  isn't set); while they're up, what passes the ordnance's
  `damageThreshold` costs that much times its `shieldCrewModifier` of
  the crew in percent, and a whole one more at most. Only what the
  shields couldn't take goes on, to where the roll (below) puts it:
  - **a system**, losing whole hit points, what's under one kept for the
    next hit; brought to nothing, or hit while out, its `CrewLoss` percent
    of the crew and one more;
  - **the hull alone**, no points, only crew: the damage times the
    ordnance's `hullCrewModifier`, in percent, and one more at most;
  - **critically**: destroyed, if a whole point got through.
  The shields at nothing are kept at nothing: they don't destroy a
  unit, as one set to nothing in the original's memory showed. A hit
  takes them below nothing, through an add with no floor (0x46af20 to
  0x46aff0), and what goes on is the part that bypassed them less where
  they ended, so the whole overflow; then, at nothing or under, they're
  set to nothing and their delay starts (0x461feb). So no overflow is
  carried to the next hit *(from the code)*.
- **Under one crew** (0x463410): none, and the unit derelict (its
  +0x4dc): its systems off; one being decommissioned is destroyed
  instead (0x4634bf). It isn't destroyed, and it doesn't keep its
  player in the game ([play.md](play.md#a-skirmish-lost)). It has no
  shields or energy: the original's save of Vendetta had its crewless
  wrecks (Pooj, Baal) on none of either, with no target, so a party
  can board them, which wants shields under a hundredth (0x463803)
  *(confirmed)*. Nor does it take a target or chase one *(inferred)*.
  A unit takes another for an enemy by its own player's stance to the
  player the other *looks* like, `SetPerceivedTeam`'s (0x46a2d0 ends at
  0x46a34a with the target's +0x19c) *(from the code)*: Cloak and
  Dagger's getaway, ours but made to look Klingon, flies out past the
  prison's guns, where Reluva, taking the player it was of, had them
  destroy it in seconds.
  A craft's test of a unit as its target passes over a derelict, but
  for a player whose flag 0x434b70 sets (0x42e127), taken for the
  computer's *(inferred)*: Worf's guns, picking their own target,
  destroyed the derelict he was sent to crew. The alert tests the target
  it holds by the same test each time (0x42e5ce calls 0x42e070), so a
  player's ship lets go of one left derelict *(from the code)*: in A
  Good Day to Die the program's player's base and destroyers stand
  idle by the crewless rebel destroyer in every save from 406.3
  seconds to the end, none of them with a target *(confirmed)*.
- **The roll** (0x461930): a whole number from 0 to 99, less each
  system's `HitPercent` in turn, engines, life support, weapons, the
  shield generator, sensors, then the hull's; it lands where it first
  goes below nothing, and past them all it's critical. The definitions'
  `criticalHitPercent` isn't read for it: the critical's share is what's
  left of the hundred, 15.5 for the Defiant (its others 84.5), none for
  the construction ship (99.5, the roll whole) while its systems work.
- **A system brought to nothing** is turned off and its share split
  evenly among the systems still working (on, or knocked out for a time
  with hit points left); the last to go hands its share to nobody, so it
  joins the critical's. The hull's share never changes. Its own share
  is zeroed as it goes (0x461eb7), and it takes it back only once
  repaired whole (0x463c10, 0x463cc0), not as its repair starts: Reluva
  had handed it back at once, so Extermination's Mother Entity, its
  systems 1 point each and repaired with no crew, never took a
  critical and outlived minutes of fire. So the construction
  ship, each of its systems 10 hit points, lost one to each 22-point
  shot past its shields; with all five out their 29.5 is critical, 30
  rolls in 100 a shot, and eight shots in the seventh volley destroy it
  94 times in 100 *(inferred)*: its five red icons after the sixth
  volley and its end at the seventh are the same thing.
- **Shields brought to nothing** wait the class's `shieldDelay` (3 in
  `craft.odf`) before they come back (0x461ff3). Which system is which
  in a unit, by their shares and crew losses in the original's memory
  (2 and 5 the engines', 2.5 and 3 life support's): engines at +0x518,
  life support +0x588, weapons +0x550, the shield generator +0x4e0 (its
  loss drops the shields), sensors +0x5c0.
- **A shot landing** (0x449d60) does its ordnance's `damageValue` and
  `damageVariance` times a random number from -1 to 1 (0x4fa4c0: the
  game's own generator, its seed times 2,273 and 31 added, modulo
  0x19981595, the remainder of 100,001 less 50,000 over 50,000), times
  a factor its caller gives, carrying the ordnance's `damageThreshold`
  and crew and hull modifiers with it. One system is picked for it
  (0x461930): a roll from 0 to 99 run down each system's share in turn.
- **A weapon's chance** is its `hitChance` changed by six modifiers, the
  definitions' own comments say ("Modifier that changes the percent
  chance (from hitChance)"): the shooter's `stopToHitModifier`,
  `slowToHitModifier` and `warpToHitModifier`, and the target's
  `toHitStopModifier`, `toHitSlowModifier` and `toHitWarpModifier`.
  The pulses' and torpedoes' base definitions (`pulse.odf`,
  `photon.odf`) hit 0.7 of the time, with 0.5 more at a target stopped
  and 0.1 at one slow; the phasers' (`phaser.odf`) all of the time.
  The program adds only the stop and warp modifiers; the slow ones are
  read but never used ([hit chance](#hit-chance)).
- **The debris** is the model's faces, each a piece of its own
  (0x572a40, the chunk manager): face by face, the density, 0.8, is
  added up, and each time the sum comes past 1, a face is broken off
  and 1 taken away, about four faces in five, starting from nothing
  again at each of the model's meshes; past
  `ST3D_CHUNK_MANAGER_MAX_CHUNKS` (1,500), the oldest go.

### Hit chance

A weapon's shot is rolled when it's fired (0x503480) *(from the code)*:

- A shot at something that isn't a craft always hits. So does one at a
  craft whose engines aren't on (+0x518, the engines' Active), and one
  at a derelict (+0x4dc). The program's saves have every station's
  engines off, and the wrecks', so a station is never missed.
- Otherwise the chance is the weapon's `hitChance`, kept per target
  class (0x4f8e00). The shooter's speed state adds its
  `warpToHitModifier` at 0 and `stopToHitModifier` at 2. The target's
  adds `toHitWarpModifier` at 0 and `toHitStopModifier` at 2. At 1
  nothing is added: the slow modifiers are read but never used. A roll
  from 0 to 1 (0x4fa510) at or under the chance hits.
- The speed state is the craft's `craftSpeedState` (+0x688), as saved.
  A craft starts at 1 (0x45ebfd). Flying for a point, it's 0 while
  farther than its physics' `tooCloseForWarp` from it (0x42cbc4), and
  1 nearer (0x42cb8a). The 0 also needs a flag its caller passes; which
  moves leave it clear isn't known. It's 2 when the move ends (0x42ca83,
  0x42cc82). Facing its target to fight, it's set to 1 each frame,
  unless its engines are off or it's derelict (0x42accd).
- Flying, a craft whose physics hasn't `borgPhysics` is set to 2 once
  within its `tooCloseToTurn` of the point (0x42cbe1, 0x42d190). With
  `borgPhysics` it's set to 2 there only when it's flagged to stop at
  the end (+0x104, 0x42cc15). In the program's first saves of A Line in
  the Sand, Unholy Alliances and four other missions, nearly every idle
  craft the map placed is at 2. The Cubes, spheres, Diamonds and
  Locutus, whose physics (`bbatphys.odf`, `bcnsphys.odf`) are the only
  ones with `borgPhysics`, are at 1 *(confirmed)*. So an idle craft is
  held at its own place by this flight, and a stopped target is hit
  more often *(inferred)*.
- In the program's saves, Vendetta's Worf fighting in place was at 1,
  three destroyers waiting were at 2, and A Line in the Sand's moving
  ships were nearly all at 0 *(confirmed)*. So a stopped target fighting
  back is hit as often as a slow one: pulse.odf's 0.7, where 0.5 more
  would make it sure.

### A fight with the computer

The Defiant from the chase (`fdestroy`: 150 `maxHealth`, 80 crew, two
`dpulse`) was sent by the minimap to the computer player's base, 5,000
off. It came under the computer's starbase's fire at 236 seconds and
was gone by 248, having fired back from about 200 off, within its
pulses' reach, without circling; the shield glowed where its shots
struck. Its memory at 243 seconds: 13.5 of its 150 shields, 79.4 of its
80 crew, its five systems whole at 10 hit points each, and its height
38.5. A ship's crew so falls little while its shields last, the
starbase's pulses (22 against a `damageThreshold` of 23) passing the
threshold only now and then, as the code has it; that the construction
ship lost 110 of its 500 while its shields lasted, above, isn't
explained by it.

The systems in memory: engines (`enginesHitPercent` 2,
`enginesCrewLoss` 5), life support (2.5, 3), weapons (10, 2), and the
shield generator's and sensors' (7.5, 2 each); then the hull's 55 and
the critical's 15.5. The Defiant's end, between frames with its shields
nearly gone, fits a critical hit, the 15.5 of the hundred the code
gives it.

### Boarding, capture and repair

From the code *(from the code)*:

- **The transporters** (0x463630, 0x463710): a ship with more than
  `TRANSPORTER_MAX` (5) crew can start. Each `TRANSPORTER_DELAY` (1
  second), while its target is within `TRANSPORTER_RANGE` (500), it
  sends a party of `TRANSPORTER_MAX` crew: to another player's only
  while that unit's shields are at 1% of their most or less (else it
  stops), the party landing `TRANSPORTER_ACTION_DELAY` (1 second) later;
  to its own player's at once, while that one is short of crew. The
  first party goes whatever crew it leaves; after each, it stops if the
  next would leave its race's `crewRetreatRatio` of its most crew or
  less (0.1 for the Federation) (0x4639a7). Vendetta's Worf, down to 10
  of 100, crews the derelict shipyard with his one party.
- **A party landing** (0x555400): on a derelict, its crew aboard and the
  unit its player's; on a unit of its own player, its crew added; on
  another's, a fight: the party's crew times its race's
  `boardingStrength` against the crew's times theirs, the bigger side
  keeping the difference over its strength in crew. The defenders
  beaten, the unit is the party's player's, its survivors its crew; a
  tie leaves it derelict.

From the files: the order buttons' tooltips (`Dynamic_Localized_Strings.h`)
say what they do. Transport, the rail's last button, "sends a boarding
party over to another vessel. On enemy vessels, the boarding party will
fight the crew and take the ship over if no crew remains. It will
reinforce crew on friendly vessels." Recrew, a station's, reinforces
it "with crew taken from the crew pool"; Repair and Recrew sends a ship
"to the nearest shipyard for faster repair and recrewing from the crew
pool". `RTS_CFG.h` has the transporters: `TRANSPORTER_RANGE` 500,
`TRANSPORTER_DELAY` and `TRANSPORTER_ACTION_DELAY` 1 second,
`TRANSPORTER_MAX` 5. Each race's definition (`fed.odf`, `kling.odf`,
`rom.odf`, `borg.odf`) has its crews' `boardingStrength` (the
Federation's 1.0, the Klingons' 1.5, the Borg's 1.75), `repairStrength`
(1.5, 0.75...), `crewYellowStatus` and `crewRedStatus` (the shares of a
crew its display warns at) with `repairYellow` and `repairRed`, a
`crewRetreatRatio`, and `crewAccumulationRate` 3.5: the crew a starbase
adds a second, more near a planet ([play.md](play.md#the-crew)). A unit built starts with its `crewCost` aboard,
of its `maximumCrew`: the starbase's 800 of 1500, as the original's
display. One a mission's map places starts with the crew the map gives
it ([bzn.md](../formats/bzn.md#objects)): Federation 2's starbase
with 1500, as the original showed it *(confirmed)*.

### Chasing

A shipyard built, and a destroyer (`fdestroy`, its `dpulse` reaching
250) from it, the destroyer was told to attack a construction ship 186
away (A, then a click on the ship). It fired from where it was. The
ship was then flown 300 away: the destroyer moved 93 towards it,
stopped 246 from it, just inside its reach, and fired again from
there, the ship's crew falling (492 to 479 over 30 seconds). Their
places were measured on the frames against the shipyard's site, to
about ten units.

### Reloading and range

- **Reloading** *(from the code)*: every frame, the program walks all
  its weapons (0x502840) and runs each one's update, whose first step
  counts its reload (+0x2c) down by the frame's time, times Death
  Chant's pace while that lasts, and no lower than 0 (0x5030f0). The
  only one passed over is one whose unit is held by an effect
  (0x46db40). A shot adds its `shotDelay` (the weapon's definition
  +0xf4) back on (0x502387). So a weapon reloads with a target or
  none: an idle unit fires as soon as one comes into reach.
- **The fire routine** for a cannon (0x502c10) fires when it's asked
  to (+0x30), is ready, its unit isn't destroyed and has the energy.
  It has no range test of its own: that's made where it's asked.
- **Range and landing** *(inferred: Federation 2's last Son'a, logged in
  both games)*: the program's starbase's eight hits on the ship landed
  one by one from 596.09 to 597.07 as it came on at 80 a second, not
  together. That fits each weapon in range from its own hardpoint
  (`weaponHardpoints`, up to 35 from the station's middle) to the
  target's middle, 400, the shot flying from the hardpoint at 300 and
  landing where it reaches the target's box: the first at about
  596.12. The cruiser's first hit fits 300 from its middle, and the
  turret (reach 300) didn't fire at the ship stopped 310 away. Of a
  weapon's hardpoints, it's the one nearest the target that fires
  *(inferred)*: from the first one listed, Assimilation's Locutus, 300
  from a Romulan cruiser's middle and stopped as in its reach, never
  fired from its far side, and the wave the program's Borg beat at 940
  killed it.
- **Letting go** *(inferred)*: the alert takes a target by the distance
  between the two units' edges, within reach less 25 (0x42e591), so a
  unit that can't move lets one go by the same measure, once it's past
  its weapons' reach.

### Research and special weapons

From the definitions:

- **A weapon with `special` 1** is fired by its own button on the rail
  over the display (`b_<weapon>`), not at what the unit attacks. 67 are
  so, of 15 kinds (`classLabel`): cannons, launchers and area weapons,
  mine layers, cloaks and cloak detectors, beams that hold or tow
  (`toggleweapon`), wormholes, self-destruct, regeneration and more.
- **Special energy:** a unit has `maxSpecialEnergy`, coming back at its
  `specialEnergyRate` (the Defiant's 1000, 10 a second); a special
  weapon's ordnance costs its `specialEnergyCost` (an Antimatter Mine
  all 1000; the cloaks keep theirs on the weapon). The info panel shows
  it as `infoSingleEnergyBar`, in `infoSingleEnergyBarColor`, yellow,
  over its `DisableColor`: the Defiant's five yellow pips on the
  original's frames.
- **Research:** a research station's build items are pods (`fresear`'s
  `fedpod1` to `5`), each built as a ship is (Antimatter Mines' 40
  seconds, 200 dilithium, 10 officers), each giving one ship class's
  special weapon. Nothing in the files names which: the pod's tooltip
  is the weapon's without its key ("Antimatter Mines - Defiant", the
  weapon's "Antimatter Mines (^F^1) - Defiant"), so for all 39 pods but
  the five Tachyon Detection Grids, whose weapons say "Detect Cloak"
  *(inferred)*. Before research, the original's Defiant had its mines'
  button dark.
- **Researching, seen:** a Research Facility built, its menu had four
  pods lit and Corbomite Reflector (`fedpod1`) dark. Antimatter Mines
  ordered took 200 dilithium and 10 officers at once (24 to 34), was
  built as a model on one of the facility's arms, growing, and done 40
  seconds on, its button in the menu was dark: a pod is built once.
- **Antimatter Mines** (`gamine`, its ordnance `amine`, an `antimine`):
  a mine left where the ship is, seeing units within its `detectRadius`,
  stations as well as ships (any with orders and systems, +0xbc & 8,
  0x4e6895; Vendetta's hint has them help destroy a base)
  (250), going for them at its `shotSpeed` (45), for 30 seconds
  (`lifeSpan`), doing 50 give or take 5; drawn as `wantmine.sod`.
  *(from the code)* (0x4e6780, 0x4e6330, 0x4e6490): a mine stays still
  until a ship within its `detectRadius` that isn't its layer's nor an
  ally's, the first found, then homes on that one alone, at its
  `shotSpeed` from the first (`shotAccel` is read but not used), turning
  at most its `omegaTurn` (2.5 the antimatter mine's) a second; it hits
  on the shields while they're up, else within a step, and goes if its
  ship does. The program flips one part of the turn when it's held to
  `omegaTurn`, which looks like a slip and isn't copied.
- **The Ultritium Burst** (the Diamond's `gutribm`): its beam does no
  harm, but leaves its `objectName`, `muball`, at the point aimed at,
  for its `lifeTimer` (5); the ball fires its own weapon, `guballbm`,
  an area cannon, every `shotDelay` (1) at up to `maxTargets` (5) of the
  others' units within its `range` (300), each a phaser of 200 give or
  take 20 (0x4e2910, 0x450ec0) *(from the code)*. Its definition gives
  no `needTarget`, so the computer fires it with no target, and that
  only triggers the weapon (0x4286ad, 0x460930, 0x5002f0)
  *(from the code)*. Reluva holds such a trigger, energy unspent, till
  the ship has a target in the beam's reach, then fires at it
  *(inferred: A Line in the Sand's Diamonds fire a moment before they
  pick a target, and wear down the player's ships as the program's do)*.
- **Sensors out** (hit to nothing, knocked out, jammed by the
  positronic jammer for its `specialValue`, or derelict) only bring the
  unit's sight to its `damagedScan`; its weapons' reach and aim stay
  (0x461c38) *(from the code)*.
- **A system out comes back** only once it's whole again, not as soon
  as it has a hit point (0x463fa0, 0x463cc0) *(from the code)*.
- **Difficulty** *(from the code)*: the game settings' (1 easy, 2
  medium, 3 hard) in a campaign, medium in any other game (0x43f803).
  In a campaign every hit on the player's units is first `RTS_CFG.h`'s
  `EASY_DAMAGE` (0.5) times or `HARD_DAMAGE` (2) times itself
  (0x461cbc); the computer players fire their special weapons each 5
  seconds times `EASY_`, `DEFAULT_` or `HARD_SPECIAL_WEAPON_FIRE_MODIFIER`
  (2, 1, 0.2), a skirmish's by each one's own setting (0x418b50).
  Changed in play, from the game settings (the campaign's only), the
  damage is the new one's from the next hit; each side's fire modifier
  is worked out afresh, but the wait already running keeps its length
  until that side's next special weapon fires (0x431310, 0x427ee8).
- **Scores wanting the AI's map or a black hole** *(from the code)*:
  - **Temporal displacement** (0x4e0ff0): hit within the last second
    among enemies of attack above 1.5, at their middle, 3 with its own
    shields or crew under a quarter, else 2(A - 1.5)/A; otherwise at the
    hottest threat its side's map saw, if that's 1500 or more, at its
    place midway up, scoring it times 0.0005. The map keeps, as each
    enemy's maxHealth times attackPower is added to its 400 cell, the
    cell's sum so far whenever a unit the side sees beats it, and that
    unit's x and z (0x420920).
  - **The warp core overload** (0x4e2c60): nothing with fewer than two
    enemies or no black hole within 600; else a third an enemy, twice
    that if the most shielded enemy can move and is within the hole's
    `GravityRadius` (`mblkhole`'s 450). The hole found is the last in the
    map's order within reach, not the nearest (0x44dc80). Its retreat
    score (0x4e2c10): 1.2 by a hole within 400, else a third an enemy
    under three, 1 from three.
  - **The wormhole generator** (0x4fee80): 2 whenever the side's map has
    a cell explored with enemy stations, or none explored at all (the
    count starts at -1, which isn't 0); fired at an enemy surveyed.
  - **The poleron torpedo** (0x4dbbc0): twice its score at a target that
    can move by a black hole within 400.

### Nebulae

A nebula acts on the ships and stations in it each pass *(from the
code)*:

- **Which:** the map is cut into cells of 50; a nebula takes each cell
  whose middle, on the plane y = 0, is within its `effectRadius` of it
  (0x43ccc0). A unit is in it when its cell is. Each of the five types,
  `mnebula1` to `mnebula5` by name, acts once on a unit in any of its
  kind, however many overlap (0x43d060).
- **The systems** its definition disables, `disableWeapons`,
  `disableShields`, `disableCrew` (life support, so crew is lost by
  `lifeSupportLoss`) and `disableSensors` (sight down to
  `damagedScan`), are taken out for a second each pass, so they come
  back a second after it leaves (0x449ac0, 0x5560f0, 0x4642c0). Its
  shields drop to nothing and are given back as they were as it leaves
  (0x465d80, 0x4626be).
- **`disableCloak`** knocks a cloak out each pass; it may be turned on
  again, to be knocked out again (0x46dfd0).
- **`hideContents`:** each such nebula counts one on every cell it takes
  (0x43ce65), and a unit's sight marks, in a map of its own, only the
  cells about it with the same count as its own cell's (0x444660): a
  unit inside is seen, and kept as a target, only by a side with one
  within its sensors' reach on a cell as many hiding nebulae take, so
  never from outside. Reluva had shown every hidden unit while any of
  the player's ships was in any hiding nebula: in Once and Again, two
  ships in a Mutara Nebula far south let a click take a Diamond in a
  Cerulean Nebula as a target, which no ship could reach or hit. Unseen,
  others' weapons let it go (0x4e7729), but an attack order keeps it,
  and the ship chases it still: a save of the original had Vendetta's
  Klingons after a hidden Worf, through a wormhole. Sight is taken as
  the distance to it within the unit's sensors' reach, where the program
  marks cells *(inferred)*.
- **`damageValue`** a second, give or take `damageVariance`, lands as a
  hit, with `damageThreshold` and the crew modifiers (0x449d60), whose
  critical destroys it as a weapon's does, being the same hit
  *(inferred)*;
  **`regenValue`** a second is added to its shields. `repairValue` (the
  Metaphasic Nebula's 3) and the marker effect it adds aren't made yet.
- **`clearEffects`** takes every effect off it, those just put on too.
- **Speed:** the least `craft_speed_coefficient` of its nebulae scales
  its speeds, and the least `craft_speed_limit` caps them (0x465560,
  0x456bac).

Vendetta's Cerulean Nebula (`mnebula5`: no weapons, shields or cloak,
and hiding) is the hint's cover for Worf: with it the original's Worf,
and now Reluva's, wait at the first wormhole under fire and live.

### What's drawn

From the same run's frames and draws:

- **The shields' glow:** where shots hit the shields, a sheet of light
  stands off the hull on the shooter's side, about as long as the ship:
  784 triangles (a sphere's, 28 round by 14 *(inferred)*), added on,
  with the texture `Xshldx01` (a name of the program's own): a 4 × 4
  flip-book of a ripple spreading. 0.4 seconds after a hit it was at its
  eighth frame. Its colour goes with the shields as the info panel's bar:
  green full, (215, 40, 0) at 59 seconds, a sixth left.
- **Burning:** from 69 seconds, after the sixth volley, small fires
  burned on the ship: its models' damage emitters ([sod.md](../formats/sod.md)).
  Between 65 and 67, after the fifth, blue sparks played over it.
- **The explosion:** at 74 seconds an orange fireball, half again the
  ship's length, with pieces of it flying out; at 75 only the pieces,
  drifting; at 76 nothing. Each ship's `fireball` is `xfirebmd`
  (`craft.odf`, which they all build on): a `fireballexplode` of 2.5
  seconds whose model, `dbName` `xplode`, is `SOD\Xplode.sod`: eight
  sprite nodes, `critical1` to `critical8`, each a billboard of
  `explosion.spr` (`bigorange` 40 across, `sparkball1` and `sparkball2`
  smaller), each a 16-frame flip-book over 1.1, 1.3 or 1.5 seconds
  (`tex4x4_1.1`...) and shown until just before then (`explode1.1`:
  `draw`, 1 from 0, 0 from 1.099). Its nodes don't move. Its shockwave,
  `xshock`, follows 0.6 seconds on.

## In Reluva

- **Rules** (`Combat`): a unit's shields are its `maxHealth`, back at
  its `shieldRate` a second; its weapons are those of `weapon1` on
  without `special` (the tractor and mining beams), with their
  ordnance's damage, variance, speed and sprite. A hit is taken as the
  code above takes it (`Combat::hit`).
- **Fighting** (`MissionView`): the attack button, or A (`Input.map`'s
  `attack` shortcut, for one unit or a group), arms the attack cursor
  (`c_attack`); a click on a unit makes it the target of the selected
  units with weapons. A right click on another player's unit does the
  same *(guessed)*: the game's settings call its default the
  right-click interface, and no enemy was near enough to try. A right
  click on the map sends the ships there, giving their attack up.
- **Special weapons:** each unit's from its definition, its special
  energy as above, the rail's buttons dark but while one could be
  fired: researched if a pod gives it, charged, ready, and made. One
  the map's tech tree lists as needing nothing needs no research, though
  its tooltip is a pod's: `tech1.tt` has the heroes' weapons (`hholdbm`,
  Locutus's holding beam, and the other `h` ones) need nothing, and the
  cube's `gholdbm` need `borpod2` *(inferred: the tree says so; in
  Reluva, Assimilation's Locutus couldn't hold, with no research
  station)*. A
  button pressed fires it from each selected unit that can, or, for
  one that wants a target, at the next unit clicked. That click passes
  over a wormhole, as an attack does, to what's behind it *(inferred:
  the program's `wormhole_obj` isn't a craft)*: an open transwarp
  conduit sits on its gate, and Klingon commandos sent at Alpha and
  Omega pt.1's gate boarded the conduit, its crew none, instead. Made
  yet: the
  mines, each going for the nearest unit of another's, ship or station,
  in its sight and hitting it when within half its size *(guessed)*;
  the cannons and launchers whose ordnance does damage, as a shot; and
  the rest as the program's code runs them (their classes' update
  methods, followed in the disassembly), each its ordnance's
  `specialValue` in seconds where it has one *(from the code)* but where
  marked:
  - **toggles:** the cloaks, regeneration, the Corbomite Reflector and
    point defence come on for their `specialEnergyCost` and go off for
    nothing when pressed again. Regeneration, the reflector and point
    defence pay their cost again each second, going off when it can't be
    paid (0x501bf0, 0x501870, 0x501510); regeneration gives its
    `regenModifier` (30) of shields a second and every system whole, off
    once the shields are full. Under a cloak no special energy comes
    back, the unit doesn't fire, and it shows itself when hit (0x4f5d30,
    0x4f5e90); a phase cloak drains its `energyDrainRate` (15) a second
    besides, and shows the unit when it can't (0x4f6260). Pressed, they
    act at once, on their own ship: only the beams read `needTarget`
    (0x4fdcab), and the cloaks', regeneration's, the reflector's and the
    detectors' definitions don't give it *(inferred: Reluva taking an
    unsaid one as 1 left Cloak and Dagger's Shrike waiting for a
    target)*;
  - **beams** (`toggleweapon`): on for their cost once, off pressed
    again; they reach by the gap between the two units, their centres'
    distance less both their sizes. The holding beam pays its cost a
    second, holds a unit of another's with its engines out, breaks past
    1.33 times its range, and sends `boardingSize` crew every
    `boardingInterval` after `boardingDelay`; the tractor beam takes only
    a ship, not a starbase, held by no other tractor, with no engines or
    with them out, derelict or slowed, and pulls it to its `targetRange`
    (60) from the holder (0x4e1c20). One whose ordnance has `omegaType`
    (the containment vessel's, `tracbmo`, 25) takes only the unit
    defined as `momega`, the Omega particle, and no other takes that
    (the name compared at 0x4e1cb8, the flag at +0x130 of the
    ordnance's class, read at 0x4e1837) *(from the code)*;
    shield inversion takes `drainRate` (50) shields a second to the
    holder, at its cost a second, to 1.5 times its range; the energy
    converter gives the holder's special energy as shields one for one;
    the Borg bore takes `specialValue` (5) crew a second, at its cost a
    second, within its `attackRange`;
  - **area weapons** (`areamissile`, `areacannon`): one shot at each of up
    to `maxTargets` units, 20 where the file gives none (0x4fc1e8,
    0x4fc4fc), by `hitCondition` (2, others'; 1, its own side's; 0,
    any). They're those the map's grid holds in the square of the range
    about the firer (0x4ff3be, 0x40e850), in the grid's order ([computer
    player](computer-player.md)), their gap then tested against the
    range *squared*, as the program compares it (0x4ff55a), so any in
    the square *(from the code)*. The Energy Dissipator drains `specialEnergyDrainRate` (1000)
    special energy over `specialEnergyDelay` (10) seconds (0x4d9550);
    the Shield Disruptor takes the shields and their generator, the
    shields given back after unless the generator was knocked out
    meanwhile (0x4df810); the Myotron, the weapons (0x4d9fa0); Engine
    Overload, the engines; the Sensor Jammer, the sensors; the
    Holo-emitter, on another's ship but a starbase, puts a hologram on
    it (its +0x484, 0x55791e), its maker's player at the hologram's
    +0x1c: while it lasts the ship takes that side for its own and its
    own side for enemies, though its side still takes it for theirs
    (0x46a170 to 0x46a2d0) *(from the code)*, its engines out; Death
    Chant makes its side's weapons reload `FireModifier` (1.5) times as
    fast;
  - **shots:** the Chain Reaction Pulsar, fired with no target, goes
    from the firer to the nearest unit within `chainRadius` (300), then
    on to the nearest not yet hit, up to `maxHits` (6), each hit
    `chainDamageModifier` (25) harder; the Polaron Torpedo does no
    damage but puts out one of the engines, weapons, life support or
    sensors, five tries for one the ship has; the repulsion field does
    its damage, puts out the engines and pushes a ship away at its
    `repulsionForce` (50), a starbase not at all; the Psychonic Blast
    kills its `percentage` (half) of the crew; the Klingon commandos take
    up to `partySize` (40) of the firer's crew as a party landing after
    `timeDelay` (5) seconds; the engineering team raises an ally's
    shields to `shieldsReturned` (half) of their most and makes its
    systems whole;
  - **the rest:** a Gravity Mine does no damage but takes its
    `slowPercent` (50) of the ship's speed above impulse: warp becomes
    impulse and half of what was over it, each mine more taking half
    again, with no end but a yard's repair, which takes every effect off
    a ship (0x4d6910, 0x5567a8, 0x46d9f0); the mine's own `lifeSpan`
    (20) is how long it waits unhit. Self-destruct counts down its
    `timer` (5), called off by pressing it again; then the ship is
    destroyed, its explosion the class's `selfDestruct` (`xselfbal`) at
    the weapon's `radius` (300) rather than its `fireball` at its size,
    and that explosion's shockwave, `xselfd`, does the damage (below);
    the black hole destroys its
    ship, its rift growing from `initialScale` to `maxScale` over
    `expansionTime`, holding, then shrinking, hurting every unit within
    its `Radius` times its size; the Temporal Stasis Field freezes the
    units not of the firer's side within 400 for its `lifeSpan` (45);
    Gemini Effect copies an allied ship for its `effectTimer`; Computer
    Override makes a ship the firer's player's; Nanites stop it taking
    orders; the Romulan Spy shows what's round it; a ship's transwarp
    (its `transwarpconduit` weapon, firing `transwarpdrive`) heads it 20
    towards a point seen and puts it there, alone, 0.6 seconds on,
    stopped (0x4e2210); a transwarp gate's generator (`wormholegen`,
    `bsuperbl`'s `gmastran`) opens a conduit, a pair of its `wormholeID`
    wormholes, one at the gate's `gate` node and one at the point 40
    under the grid, for all its special energy and its `lifetime` (90
    seconds), which ships are sent through as through any
    ([wormholes.md](wormholes.md)); fired again it shuts for nothing,
    and it shuts too when its time's out or its gate is gone (0x504e20,
    0x505200) *(from the code)*. Not
    made: those the files mark unfinished ("THIS IS A BUG", "WRITE ME").

  A pod built gives its player its weapon instead of a ship; one for a ship
  whose yard can't be built yet is dark, as the original's Corbomite
  Reflector, the Sovereign's of the Advanced Starship Yard, was with no
  shipyard *(inferred)*. Built, its model is fixed
  to the station's next pod node (`podHardpoints`), and goes dark in
  its station's menu. A mine gets up to its speed at its `shotAccel`.
- **Crew and systems,** as the game's code takes a hit (above); a
  derelict neither moves nor fires, regains nothing *(inferred)*, and
  doesn't keep its player in. Repair brings the shields back with the systems. A system
  with none left is out until
  repaired over its repair time: engines out, the ship stops; weapons,
  it doesn't fire; the shield generator, its shields don't come back;
  life support, it loses `lifeSupportLoss` percent of its crew a second
  and one more, the step taken at a second at most, and with under one
  left none, derelict (0x4627c0, 0x463410) *(from the code)*: so a
  destroyer of 40 crew is drained in about 22 seconds. In A Good Day to
  Die the program's raiding destroyer `Bop2T`, its five systems out,
  was crewless by 351.7 seconds, and with this drain Reluva's
  `8001001c`, left with its life support out at the player's base, is
  crewless by 547.1 *(confirmed)*. The info
  panel shows the crew so, and each system's icon from green, whole, to
  red, out. A unit burns while one of its systems is out, as the
  original's caught fire after the first volley on its hull.
- **Boarding,** as the code below: the transport button, then a unit:
  the ship goes within 500 of it, then sends a party of 5 a second; to
  another's only while its shields are at 1% or less, landing a second
  later; to an ally's at once, while it's short of crew. After a party
  it stops if the next would leave its race's `crewRetreatRatio` of its
  most aboard or less. On another's, the fight is `Combat::board`; a crew beaten,
  the unit is the boarders' player's, in their colour, counted lost and
  destroyed as a kill is; a derelict is the first party's. An order to
  go or to attack gives the transport up, a unit having one order at a
  time *(inferred)*: Assimilation's Locutus, sent on after taking a
  battleship, kept following it to crew it, and turned back once it was
  full.
- **Repair** *(from the code)*: a system mends a point at a time, each
  its `<system>RepairTime` over its hit points, times its race's
  `repairStrength` (so the Federation's 1.5 makes it *slower*), times
  `repairYellow` or `repairRed` while its crew is at or below
  `crewYellowStatus` or `crewRedStatus` of its most (0x4645e0,
  0x464950); unset, the program's own 0.5, 0.25, 2 and 4 (0x441b73).
  That time is a save's `ModifiedRepairTime`, the seconds to the next
  point its `RepairTimeLeft`; the Premonition's weapons, 60 seconds and
  20 points with its crew at 65%, took 4.5 a point, and a Borg
  cruiser's engines and life support came back at their 0.625 and 1.25
  in Premonitions' saves *(confirmed)*. The step is the frame's seconds
  times the game speed's share (0x46d520). A system knocked out for a
  time, or turned off by a script (`DisableWeapons` and the rest, the
  system's byte 0x30), isn't repaired meanwhile; a `TimedHyper` effect
  divides the time by its repair modifier, which Reluva has none of.
  Repair and Recrew, lit for a ship short of hull, systems or crew with
  a shipyard or starbase of its player's *(inferred)*, as the original's
  whole construction ship had it dark: the ship goes there, its effects
  are taken off, its systems mend 15 times as fast (0x464b10), crew
  comes from the pool at 20 a second; Reluva mends its hull and shields
  over half a minute by its `repairStrength` *(guessed)*. A station's
  Recrew takes crew from the pool the same way, to its most.
- **Hit chance:** each shot hits by its weapon's `hitChance` with the
  modifiers for how it and its target move, a roll of Reluva's own;
  one that misses flies past. Each ship keeps its speed state as the
  program does ([hit chance](#hit-chance)): at warp flying while
  farther than `tooCloseForWarp` from its next point, slow nearer,
  stopped when the move ends or idle without `borgPhysics`, and slow
  again fighting in place. Every move counts as one that may warp
  *(guessed)*. It's loaded from and
  saved to the program's `craftSpeedState`.
- **Destroyed,** a unit breaks up: its model's faces, each a piece, at
  the chunk manager's density, as above, flying and turning by a roll
  of Reluva's own within the chunk manager's speeds, each about its
  own middle *(guessed)*; and its fireball's shockwave
  follows by its `shockwaveDelay`, a flat ring of `xshock`'s 16 rays
  in `wselfdes`'s texture and its colour *(from the code)*: its front at
  twice its `rate` a second, gone at its `radiusFactor` times the size;
  past its `fadeFactor` of the way, a third of its colour, falling to
  none at the end (0x515580, 0x51587c). Only a unit bigger than
  `shockwaveMinimum` (40) throws one (0x514229): the original's
  construction ship, about 30, threw none. Only a shockwave whose
  `damageBase` is over 0.1 hurts, so an ordinary death's `xshock` does
  nothing: a self-destruct's `xselfd` gives each unit within its front,
  any player's, its 380 give or take 10, times one less its distance
  over the front's radius, every second, as a hit on its shields first
  (0x5155e5). Its front at 120 a second, out to 300 in 2.5 seconds: in
  all about 950 at its middle, 285 at 100, 60 at 200 *(inferred)*.
- **Artillery** *(from the code)*: an ordnance of `classLabel`
  `artillery` (the Steamrunner's and Raptor's `cbltphot`) does no
  damage itself. It is made with its `objectName` (`xartil` if unsaid)
  and its `blastRadius` (100 if unsaid, 150 in `cbltphot`) (0x4d26c0).
  It flies straight to the point it was fired at, whatever becomes of
  its target, and there leaves that explosion, the shooter's and its
  player's, `blastRadius` wide (0x4d29d0, 0x4d2aea). `xartil` is a
  shockwave like `xselfd` above, 160 give or take 10 at its front's
  middle; so a shell hurts whatever is near where it lands, any
  player's, and a ship that moves off in time is missed *(inferred)*.
  In Reluva one Steamrunner 600 from a Borg freighter took its shields
  and crew in about 40 seconds.
- **Cloak detection** *(from the code)*: a unit with a detector of
  `detectClass` 3 (the races' `gdetectf`, `gdetectk`, `gdetectr` and
  `gdetectb`, on their scouts and sensor arrays) whose pod its player has
  researched shows every other's cloaked unit within its `rangeScan`
  (`damagedScan` with its sensors out) to its player, all the time,
  without its button or its `detectTimer` (0x500dc0, 0x4448a0); a
  detector of class 1 or 2, which no unit has, does nothing. A unit
  cloaking or uncloaking is seen as usual.
- **Decloaking to attack** *(from the code)*: a cloaked ship sent to
  attack flies there cloaked and presses its cloak's button (0x46dfd0)
  once the goal's distance less its own radius is under a reach: its
  weapons' longest for the player's or a script's `Attack` (order 5,
  0x4279aa), its cloak's `unsafeCloakDistance` (400 in `gcloak`, 400 if
  unsaid, 0x4fcbae) for the computer's and `AI_Attack` (order 7,
  0x428041). The computer never chooses the cloak itself: its score is
  the default, 0 with no ordnance (0x4fe230). A target a ship took up
  by itself, under no attack order, doesn't decloak it *(inferred: the
  idle order decloaks only when hit, 0x428d56)*; one it took up under a
  hunt does. Without this, the cloaked Birds of Prey that
  Unholy Alliances sends after Sela sat beside her for good.
- **Chasing:** a ship whose target is out of its weapons' reach flies
  to the point on its way at 0.95 of that reach from the target, set
  afresh as the target moves, and stops there; within reach it holds
  where it is, as the original's destroyer did. Further than twice its
  reach it goes by the path planner's way, as a move does
  ([movement](movement.md#the-path-planner)), planned again once the
  target is its reach off the way's end *(inferred: when the program
  plans again isn't read)*. The original's two Jem'Hadar sent from
  Federation 1's north-west at its base, from its second save, flew
  round the Metreon gas on an 11-point way 5,260 long, as its save 56
  seconds on had it; Reluva's flew straight into the gas and died in
  it. Planned, they came to the base where the original's had, 100
  behind them. An order to go
  somewhere ends the chase as well as the attack *(inferred: the
  ship goes where it's sent)*: without this, Sela sent home from the
  Borg base dropped her new goal with the chase and sat on its
  route.
- **Alert levels** *(from the code)*, each unit's, kept by its process
  as `AlertStatus` (0x424ea0): red, every unit's to start (none of the
  definitions sets `defaultGreenAlert`), takes the nearest enemy in its
  weapons' reach of itself; yellow only one firing at it; green none
  (0x42e540). The reach is its longest non-special weapon's `range`
  less 25 (a double at 0x5bd6e0), measured hull to hull: the distance
  between middles less both units' radii (0x42e591, 0x42e7e8). Only
  one its player sees counts: the unit's mask of the
  players seeing it must have the looker's (0x42e09a, its +0xb0), so a
  shell is never thrown at what the fog hides. The target it took up
  is checked each time (0x42e070), and one no longer an enemy
  (0x46a2d0), no longer seen or out of that reach (0x42e633) let go
  and another looked for, or none:
  without this, Locutus kept the Enterprise the Twilight Hour's escape
  had made a friend, and chased it through the rift into the
  Federation's base. An order to attack works at every level. Yellow or green
  drops what it was firing at (0x425ad4); a green ship standing still,
  hit or with a friend hit, as below, goes to its player's nearest
  shipyard (0x428ba0, 0x428d31), next to it, its ring's half and 50
  short of its middle *(guessed)*. A computer's
  ship standing on red, of a class that `canAttack` (1 unless set; 0 in
  `freight.odf` and `const.odf`, so for freighters and construction
  ships), hunts (order 7, as `AI_Attack` with no target) once its alert
  has taken an enemy, whether or not the script holds it; with none
  taken, hit in the last second by a unit still there, it hunts towards
  that unit's place (0x428ba0, 0x428c80, 0x428cd5) *(from the code)*.
  Short of both, on red or yellow, it hunts with no target if a craft
  within 400 of it in x and in z, itself or of its side or an ally
  (0x46a250) that its side sees, is alive and was hit in the last
  second (0x428a30, 0x46a670 on the unit's +0x45c; 0x428d8f): the
  program's `attack_force3` in A Line in the Sand, two battleships and
  a special ship stopped by the turret west of Sensor5, stands on its
  move till 453.2 seconds, is hunting by 456.7 with only a timer's
  script value changed between, and fires at the turret by 460.3
  *(confirmed)*. The program finds them in its unit grid's cells that
  the square covers; Reluva takes the square itself *(inferred)*.
  A ship whose cloak (the unit's +0x1ac, its first `CloakingDevice`
  weapon, 0x46a7d3) is in any state but 0 does neither *(from the
  code)*. In A Line in the Sand the program's second wave, still held,
  came out of the wormhole's far mouth by the player's turrets; its
  first cruiser out, stopped at its curve's end, is hunting by 407
  seconds (order 7, its last 2) *(confirmed)*. In Vendetta Toral, held
  and standing after the opening's talk, is hunting by 48.1 seconds
  with no target and his 1000 energy kept, and on the script's attack
  by 52.4 *(confirmed)*. His Ion Cannon (`needTarget`) stays unfired
  because he is firing at Worf (his `WhoToFireAt` in the save): a
  hunter with something to fire at bids over an empty survey
  (0x4280fb, its +0x68, set by 0x425ade), so only a weapon needing no
  target can score (0x4286ad) *(from the code)*. Reluva makes the
  first hunt and the friend's, and bids so; the hunt towards whoever
  hit isn't made. With them its Vendetta's Worf has about 412 shields at 54.7 and
  keeps 19 crew, dead by 84.7 without them (the program's: 403 at
  54.8, 16 crew at 79.4); its A Line in the Sand's player has at 1078
  the program's warships, freighters and mining stations
  ([saved games](saved-games.md)) *(confirmed)*. Stations
  have the level too. A station lets go of a target past all its
  weapons' reach, as it can't go after it, and takes the nearest in it
  again *(inferred)*: Assimilation's Borg starbase, keeping a cruiser
  4300 away, never fired at the Romulans' warships beside it. The order panel's first three buttons (`b_galert`,
  `b_yalert`, `b_ralert`) and Shift+G, Shift+Y and Shift+R set it; the
  level it's at is lit, where the original's is drawn pressed
  *(guessed)*.
  Search and Destroy sets red. Not made: a ship's helping an ally hit
  near it, and its manoeuvres about the place it stopped.
  A ship whose attack target is out of its reach turns its guns on the
  nearest enemy in it, as its alert would pick, while it flies on at its
  target and its order stays on it: the attack (0x427f10) asks 0x42e160
  for what to aim at, which gives the target only while it's in reach
  and otherwise the alert's search (0x42e540), and hands that to the
  weapons (0x4280db) and the target's place to the steering (0x42caa0)
  *(from the code)*. A computer's ships so shoot derelicts they pass:
  Dark Omens' first Borg, sent at the Enterprise, destroyed a crewless
  scout near their way between 352.7 and 384.9 seconds in the original,
  their order on the Enterprise throughout *(confirmed)*.
  A target a ship took up of itself on its way somewhere it was sent,
  once out of reach, is let go rather than chased *(guessed)*: the
  script's Borg, passing the Premonition on their way into a wormhole,
  went after it instead. A wormhole is never a target *(inferred)*.
- **Mines, the Ultritium ball, sensors out, systems back only whole,
  and the difficulty's damage** as the code has them, above; the
  difficulty set in play reaches the mission when the settings close.
- **A computer player's special weapons:** each 5 seconds times its
  difficulty's modifier, the best scored of its ships' (half again with
  its shields under a fifth) is fired at once, at the enemy in reach
  with the most attackPower to its shields, then the most shields, then
  the nearest, or the ally weakest then strongest for those that help.
  The scores, by the units in the square of its `rangeScan` about it,
  across the map, that the map's grid gives (0x424087, 0x40e850; the
  grid's cells may widen it a little, not made): each weapon class's
  (regeneration, the reflector, point defence, self-destruct) or its
  ordnance's, as the program has them (0x4fe230 and each class's own),
  by default its `damageBase` over its `specialEnergyCost`; temporal
  displacement, the warp core overload, the wormhole generator and the
  poleron as above, the map's record kept at each plan, the sight of a
  unit taken as one of the side's within its sensors' reach, and the
  black holes the map's own (not those a weapon makes). The Holo
  Emitter scores a fifth of the enemies' attack with three enemies or
  more surveyed (0x4d7420). The Myotron and the Positron Jammer score a
  fifth of the enemies surveyed times a share of the three targets
  above by the system they put out, weapons or sensors (0x4d9e00,
  0x4dc180): the program's helper (0x424480) counts the first if that
  system works and the other two if it's out (a derelict counting as
  out), so with all working the share is a third *(from the code)*.
  In Assimilation the third wave's Holo Emitter so outbids its
  cruiser's jammer (0.5 to 0.2, three Borg surveyed); counted as the
  enemies whose sensors work, the jammer took that bid, and the
  special ship's next went to a Psychonic Blast on Locutus
  *(confirmed)*. A ship bids
  when it's hunting (`AI_Attack`), fighting where it is, or standing
  with no order *(inferred: the idle routine 0x42f9a0, which looks for
  its alert's target, runs the same pass for a computer's ships)*.
  One flying somewhere bids too, once within 750 of its way's end
  (0x426e9c to 0x426f08), and one in a formation once within 750 of
  its place by the leader (0x427628 to 0x4276b9), a computer's ships
  only (its player's record's +0xa8) *(from the code)*. In Reluva a
  formation's ship is taken by its own goal, its place *(inferred)*.
  The program's special ship in Assimilation, loaded at 886 and on its
  way to the Borg, spent all its 1000 on the Holo Emitter at about
  908, the energy's one store of -1000 (0x4ff2de) *(confirmed)*.
  A standing ship the script holds (`SetSpecialForcesFlag`) doesn't
  bid: the two standing passes skip it (0x426e90, 0x42769d), where an
  attack's doesn't (0x427f10). *(from the code)* Vendetta shows it:
  Toral, held and stopped for the opening's talk, fired his launcher
  at Worf before the fight in Reluva (481 of Worf's 700 shields), and
  not in the program. *(confirmed)* A ship whose side the script lets
  (`AllowMultipleSpecialWeaponFire`, the player's flag, 0x435580) or
  whose class has `alwaysUseSpecialWeapons` (Species 9341's entities)
  doesn't bid: it fires its own best at once, whenever one scores, with
  neither the timer nor the shields' half again (0x4285d7, 0x4288ee).
  A ship with a beam, point defence, the reflector or regeneration on
  (the weapon's +0x31; the cloaks keep no such flag) neither bids nor
  fires: the pass stops at it (0x4286a4, 0x42867b, 0x4288c8), so the
  computer never turns its own beam off *(from the code)*. Reluva's
  computer, choosing a beam already on, turned it off: Sto'Vo'Kor's
  Borg cruisers' assimilators ran five seconds in ten, one at a time,
  and left the Klingon mining station 40.5 crew where the program's
  took them all *(confirmed)*.
  Not made: the transwarp drive's score, the defensive score of a
  retreat, a bid locked a frame before it's fired, the 1.2 an
  attacking ship's bids take with a target given it (0x4285c9), and
  the player's other flag that sends its ships elsewhere instead
  (0x427e30).
- **Shown:** the bar over a unit being attacked, and the info panel's
  shield bar, with their colours; the shots as their sprite, added on,
  along their way and turned to the camera.
- **The shields' glow** *(from the code)*: at each hit while the shields
  are up, `SOD\Xshldx01.SOD`, a cap of a sphere a sixth of the way round
  (60 degrees from its axis), added on, laid on the unit's shield where
  the shot's way to its middle meets it, for the ordnance's
  `shieldDuration` (0.8, 1 for `phasero`, `fedrep` and `remod`); each
  shot its own. The shield is an ellipsoid through the corners of the
  model's box, grown or shrunk until its farthest vertex is on it, then
  each axis longer by `shieldPad` (0.5) over the longest (0x467c90,
  0x467ec0, 0x46684d). The texture's flip-book, `tex4x4`, runs its 16
  frames in half a second (`tex_anim.spr`), over again while the glow
  lasts *(inferred)*; red the shields' share gone, green what's left of
  them, at the hit (0x50f410) *(from the code)*.
- **A shield whose generator is off,** knocked out or brought to
  nothing, glows white all over, `Xshlddie.SOD` laid on the whole
  shield, while the unit isn't derelict nor cloaked (0x4635f8) *(from
  the code)*.
- **Burning:** a unit's damage emitters run once its hull is down to two
  thirds *(guessed)*: the original's ship burned after its sixth volley,
  a third of its hull gone, and not after its fifth.
- **The explosion:** its `fireball`'s model, at the unit's middle, from
  its death, for 1.5 seconds, its sprites' flip-books and `draw`
  animations played from then.

## Sources and checks

- **Where the facts come from:** the original's draws every second from
  45 to 140 seconds; its Defiant against the computer's starbase, its
  frames every two seconds and its memory at 243 seconds; the definitions (`fbase`, `fbpulse`, `fbpulseo`,
  `fconst`, the weapons' bases); the program's code, for a shot's
  damage, the system it hits and the debris.
- **How it was checked:** the unit tests (`storm3d.unit.play`) fire the
  starbase's volleys at the ship's vitals: three quarters of its shields
  after the first, none after the fifth, gone at the seventh, 27 seconds
  in, as the original's; and a pulse's chances by how it and its target
  move. `engine-shot` giving the same orders: the bar
  falling, and the ship gone, its officers back, as in the original's
  frames.

## Open questions

- How the construction ship lost 110 crew while its shields lasted.
- How fast and which way the debris's pieces fly and turn, within the
  chunk manager's limits, and the blue sparks of hull hits.
- How a computer's special weapon fired at a place finds its range,
  and where its wormhole generator's conduit goes. No special weapon
  has been seen in the original: that wants its ships researched and
  in a fight.
- Which pod node the original takes first (its Antimatter Mines went
  to an arm, not known which), and the pod growing as it's built.
- How fast a yard mends a hull and recrews, and whether a starbase repairs
  too.
- When ships circle their centre of combat
  ([movement.md](movement.md#height-and-moving-in-a-fight)): neither the
  destroyer chasing a construction ship nor the Defiant against the
  computer's starbase did; ships against ships haven't been seen.
- The systems (engines, weapons, shields, life support, sensors) and
  their hit points.
