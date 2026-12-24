# Star Trek: Starfleet Command II: a battle in memory, and the pilot

> **Status:** partial · **Code:** `src/engines/sfc/host/battle.cpp` (reading it), `src/engines/sfc/host/pilot.cpp` (flying the player's ship), `src/engines/sfc/tools/host.cpp` (`-survey`, `-pilot`) · **Checked against:** English retail 1.0, in Reluva's x86 emulator: campaign battles surveyed, and the readings checked against the HUD · **Confidence:** from the code where marked, seen otherwise

## Overview

A mission's battle is kept in the program's memory as objects by
number: the ships, the planets and bases, and the smaller things around
them. Reading them lets a test see what the game sees, and the pilot
uses that to fly the player's ship by the game's own keys and clicks,
for testing missions headless. Inputs fixed in advance can't answer an
enemy: they win easy fights and lose the rest
([hosting.md](hosting.md#its-missions)). This page says where the
battle is kept and how the pilot plays it.

## How it works

### The world and its objects

- **The world** is at 0x83fea0, the object the battle's code works on.
  The player's object's number is at +0x24 (0x422404), and its objects,
  by number, are pointers from +0x30; it takes numbers below 0x4000
  (0x422172) *(from the code)*.
- **Ships** are numbered from 1024 in the battles seen, each object
  starting with the ships' class's table of methods, 0x71bd3c. The
  others below 1024 (0x71b664, 0x73072c, 0x73080c) aren't ships, and
  sit at 0,0 but for two *(seen, not traced)*.
- **A ship's object:**

  | Offset | What |
  |---|---|
  | +0x18 | Flags: bit 0 set on what moves, 3 on ships, 0xb on Organia *(seen, not traced)* |
  | +0x1c | Its own number |
  | +0x28 | The number of the object it has targeted, -1 for none; the player's own is the HUD's target, changed by the targeting keys *(seen, not traced)* |
  | +0x2c | How far it reaches from where it is, a float in the world's units: 150 on J'Accuse's Organia, 11.8 a defense platform, 3.9 a destroyer *(seen, not traced)* |
  | +0x34, +0x38, +0x3c | Where it is (floats), as 0x4221ab takes it *(from the code)*; +0x40 on, where it was a moment before *(seen, not traced)* |
  | +0x60 | Its slot among the mission's teams, as 0x4a7b2c takes it *(from the code)* |
  | +0x98, +0xa0 | The way it faces, a unit vector in the plane, the way it moves *(seen, not traced)* |
  | +0x13c | Its name ("USS Berlin", "IKV Glory", "Organia") |
  | +0xac8 | Its systems' object, which the HUD asks for its attack shift (0x49886d) *(from the code)* |

- **A ship's systems** (the object at +0xac8), by the names the game's
  own serializer gives its fields (0x443bec) *(from the code)*, checked
  in battle *(seen, not traced)*:

  | Offset | Name | What |
  |---|---|---|
  | +0x6fc | `fPhaserCapacitor` | The phasers' charge, a float: emptied by a volley, filling again over seconds |
  | +0x700 | `fMaxPhaserCapacity` | The most it holds: 4 on a frigate, 3 on a raider |
  | +0x6d8 | `fDesiredPhaserRate` | A record: the share of the phasers' charging that is powered, 0 to 1, at +0x18 |
  | +0x754 | `fCurrentSpeed` | A record: the speed at +0x18, the most the ship makes at +0x1c (31 on a frigate) |
  | +0x778 | `fDesiredSpeed` | A record, its value at +0x18 like those below |
  | +0x79c, +0x7c0 | `fPowerUsedForSpeed`, `fDesiredPowerForSpeed` | The power the speed takes: 1 a step on an I-BCH, 1.5 on an I-DN |
  | +0x7e4, +0x808 | `fPowerUsedForShields`, `fDesiredPowerForShields` | |
  | +0x850 | `fExcessPower` | What's left once all is paid for |
  | +0x874, +0x898 | `fTotalDesiredPower`, `fTotalPowerUsed` | |
  | +0x8bc | `fHealth` | A record: how whole the ship is at +0x18, 1 undamaged, 0.6 near a frigate's loss |
  | +0x904 | `fEnginePowerRatio` | The power the engines still make, a share of what they made whole |

  The record at +0x928, its value at +0x940, is the power the ship has:
  44 on an I-BCH, 56 on an I-DN, falling with damage, and
  `fEnginePowerRatio` is it over what it was whole *(seen, not traced)*.
  The offsets are from the serializer's own order (0x443bec); their
  meanings, from how the values move in battle.

  The hull's boxes (`fForwardHull`, `fCenterHull`, `fAftHull`, 0x408ca1)
  belong to the ship's specification, not its state; the shields'
  (`fReinforcementCapacitor`, 0x43a008) are another object's, not
  found.

- **Range** as the HUD shows it is a tenth of the distance between two
  objects' places (0x71be90, 0.1) *(from the code)*.
- **Sides:** the HUD's "Allied" over a target comes from the target's
  slot (+0x60) and a table of how the teams stand (0x4a7b43). The teams
  object (pointer at 0x8872d4) holds the player's slot at +0x6200
  (0x4bf781); the table (pointer at 0x86a758) has a row for each of 20
  slots from +0x54, each row's entries from +0x10, and a slot stands 1
  to itself (0x424fbf) *(from the code)*. The values seen: 1 the
  player's, 2 allied (a convoy), 5 neutral (the peace conference's
  delegates in Peace In Our Times), 6 enemy (raiders, the ISC).

### Where the phasers' charge goes

The capacitor changes only through three of the systems' methods: an
add held to the most it holds (0x446f6d), a subtraction held to 0
(0x446f95) and a set (0x446fbb) *(from the code)*. It doesn't leak.
Every fall seen in battle was a shot, its cost taken at once: 0.5 or
1 for each phaser mount that fires *(confirmed: each write to it
logged, with the instruction that made it)*. They came by two paths:

- **The player's order:** Z goes to the ship as a message, through the
  objects' dispatch (0x450552, the table at 0x83fed0), and on to the
  mounts' firing (0x4cd8a4) *(from the code; that this is Z, inferred
  from its frames)*.
- **The ship's own defence:** each frame the ship's systems update
  every weapon (0x44553a, then the weapon's own update, 0x44cf2e). A
  phaser mount goes through the seekers near the ship, skips those of
  slots standing 2, 3, 4 or 7 to it (allied and the like), and fires
  at the first within 60 of the world's units, range 6 (0x4ce12e, the
  60 kept in the data at 0x7c5690); each shot is taken off the
  seeker's strength, and at 0 the seeker is gone (0x4ce0b3)
  *(from the code)*. Nothing the player does starts it: in The War
  Criminals it fired at drones (`tEntity_DriftingSeeker`) with the
  pilot holding fire *(confirmed)*.

Filling it takes power, and the speed is paid for first. An I-BCH has
44: 31 for full speed, 2 for its shields, 10.5 elsewhere, 0.5 over
(`fExcessPower`). Slow, its phasers filled at about 0.01 a frame,
0 to 11 in 1,170 frames; at full speed, after a shot, at 0.0005. An
I-DN has 56, and a step of speed costs it 1.5: at 24 the game cut its
`fDesiredPhaserRate` to 0.14. Damage takes power away (the I-BCH's 44
fell to 23 by range 10), and the game then lowers the speed it holds
(31 to 18) *(seen, not traced)*.

### The pilot

Each frame it reads the battle and gives one input, a key or a click
(the game drops presses that come together: six presses of S in one
frame left the speed at 1):

- At the start of a battle, and whenever the game moves the player to
  another ship when theirs is lost, red alert and the game's nearest
  enemy chosen (the backquote). R raises red alert and doesn't lower
  it: pressed from NORMAL the alert box turned red, and pressed twice
  more it stayed red; the box's three lights set it (green NORMAL at
  (647, 585), yellow at (657, 585), red at (668, 585)) *(seen, not
  traced)*. Promises to Keep begins at NORMAL, and a run whose press
  was lost stayed at ease, its phasers at 0 of 18, its shields whole
  but taking nothing (the debriefing's "shield efficiency 0%", all 507
  damage internal). So when the phasers haven't charged 150 frames
  after the press, and aren't full, it presses again. Nor Iron Bars A
  Cage with a fleet begins with the phasers full, and there they
  drained to 0 of 18 after the press, for a reason not known. So every
  600 frames it looks
  again, and presses when they're under two-fifths and haven't risen
  from their lowest since the last look. It chooses again when its target isn't
  an enemy, or when another enemy is under 0.7 of the target's range.
- It follows the target with the helm's own steering (the keypad's *),
  pressed again when the target changes or is more than 20 degrees off
  the bow, and at most every 60 frames (the time a turn takes to show).
  A target reaching more than 50 (a planet, Orion Moon's base) it
  orbits instead (the keypad's ., `HelmOrbit`), pressed again only for
  a new target: following the base flew a battleship into it, and the
  orbit held it 140 to 145 from the base's middle *(confirmed)*.
- Its speed follows what it sees: the most it can make, but half that
  with the target within range 15 and more than 60 degrees off the bow
  (S and A, a step a press, 30 frames apart): slower ships turn tighter,
  and at full speed raiders sat on its beam.
- Of the two shield facings the target is between (the keypad: 8
  forward, 9, 3, 2, 1, 7 round to the right), it reinforces the weaker
  against its most, read from the ship
  ([ship-systems.md](ship-systems.md#the-shields)).
- It fires each kind of weapon at its own reach, read from the ship's
  mounts and the program's range tables
  ([ship-systems.md](ship-systems.md#the-weapons-reach)): photons with
  the target within 90 degrees of the bow (the frigate's tubes bear
  forward) and range 31, once a tube is armed
  ([ship-systems.md](ship-systems.md#arming-photons)); phasers when
  they're three-quarters charged, or two-fifths and not charging further
  for 120 frames, and the target within their reach
  (76 for Ph-1), wherever it bears, since the game fires only the
  mounts whose arcs hold it. Weapons whose reach isn't known are fired
  at any range.
- Hellbores ([ship-systems.md](ship-systems.md#the-weapons-reach)):
  while any is short of its charge the ship keeps to a quarter of its
  speed, and while any is armed it doesn't fire at all beyond range 9,
  since Z fires every armed weapon and a hellbore's hits there are its
  heaviest (13 to 20 against 4 to 10 farther out). At full speed a
  Dragoon's hellbores never armed: the charge rose to 2.5 of the 6 a
  shot takes, then drained *(seen, not traced: power taken by the
  engines, inferred)*.
- Disruptors (Dis1 to Dis4 and DisF, 2 to 6): the same quarter of its
  speed while any is short, and while any is armed with an overloaded
  shot (holding 4, not 2) no fire beyond range 9, where such a shot can
  go
  ([ship-systems.md](ship-systems.md#arming-disruptors)). The hold isn't
  kept against a body, a station or planet: those are circled at about
  14, so held, they were never fired on (Massacre as the Mirak). Shots
  not overloaded aren't held: they go from 41, and held to 9 against
  Massacre's Lyrans, Talon wore them only to 0.95. At full speed a
  Mirak battleship's drained as the hellbores did; held to a quarter
  they armed and fired ([hosting.md](hosting.md), Desecration as the
  Mirak) *(confirmed)*. The pilot doesn't overload them: a run does,
  with a key bound to `AllWeaponsOverload`.
- Told to hold off (`-standoff <near> <far>`), it fights ships from
  between the two ranges: within `near` it lets its target go and runs
  away by the helm, back in once 2 beyond it; it fires only within
  `far`; and it picks its target itself, the nearest ship over any
  fighter (3 across, against a destroyer's 3.9), with T. Once no ship
  is left it fights as it would otherwise. Against Massacre's Lyrans,
  as fast as the battleship, the range never opened past 15.5 while it
  ran; held off from 10 it fired more than twice as often as from 15,
  but didn't win ([hosting.md](hosting.md), Massacre as the Mirak).
- Told to escort a ship (`-escort`), it keeps 4 from it instead,
  targeting it by T and following it, its speed that ship's and 2 more
  for each unit of range beyond. Once it or that ship has been hurt, it
  fires on enemies within 12 of that ship from where it is, the enemy
  targeted and the speed kept to the escort's. Told to deliver too
  (`-deliver`), it runs in to the object named once it's on the inside
  of the ship escorted (3 nearer the object than that ship, and that
  ship within 40 of it), opens the transporters (N) within range 13,
  clicks the first BEAM OUT icon, ENERGIZE four times, and goes back at
  full speed.
- Told to approach a ship (`-approach`), it first flies there round the
  asteroids in the way, steering by clicks on the 2D map, then fights as
  usual from range 30. TAB shows the map in the panel at the top left,
  and leaves it shown if it is; the ship shows at its middle, (87, 128),
  north (the world's +y) up, and a click on it turns the ship toward the
  place clicked, whatever the view shows: 50 pixels right of the ship
  turned it to the east, 50 above to the north, and one down and to the
  left to the south-west *(confirmed)*. So it presses TAB, waits 20
  frames for the panel (on the helm's panel the click would land on a
  High Energy Turn), and clicks 50 pixels off in the world's direction
  it wants; again every 30 frames until within 5 degrees.
  - Clicks on the view turn the ship toward the point clicked when
    nothing is under it: with no target the camera sits behind the
    ship, at (500, 455), and a click 100 pixels to its right turned it
    about 90 degrees right *(confirmed)*. At The War
    Criminals (as the ISC) those clicks didn't steer: the ship held the
    heading it began with into Organia, the planet filling the view
    ahead, and "Target out of range!" showed, so they probably fell on
    the planet or the ships beside it *(seen, not traced)*. Sent the
    same way by the map, it went round the planet.
  - The way it takes is the nearest to the ship's bearing, in steps of
    15 degrees, along which no asteroid comes within 70 for 250 ahead
    (the world's units; Nor Iron Bars A Cage's lie 100 apart), nor
    anything else reaching more than 50 (+0x2c) within 70 of its edge:
    J'Accuse's ship rammed Organia, approaching the planet and following
    a platform past it, until it went round.
  - A target held is let go first (DeSelect, `\`, `bindings.ini`), so
    the helm isn't left following it.
  - The helm panel's arrows (left at (50, 85), right at (113, 85)) are
    High Energy Turns: one turned the ship a quarter whatever the view,
    with CHANCE FOR HET 100.0; the next, at 71.2, failed with "Ship hull
    integrity has broken down" and the ship nearly stopped *(confirmed)*.
  - Told a place to pass (`-via x y`, in the world's units), it flies
    there first, to within 30.
- Told to hail an object (`-hail`), it does that before anything
  else, and presses no nearest enemy at the start. It flies to the
  object straight, not round it (the clear way led round the moon it
  was making for), slowing to speed 3 from range 130. Within 50 it
  stops steering and slows, then targets the object, with U (Select
  Ally) if it's friendly: T went round The Battle of Claw's Edge's
  Mirak and never reached the allied relay, and U took longer than 8
  frames to show, so it waits 40 frames and an empty queue between
  presses. Then it clicks the communications icon (183, 114) and twice
  more at (85, 212), 60 frames apart: HAIL, then the first offer,
  which shows in the same place *(confirmed)*. Held at speed beside
  the relay's moon, the battleship ran into it; slowed from 80 out it
  reached the moon at 13, from 130 it was at speed 3 by range 44.
  Given a range to hail from (`-reach`), it closes to that instead of
  50, slowing to speed 3 from 80 farther out (or as far as
  `-hail-slow` says, for short hops: at speed 3, Dilithium Dance's
  nearest cargo, 73 off, was still 53 off after 8,000 frames). Anything
  smaller than a body, a ship or a cargo box, is picked with T and
  followed by the helm instead, closed on as if to 1 inside the reach:
  steered by clicks on the view after the first box, held targeted, the
  ship circled the second, the clicks being reckoned from a view still
  turned toward the first *(confirmed)*. Homeworld Bound's
  Romulans answer a hail from 47 with "Hail us when you get in
  transporter range", and lower their shields to one from 21
  *(confirmed)*. Given more than one, it hails each in turn: Temple In
  The Sky's ISC hail Sevrin's transport for its secret, then the
  pulsar. One under way is followed by the helm, and while the helm
  still follows the one before, the next is followed too: the clicks
  didn't steer then, and the ship circled the transport at speed 3,
  range 72 from the pulsar; with this, it closed on the pulsar to 4.5
  *(confirmed)*.
  A hail given a frame (`-hail-at <frame> <name>`) waits for it, the
  pilot fighting as asked meanwhile: Bomber Men's freighter, told to
  orbit Asteroid A from its comms menu, takes the second base's order
  (ORBIT ASTEROID B in the same place) only once its bomb is off
  *(confirmed)*. Till then the pilot starts as it would without it, the
  nearest enemy picked: left unpicked, What's So Funny, Part I's Lyrans
  took the base by 5:55 *(confirmed)*.
  A hail given its own range (`-hail-within <range> <name>`) closes to
  that one, the others to `-reach`'s or 50: The Wheel of Pain's planet,
  radius 150, has to be hailed from beyond 15, and with `-reach 17`
  for all three the freighter's hail waited till 17 too, which moved
  the Mirak's comms menu, and the answer timed for it, off by a
  thousand frames *(confirmed)*.
- Told to attack ships (`-attack`, each name in turn), it fights those
  first, whichever side the game counts them on, picking each with T
  until it's the target: J'Accuse's jamming platforms are neutral
  (relation 5), so the game's nearest enemy never picks them, and after
  an approach to one the pilot found nothing to fight and flew on out of
  the system ("We have left the system") *(confirmed)*. From beyond
  range 80, by the place to pass if one is given, or with a body over
  50 across the way, it flies to each as an approach does, by clicks on
  the 2D map: T reaches only what's near (below). Otherwise it picks it
  with T and the helm follows it. Steered by clicks on the view,
  Massacre's Talon circled the transport at range 40 to 100 and never closed; followed,
  it was picked at range 59 and reached *(confirmed)*. Once none of that
  name is left whole it approaches the ship to approach, if one is
  given (Organia, reached once its jammers are gone), and otherwise
  fights as usual.
- A ship to attack that reaches more than 50 is still to fight at 0
  health: Orion Moon's base, worn to 0, wasn't destroyed. One with such
  a body within 70 of its edge across the way is flown to round it, as
  an approach is: chasing a ship on the base's far side flew the
  battleship within about 102 of the base's middle, where it was lost
  *(confirmed)*.
- Told to orbit a body (`-orbit`), it picks it with T, presses the
  orbit once, and from there fires on the ships named to attack, else
  on an enemy, else on the body; T doesn't break the orbit. Once the
  ship it fired on is gone it fires on the body for 450 frames, its
  phasers at any charge: Orion Moon's base is open to harm for half a
  script time unit after a ship it launched dies (see
  [hosting.md](hosting.md)), and how many frames that is isn't traced.
- Told to capture a ship (`-capture`), it approaches it the same way,
  then targets and follows it, closing as an escort closes (at its
  speed, 0.5 more for each unit of range beyond 3), and within range 3
  engages the tractor beam: J, then the panel's ENGAGE at (57, 380).
  It doesn't stop to fight the ship's guards: Nor Iron Bars A Cage's
  two cruisers wore a battleship down every time it did, and they're
  slower than its tow (about 0.13 a frame, in the world's units, to
  0.2). Ships named with `-attack` are fought before it closes: Tug of
  War's four guards wore the battleship down while it towed, and were
  destroyed first when named. Once the beam holds it tows at its most speed, the helm still
  following, which pushes the ship ahead of it: at the ship's own speed
  the two hardly moved. It doesn't board: on
  Nor Iron Bars A Cage the prison freighter was destroyed every time it
  was boarded (see [hosting.md](hosting.md)). From 300 frames after the
  beam holds it steers the tow with the tractor panel's ROTATE: held to
  the right (its arrow at (181, 446)) or left (132, 447), the ship and
  what it holds go round in circles that way, about 150 across and a
  quarter turn in some 1,000 frames, and its middle (165, 447) stops
  them *(confirmed)*. It turns them toward the map's nearest side, from
  the two edges' corners, until the ship's heading is within 15 degrees
  of it, then stops. Given `-deliver <name>` too, it turns them toward
  that object instead: Insurrection's troop transport, held, was towed
  to its station at about 0.25 a frame (see [hosting.md](hosting.md)).
- Told to board ships (`-board`, each one named in turn), it waits while
  any ship named with `-attack` is yet to come or still whole, fighting
  as told meanwhile: Massacre's station once its transport is stopped.
  It waits too for a ship to board that hasn't yet come, fighting as
  told: Massacre's transport, launched from its station some 7,000
  frames in, was boarded once it came (see [hosting.md](hosting.md)).
  Ships named with `-attack-after` instead are fought once every ship
  to board is taken: Massacre's transport, chased after its station
  fell. Given `-standoff` too, it holds off from the enemy as in a fight
  from 200 frames after ALL MARINES until marines could be sent again:
  the marines went about 100 frames after the click, and a target
  changed before then sent none *(confirmed)*. Then it first
  flies by the place to pass, if one is given (`-via`), steering by
  clicks as an approach does and with nothing targeted; then it targets
  and follows the first, closes as an escort closes to range 4, and
  sends marines across from the security officer's panel: the officers'
  strip at (183, 75), CAPTURE (45, 43), then ALL MARINES (88, 217),
  again 600 frames later while the ship is still the enemy's. Once it's
  the player's or gone, the next; after the last, it fights as usual.
  The transporters' BEAM OUT icon and ENERGIZE, which beam cargo, sent
  no marines: the panel's count stayed at 8 *(confirmed)*. At red alert
  and at green alike, ALL MARINES took A Thief In The Night's crewless
  freighter at once ("Objective complete. Target Captured", the
  security officer's "We have control of the freighter. We're sending
  it out of the system"), its relation turning to the player's and the
  freighter moving off; the gauge's left number, the marines aboard,
  showed 8, the transporters' count, and the 15 icons stayed
  *(confirmed)*. Told to unshield from a range (`-unshield <range>`), it
  sends no marines while the ship's shield facing it holds, but keeps
  that range and fires on it from within 2 of it, as in a fight. Once
  that facing is seen down it closes without firing, as if on 2, and
  boards at 4 even if the shield comes back, firing again only once
  marines could be sent again, 600 frames on. Closing on 4 itself
  slowed to the freighter's speed short of it: still at 5.2 after
  Cuckoo's Egg's freighter had been unshielded 1,150 frames. Marines
  sent while the shield held didn't take that freighter, every 600
  frames for 15,000 frames; its facing of 5 boxes was back to 3 some
  500 frames after a volley brought it down *(confirmed)*. Not by
  default: firing on A Thief In The Night's transports brought the
  debriefing some 20,000 frames later (the same win), and on the moves
  tried after, Cuckoo's Egg wasn't offered *(seen, not traced)*.
- A crewed ship is fought for. The ship's handler of marines sent
  (0x4172f1) takes a kind, the target, a count and a system: kind 0
  moves the count, capped at the marines the sender has, from its
  security system (0x432edf) to the target's (0x4328e1); the other kinds
  roll against the target's marines and hit one system *(from the
  code)*. Temple In The Sky's freighter, by hand just after a volley
  brought its facing shield down: CAPTURE and ALL MARINES sent 5 (kind
  0); the gauge, the holders' marines against the boarders', went from
  2 against 0 to 1 against 4, then 0 against 4 within 2,400 frames, and
  the ship changed hands 3,250 to 3,450 frames after the send. A second
  5, sent 1,240 frames after the first (after another volley,
  "Transporters not ready" between), brought the change to 1,850 to
  2,050 frames after the first *(confirmed)*. A Thief In The Night's gauge, 8 against 0 after
  its capture, fits the same reading *(inferred)*. The pilot gives the
  security panel's three clicks 20 frames apart: given in one frame,
  CAPTURE and ALL MARINES fell on the panel still shown, the helm's,
  and the security panel opened in HIT & RUN, so the marines went as
  kind 1 ("Hit and Run Target Destroyed!"). Interceptor's courier, sent
  so, lost half its health and wasn't taken; with the clicks spaced it
  was captured *(confirmed)*.
- How a ship is taken, from the security system's code: arriving
  marines join the holders (+0x94) if the sender is friendly, else the
  boarders (+0x9c); the first to arrive with no boarders aboard record
  their ship at +0xa0 (0x41f0a7). Once the holders are down to none,
  the boarders work through the ship's control spaces (the four systems
  at +0xb0 to +0xbc), and with all four taken the capture is announced
  (0x432bc5) for the ship at +0xa0, which then swaps holders and
  boarders (0x432c26, from 0x417b20) *(from the code)*. Massacre's
  station, the holders 21 at first, fell to the marines of Talon,
  already destroyed: the swap came, but the station stayed Lyran and
  its gauge soon showed defenders again. When Talon's party had died
  out before Blood Urn's came, the station turned the player's (slot
  0, relation 1) *(confirmed)*. Each send moved 7 to 9 marines, and a
  ship sent again some 2,600 frames on ("Transporters not ready" in
  between) *(seen, not traced)*.
- The fire key fires the weapons chosen on the ship panel, all of them
  (MULTIPLE) unless some are clicked, and the battleship's drone racks
  with them: after volleys with all chosen, Cuckoo's Egg's freighter
  lost hull in steps 400 to 1,300 frames on whatever the battleship
  did (held still, its target changed, the freighter out of the
  asteroids) until it was destroyed, and "Missile lost due to control
  limit!" was shown. The photons set OFFLINE (64, 409) didn't stop it;
  the missiles' panel has no OFFLINE. With only a bank of three
  Phaser-1 chosen (clicked at (160, 267)), a volley from range 7 brought
  the facing down and left the hull at 0.94 *(confirmed)*.

What it did, played, as it was changed:

| Battle | Fixed inputs | The pilot |
|---|---|---|
| Convoy Escort, the frigate alone | Won each time (Astounding Victory) | Steering by clicks, turning away inside range 3, firing inside range 8: lost at 4:18, 228 damage done. Following with the helm, firing whenever ahead: undecided at 40 minutes, the raider repairing as fast as it was hurt. With volleys: lost at 18:19, 605 damage done, the convoy unharmed |
| Convoy Escort, a frigate and a destroyer | Lost three times in four | Lost each version; once both raiders destroyed (enemy losses 188) before the frigate went, the destroyer flown on |
| Peace In Our Times, a frigate, after the delivery | Lost | Lost: the ISC destroy it on arrival |
| Peace In Our Times, a light cruiser (F-NEC) | Not tried | Lost at 5:23: it lived through the arrival, 146 damage taken and 126 done |
| Peace In Our Times, a light and a heavy cruiser (F-NCL, F-CAR), turned away from Organia as the diplomat went | Not tried | Won at 4:41 ("Victory"), no ship lost |
| Peace In Our Times, a destroyer (F-DD+), turned away the same way | Not tried | Lost at 3:47, two minutes after the ISC came |
| Convoy Escort, the frigate alone, the pilot reading its shields and its weapons' reach and slowing to turn | Won each time | Won at 2:39 (Astounding Victory): 219 damage done, 33 taken, all on the shields |
| Promises to Keep, the frigate escorting the freighter | Lost on the way back from the colony | Lost: kept 4 from the freighter for 13,000 frames, through the minefield, but the police ships (I-POL) attacked it at the colony whether it fired or not; its engines hit, it fell back out of the screen at 6 against the freighter's 15, before the delivery |
| Promises to Keep, a battleship (F-BB) escorting the freighter, red alert pressed once | Not tried | Lost at 9:01: at ease, its phasers never charged nor its shields took a hit; 507 damage taken, 79 done |
| The same, red alert pressed again | Not tried | Lost at 37:57: through the minefield and two police cruisers (CC-2, CC-4) at health 0.99, one cruiser destroyed (enemy losses 220), 897 damage done; but the freighter circled the colony 32 out for 20 minutes and the escort never came inside it, so never ran in, until the police wore it down |
| The same, running in once the freighter had circled 600 frames | Not tried | Lost at 7:36: from 37 out at speed 26, health 0.99 to 0.59 in 450 frames and lost before range 16, inside the circle the freighter keeps out of |
| The same, the freighter's course set to the ISC defense platform | Not tried | Lost: no peace offered, the escort fought the police on the way and destroyed the platform (DefSat); Offer Peace then crashed the game in the mission's script, which reads the platform's ship and finds none (0xC0000005 at `Uni_2Promises.scr` +0x4617) |
| The same, peace offered to CC-2 on the way (`-hold` while it was hailed), at the platform the helm following it and the green light clicked | Not tried | Won at 10:30 ("Astounding Victory", 300 prestige): the ISC didn't fire on the way; the helm following the platform at NORMAL, 6 to 11 from it at each survey, the ISC accepted as it came to about 6, and the debriefing praised a peaceful win; 0 damage taken or done |
| A Thief In The Night, three battleships (F-BB), the player's boarding the transports in turn | Not tried | Three of the four taken (frames 34,871, 39,082 and 42,991 after the start at 28,000), the fourth not: the marines had all gone with the first three, the panel's icons empty; the platforms wore it to 0.62 meanwhile |
| The same, boarding three, then fighting as usual | Not tried | Won at 23:25 (both goals, 225 prestige and 360 bonus): the cruiser CA-8 Sheriff and the four defense platforms destroyed by the player's ship and the two others, none lost, 569 damage taken and 685 done |
| The same, the cruiser targeted first (`-target`) | Not tried | Still fighting at 80,000 frames: the last platform held at range 0, the pilot circling it |
| Nor Iron Bars A Cage, the frigate approaching FSPh-115 | Lost among the asteroids at the start | Out of the ring of asteroids and across to the freighters at speed 31, health 0.98; then lost fighting the two police ships (POL-3, POL-12) there, no capture tried |
| Nor Iron Bars A Cage, a battleship (F-BB) boarding the prison freighter (FSPh-126), with the tractor beam or without, its shield facing first brought down by phasers | Not tried | Lost at 3:33, three boardings in (the security officer's CAPTURE, its CONTROLLING RACE gauge's defenders 4 to 2): the freighter's health 0.78 to 0.39, then destroyed; the other freighter boarded the same way, the same |
| The same, the tractor beam only, held | Not tried | Lost at 5:52: the freighter held at range 0.5 to 3, but the two ISC cruisers (I-CA) wore the battleship down from 0.77 to nothing |
| The same, towing it, the helm following it | Not tried | Lost at 9:47: towed at speed 19 to 28, the beam holding, to (-122, 1417), 83 short of the map's side, and worn down there. The clicks didn't steer it: clicked toward the east side, another run went south, toward the planet the freighter was bound for |
| The same, fighting the two cruisers first | Not tried | Lost each time, five runs, in about 6,000 frames: the battleship from 0.82 to nothing, the cruisers at 0.96 to 1.00, astern of it most of the fight, 90 damage done to 747 taken. Slowing to close at the cruisers' speed (5 to 9) rather than full speed, firing phasers stalled at two-thirds charge, and photons as they armed made no difference |
| Nor Iron Bars A Cage with a fleet: the F-BB and two cruisers bought (F-GSC+, F-GSC), the prison freighter FSPh-120 | Not tried | The ISC sent a CA-6 and a CA-12, which left the freighters and went for the fleet's start. With the pilot sitting still (it was told the wrong freighter), its cruisers destroyed both (enemy losses 370) and the mission was lost at 5:43, the prisoners not delivered |
| The same, the pilot capturing FSPh-120 straight | Not tried | Ran ahead of the fleet at speed 30 with its phasers at 0 (red alert pressed off), met the CA-6 and was lost; the game moved the player to each cruiser in turn |
| The same, by (0, -400), south of the cruisers' way | Not tried | Came up to the freighter unharmed and held it in the beam (frame 20,190), but towed at its speed it hardly moved, and when the CA-6 came back within 40 the pilot let it go to fight, phasers at 0 |
| The same, held, towed at full speed and the alert looked at again | Not tried | Towed 1,440 west in 7,000 frames, the beam holding, the battleship at 0.99; but west was the asteroids round the fleet's start, where the freighter fell to 0.39 and was lost: "Devastating Defeat" at 7:37 |
| The same, the tow turned by ROTATE toward the nearest side | Not tried | Won, "Victory" at 7:01 (225 prestige; the secondary goal, samples of ISC technology, not met): held at frame 19,850, turned left round to the east by frame 22,670, then straight across to the east side, out at x 1,500 by frame 25,850, the freighter whole: "Tractor beam is holding. We'll be able to board at our leisure. Primary objective accomplished." Player fleet losses 16 |
| Nor Iron Bars A Cage, the battleship alone, by (0, -400), fighting what came within 15 | Not tried | The two cruisers (CA-9, CA-10) left the freighters for it; within 15 while it was 27 from the freighter, it turned to fight them and was worn down to 0.15 |
| The same, not stopping to fight, the tow turned by ROTATE | Not tried | Won, "Victory" at 6:57 (225 prestige, no losses): held at frame 21,400, turned east by 23,800 and out of the east side by 27,000, the cruisers left behind; 123 damage taken, all on the shields. The fleet's run, played again the same way, won as before |
| The same, ROTATE held right or left from frame 20,400 | Not tried | The two went round in circles about 150 across, right or left as held, the beam holding |
| The same, the helm put to maneuvering to steer by clicks | Not tried | The beam let go at once, engaged before the change or after, the beam's strength full or at 60%; with nothing targeted (DeSelect) it let go too |
| A skirmish, a Hydran Dragoon (4 hellbores) against a Mirak Z-DF+ at COMMODORE, its one fighter launched | Lost, left still and firing every 90 frames ("Defeat" at 3:00) | At full speed, the hellbores never armed: lost twice. Holding the hellbores to range 9 changed no press in that fight. Kept to a half of its speed while they charged: lost; a third: lost, the Mirak's health at 0.46; two fifths: the battle ended with the Dragoon at 0.56, not seen to the debriefing; a quarter: won at 3:44, every hellbore shot from range 5 in ("You are the winner!", 184 damage done, 214 taken) |

Towing, the clicks went wrong in two ways besides: with a target held
the camera looks along the ship's line to it, and the freighter beside
the ship is drawn where the clicks fall, so a click 100 pixels out
targeted it instead.

What didn't help: breaking off when hurt (raiders are faster, and
followed), steering itself rather than by the helm (raiders sat off the
beam as often), holding fire for range 8 or for full phasers. Against
an interceptor astern of a Mirak battleship: turning at full or half
speed rather than slowing, and the helm's 180 degree high energy turn,
which left the ship nearly stopped ([hosting.md](hosting.md),
Desecration as the Mirak). As an
escort: fighting the police ships as in a battle, which chased them
out of the freighter's screen into the mines (lost at range 17 from
it), and firing on them before they had attacked, which brought them
on sooner (hurt from frame 18,800, against 20,100). Running in to the
colony from outside the circle its freighter keeps (above).

### A stronger ship before the story

Peace In Our Times is offered on the first move after 800 prestige. The
campaign was replayed from its first win's save with that in mind:
Convoy Escort won at the base (650), the move back onto the base offers
it again, won as a "Victory" (875); there, SHIPYARD's F-NEC light
cruiser (826) bought and the frigate traded in (170), leaving 219, and
Peace In Our Times was offered at once. The shipyard's list scrolls by
itself a moment after it opens (to the selected class); a class clicked
within that moment, and BUY three times over 120 frames, buys it. The
auto-save is made before what's bought after a mission, so a fleet
changed is saved by hand (SAVED GAMES, SAVE).

For Promises to Keep, the next story mission is named in the player's
record (`tServCharacter`, after the "Player" name and two words): the
script's name, as a length and its letters, then a word (350 for
`Uni_2Promises`). Forfeiting the mission empties it (length 0, then 0),
and it isn't offered again. Written back, with the record's two sizes
before its class name 13 the larger (212 to 225), the game loads the
save and offers Promises to Keep on the second move after. So the
campaign's save from before Promises was played on: Promises
forfeited, a battleship (F-BB, 342) bought with prestige set to 20,000
in the save, the frigate traded in, and the mission's name written
back. That battle is in another hex, so the colony is "System 17x.1y
colony" and the police heavy cruisers (CC) where the frigate met
I-POLs.

`reluva-tool sfc campaign <save> -mission <script>` writes the
name ([sds.md](../formats/sds.md)), so a save can start at a later
story mission without the ones before it. From the battleship's save
at Promises, each named in turn, Nor Iron Bars A Cage, J'Accuse and The
Grim Resolve were offered on the second move, as Promises was, with
FORFEIT and ACCEPT *(confirmed)*. Temple In The Sky was offered on none
of seven moves there, nor Thief on the second, though Temple came on
the fourth move from its own place in the story. Its spec asks for no
particular hex, as no story mission's does, so why it wasn't offered
isn't known ([scr.md](../formats/scr.md)). Interceptor, not in the
campaign's `.mct` and with a player's side that can't be the
Federation, gave a Patrol.

## In Reluva

- `reluva-tool sfc host <game> ... -survey <frame>` lists the world's
  objects at a frame: number, address, class, flags, place, slot,
  relation, name, and each one's first 3 KB as words, and a ship's systems'
  first 4 KB, to tell fields apart.
- `-shots <from> <to>` lists, frame by frame between the two, each
  ship's shots and the hits it takes: a mount's charge falling (a shot,
  or energy drawn off it when it doesn't fall to 0), the phaser
  capacitor falling (a volley), a shield facing or the health falling.
  And every object that appears or goes, with its class and place:
  drones and fighters, whose racks hold no charge to see fall. The
  classes, by the program's own type names: 0x71c654
  `tEntity_Seeker`, 0x71c824 `tEntity_DriftingSeeker`, 0x71c334
  `tEntity_DirectFire`, 0x71c54c `tEntity_ESG`, 0x71c0b4
  `tEntity_ShipPiece`, 0x71c194 `tEntity_Transporter`, 0x71c118
  `tEntity_Tractor`, 0x71c934 `tEntity_Shockwave`, 0x73080c
  `tAICaptain`, read from each class's type information *(from the code)*.
  A seeker's team is read from +0x60, where a ship's is: in the Lyran
  Patrol, the `tEntity_Seeker`s that came out three a shot just after
  the player's weapon-2 shots read relation 1, and the
  `tEntity_DriftingSeeker`s after the Mirak Faux's weapon-7 shots read 6
  *(seen, not traced)*.
- `-target <frame> <name>` presses T from that frame until the player's
  target is the object of that name ("Organia"): with a fleet, the order
  T goes through the targets in changes, so a count of presses doesn't
  reach the same one. Given more than once, each waits for the one
  before. `-follow <frame> <name>` does the same and then presses the
  keypad's * (the helm's follow): pressed before anything is targeted,
  the follow steers at whatever the game has chosen, a planet in the
  way as like as not. T reaches only what's near: Organia at range 88,
  not freighters 130 away. A name given as `#` and a number is the
  object of that number, for ships that share a name (Smuggler's
  Blues' three "Large Merchant Ship"s); the pilot's names take it too.
- `-pilot <frame>` lets the pilot fly from that frame on, logging what
  it sees ("pilot: ship 1024 health 0.98 phasers 3/4 shields 9 9 9 9 6
  9, target 1025 health 0.80 at range 8 bearing 30, 2 hostile", the
  shields in boxes); `-escort <name>` and `-deliver <name>` give it an
  escort's orders ("pilot: health 1.00, escorting 1028 at range 4.0,
  speed 15.0 of its 15.0; System 19x.2y colony at 36.6, waiting", with
  its shields, the enemy it would fight, its target and its phasers);
  `-via <x> <y>` past a place on the way (its line "passing <x> <y>",
  with the range, bearing and speed); `-hold <from> <to>` keeps
  its hands off the controls between those frames, for clicks and keys
  given on the command line (its own T would take back a target chosen
  for a hail); `-approach <name>` sends it
  to that ship first ("pilot: health 1.00,
  approaching 1030 at range 158.1 bearing -35, steering -20, speed
  0.0"); `-orbit <name>` to orbit that body and fire from there
  ("pilot: orbiting 1025, health 0.51, firing on 1106 health 0.26 at
  range 10"); `-attack <name>`, given once for each name, to fight those
  first though they aren't enemies; `-attack-after <name>` to fight
  it once the boardings are done; `-mirak` for the Mirak's tractor
  panel, laid out apart from the Federation's (ENGAGE at (68, 392),
  ROTATE a dial at (163, 432)), where the Federation's ENGAGE hit the
  banner and Tug of War's freighter was never held *(seen, not
  traced)*; `-capture <name>` to capture it,
  and tow it to the object `-deliver` names if one is given ("pilot:
  health 0.77, capturing 1030 (health 1.00) at range 2.4, tractored, at 626 617, turning 0",
  where it is on the map, and ROTATE held: 1 right, -1 left, 0 not),
  and with `-tow-fire` to fire on it once the beam holds it, for a
  ship to destroy rather than deliver: its phasers as in a fight, and
  Z whenever a plasma torpedo (PlaR to PlaD, weapons 11 to 16) or PPD
  (18) holds its shot, at any range, since their reach isn't known
  ([hosting.md](hosting.md), The War Criminals);
  `-esg <x> <y>` to keep the ship's ESG offline while no enemy ship or
  drone is within 12 beyond its sphere's edge, and fire it once one is
  between 0.75 of its radius and 1.5 beyond, the mount clicked at that
  place to bring up its panel ((60, 291) on the L-FF). A drone comes
  out some 4 away and strikes 150 frames later, sooner than the panel's
  clicks follow it into the band, so the sphere is put online early.
  Clicking the mount leaves the ESG the only weapon selected; so at the
  start each ESG is Shift-clicked out of the selection, which shows its
  line red, and the rest saved as group 1 (Ctrl+1), pressed again after
  each change. The fight's Z then leaves the ESG alone: kept online in
  the group, it had gone off at range 9.4 with nothing near. It's fired
  by its mount's click and Z. The clicks wait 30 frames for the panel,
  which took none sooner *(confirmed)*
  ([hosting.md](hosting.md), Lyran vs Mirak). Given once for each ESG,
  in the order of the ship's mounts, each is managed by its own place:
  (118, 283) and (90, 305) on the L-DN, the upper mount the first
  *(confirmed)*;
  `-board <name>`, given once for each ship, to board them in turn,
  with `-unshield <range>` to bring its shield down first ("pilot:
  health 1.00, boarding 1027 "FSPh-122" (relation 6, health 0.83,
  shield toward it 3) at range 12.4, speed 12.0, marines sent no": its
  health, and the boxes of its shield facing the player);
  `-bombard <name> <range>` to hold at that range from it and fire on
  it till it's gone, never closing in (its note gives its own health,
  the target's number, name and health, and the range): Dropping The Hammer's
  planet destroyed the battleship at range 14, but didn't fire on it
  at 23 ([hosting.md](hosting.md)); `-speed <frame> <most>` to go no
  faster than that from the frame on. An I-DN's phasers stayed at 0 of
  14 at speed 22 to 24 and charged at 12 to 16; an I-BCH's stayed full
  at 31 *(confirmed)*. The note of a ship going to attack gives its
  speed and phasers ("speed 31, phasers 11/11").
- `sfc.unit.battle` lays a battle out in memory as the game does and
  checks the reading (the shields and mounts too) and the pilot's
  inputs: its first, the weaker shield, each weapon by its reach, an
  enemy close astern, a speed cap held from its frame on, a turn made
  by a click on the 2D map once it's up, the way round an asteroid ahead, red alert
  pressed again when the phasers don't charge (also later, begun full),
  photons fired once armed, a body orbited and fired on at any charge
  once the enemy fought from the orbit is gone, a tow turned toward the
  nearest side, a target bombarded fired on only from about its
  range and never boarded, a ship to board waited for till it comes,
  and a
  capture's tractor
  beam engaged within range 3 and not before, a ship towed fired on
  only with `-tow-fire`, and an ESG taken offline with no enemy near
  its sphere's edge, brought online for an enemy ship or drone there,
  and left online with one 12 beyond, and two ESGs each Shift-clicked
  out of group 1, then taken offline by its own mount's place.

## Sources and checks

- **Where the facts come from:** the program's code where marked, by
  following the HUD's target panel (0x4983f5: the range and speed it
  prints) and its "Allied" label (0x4a7b7d) back to the data they read;
  the rest from surveys of campaign battles, compared object by object.
- **Checked:** the systems' fields against the HUD (the phaser
  capacitor's bar, the speed) and against damage taken in battle; the
  relations against the HUD's labels and the debriefing
  (the convoy allied, raiders enemy); the heading against each ship's
  movement; the bearing's sign against the screen (a target the pilot
  put 30 degrees to the right showed right of the middle); the range
  against the HUD's.
- **Not checked:** the meaning of the classes below 1024 other than
  the asteroids (0x71acf8, `tEntityAsteroid` by the program's type
  information), their dust clouds (0x71b8b4, `tEntity_DustCloud`) and
  the map's edges (0x71b664, `tEntity_Astral_Edge_O_Space`: two, at
  (1500, -1400) and (-1400, 1500) on Nor Iron Bars A Cage, the west one
  where the tactical map (TAB) draws its red line, measured against the
  asteroids it shows; that they are the map's corners is *(inferred)*,
  held by a tow that left it at x 1,500),
  and the relations other than 1, 2, 5 and 6 (3 is seen, on Nor Iron
  Bars A Cage's planet). How big an asteroid
  is isn't read: 70 is a guess that held.

## Open questions

- How long a mission script's time unit is: Orion Moon's base is open
  for half of one, and in All Doors Must Open one unit came to some 800
  to 1,000 frames *(seen, not traced)*.
- How the AI's ships fight: the pilot's turns win against one raider,
  not yet against two, nor against Promises to Keep's police ships, nor
  a battleship against Nor Iron Bars A Cage's two ISC cruisers, which
  kept astern of it out of its photons' arcs.
- Promises to Keep's delivery: a battleship lived to the colony but
  never came inside the circle the freighter keeps, and running in from
  outside it was fatal. Whether the frigate's delivery worked because
  it was inside the circle, and what holds the freighter outside, isn't
  known (the mission was won the peaceful way instead). Nor is where
  the alert state is kept: the ship's +0x184 went from 4 to 6 as R
  raised it, and was 5 and 7 at times in a fight, but isn't traced.
- The helm panel's arrows are high-energy turns (its hint: "Left High
  Energy Turn"), each lowering the "chance for HET" (100 to 69.4), so
  they aren't used to steer; the keys for them (`HetLeft`,
  `HetTurnHardLeft` and the rest) are unbound in `bindings.ini`.
