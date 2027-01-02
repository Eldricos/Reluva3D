# Star Trek: Armada: how ships move

> **Status:** partial · **Code:** `src/engines/storm3d/play/movement.cpp`, `src/engines/storm3d/play/directors_cut.cpp`, `src/engines/storm3d/play/mission_view.cpp` · **Checked against:** the original running a skirmish in Reluva's x86 emulator, its draws every tenth of a second and a ship's matrix every frame · **Confidence:** seen, the rules inferred from three flights of one ship; the Director's Cut from the code

## Overview

A ship selected is sent somewhere with the right button: it turns
towards the point, gathers speed, flies round a station in its way,
and brakes to a stop there. How fast and how sharply comes from its
physics file, named by its definition's `physicsFile`
(`cnstphys.odf` for the construction ships); the rest was fitted to
the original's tracks.

## How it works

### Watching the original

A construction ship in a skirmish's first minute was selected, then
sent with the right button to a point on the map (a left click there
does nothing). The host wrote the original's draws every tenth of a
second, each with its frame's time ([hosting.md](hosting.md)). The
selection's ring, a quad on the plane under the ship, placed back in
the world through the overview camera ([camera.md](camera.md)), gives
where the ship was; its direction of travel, its heading. The ring
doesn't turn with the ship.

Two flights:

- **Straight ahead,** 145 units: it set off a third of a second after
  the click, was at 46 a second after one second and 49 to 50 after
  two, held it, and braked to a stop over its last 70 units, its speed
  about as the square root of the distance left.
- **To a point past the starbase,** whose straight line passed 52 from
  the starbase's middle, inside its reach: the ship flew up the side
  away from it, slowed to about 26 as it turned, then turned at about
  40° a second towards the point while gathering speed, and passed the
  starbase 75 from its middle before braking to a stop.

Each stopped within 3 to 6 units of the point where the click's ray
meets the plane its units stand on (y 38.5). The ship rose as it flew,
about 0.6 a second (its file's `maxVerticalSpeed` is 0.667), 2 to 3
units in all.

### The rules, as fitted

A ship's speed closes on the speed it wants at 4.5 a second (an
exponential approach). Under way its heading turns towards where it's
going at three times how far off it is, in radians a second, at most
1.05, and comes to that rate over 0.15 seconds *(inferred)*: fitted to a
third flight, below. `yawRotationRate` (0.72), "the docking rotation" as
its file says, is how it turns in place, and how fast it may turn
round a wormhole's curve ([wormholes](wormholes.md)). The speed it wants is the
least of:

- `warpSpeed`, 50: its top speed *(inferred)*: it held 49 to 50;
- what lets it stop at the point, braking at 14 units a second, every
  second (√(2 × 14 × distance left)) *(inferred)*;
- `impulseSpeed`, 20, while the way it's going is more than 45° off
  its heading (below).

It's there within 8 units of the point *(inferred)*, and then slows to
a stop. In the way of a unit that doesn't move, whose ring's half side
and the ship's together reach the straight line, it first flies to a
point square to the line from that unit's middle, on the side away from
it, 1.4 times those half sides out *(inferred)*; within 35 of that
point it heads on for the end *(inferred)*. Reluva passes such a point
within `pathLeadDistance` (below), which this flight hasn't been
checked against.

These, from both flights at once, put the ring within 3.3 units of the
original's, on average, at each tenth of a second.

A third flight, with turns, was filmed by its place in memory: the
construction ship's matrix, written every frame (about 95 a second),
caught by the host as the program stored it, the frames timed by the
input's marks. Sent by a right click, it turned 31 degrees, flew on,
then turned 81 more, and stopped:

- **The turn** rose smoothly to 60 to 67 degrees a second and fell
  smoothly to nothing, with no overshoot. The program's banked turn
  (**Turning**, below) from a step of 81 degrees peaks at 110 to 130
  degrees a second at 20 to 48 a second, so the point the construction
  ship steered for must have swung round more slowly than a step
  *(inferred)*.
- **The braking:** speed against the distance left, on its way in,
  gives 13.2 to 14.6 units a second, every second: the 14 fitted before.
- **The top speed** reached was 48.6, under the file's 50, the leg too
  short for more.

A freighter turned the same would come round its dock and moon 2.2
seconds sooner than the original's 44.3 a round *(inferred)*. It
doesn't turn in place off its dock, but is slid out along the dock
line first ([mining.md](mining.md#in-reluva)) *(confirmed)*.

A group, as the original sent its two construction ships, 53 apart
side by side, to a point 300 away (both selected with a box, then the
right button): the one on the right came to the point (to 4 units,
placed by its model in the draws), the other to 100 left of it, its
side kept, its gap now `RTS_CFG.h`'s `FORMATION_SPACING`, as the
program's group move below has it.

### Steering, from the code

*(from the code)*, but where marked:

- **Warp** (0x42caa0, 0x42df80): a ship hurrying flies at warp,
  `warpSpeed` (the destroyer's `destphys.odf` 100, the construction
  ship's 50), headed within 45 degrees of the way it steers, round
  others too (0x42d1b0's way), and further than `tooCloseForWarp` (10)
  from its end; otherwise at impulse.
  `headingCloseEnoughForWarp` (30 degrees) is read but, by the order of
  the calls, never decides it *(inferred)*.
- **Round others** (0x42d1b0, 0x42d570, 0x42dd10): further than
  `tooCloseToTurn` from its end, a ship's speed is the length of the
  way it steers times its warp factor and impulse. A way the avoidance
  chose is 1 long (0.75 blocked), so a ship going round others drops
  the braking for its end that the way to it carries. In Call to Power
  a destroyer out of its yard, going round two at its point, came to
  79 within 47 of it, and ran on into the next cell, which it so
  explored *(confirmed)*.
- **From its middle** (0x42d1b0): the way a ship wants is from its
  model's sphere's middle (+0x12c), which the program sets from its
  point (+0x88) each frame through its matrix (0x46d797), towards its
  steering point (+0xb4), in three dimensions. So a ship whose middle
  isn't level with its point drifts: A Line in the Sand's Borg
  battleships, their middles 0.504 over their points, sank from 39.004
  towards the plane its way's points are on, to 38.586 by 92.5. Sent at
  a unit, its steering point is that unit's middle, Sensor3's at 40.4,
  and it rose towards it after *(confirmed)*.
- **The end:** when its middle is within its own `tooCloseToTurn` (50
  the construction ship's) of its end, through the air (0x42cb94,
  0x424590, 0x42cbdb), a ship no longer turns but is pushed by a spring
  on its middle: `fastphys.odf`'s `braccelControlStiffness` (1.5, +0x4b4)
  times how far the point is, less twice its root (2.449, +0x4b8) times
  its speed, critically damped. The push is made the throttle that
  gives it, adding back the drag its speed takes, and that is held to 1
  speeding up and to `maxReverseSpeed` (4, +0x4ac) braking; a throttle
  of 1 drives it at `impulseSpeed` over `frontBackInertia` (53.3, +0x6fc)
  less its speed over `frontBackInertia` (2.667 its speed, +0x6f0), so
  at most to `impulseSpeed` (0x42ccb4, 0x456e3e). A ship by
  `borgPhysics` (+0x1ec) is pushed so whichever way it faces (0x42cea6);
  any other along its heading alone (0x42d157, 0x462090), and its order
  is done there below half its speed (0x426dbe). It never backs:
  `maxReverseSpeed` is only how hard it brakes, and the brake stops at
  nothing (0x456b6b, 0x456bff). The values were read from the program's
  memory in A Line in the Sand *(confirmed)*.
- **Turning** is by banking: at its most bank a ship turns at
  `impulseSpeed` over `turnRadius` radians a second whatever its speed
  (the construction ship's 0.5, the destroyer's 2), less while it's
  slow, by `velocCoeffStill` and `velocWhenCoeffHalf`; a point inside
  the circle of `turnRadius` to its side isn't turned for, but flown
  straight past, braking (0x452d4e, 0x457061, 0x42cf4a).
  `yawRotationRate` isn't read for it ("the docking rotation", its file
  says). Its yaw command is the radians it's off the way it wants times
  `sy_yawAngleCoeff`, less the radians a second it's turning times
  `sy_yawVelocCoeff`, held to ±1 (0x455e90); with the Game settings'
  box 0x594 unticked (0x5ef760, 0x4934ff) the angle of its velocity
  times `sy_velocAngleCoeff` stands in for its turn. The command drives
  its bank as a spring, 25 to the radian, damped by 10 (0x456ac2),
  pushed by a gain that banks it to `maxRoll` at full command at
  `impulseSpeed`, scaled by its speed's share (0x456a50); its turn is
  its bank's share of `maxRoll` times `impulseSpeed` over `turnRadius`
  (0x45706f). By `fastphys.odf` the share of its bank is 0.3 stopped,
  0.5 at 14 a second, and the most turn 2.67 radians a second *(from
  the code)*. Watched each frame, Assimilation's Klingon freighter's
  steering command (+0x494) put through these gave its facing (+0x64's
  third row) within 0.02 radians over a second and a half of swerving
  round a battleship, at up to 1.9 radians a second *(confirmed)*; the
  spring's 25 and 10 were read from it (+0x6cc, +0x6c8), their source
  not found.
- **Speed** comes up to what it wants over `frontBackInertia` over
  `impulseSpeed` seconds (0x456780).
- **Into a moon or an asteroid field's rock** (+0xbc 0x100000, 0x8000)
  a ship can't fly: each frame, for each ship that isn't a station
  (+0x235), what's within three times its sphere is found (0x461530),
  and from each such object its middle is put back, in the plane, to
  where their two spheres touch, its height, heading and velocity left
  as they are (0x4613c0); a black hole's by 1.5 times a field of its
  own (0x461425) *(from the code)*. So a ship that turns into a moon slides
  round its edge. Assimilation's Klingon freighter, turning for its
  way back, was held at 81.10 from its moon's middle, its 24.5 and the
  moon's 56.6, from 22.8 to 26.8 seconds, its velocity turning with its
  nose all the while, and climbed from 13 to 28 *(confirmed)*.
- **Into another ship** a ship is pushed back too, by the same
  search: for a unit (+0xbc 0x8) the two are tested (0x460f10), first
  by their spheres (+0x60), within 1.5 times the two together. Then
  each one's reach along the line between their middles is taken from
  its shield's ellipsoid, the one the shield is drawn on
  ([combat](combat.md)): the definition's +0x38, its semi-axes and
  middle in the model's axes (0x467c90), `shieldPad` (+0x19c) the key
  read for its padding. The point measured towards is 4 times the
  ship's sphere from it towards the other, for the other 4 times its
  own towards the ship; but the program makes that point a direction
  by itself, from the map's corner, not from the ship's middle, and
  lays it on the model's axes whichever way the ship is turned
  (0x460e70, 0x44e420), so the reach is that of the ellipsoid's
  semi-axes along the direction of the point from the corner, plus its
  middle. The overlap is the two reaches less the distance; none, no
  push. Two at the same place (under 0.01) are pushed the ship's
  sphere straight up *(from the code)*. The push is along the line in
  three dimensions, 0.3 (0x5bfdfc) added to its height upwards for the
  higher of the two or downwards for the lower, by their points' heights
  (+0x8c, 0x4617d8), a tie going up for the one being moved, and shared by their
  speeds, each moved by its own speed's part of it, half each when both
  are still (below 0.01); a ship on a wormhole's curve (+0x67c) isn't
  moved, the other taking it all, and a station (+0xe0 to +0x235)
  isn't moved (0x4616f5 to 0x46191b) *(from the code)*. A Line in the
  Sand's Borg destroyer, off the transwarp gate's curve while the
  battleship and cruiser were still on theirs, was pushed 17.24 and
  7.74 in the frame it came off, along the lines from them, where
  their ellipsoids make 17.11 and 7.43, with 0.3 more up, and their
  spheres 15.59 and nothing; then on and up each frame after, 35
  across and 37 up in a second ([wormholes](wormholes.md))
  *(confirmed)*.
  Reluva pushes ships apart by the same rule, its shields' ellipsoids
  built as the program's ([combat](combat.md)). Its formation moves and
  its ships sent clear of a yard have their goals at the plane's height
  (38.5), as the program's points are, so a ship pushed up or down
  comes back as it moves: the program's destroyer, pushed to 76.2,
  stood at 22.1 six seconds on *(confirmed)*. By spheres in the plane,
  A Line in the Sand's four Borg ships sent at the transwarp gate's
  queue held each other off their points, and joined the queue only
  once a ship sent into a wormhole joined it within its
  `tooCloseToTurn` of the point, as the program's do
  ([wormholes](wormholes.md)); over the 20 missions that push did more
  harm than good, To the Gates of Sto'Vo'Kor's freighters bringing 121
  loads to 150 *(confirmed)*. By the ellipsoids, against the queue join
  alone: Dark Omens' player loses 6 of its 23 units, as the program's
  does, where it lost 16; A Line in the Sand's units stand as near the
  program's (128 differences to 129); the freighters' loads stay within
  2 of what they were; and Call to Power's player loses 2 more units,
  10, where the program's loses 4 of them
  ([saved games](saved-games.md)) *(confirmed)*.
- **`pathLeadDistance`** (150), from the physics file and kept
  squared (0x4529bb), is how far ahead on its way the point is that a
  ship steers for, and when it goes on to the next leg. The point is
  moved on along the planned way, 10 units at a time, while it's
  nearer the ship than that (0x42c891, 0x432da0); a leg's end within it
  is passed (0x42c6ea) *(from the code)*. Reluva moves its way's first
  point on the same, 10 at a time towards the next, round the corners.
  Heading for the next point once within 150 of one instead, A Line
  in the Sand's freighter, full by the moon's top, flew at its way's
  next point across the moon and was held sliding along it for two
  seconds, where the program's flew round it at 40 a second
  *(confirmed)*.
  A Line in the Sand shows it: the Borg battleships sent at the
  player's turrets with the Diamond fly a way with a corner at (5100,
  2300). Passed only within 35, Reluva's circled it, too big to turn
  that tightly, and came up after the Diamond, which the turrets then
  shot down; passed within 150, they come up first, as the program's
  do, and the turrets fire at them while the Diamond is left whole
  *(confirmed)*.
- **The last 400:** a ship sent to a point follows its way only while
  its middle is further than 400 from the point, through the air
  (0x4277b1, 0x5e997c). Nearer, it leaves the way, lead point and all,
  and flies straight at the point, its way kept but not followed. It
  plans its way again if the point has moved more than 300 from where
  it planned it to (0x5e9978, +0x80). Both numbers are set at 0x4246c0
  by a flag (0x617cf4): 400 and 300 as the program ran A Line in the
  Sand, 600 and 500 with the flag *(from the code)*. There
  `attack_force1_3`'s lead point stopped moving on at 95.205, 399.0
  from Sensor1's middle, and from then it steered for that middle,
  (1242, 40.4, 2840). Its partner, 80 behind, did so by 96.0. So each
  steered for the same point by a different way, which decides which
  of them turns away from the other: the partner did, and
  `attack_force1_3` stopped at (1242, 10, 2552) *(confirmed)*. Reluva
  drops a ship's way at 400 the same, and its `attack_force1_3` stops
  at (1248, 2557). Kept to its way, it turned away east from its
  partner instead, and stopped at (1342, 2584) *(confirmed)*.

- **`fastphys.odf`:** the program reads it as a physics class of its
  own (0x617cfc), and from a ship's first move on flies every ship by
  its constants (0x455ac0, from 0x42caa0 and 0x42b46f), but in a
  network game (0x4ed0d0, 0x6727fc 2) or with the Game settings' box
  0x595 ticked (0x61e7be), which keep its own. The first move is the
  first through the move set-up 0x42caa0: a freighter's own rounds
  aren't, so Assimilation's Klingon freighter flew by `cnstphys.odf`'s
  until it first docked, and by `fastphys.odf`'s at 209 seconds
  (+0x77c, +0x78c 1) *(confirmed)*: its inertia
  (7.5 over 20, 0.375 seconds), its braking (1.5), its bank and its
  `turnRadius` (7.5). The ship's own file gives only its warp factor,
  `tooCloseForWarp`, `tooCloseToTurn`, `headingCloseEnoughForWarp` and
  `pathLeadDistance`; its own constants come back only in cut scenes and
  the Director's Cut's manoeuvres. With them the construction ship is at
  47 a second after one second and 49.8 after two, as measured, worked
  through by hand rather than run *(inferred)*.
- **Game speed** (0x5442e0, 0x43daa0): the world steps `speed` thirds of
  each frame's time, the setting 1 to 6 (12 in a network game), 3 by
  default and forced to 3 at the start of a game outside the campaign;
  1 in a cut scene. Physics, the units' and effects' updates, the
  computer's special-weapon timers, sight and the scripts' timers are
  scaled; the count of updates, and so the computer players' plans
  counted in them, and the clock that `GetTime`, the "hit in the last
  second" test and the stuck tests read are not.

### Group moves

*(from the code)* (0x47cc50, 0x47be70, 0x47c420, 0x47c5f0, 0x427340):

- **Clusters:** the ships selected are split into clusters, each ship
  joining the first whose middle is within 800, else starting one.
- **The leader** of a cluster is its slowest, by `warpSpeed`, the first
  selected of those as slow: each ship added to the cluster takes the
  lead only if it's slower than the leader so far (0x480a00). A
  computer's goal sends its ships in its list's order, the order its
  walk took them (0x413a90). Read in the program's memory in Unholy
  Alliances at 38.1 seconds, the attack at (1400, 200) listed
  `kdestroy6`, `kcruise134`, `kdestroy7` and `kcruise135`, the walk's
  order of their bids, and `kcruise134`, the first cruiser, led, the
  others following it *(confirmed)*. Reluva sends them in the walk's
  order (`Strategy::Scheduler::taken`) and picks the leader so; by the
  slots' order instead `kcruise135` led, and the destroyers took its
  way west and fell behind.
- **The grid:** each cluster in a square grid, n by n for n the square
  root of its count rounded up, `FORMATION_SPACING` (100) apart, square
  to the map, centred on the point. Its slots are taken row by row from
  the far side, each by the ship nearest it with the grid laid from the
  cluster's corner, its least x and z (0x47c0a0, 0x47c420; the program
  measures in three dimensions from a fixed height, Reluva across the
  plane, the same for ships at one height). With two ships both take the first row, one on the
  point and the other 100 beside it, as the original's went.
- **Moving:** the leader goes to its own slot by the planner; the
  others take its way, off by their slots' places from its, each flying
  at its own speed.
- **More clusters** are laid side by side across the way they're going
  on average, each the grid's side further.
- **Formation moves** (the leader slowed by `FORMATION_LEADER_SLOWDOWN`,
  0.9, the others keeping to its speed) are the scripts' and computer
  players' moves, and the player's with Ctrl held (0x63fa80, a copy of
  `Input.map`'s `control`); `DEFAULT_TO_FORMATION_MOVE` is 0.
- **Keeping to the leader** (0x427628): each update a ship in a
  formation is held to its leader's speed then (+0x138) only while it's
  no further from its place than the leader is from its own, both in a
  straight line; one further behind flies at its own speed. Read in the
  program's memory in Unholy Alliances *(confirmed)*: the Klingons'
  special ship led two cruisers to the player's start at 45, 0.9 of its
  50, while `kcruise28` closed on it at 80 and `kcruise10` at 80, then
  48 once it had caught up. The speed is given in that update only
  (0x427670, called only while it has a leader), so a ship whose leader
  has died is held to nothing after *(from the code)*. Reluva keeps the
  leader's speed as a cap from frame to frame and drops it with the
  leader: kept, A Line in the Sand's Borg battleship, its cruiser leader
  stopped as it died at 463.9, crept on at 0.001 a second for the rest
  of the mission by the player's mining station *(confirmed)*.
- **A leader sent on** (0x42747e, 0x4274a8): joining, a follower
  keeps its leader's command serial (the leader's process +0x14, in
  its own +0xf0); each update, if the leader's serial is no longer
  that, the follower is given order 2 and stands *(from the code)*.
  Read in the program's memory in Assimilation at 555 and 560 seconds
  *(confirmed)*: the third Romulan wave's destroyer, `rdestroy32`,
  followed `rspecial31` to (9000, 9000) keeping serial 15135; by 560
  the special had 16062, sent with two cruisers for the Borg fleet,
  and the destroyer stood at the wormhole's far mouth, which it held
  past 611. Reluva counts each ship's moves and stops a follower so.
  Its destroyer still goes for the Borg there: its computer's walk
  sends it and the home battleship to (9000, 9000), not the special
  and the cruisers ([computer player](computer-player.md)).

### Keeping clear

*(from the code)* (0x42d570, 0x423880, 0x423dc0):

- **Not a push:** a ship steering round others picks the best of ten
  ways: the way it wants, that yawed 15, 30 and 60 degrees either side,
  its heading, and the way it wants pitched 15 degrees up and down.
  Each scores 100 times the cosine of its angle from the way wanted,
  less, for each other in its way, 100 times the square of 1.1 times
  their sizes (+0x60, their models' spheres) together over the square
  of how near it would pass them
  (twice that for one nearly still), and 50 times how near it keeps to
  last frame's choice. If even the best scores under nothing, it flies
  at 0.75 of its speed.
- **Who:** only units whose definitions have `avoidMe` (1 by default),
  within four seconds at its speed, that it would come nearest within
  four seconds; not one of a smaller `avoidanceClass` (scouts 1,
  destroyers 3, most 5, battleships 8, the Borg 9, stations 1000)
  moving faster than 1 a second; not its target, a ship after the same
  target, nor one after it. Where another's going is a fifth its
  velocity and the rest its speed towards the point it steers for.
  Its target is two things. Fighting (0x42b240, 0x42ba50, 0x42c2e0),
  as an attack does once its target is within its weapon's range less
  50, hull to hull (0x4279af; further, it flies there by 0x42caa0),
  the steering is handed what the ship fires at, its process's
  `WhoToFireAt` (+0x6c), and passes it by unless it stands, as a station
  does by its definition's flag at +0x235 (0x42d66f, 0x42d783); on its
  way (0x42d299) it is handed none. The other ships are let by through
  what the ship last went to, its process's `GotoObject` (+0x7c),
  whether fighting or not: a move sets it to the move's
  object, none for a point (0x425c05), a follow to the ship followed
  (0x425ef2), and Search and Destroy to its find (0x42a19b); an attack
  (orders 5 and 7, 0x425f2e) and an idle ship's alert leave it as it
  was. Order 0x17 clears it as it starts (0x4266db) and sets it to the
  enemy it takes (0x428f6d, its frame's handler by the order's table at
  0x426a82), but no call in the program passes that order
  *(from the code)*. With none, it keeps clear of every ship but what
  it fires at (0x42d8f8) *(from the code)*. The program measures the
  range by the unit's weapon at +0x1c4, Reluva by its longest
  *(inferred)*. In the program's saves of the 20 missions no
  process was on order 0x17, the 44 ships attacking a unit had no
  `GotoObject`, and 291 idle ships had one, kept from earlier orders
  *(confirmed)*. A Line in the Sand's
  first Borg battleship, firing at `fturret27` on its attack at the
  third sensor's point, had 0 there in the program's memory
  *(confirmed)*. At the first sensor its partner, firing at the same
  turret, came to rest 105 from it, and at the third it stopped where
  only `fturret27` could reach it.
- **Height:** a ship climbs or dives only by the pitched ways, never
  past a station; its upward part is dropped above the ceiling and its
  downward below the floor. Otherwise the way it wants leads back to the
  plane its points are on.
- **Settings:** the look ahead's four seconds and the other numbers are
  in a debug dialog's variables, not a file. `RTS_CFG.h`'s
  `Y_REPULSION` and `OLD_AVOIDANCE_FORCE_WEIGHT` are never read;
  `COLLISION_LOOK_AHEAD_TIME` (1.4) and `COLLISION_SAFETY_MARGIN` (1.2)
  are only for asteroid fields, where a ship holds still rather than
  steer round; `Collision.cfg` feeds a function nothing calls.
  `ObstacleAvoidence`, a script's, turns it all off.

### Height, and moving in a fight

From the code *(from the code)*:

- **Height:** `RTS_CFG.h`'s `SHIP_COMBAT_FLOOR` (10) and
  `SHIP_COMBAT_CEILING` (67) make the plane ships fly on, their middle,
  38.5: where a ship is sent, and every point the program makes for
  ships to go to, is at that height. In a fight the steering is three
  dimensional, but its upward part is dropped while a ship is above the
  ceiling and its downward part while it's below the floor (0x42b53d,
  0x42c457 and five more places).
- **Flying the way** (0x42dd10): out of a fight a ship isn't moved up
  or down along the way it wants. The way sets four sticks, each held
  to ±1: its throttle, its length; its heading, by the yaw servo
  (0x455e90); its lift, 0; and its pitch, by a servo towards the way's
  climb, the arcsine of its upward part (0x42df28, 0x455fe0). The
  command is `sp_pitchAngleCoeff` times its nose off that climb, plus
  `sp_pitchVelocCoeff` times its pitch rate, plus the climb over
  `maxPitch`, the command that holds its nose there, plus
  `sp_velocAngleCoeff` times its path's angle off the climb.
  - **Its nose** (0x456a56): its pitch rate is damped by
    `pitchRotationSpeed` times `impulseSpeed` a second, or one over the
    frame if that's less, and sprung to the command's angle, critically
    damped at impulse; the spring and push weaken as its bank does when
    slower, by `velocCoeffStill` and `velocWhenCoeffHalf` (0x452cde).
    A full command holds its nose at `maxPitch`, and the program holds
    its pitch within 1.5 radians (0x457197).
  - **Its push** (0x456b2f, 0x456c6a): its engine drives it along its
    nose, and drag along its other two axes (`leftRightInertia`,
    `upDownInertia`) takes off their speed within a quarter second, so it
    climbs or dives as its nose is pitched. Forces are accelerations,
    integrated in two half steps (0x456ff3).
  - **Its settings:** once it's moved, a ship flies by `fastphys.odf`'s,
    as it turns (0x455ac0): `maxPitch` 45 there, where the freighters'
    own `cnstphys.odf` has 40; the program's Klingon freighter flew by
    the 45's gain.
  - **Holding a height** (0x462200): a second pair sets the lift to the
    height wanted less its own and the pitch by `shp_verticalPosCoeff`,
    `shp_pitchAngleCoeff` and the two `shp_` rate coefficients, a
    twentieth of the file's (0x462140, 0x455e10); what calls it isn't
    found.
  Assimilation's Klingon freighter, its sticks watched each frame,
  steered out from its dock for a point 85 from its moon's middle at 10
  high, not the moon's −50: a climb of 5 to 7 degrees down; its nose
  followed 2 seconds behind, and it dived about 7 degrees at 50 a second
  *(confirmed)*. The servo, fed its track, gave its height within a unit
  until it slowed by the moon *(confirmed)*. On its way home it dived
  under its station to 9 and climbed back to 40 *(confirmed)*. Reluva
  moves a ship's height along the way it wants, so its freighter dives
  11 degrees there (see [mining](mining.md#in-reluva)). Flown by the
  servo in Reluva, the freighter's first shot came 115 across at 16, as
  the program's, but its rounds fell from 53.8 to 53.6 seconds, the
  program's 54.2 to 54.4: under its station it dived to −6. The
  program's stop by its line-up point costs it no time over Reluva's
  way in; with the program's slowing by the moon its rounds come each
  54.5 seconds without the servo ([mining](mining.md#in-reluva)).
- **A fight, by default** (0x42b240): a ship closes on its target at
  impulse, never warp, to its weapons' reach, stops, and keeps turning
  to face it; a ship that only turns its turrets only turns. Centres of
  combat are off: `RTS_CFG.h`'s `MORASS_SHIP_LIMIT` and
  `MORASS_FRIENDS_LIMIT` of 1 end their update at once (0x422140).
- **Centres of combat, with the Director's Cut** (the game setting,
  0x617cf4): ships fighting are gathered to centres, one within twice
  `CENTER_OF_COMBAT_PERSISTENCE_CUTOFF` of a ship taking it (0x422960).
  The anchor, at the head of each chain of ships after one another, is
  part 7: steered round its centre towards a point `ANCHOR_RADIUS` (4)
  out, turned `ANCHOR_PURSUIT_POINT_ANGLE` (30 degrees) from the way to
  the ship, at `SCRIPTED_ATTACK_TARGET_SLOW_DOWN` (0.6) of its impulse
  speed (0x42c2e0); the centre is at its ships' mean, kept where it was
  until that moves more than `CENTER_OF_COMBAT_PERSISTENCE_CUTOFF` (24),
  at half the floor and ceiling's height (0x422a40, 0x42ad3c). Down the
  chain the parts go 3, 2, 1 and over (0x422d90): 3 flies one of its
  attack paths, or with none pursues at full throttle; 1 and 2 pursue
  (0x42ba50), 1 at 0.6; a
  station attacked is circled at twice its radius and 1.5 the ship's,
  at 0.6 (part 10). With the Director's Cut a ship leaves its way to
  fight 600 from its target (400 without), and plans afresh when the
  target's moved 500 from the way's end (300) (0x427750). That move
  is in every ship process's table (0x5bd824 and two more): Assimilation's
  Klingon freighter, sent home to its line-up point, left its way
  for the point 399 out *(confirmed)*.
- **Pursuit** (0x42ba50), with no lead: a target ahead is flown straight
  at, nudged 0.75 up or down as the heights and its climb go; one
  behind, with the ship in front of it, is broken away from, aside at
  0.75 unless the ship is in its 45-degree nose cone, and up until above
  90 then down until below 50; one behind with the ship behind it is
  turned to. A target stopped is lapped round a square 9.2 out, corner
  by corner.
- **Filmed in the original** with the Director's Cut on, Federation 1's
  fleet sent past a Jem'Hadar patrol, its ships' parts read from memory
  every second: the Enterprise and its cruisers, with no attack paths,
  were given part 3, not the 1 a reading of 0x422d90 had; the Jem'Hadar
  they attacked was the anchor, at 12, 0.6 of its impulse; and the fleet,
  under its move order, kept its course at 80 while in the centre. The
  fleet had picked the Jem'Hadar before it picked anyone, so it headed
  the chain and was made the anchor, and kept that when it fired back,
  as last update's anchor does; it was destroyed six seconds in. Reluva,
  sent the same way, had the Jem'Hadar pick a cruiser first, so the
  cruiser was the anchor and the Jem'Hadar flew its path: the parts
  follow the same rules from a different first target.
- **Attack paths** (0x42adef, 0x42f470): `attack_path0` and on name
  files in `3D_Paths`, a count and that many "x y z"; only `fdestroy`
  and `zjemdest` list any (`p2.pth`, `p3.pth`). Each step is placed in
  the target's frame, its right, up and front, afresh each update; it's
  reached within `PATH_POINT_RADIUS` (35), flown to at
  `SCRIPTED_ATTACK_SPEED_UP` (1.2); after the last the ship pursues.
- **Helping:** an idle ship hit, or with an ally it sees hit, within
  400 each way in the last second (0x428a30), doesn't go to it: the
  player's, on red or yellow alert, fights what's in its own reach as
  its alert lets it; on green, goes for a shipyard; a computer's takes
  AI_Attack.
- **`DOGFIGHT_RANGE`** (70) is read from `RTS_CFG.h` and never used.

Seen: a Defiant sent to the computer player's base fought its starbase
from where it stopped, within reach, at 38.5, neither circling nor
climbing ([combat.md](combat.md#a-fight-with-the-computer)).

### The path planner

From the code *(from the code)*, the program keeps what it costs to fly
over each part of the map in a quadtree (`A_Star_Graph_Map`), over the
map and 500 past each edge (0x408d38), split down to
`HIGHEST_QUADTREE_GRID_RESOLUTION` (50); each part costs
`DEFAULT_TERRAIN_VALUE` (100) but where an object marks a square
(0x4097c0, its middle and a half side, the square kept within the
quadtree, 0x40983a):

| What | Its square, each way | Its cost |
|---|---|---|
| A nebula (`nebula_obj`) | its `effectRadius` × `NEBULAE_PATHING_SAFETY_COEFFICIENT` (1.8) | its own `pathing_cost`, 199 if it says none (0x449934) |
| An asteroid belt | half `ASTEROID_BELT_PATHING_DISTANCE`, 75, at its path's first point and each time the path has gone more than 75 on, by 0.01 of a segment (0x432f80, 0x433073) | `ASTEROID_BELT_PATHING_COST`, 201 |
| An asteroid field on no belt | 75, one square about its middle (0x44cfcd) | `IMPASSABLE_TERRAIN`, impassable: the planner's own value (0x44cff7) |
| A black hole | its size × `BLACKHOLE_PATHING_SAFETY_COEFFICIENT` (1.5) (0x44dd25) | `BLACKHOLE_PATHING_COST`, impassable |
| A wormhole | its size and 80 (0x451415) | 500 |
| A moon (its class's mark, 0x4505e0) | a box of no size at its middle, widened by its sphere (+0x60), which counts its sprite nodes: Assimilation's 56.6, its glow's 40 each way with its meshes | 198 |
| A standing unit whose definition's flag at +0x235 is set: every station | its model's box about where it stands, not widened (0x4697c9), kept when it goes (below) | 198 |

One mark (0x4097c0) marks the placement grid too
([building](building.md)), each by its own widening: a station's box
by its `footprintBuffer` there, by nothing here. A cell takes a mark
over the default, over a cheaper cost, or as impassable, never over
impassable, and not a cheaper cost over another's, which every mark
asks be kept (0x40c5c0, its last argument 1 from 0x4097c0) *(from the
code)*. So the Metaphasic Nebula's 2 makes its cells cheaper than open
space, and a station costs 198 to go through. In Sto'Vo'Kor's quadtree,
read at 285 seconds, every station's cells cost 198, the mining
station's three by three about it, and the cells of its nebula of
`pathing_cost` 2 cost 2 *(confirmed)*; Reluva had marked neither, and
its Borg cruisers took another way to the mining station than the
program's. A station's unmarking when it goes (0x409940, from its
destructor) goes through the same 0x40c5c0, also asking that a dearer
cost be kept, so its cells stay at 198 *(from the code)*. A Line in the
Sand's planner's quadtree, read at 139, 156, 185, 220 and 253 seconds,
is the same each time, its 198 cells among them, though turrets died
between; the cell of `fturret23`, killed about 231, is still 198
*(confirmed)*. Reluva had taken the dead turrets' cells off, and its
first Borg force planned another way to the first sensor, stopped out
of reach of `fturret23`, and was never sent on to the third sensor.

Along each outer edge of the quadtree a strip 550 deep (500 and
`HIGHEST_QUADTREE_GRID_RESOLUTION`) is marked impassable, with every
cell it touches (0x408f83 to 0x40900b, by 0x40c5c0), so the outer 600
is impassable and the map open only from 100 inside its edges, where
`MAP_EDGE_BUFFER` (100) keeps where ships are sent (0x448180) *(from
the code)*: Sto'Vo'Kor's quadtree in the program's memory has 12 such
cells along each side *(confirmed)*. A dear part only
costs more: the search shuts out nothing but wormhole links it isn't
allowed (0x4079ba), and `CANNOT_PATH_INTO_COST` (200) is only stored
(0x408d2d) and gives a nebula with no `pathing_cost` its 199 *(from the
code)*. The program's graph in Assimilation's memory bears it out: its
parts inside the radioactive nebulae are there and linked, and none
lies on an impassable square *(confirmed)*. A wormhole's parts are
marked as such; a search lets them in only for a player that
`EnableWormholeTravel` has let through (0x434c30, the player's flag
read at 0x42c645), or when the planner's own flag says so (0x40a27d)
*(from the code)*. Being only dear, the radioactive nebulae
(`pathing_cost` 2000), and those at 400 and 800, are gone round where going round is cheaper; the
Metaphasic Nebula's 2 is cheaper than open space; a plain nebula, 199,
is gone through if going round costs more. The settings'
`NEBULAE_PATHING_COST` (198) is read but never used. The search is an
A* (`A_Star_Search`), and its way is then smoothed
(`PERFORM_RUBBER_BANDING`).

A destination in an impassable part fails the search at once
(0x40a30c), and the ship stops. A start or a destination in a dear part
is only a dear cell: out of it, or into it, by the cheapest way
*(from the code)*. Federation 2 shows it: the hidden Son'a, sent along
paths whose points lie in the Metreon gas's margin, keep mostly
clear of the gas in the program's saves, at worst grazing its edge
(82 from a cloud's middle, a few shields lost). Reluva's, from the
same save, keep as clear but for a few moments at the gas's edge, 43
from a middle at the nearest; with no way into a dear part from
outside, and a
ship in one let only through such parts, Reluva's flew through the gas
and died in it *(confirmed)*.

The parts the search goes by are the quadtree's leaves: the cells are
put in a pyramid of squares, each level half the one below, rounded up,
squares past the grid's far sides left out, and a leaf is the largest
square whose cells all cost the same, its full size even where it runs
past the grid *(inferred)*. Built so from its cells' costs, all 3,091
leaves of Sto'Vo'Kor's quadtree in the program's memory come out as
they are there *(confirmed)*. Two leaves sharing a side are linked
each way, but no open leaf to an impassable one; a link weighs the
straight line between their middles, the length of it in each leaf
times that leaf's cost, the impassable's -1 too, and 1,000,000 between
two impassable leaves. In that memory all 13,553 links are those, and
the 10,910 out of open leaves weigh so *(confirmed)*; a link between
two plain parts 50 apart weighs 5,000, one from a plain part into a
2,000 nebula's 52,500 *(confirmed)*. The order of a leaf's links
follows how the quadtree was split and isn't known: Reluva takes its
sides low x, high x, low z, high z, each from its low end
*(inferred)*. It matters only between ways that cost the same: of 60
plans across Sto'Vo'Kor's graph, a fixed order of either axis first
finds another way than the memory's own order in 2 *(confirmed)*.

The search (0x4083c0) goes from the start's leaf to the goal's, a
leaf's guess its middle's straight distance to the goal leaf's times
a scale, its values kept as 32-bit floats. The scale is the search's
own (+0x20): the leaves' search (the planner's +0x14) has
`DEFAULT_TERRAIN_VALUE`, 100, but 1 once the planner holds a linked
wormhole pair (0x4094e6, 0x40c23f); the rubber band's (+0x18) keeps 100
*(from the code)*. Each pair is added to the planner's list as it's
linked, by the pairing (0x4511f0) and `LinkWormHoles` (0x4516a0), both
by 0x409770, and nothing takes one out *(from the code)*. Assimilation's
planner holds `mwrmhole0` and `mwrmhole1`, its leaves' scale 1 and its
band's 100 *(confirmed)*. The start is gone through first
and left in the heap (0x408800). Then the node of least f is taken from
the heap, the standard library's, which reads each node's f as it is
now, and closed, and each link out of it tried (0x408520): a node not
yet reached gets its g, f and parent; one closed already is reached
again if more cheaply, bettered and put back in the heap; but one still
open is never bettered, so the way found need not be the cheapest. It
ends when the goal's leaf is taken, and fails when the heap runs out
*(from the code)*. Searching Sto'Vo'Kor's graph so gives the program's
own way in each of four plans read in its memory *(confirmed)*.

With start and goal in one leaf, the way is straight there, and with
`PERFORM_RUBBER_BANDING` cleared too (0x40a458). Otherwise, when the
way passes three leaves or more and that flag is set (1 in
`RTS_CFG.h`), it is rubber-banded (0x40ab40): for each pair of leaves
passed, the opening between them, on the side of the next the line
between their middles comes in by, x or z by which differs more, and
its two ends, the overlap of the two leaves' sides (0x40a8e0); the
start linked to both ends of the first opening, each end to both of
the next, the last two to the goal, a link its length times the cost
of the leaf it crosses; and the same search along those. Then, from the
start, a funnel (0x40b780): on along the band while each next point
lies within the openings passed since the last corner, the funnel
narrowed by each, and the corner short of the opening; where one
doesn't, the last that did is a corner, and on from it. The goal's leaf
is counted once more at the end, so the last step is checked against
the funnel but no opening *(from the code)*. The way is then the start,
the corners and the goal (0x40a6e7), a corner at times twice. Rebuilt
so from the leaves the program's first search passed, the band is the
program's own in six plans read in its memory, and the corners are the
way it kept, the ship's own, in seven plans read fourteen times
*(confirmed)*. Its corners are at the plane's height, 38.5, whatever
the ship's: Assimilation's Klingon freighter, full at 8.3 by its moon,
had its way's five there, and climbed to them *(confirmed)*. In Sto'Vo'Kor
its Borg cruisers' way from their yard at (2425, 2394) to the mining
station at (966, 459) is (2300, 2350), (2100, 2000), (2000, 2000)
twice, (1500, 1150), (1300, 700), (1100, 500) and the station
*(confirmed)*. A way through a wormhole isn't banded: it is the
leaves' middles (0x40a4e0) *(from the code)*.

A destination walled off by impassable parts finds no way either: the
search runs out of parts and fails (0x4083c0 giving 1), and the ship
is stopped as for an impassable destination (0x42c6dc) *(from the
code)*. Assimilation shows it: the Romulan home is ringed by asteroid
fields on no belt, its only way out the wormhole, which the computer
player may not use until the script lets it. The program's Romulan
ships at home never move: every plan from there, to the Borg fleet and
the computer player's other goals, fails, each about a second, and
the ship is stopped again *(confirmed)*. Reluva stops a moving
formation where its leader's plan fails *(inferred: each of the
program's ships plans its own way)*.

The program's graph in Assimilation's memory, read after loading its
save at 1433.3 s, shows how the home is shut in: links go one way at a
wall. A part that is impassable, inside the map or in the strips along its
edges, is linked out to its neighbours, at 1,000,000 a link where the
next part is such a part too; an open part has no link into either.
The fields' wall ends at the map's left edge, by a field at x 1.4, and
the margin past it is there and linked; yet without the wormhole's
parts the 538 parts reached from the home all lie within x 200 to
4,325 and z 6,875 to 9,875. The script's waves, made off the map at
(-276, 8021), leave by two such links onto the map and go on through
the wormhole, as the program's saves show them do *(confirmed)*.
`OFF_MAP_PATHING_COST` (90,000) is read and stored (0x442d15) but
nothing uses it *(from the code)*.

That the black hole's and wormhole's sizes are their models' is
*(guessed)*: the program's fields for them aren't named. These squares are the grid's that stations are placed by, too
([building](building.md)).

### Asteroid belts

An asteroid field (`classLabel "asteroidfield"`) whose map says it's on
a belt is carried along a path of kind 3 *(from the code)*:

- **Set up** (0x44cf60, 0x44d120): the map's fields after its object's
  give whether it's on a belt, its offset, its place along the path,
  its time, its speed and the path's name ([the map](../formats/bzn.md));
  the path's own `asteroid_belt_speed` is its speed. Its place is found
  again: of the path's points each 0.01 of a segment along it, the
  nearest within a squared distance of 100,000, and its offset the way
  from there to it; its time starts there.
- **Each update** (0x44cd90): it is at the path's point for its time
  (0x4ab530: the curve the cut scenes' camera follows, 0x4ab260, held at
  the path's ends) plus its offset, then put back on the map (0x44ce63),
  which keeps the map's height for it whatever its offset's; and its
  time goes on by the speed a second, in segments, round again past the
  last point.

Only Romulan 3 among the campaign's maps has belts: ten fields on
`asteroid_path_1`, twelve points, at 0.15 segments a second. A field on
no belt stays where the map puts it. The original's save of Romulan 3
at 94.77 seconds of its clock and Reluva's at 94.78 have the ten at the
same places along the path, each 0.15 × the clock past where it was put,
round past 11, and within 0.6 of each other, at the map's heights
*(confirmed)*; Reluva had at first lifted them by their offsets'
heights, up to 50.

### Search and Destroy

The Orders panel's Search and Destroy (`b_sandd`, place 6), and a
script's `SearchAndDestroy`, give a ship order 0x19 *(from the code)*:

- **Given** (0x42679c): its alert goes red, it says it's acknowledged
  (`eventAcknowledge`), and its point is set where it is.
- **Each pass** (0x42a550): if the target choice a red alert makes
  (0x42e540) finds one, it's fought, chased once it's further than its
  weapons' reach less 50.
- **With none,** it flies on to its point. Once within its
  `tooCloseToTurn` of it, or after 6 seconds of moving less than 1, it
  picks another: anywhere on the map 100 in from the edges, at the
  ships' plane (half of the combat ceiling and floor, 67 and 10). Up to
  100 points are tried for one the path planner takes (0x409c70), which
  is taken to be one whose cell can be entered *(inferred)*.
- **It ends** when the ship is given another order.

## In Reluva

- **Ordering:** the right button on the map, with units selected that
  move, sends them to where its ray meets the plane they're on
  (`MapScene::pointOn`); the cursor over the map is then the move
  cursor (`c_move`), as the original's was.
- **Flying:** `Movement` holds a ship's place, heading, speed, goal and
  way, and steps it by the rules above each twentieth of a second;
  `MapScene::moveUnit` turns and moves its model, ring and box.
- **From its middle:** `Movement::wanted` steers a ship's sphere's
  middle (`SodMeshes::Built::sphereMiddle`, by the program's rule,
  [building.md](building.md)), turned with it, and a ship chasing a
  unit aims at that unit's middle's height. A Line in the Sand's
  battleship sinks to 38.565 by 92.4 as the program's does, and meets
  its partner the lower of the two, 38.021 to 38.077, so the push takes
  it down as the program's.
- **The end:** `Movement::step` measures what's left from the middle
  through the air, and within `tooCloseToTurn` pushes a ship by the
  program's spring, throttle and limits, `fastphys.odf`'s: a Borg ship
  in the plane whichever way it faces, its height left to its climb,
  any other along its heading. Its order is done where its point is
  less than 8 ahead, not by the program's half-speed test. So Call to
  Power's Cardassian battleship, held at its yard's point before,
  joins the raid on the Romulan mining station, there by about 525 as
  the program's first raid is by 500, and dies there at 558.
- **Steering** by the code: warp within 45 degrees, no turning near
  the end and no backing, the group's grid and leader, Ctrl for a
  formation (the leader at 0.9 of its top speed, the others at its
  speed unless behind), the speed's
  approach `fastphys.odf`'s, a freighter's too (its own physics' until
  its first docking is left out, [mining.md](mining.md#in-reluva)); the
  turn by bank as the program's, by `fastphys.odf` or a freighter's
  own file until it first docks, but by its turn, not its slide; the
  braking further than `tooCloseToTurn` as fitted to the flights, and
  no turning circle;
  `yawRotationRate` for turning in place. In a fight a ship closes at
  impulse and, in reach, stops and turns to face its target.
- **The Director's Cut** (`DirectorsCut`), on from the game settings in
  a campaign and the setup's toggle in a skirmish: the centres, their
  anchors and the parts down each chain, as above; within 600 of its
  target each ship steers by its part, its way and throttle given to
  `Movement` as a point far along it, at that share of its impulse
  speed. Only a ship fighting is steered: one standing, one chasing its
  target, or one already steered whose goal no order has since changed.
  A ship the player or a script has sent somewhere is moving, as the
  program's move order runs rather than its fight *(inferred)*: steered
  anyway, Federation 1's Premonition, sent to its start, went round the
  Borg it had picked instead, and the script waited until it died. Its own physics file isn't switched to, nor are ships that
  only turn their turrets given part 8.
- **Asteroid belts** (`MissionView::readBelts`, `runBelts`): as above,
  each field carried along its path every update, the squares it marks
  set once along the path.
- **Game speed:** the world's step is scaled by the setting over 3, but
  in a cut scene; the clock the scripts' `GetTime` reads is not. The
  computer players' periods are counted in Reluva's seconds, so they're
  scaled too, where the program's are not.
- **Keeping clear,** by the program's collision avoidance and
  `RTS_CFG.h`'s pathing settings:
  - **the way,** set as a ship's sent, by the program's planner
    (`Movement::plan`) over the map's terrain (`Movement::Terrain`), its
    cells of 50 with the edge strips impassable, each moon's sphere
    with its sprite nodes and each standing unit's box at 198, marked
    again as stations come and go, the leaves' guess scaled by 1 once a
    wormhole pair is linked: the
    quadtree's leaves
    built from them, the search, the rubber band and the funnel as above,
    the leaves' links in Reluva's own order. Each leg of the way then
    goes round each standing unit it would come too near, nearest first,
    on the side away from it. A ship is kept out of each moon by
    their spheres, in the plane, after it moves; not out of the
    asteroid fields' rocks, which Reluva doesn't place one by one.
    For a player with wormhole leave, the
    planner may also take a linked pair's link, at 500 a step's length
    over open space, and its way then ends at the wormhole
    ([wormholes](wormholes.md#in-reluva)), the leaves' middles to it
    *(inferred)*; the program links a wormhole's own nodes into its
    graph (0x40bc00), not yet read. Given
    each plan's cell costs, start and goal from Sto'Vo'Kor's memory,
    Reluva's planner makes the way the program kept in each *(confirmed)*.
    A ship off the map or caught in a field works its way out by the
    impassable leaves' links; were there links into them, a way out of
    Assimilation's Romulan home would go round the end of its wall past
    the map, and were there none out, a wave ship stopped in the wall
    would find no way out, as Reluva did from the program's save
    *(confirmed)*;
  - **as it flies,** each moving ship picks its way from the ten, as
    above (`Movement::avoid`), and turns and climbs by it. The
    program's sizes (+0x60, read at 0x423e1c) in Assimilation's memory
    were each type's sphere within 4 percent, the Klingon station's
    46.7 and its battleship's 39.0 *(confirmed)*. Reluva sizes a
    freighter's way by the spheres, its own and the others', and every
    other ship's by the half side of each unit's turned box: by the
    half side, the station's 84.2, Reluva's freighter couldn't pass the
    163 between the two, where the original's did, 81 from each
    ([mining](mining.md#in-reluva)) *(confirmed)*; by the spheres for
    every ship, the 20 missions played without orders came out further
    from the original's, 586 units' differences in their saves against
    483, A Line in the Sand's 230 against 184 and A Good Day to Die's 37
    against 9, where by the spheres for freighters alone they came out
    nearer, 432, Enemy Within's alone further, 22 against 17
    *(confirmed)*, so something else Reluva's other ships fly by
    is sized to the half side *(inferred)*;
  - **the map's edge:** ships and where they're sent, each point of
    their way too, kept 100 inside it (`MAP_EDGE_BUFFER`). A way along
    the edge strips comes to the 100 at their leaves' corners; were
    such a point a little outside, it would hold Vendetta's Worf against
    the edge.
    A ship is held to the edge only once it has been inside it: a
    craft starts with its flag (+0x488) clear (0x469b97), each update
    sets it when the craft is within the edge (0x46d730), and only
    with it set does a new place get pulled in (0x46d600) *(from the
    code)*. A Line in the Sand's Borg raiders start at x −160 to −200;
    the program's battleship flew on across x 100 at 80 a second,
    where Reluva's, pushed off its cruiser and pulled in, jumped 125
    in a frame and came to the transwarp gate's queue a second early
    *(confirmed)*. Finale 6 builds its heroes 100 to 240 outside the
    map, by the far end of a conduit opened there, and sends them
    through it to the player's transwarp gate.

  `engine-shot` sent both construction ships to one point: they came to
  it side by side, apart.

## Sources and checks

- **Where the facts come from:** the original's draws every tenth of a
  second over two flights, and its ship's matrix each frame over a
  third; `cnstphys.odf`; the model's box from `fconst.sod`; the
  program's code, for height, moving in a fight, the Director's Cut and
  the game speed.
- **How it was checked:** our flight, shot by `engine-shot` every second
  from the right click, set beside the original's frames at the same
  times: the way round the starbase, the turn and the stop match. The
  unit tests (`storm3d.unit.play`) check the straight flight's times and
  speeds, the way round, the click's point and a group's goals, a ship
  pushed up or down kept within the floor and ceiling, the banked turn's
  peak rate, time and overshoot, as the freighter's, a freighter's 44-second rounds, and the Director's
  Cut's chains, anchor point, pursuit and a path's step.

## Open questions

- The order of a leaf's links in the planner's graph, which decides
  between ways that cost the same; how a wormhole's own nodes are
  linked into it (0x40bc00); the fields its black holes' and wormholes'
  squares are sized by.
- The program's braking control by `fastphys.odf`'s constants worked
  through; where its bank's spring and damping (25, 10) come from; its
  sideways slide, which the turn's command reads with box 0x594
  unticked.
- Part 8 with the Director's Cut (ships that turn only their turrets),
  and whether a fight's ship flies by its own physics file then.
- When a ship passing under a move order takes up a target, against
  when an idle enemy does: in the filmed fight the original's fleet
  picked first, Reluva's Jem'Hadar did.
- How its other physics files' ships fly (only the construction ship's
  flights were measured).
