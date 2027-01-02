# Star Trek: Armada: mining dilithium

> **Status:** partial · **Code:** `src/engines/storm3d/play/mission_view.cpp` · **Checked against:** the original running a skirmish in Reluva's x86 emulator, its frames every second and draws every five, as a Mining Station was built and its freighter worked · **Confidence:** seen, where the freighter mines inferred

## Overview

Dilithium comes from the dilithium moons (`mdmoon`, class `scrap`): a
Mining Station (`fmining`) built by a construction ship comes with a
Dilithium Freighter (`ffreight`), which mines the moon and carries what
it mines back to the station, where it's added to the player's
dilithium.

## How it works

The original was run to 266 seconds of its clock: a construction ship
sent to build a Mining Station about 300 from the first moon (at
1118.5, 577), the camera moved there by a click on the minimap.

- **The station** was paid for as the ship got there (1000 dilithium,
  250 crew, 4 officers) and stood whole by about 108 seconds. Its
  builder waited 100 from its middle, where it had waited 53 from a
  Pulse Cannon's: each the station's ring's half side and 37
  *(inferred)*.
- **Its freighter** came with it, out of the station, unasked: a second
  ordered from the starbase wasn't needed for anything seen here.
- **Its round,** read from its model placed back in the world from the
  draws: it flew out past the moon's side and out of view beyond it, a
  little more than 100 from the moon, mined there, came back and docked
  at the station's middle (920, 796), and unloaded.
- **The dilithium** rose by 150 each time, the freighter's `maxScrap`,
  by 15 a second for ten seconds (2000 to 2150 from 143 to 153
  seconds), the station's `dilithiumTransferRate`. The rounds began
  unloading at 143.0, 187.3 and 231.5 seconds: one each 44.3 seconds,
  the first about 33 after the freighter came out.
- **Its beam,** `gminebm`, reaches 120, fires every 1.5 seconds, and its
  ordnance (`minebm`) does 15 a shot: 150 in ten shots.

## In Reluva

When a Mining Station is built, a freighter of its race (its letter
and `freight`) comes out of it and works the nearest moon
(`MissionView::work`): it flies for 94 from the moon, at its side
square to the way from the station *(inferred)*; from 132 of the moon's
middle on the way, in three dimensions, it takes a shot of 15 and one each 1.5 seconds to its
150, lapping the moon at its impulse, 86 out, the way round its heading
is nearer; full, it leaves along its lap for its station, docks, and
unloads 15 a second into the player's dilithium, up to `RTS_CFG.h`'s
`cfgMaxDilithium` (999999); then again. With the movement rules
([movement.md](movement.md)), in the original's Federation station and
moon alone, with nothing to steer round, its rounds come each 40.6
seconds, the first 29.6 after it comes out, against the original's
44.3 and 33; in Assimilation each 53.8, against the program's 54.2
to 54.4, its position watched each frame *(confirmed)*. There, on its
second and third rounds, both unload for 10.0 seconds and both dock
21.2 seconds after they leave the moon full; Reluva's fills 22.8
seconds after it leaves its dock, the program's 23.3 to 23.5. From
(8831, 9016), on the far side of its station, both take 8.1 seconds to
dock: the program's stops by its line-up point and turns at 5 a
second for 1.5 seconds, then flies in at 50 and stops on its dock;
Reluva's turns there at 17 and slows from 31 over its last 2 seconds
*(confirmed)*.
Its way in is two moves, to its line-up point, `dockingBuffer` (70,
every station's) back from the dock, then on to the dock (0x45778b,
0x4578bb) *(from the code)*: watched each 0.5 seconds in Assimilation,
the program's slowed to 5 or 6 there, and docked 21.1 seconds after
it left its moon, where Reluva's, steered straight in, took 18 to 19.
Stopped there as the program's, it takes 20 *(confirmed)*. By its
queue stage (its +0x67c), set by its station's arrival queue (0x54e080)
and undocking queue (0x54d530), the program's flew its in-curve for
2.3 to 3.4 seconds, sat docked 1.25 before it unloaded, unloaded for
10, and was 1.6 in the undocking queue, each round alike
*(confirmed)*. Watched by
its load (its +0x798), the program's first shot is 0.4 to 1.5 seconds
after it's within 120 across the plane, as it comes within 131 to 133
of the moon's middle in three dimensions each round, its height read
too (its +0x130) *(confirmed)*: Reluva's mines from 132, its beam's
120 and a tenth *(inferred)*, not 120 across the plane. Its first
unloading stopped 2.7 seconds with 25 left, its others not *(confirmed)*.
The rest of a round's gap is 0.5 to 1 seconds on the way back to the
moon *(confirmed)*. Its moves end at the moon's height and its dock's,
its process's destination the moon's position (y −50) or the dock
(y 44), not at the height it's at: watched each second (its +0x130),
the program's dived from 38 to 8 on its way to the moon, mined at 8 to
10, climbed back to 38 by its station, and held 40.3 docked and all the
way out of its dock, not pushed by its station while in its undocking
queue *(confirmed)*. Kept at its own height and pushed up out of the
station's middle, Reluva's went from 38 to 134 and passed over the
Klingon station 60 from its middle, out of the avoidance's reach, where
the program's kept 81 to 86 off; with the heights, 83 to 94
*(confirmed)*. Of the 1.8 seconds a round Reluva's is ahead, that
gives back 0.2. Empty, it slides out of its dock at cnstphys.odf's
`dockingSpeedFactor` (2.5) times its impulse, 50, until it's 1.1 times
its station's sphere and its own out, 77.6 for the Klingon station's
(0x54d6a3, 0x462420) *(from the code)*: the program's slid 78.2 in 1.6
seconds, then was put 88.6 out *(confirmed)*. From there both games'
take 3.5 seconds to come within 247 of the moon and 4.1 to 4.2 more to
come within 120, the program's heading for the moon itself and turning
for its side 175 out, Reluva's heading for its side *(confirmed)*; the
program's first shot is then 0.4 seconds on, as above. With the
slide and the first shot as the program's, Reluva's is 9.4 seconds
from unloaded to its first shot, against the program's 9.8 and 9.1
before. Full, Reluva's is docked 20.0 seconds on, the program's 21.0,
watched each 0.1 seconds in the second round *(confirmed)*. It is 18
ahead 4 seconds out, going round the moon tighter: about 0.4 seconds.
Its way home is the program's own: the same five corners as
Reluva's plan, read in the program's memory (its process's +0xf8). But
399 from its line-up point it left the way and steered straight for
the point, by the move's rule for a ship within 400 of where it's sent
(0x427750). So it came by the station 20 north of the way and swung
south round it *(confirmed)*. Leaving its way so, Reluva's keeps within
10 of the program's track. Where the program's slowed to 29 going round
the station, Reluva's keeps on at 50: about half a second
*(confirmed)*. It slows on turning back: watched each frame (its
steering's +0x494, and the way 0x42dd10 is handed), the program's
steered 60 degrees south of the way it wanted at warp from 96.9
seconds, its heading swinging round to about −2.65; at 97.3, by
(8878, 9037), it turned back to that way yawed 15 degrees, then to the
way itself, each over 45 degrees from its heading, so at impulse until
its heading came within 45 of them at 97.9 *(confirmed)*. Its way's corners are at 38.5, not at the freighter's height, and
its avoidance measures from the units' positions (+0x12c, 0x423dc0),
not their models' middles *(confirmed)*. Its way yawed 15 degrees,
taken at 96.0, passes 68.3 across from the battleship's position at
(8912, 9058), inside the 69.8 it keeps clear (1.1 times the two
spheres): 3 under the battleship, the way is blocked there, and the
program's swerves south at 96.55 *(confirmed)*. Reluva's, its corners
at the freighter's own height, flies at 20 there, 21 under, misses
by 71.5 and keeps on 20 further. With its corners at 38.5, its
avoidance from positions and the program's bank
([movement.md](movement.md)), Reluva's swings to −2.66, as the
program's −2.67, and slows to 36 by (8872, 9027), where the program's
slows to 29 by (8867, 9027) *(confirmed)*. Passing the
station, Reluva's also dives, to 1, where the program's dips to 29
(open). Watched each frame in Assimilation, a round's
other parts match within 0.1 seconds: out from its dock's 40 to 120
of the moon across the plane, 9.7; from leaving the moon's 110 to the
dock's 40, and docked to out of it, 28.8 together *(confirmed)*.
The 0.4 seconds a round is at the moon, by the freighter's height.
Out from its dock the program's holds 40.4 for 2 seconds, then dives
about 6 a second at 50, then about 1.8 a second as it slows near the
moon. It is at 15.9 within 120 of the moon across the plane, and
within 132 of its middle 0.43 seconds on, at 114.8 across. Reluva's
dives 10 a second, the way straight at its spot at the moon's height,
and is at 10 by 4.2 seconds. So it is within 132 as it comes within
120, at 118 across. From there to out of the 110 Reluva's takes 16.3
seconds, the program's 16.7: the same 16.2 to 16.3 from when each is
within 132, the program's shots not watched here *(inferred)*. The first round, from the start by the moon, the program's is
still at 31 within 120 and shoots 1.35 seconds on; Reluva's is at 16
and shoots 0.4 on. The program flies its height by pitch and lift
([movement](movement.md#height-and-moving-in-a-fight)), not along its way. The program's laps spiral from 115 to 85 out in
6 seconds; Reluva's hold 94 to 98. From its
line-up point both take about 4.7 seconds to unloading, the program's
all but stopping, 5 to 10 a second, in its curve in *(confirmed)*. A moon
holds its `maxHealth` of dilithium (20,000) *(inferred)* and, dry, the
freighters go to the next nearest, `MoonDepleted` said. An inexhaustible
one (`mmooninf`, with `infinite = 1`, on 26 maps, Finale 6's among
them) never runs dry: Reluva had run it dry like the others. One mines a
moon at a time, another waiting 30 further out. Loaded, it flies,
steered round its station and the ships by it, to the point it comes
back to, `dockingBuffer` (70) and 40 back from the station's
`dockingHardpoint` node (`dock` without) along the node's z axis, and
from within 70 of that point in to the node, one at a time, the others
waiting there *(from the code)*; going in and docked, it isn't steered
round its station *(inferred)*. Every race's mining station
has its `dock` at its middle. In the original's saves Assimilation's
Klingon freighter mined as it lapped the moon at 20, 85 to 87 out, its
angle round the moon falling about 70 degrees each 5.6 seconds on each
of three rounds, its first load 109 out; full at about 10 degrees, it
left south-east along its lap, past the moon's east side, and came by
its station's south on its mining order (24), 81 off, at 209.8
seconds, between the station and the Klingon battleship 163 south of
it; on its dock order (8), queued at the station and going to no
object, it was at the middle by 215.4 with its 150, had 69 at 221.0,
and was off for the moon at 226.6 on its mining order again; the next
round, on its dock order 86 off at 265.8; a round each 54.6 seconds
*(confirmed)*. In the program's memory at 78 seconds its station's
queue held the dock line's axis (0.914, 0.004, 0.406) and its point
(−63.7, −5.8, −28.9) from the middle, as Reluva reads them, and the
program's sizes for steering were each model's sphere, the station's
46.7 and the battleship's 39.0 *(confirmed)*. Reluva's, mining from a
spot by the moon, steered for the line-up point and sized by its
turned box, the station's 84.2, went round the station's north side:
28 seconds from the moon against the original's 17, a round each 62.
With its lap, the point it comes back to and the program's sizes for
a freighter's way, it comes by the station's south, 84 off, 18.3
seconds from full to unloading, against the original's about 20, a
round each 51 to 54 seconds *(confirmed)*; with the lap and the point
but sized by its box, it went round the north again, a round each 73
*(confirmed)*.

The original's rounds, read each second in its memory (its clock at
0x6629c4, its load at the freighter's +0x798) *(confirmed)*:

- **From the start,** 137 from the moon's middle, it came up to 19 a
  second over ten seconds and no faster, within 120 at 4.0 seconds, its
  first 15 by 5.7 and its 150 by 19.7, a shot each 1.5 seconds.
- **Full,** it turned right at full bank, 0.47 to 0.49 radians a
  second, its own `cnstphys.odf`'s impulse over its `turnRadius` (20
  over 40, +0x488), at 16 to 19 a second, round towards its way back.
  That turn took it into the moon: from 22.4 it was held at 81.1 from
  the moon's middle, the two spheres together (movement.md), and slid
  south along it, slowing, to (9225, 9354) at 24.1, and then north as
  its velocity came round with its nose, off the moon by 26.8. It went
  round the moon's north side about 100 from its middle, by (8526,
  9138), west of its station, at 44.7, and came in from the west,
  unloading from about 52.3. Its later rounds went round the south
  from about the same place *(confirmed)*.
- **Its way back** was planned once, as it filled at (9212, 9419) at
  about 18.6, to its dock line's point (8635, 9031): by (9200, 9450),
  (9000, 9450), (8900, 9400) and (8650, 9200). The moon's cells cost
  198 from (9050, 9250) to (9250, 9450), its sphere of 56.6 with its
  glow's 40 each way (movement.md), and with a wormhole pair linked
  the search's guess is scaled by 1, so that way round the north is
  the cheapest found from where it filled; full further south on later
  rounds, about (9225, 9392), the same search goes round the south.
  It then steered for a point moved on along that way, 10 at a time,
  while within 150 of it (0x42c821 to 0x42c9be): at 19.8 (9065, 9450),
  180 on, so it turned about *(confirmed)*.
- **Off its dock,** read each 0.1 seconds in A Line in the Sand: empty
  at 352.43, on its dock order still, it was slid on along the dock
  line, away from the point it comes in by, along the line's axis
  (0.635, 0.772), at 51.5 a second, its speed and velocity 0, 73.6 out
  by 353.92 and 87.5 out at 354.01, given its mining order there, and
  flown from almost still, at 42.2 by 354.72 *(confirmed)*. Reluva
  slides it the same, then flies it from 87.5 out. With that and the
  point it steers for moved along its way ([movement](movement.md)),
  its rounds there come each 45.9 seconds against the program's 47.1,
  from 48 before: its unloading starts 4.5, 3.3, 2.0, 0.6 and −0.9
  seconds after the program's from 201 *(confirmed)*. The 1.2 left
  each round is mostly the program's wait by its line-up point, about
  a second at 388. Its first round ends 7 seconds after the program's
  (106.8): on the same loads at the same times it's about 2 seconds
  further round the moon, full at (1244, 5813) against (1166, 5803),
  east of the moon's top, and its way round the north is longer
  *(confirmed)*.
- **Its speed** came up over 3 seconds until it first docked, as its
  own `cnstphys.odf`'s `frontBackInertia` over `impulseSpeed` (60 over
  20) gives: to 45 from 24 seconds. After, it was at 44.7 a second after
  setting off, by `fastphys.odf`'s 0.375 seconds
  ([movement.md](movement.md)).
- **Going out,** along the line from its station to the moon's middle,
  its order's point, it was at 50 207 from the moon, 32.8 by 160 and
  20.5 by 140, slowed from about 175; within 120 8.5 seconds after it
  left its dock. A Line in the Sand's east freighter, read each second
  there, slowed the same, to 23 a second by 128 from its moon *(confirmed)*.
  It isn't braked: within its beam's range less 15 of the moon,
  between their spheres in three dimensions, its order turns from
  flying there to lapping the moon (0x429fb3, 0x42a0c7), steered round
  a circle by the moon (0x42c2e0) at a throttle of 1, its impulse, no
  longer 2.5, and drag alone slows it *(from the code)*. Its sticks
  watched each frame in Assimilation, its Klingon freighter turned to
  lapping 187.2 from the moon's middle, its 24.5 and the moon's 56.6
  apart, and slowed from 50 to 21 in 1.3 seconds; its loads came 9.91
  seconds after it left its dock, then each 1.5 seconds *(confirmed)*.
  Reluva slows it the same. With a fitted braking in its place, Reluva's
  freighter there loaded 9.41 seconds out, and its rounds came each
  53.8 seconds; slowed as the program's, each 54.5, the program's 54.2
  to 54.5 *(confirmed)*.
  In A Line in the Sand the program's three Borg freighters at the moon
  at (5764, 695), their loads watched each frame, came round each 50.5
  to 50.7 seconds, taking turns at the moon: each took its first load 9.6
  seconds after it unloaded, none waiting. Reluva's came round each 55.3
  seconds with the fitted braking and 53.0 slowed as the program's,
  bunched, each waiting its turn for the moon (open). Against the
  program's saves, that mission's count of units differing rose from
  135 to 231, mostly the Federation's turrets lost sooner, and
  Assimilation's from 12 to 16, in its Romulan raid *(confirmed)*.

Reluva's Assimilation freighter was within range at 1.2, full at 15.2
at (9224, 9401), and planned the original's way back round the north,
unloading from 44.2, 29 seconds after it filled against the
original's 33.7; its second round went round the south. Until it first
docks it turns no faster than its file's impulse over `turnRadius`,
and it's held off the moon by their spheres: it met the moon at
(9232, 9341) at 19.2 and slid off it north. It's at warp sooner, its
inertia `fastphys.odf`'s from the start. Tried with its own physics' inertia until it's
first sent in to its dock, the first shot's delay, and the moon's
middle and impulse from 175, it came within range at 3.7, was full at
about 19 and unloaded from 41.5, its rounds each 56.6 seconds: out 9.4
seconds, back 21 to 23 against the original's 20.6. Its wave then took
the attack its freighter made coming back, at about 199 seconds, not
going out at 208.4, and the 20 missions played without orders came out
further from the original's: 481 units' differences in their saves
against 432; with the inertia alone 440, Assimilation's 61 against 46;
with the rest alone 523 *(confirmed)*. Reluva keeps neither.

Stopped short of its spot, where the way ends (Dark Omens'
moon has its side in cells a ship can't enter), it mines from there;
kept from the dock the same way, five seconds within 100 of it count
as docked *(inferred)*. A computer player's freighter that came with the
map works from the start for its player's nearest mining station; the
player's own waits for an order or a script's `Mine`: the original's
player freighters in A Good Day to Die and Call to Power stood idle by
their bases all game, and Sto'Vo'Kor's mined only once its script's
`Mine` sent it, while its computers' freighters were mining from the
first save *(confirmed)*. One built at a starbase goes to work the same
way, for its side's nearest mining station, the one the original's
takes its cargo to when it wasn't sent to one *(inferred)*: Reluva had
left it idle by its starbase, Finale 6's Klingon one among them, till
ordered. One sent anew works for the player's mining
station it's right-clicked onto; without a crew it waits (Dark Omens'
freighters are wrecks till crewed) *(inferred: the original's
freighter takes its cargo to the station it was sent to, 0x4d9b20)*.
Sent anywhere else, it leaves its rounds and keeps what it carries,
till it's right-clicked onto a station again, where it unloads first,
or a script's Mine sets it back to work *(inferred: Call to Power's
Ferengi count the dilithium aboard the freighters brought to them,
Romulan4R.drl's 0x1000ad9a; Reluva's had unloaded it where they
stopped, and the deal was never made)*. Not made: the moon's being
seen, and the computer's freighters passing moons with three ships
near. Its beam isn't drawn
yet.

*(from the code)* (0x4532a9, 0x45778b): a mining station's dock line
is set from its `dockingHardpoint` node's place and axes, its point
`dockingBuffer` back along the node's z axis.

*(from the code)* (0x428ff3, 0x42988b, 0x42a23d, 0x54ce20): a loaded
freighter on its mining order flies, by the steering that goes round
others (0x42caa0), for its station's dock line's point and 40 further
back along the axis; within its `tooCloseToTurn` (+0x208, 50) and 20
of it (one of the three, `tooCloseToTurn` alone), it joins the
station's queue and takes its dock order (8).

*(from the code)* (0x455630, 0x4d9b20): a freighter mines from √(120² −
60²) − 10, about 94, from the moon; one at a moon, others waiting 30
further out; it keeps its moon while it has dilithium, else takes the
nearest its side has seen with any (a computer's passing moons it finds
dangerous or with three units or more within 125), saying
`MoonDepleted`; it takes what it carries to the station it was sent to,
else its side's nearest mining station; at a station they line up
behind its `dock` node, from `dockingBuffer` (70) back a ship's width
apart, and dock one at a time; unloading stops at the dilithium's most.
A moon's definition's `infinite` is read with its others (0x44a3f7);
where it's set, the moon's health is never changed (0x450730), so what's
mined never lessens it, and its info panel shows the
`GUI_SD_BAR_DLTH_INF` bar (0x4886c5).

## Sources and checks

- **Where the facts come from:** the original's frames every second, the
  dilithium counter in them, and its draws every five seconds from 60 to
  265; the definitions (`ffreight`, `freight`, `gminebm`, `minebm`,
  `fmining`, `mdmoon`, `mmooninf`).
- **How it was checked:** the unit tests (`storm3d.unit.play`) fly a
  freighter between the original's station and moon and check its
  deliveries' times and amounts; `engine-shot` placing the station as
  the original's run did.

## Open questions

- How much a moon holds: 20,000, its `maxHealth`, isn't sure.
- A factor of 40 in where freighters line up, not followed.
- What slows a freighter to its impulse about 175 from the moon.
