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
(`MissionView::work`): it flies to 94 from the moon, at its side
square to the way from the station *(inferred)*, takes a shot of 15 as
it gets there and one each 1.5 seconds to its 150, flies back to the
station's middle and unloads 15 a second into the player's dilithium,
up to `RTS_CFG.h`'s `cfgMaxDilithium` (999999); then again. With the
movement rules ([movement.md](movement.md)), its rounds come each 44.6
seconds, the first 33 after it comes out, as the original's. A moon
holds its `maxHealth` of dilithium (20,000) *(inferred)* and, dry, the
freighters go to the next nearest, `MoonDepleted` said. An inexhaustible
one (`mmooninf`, with `infinite = 1`, on 26 maps, Finale 6's among
them) never runs dry: Reluva had run it dry like the others. One mines a
moon at a time, another waiting 30 further out. Loaded, it flies to
its station's line-up point, `dockingBuffer` (70) back from the
station's `dockingHardpoint` node (`dock` without) along the node's z
axis *(from the code)*, and from there in to the node, one at a time,
the others waiting at that point; going in and docked, it isn't
steered round its station *(inferred)*. Every race's mining station
has its `dock` at its middle. Assimilation's Klingon freighter came by
its station's south on its mining order (24), 81 off, at 209.8
seconds; on its dock order (8), queued at the station and going to no
object, it was at the middle by 215.4 with its 150, had 69 at 221.0,
and was off for the moon at 226.6 on its mining order again; the next
round, on its dock order 86 off at 265.8; a round each 54.6 seconds
*(confirmed)*; circling the station at 80, steered round it, Reluva's
takes about 70, and going in from its line-up point, 62: its way
back from the moon, round the station's north side to that point,
takes 28 seconds against the original's 17, which swung south past
the moon. Stopped short of its spot, where the way ends (Dark Omens'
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
