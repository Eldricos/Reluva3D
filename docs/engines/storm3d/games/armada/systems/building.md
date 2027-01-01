# Star Trek: Armada: building

> **Status:** partial · **Code:** `src/engines/storm3d/play/mission_view.cpp`, `src/engines/storm3d/play/hud.cpp` · **Checked against:** the original running a skirmish in Reluva's x86 emulator, its frames and draws as its starbase built a construction ship · **Confidence:** seen, the rules for what's lit and where ships go inferred from one build

## Overview

A unit with a `buildItem0` in its definition (a starbase, a
construction ship) has the build button on its control panel. Pressed,
the control panel shows what it can build; an item pressed is queued,
paid for as it starts, and built over its `buildTime`, after which the
new unit flies out.

## How it works

### The build menu

From the original's draws after its starbase's build button:

- **Its items** are the definition's `buildItem0`, `buildItem1` and on,
  but not the officers' quarters (`fedoff`, `borgoff` and the rest,
  class `upgrade`), which are the officers' button's. Each is a button
  from the control panel's first place on: its icon `b_<item>` in the
  button grey, its border `bb_build` added on in the border grey
  ([gui-config.md](../formats/gui-config.md)).
- **A dark one:** the starbase's Dilithium Freighter was near black, as
  an order a unit can't give. The player had no mining station, and the
  computer player's build list (`federation_build_list.aip`) builds one
  before each pair of freighters: a freighter waits for a mining station
  *(inferred)*.
- **Back:** `b_back` in the last place, in its standard border.

### An item built

The construction ship's button pressed at 46.0 seconds:

- **Paid at once:** dilithium 3000 to 2500, crew down 500, officers 4 to
  6 of 120: its `dilithiumCost`, `crewCost` and `officerCost`.
- **While it's built,** its button is drawn in (214, 174, 131) with its
  border in (254, 235, 142); a cancel button, `b_cancel`, takes the place
  before back; the rail over the info panel shows it, in its build
  border, and over it the icon again in orange (255, 153, 51) as far
  round from twelve o'clock, clockwise, as it's got, a fan from its
  middle (its angle within a few degrees of its share of 360°); and the
  info panel's construction bar fills, 13.3 of its 48 pixels at 60.0
  seconds and 46.9 at 95.0, as the time since the press over its
  `buildTime` of 50 seconds, exactly.
- **Done,** about 96 seconds, the new construction ship came out of the
  starbase and flew to 131 to its −x and 110 to its −z, 15 above its
  plane, where it stopped: placed back in the world from the main view's
  draws at 99, 101 and 103 seconds, from one build *(inferred)*.

### A station built by a construction ship

From the original's frames every second and its draws at 46, 48, 50,
55, 62, 70, 80 and 88 seconds, a construction ship building a Pulse
Cannon (`fturret`, 250 dilithium, 2 officers, 25 seconds):

- **Its menu:** the construction ship's ten items, the first six lit
  (Starbase, Shipyard, Sensor Array, Pulse Cannon, Mining Station,
  Research Facility), the last four dark (Science Station, Advanced
  Shipyard, Torpedo Turret, Temporal Research). Their definitions don't
  say why; the map's tech tree does ([tech-tree.md](../formats/tech-tree.md)):
  those four need a shipyard, a research facility, or both.
- **Placing:** the item pressed is drawn in (254, 235, 142), and over the
  map the station's model follows the pointer on the plane its builder
  is on, where it will stand: not moved to a cell's middle. Under it, on
  the plane y = 0, the placement grid's cells (`RTS_CFG.h`'s
  `STATION_PLACEMENT_GRID_SIZE`, 50): the cells taken in yellow
  outlines, the station's own in green. The cells' texture is the
  program's, made in memory; Reluva draws its like them
  *(guessed)*.
- **Sent:** a click there placed it, and the ship flew to 53 from the
  site, on its side, and stopped (100 from a Mining Station's: the
  station's ring's half side and 37 *(inferred)*). Nothing was paid yet: dilithium was
  3000 until between 58 and 59 seconds, when the ship had got there, and
  2750 after; officers 4 to 6.
- **Built:** worker bees flew round the site, the station's model came
  bit by bit, and it was whole by 88 seconds, 25 after it was paid for.
  All the menu's items were dark meanwhile, and cancel lit.

### Which cells are taken

From three more placements, of a Mining Station (`fmining`), near the
first dilithium moon:

- **A standing unit's:** the cells under its model's box, widened each
  way by its definition's `footprintBuffer` (80 for every station, from
  `station.odf`). The starbase's box, 37.7 and 36.6 each way from its
  middle, gives cells 11 to 15 by 7 to 12, its yellow block to the cell.
  They come free when it goes: a unit's destructor (0x45eed0), where
  its definition's flag at +0x235 is set, takes its box's cells off the
  grid by 0x409940, the twin of the marking 0x4097c0 *(from the
  code)*. Reluva had kept a destroyed station's, refusing a mining
  station where Assimilation's Klingon one had died. The planner's
  grid is another matter: its marks stay ([movement](movement.md)).
- **The map's objects,** by their class, as the program marks the grid
  (0x4097c0) *(from the code)*: a dilithium moon (`scrap`) its model's
  radius about its middle (0x45062b), which gives the moon's 3 × 3
  block, and is never taken off; a nebula its `effectRadius`
  (0x44f410); a black hole half again its `effectRadius` (0x44dd6a); a
  wormhole its radius (0x451468); an asteroid field on no belt 75 about
  its middle (0x44cfcd); an asteroid belt 75 about points along its
  path, as [movement](movement.md#the-path-planner) gives (0x433073).
  Planets and backgrounds mark nothing. A model's radius is the sphere the program copies from the model
  (0x582ba0), times the model's scale. The model works it out once
  (0x58c270), each node adding its points: a mesh its vertices, at every
  detail level and with the Borg parts it shows once assimilated
  (0x5861f0); a sprite node the corners it's drawn with (0x58ea50), a
  billboard's its middle and its size either way in x and y, any
  other's half its size either way in its node's plane through the
  node's matrix, and nothing if it has no sprite. The sphere's middle is
  the middle of the box round those points and its radius reaches the
  farthest (0x548680) *(from the code)*. Call to Power's Cardassian
  yards' radius is 64.07, matching memory, and 34 of A Line in the
  Sand's 40 models have the middle and radius memory has, `bbattle`'s
  middle 0.504 up by its sensor light's billboard, 2 high, at 24.786.
  The other six are off by up to 20, for a reason not traced
  *(confirmed)*.
- **A station's own,** drawn as it's placed: an odd square of cells
  about its site's cell, as many across as its box widened by its
  buffer is, in whole cells. The Pulse Cannon's (12.3 and 10) is the one
  cell; the Mining Station's (45.1 and 80), five by five, drawn as one
  frame 250 across, broken in the middle of each side, red over a site
  that can't take it, the station's model red with the `c_nobuild` sign
  on it.
- **Refused** *(from the code)*, by 0x45dd60 and 0x445b50: a site where any
  cell its box widened by its buffer covers, from the least edge's to
  the greatest's, counted from the map's least corner, is taken; where
  any unit's or map object's middle (but planets' and backgrounds'), the
  builder's too, is strictly inside its box widened by that one's
  radius; within 100 of the map's edge; or within 450 of another side's
  station, not an ally's and not a sensor array. Clicked, the original
  writes "Can not build at specified location." at the top left, in
  green. The original refused a Mining Station by Federation 1's moon,
  its frame 250 across beside the moon's cells, which Reluva had taken
  when it checked only the drawn square and gave the moon its box and
  10. A map's ship or station counts where it is now, not where the map
  put it: Reluva had kept the starting places of Cloak and Dagger's
  fleet as blockers, refusing a shipyard in the open south of the base.

### From the code

*(from the code)*:

- **Where a station may go** (0x45dd60), the same for every kind, a
  mining station not needing a moon near: its cells free, as above, and
  its box widened by its buffer not within 100 of the map's edge; no
  unit's middle, ships and moons and the builder too, within its box
  widened by that unit's radius; no station of another side, not an
  ally's, within 450 of its edge, less its own radius; not where the
  player hasn't seen. The program takes the cells from the station's
  box where it falls, which may be off the site's middle, rather than a
  square about the site's cell: the likely reason for the shipyard's
  square 20 pixels off. The site is looked at again as its builder gets
  there; taken meanwhile, "CantBuildThere" is spoken, the site given up
  and the ship stopped (0x429dea).
- **The builder waits** its radius, the station's box's half diagonal
  or its radius if more, and 10 from the site.
- **Paying** (0x458c70): nothing as an item's queued; the first of the
  queue is paid for as it starts, a shortfall spoken
  (`InsufficientDilithium`, `InsufficientCrew`, `InsufficientOfficers`)
  and the start put off. Items aren't dark for want of dilithium or
  crew. A station queues 5 at most, the one building too; a
  construction ship's items are dark while it has a station to build.
  Destroyed, a station's queue goes with it *(inferred)*: Reluva's
  went on, and a Borg yard in Sto'Vo'Kor set its cruiser out from far
  under the map, where it lived on and kept the mission from ending.
- **Cancel** (0x458e20) takes off the one being built, paid back whole
  however far it got, `ConstructionCancelled` spoken, and the next
  starts; the others can be taken off one by one, costing nothing
  (0x4587a0). A site given up is paid back if it was begun.
- **Where a ship comes out:** at the builder's `buildHardpoint` (the
  definitions' `build`, `hp01` without), and it goes to three of the
  builder's radii on from the node, along the node's own z axis
  (0x45ba30: twice the radius times an axis 1.5 long): five yards in
  Call to Power at 192.2 for their 64.1, the Romulan starbase at 303
  for its 98 *(confirmed)*; a
  mining station's freighter at its `dock`. Every ship a builder makes
  goes to that one point, which the rally point moves (0x425b38), by an
  order of its own, 0x27 (0x54d681). Under that order a ship within 100
  of the point past its own radius, below half its `warpSpeed` (the
  definition's `impulseSpeed` times `warpSpeed` over `impulseSpeed`,
  0x45e8e3, a script's speed change scaling it), and with
  every way round the others scoring under nothing, is stopped where it
  is (0x42daad): so each stops short of those already there, rather
  than coming to rest on the last *(from the code)*. Without it,
  Reluva's Gray Eminence stacked 22 Birds of Prey on one point, where
  each shell of two Raptors' artillery caught them all at its middle.
  A ship comes out at its yard's middle (`kyard`'s `build` node is at
  0, -1.8, 0), so its yard and any station it is still inside are left
  out of what it keeps clear of while it leaves *(guessed)*: counted,
  they block every way from the first frame, and each ship stopped in
  the yard's mouth, where the next came out on top of it.
  Ships out of one yard still sometimes end on one point in twos and
  threes: each takes the same way out, is stopped at the same place by
  the same ships, and runs on along its heading the same distance
  *(inferred)*. Whether the original's do the same isn't known.

## In Reluva

`MissionView` opens the menu from the build button (`Hud::controlAt`
finds the button under a click), lists the items (`buildListOf`, lit by
`buildMenuOf` where the map's tech tree allows them), queues one (`orderOf`), five at most; each builder's first item is
paid for as it starts (`pay`), waiting while it can't be, and built on
by the frame's time, and when it's done, `MapScene::addUnit` adds the
unit at its builder's `buildHardpoint`, from which it flies three
of the builder's radii along the node's z axis, or, without the node,
to `launchPointOf`,
by the movement rules ([movement.md](movement.md)). Cancel takes off
the one being built, paid back whole if it was paid for. The computer's
voice says each as the program does
([formats/events.md](../formats/events.md)), short once an item; what
starts an item put off again isn't known: it's tried each frame. A computer player orders only what it can pay for at
once. A derelict builder builds nothing, its work held till it has a
crew again, and the computer orders nothing from one *(inferred: a
derelict's systems are off, 0x463410)*: without this, Resurrection's
Jem'Hadar yard, drained to no crew, kept sending out destroyers.

A ship that moves places a station instead: the station's model at the
pointer with the cells (`takenCellsOf`, `siteCellsOf`; a click on a
site that overlaps a taken cell, or that the code's rules above refuse
but for the moons and what isn't seen, does nothing, and nothing's
written), then the ship flies to `standOffOf` the site, its radius, the
box's half diagonal and 10 short, looks at it again there, giving it up
if it's taken, pays as it gets there, and the station is added when its `buildTime` has passed, its
`officerGain` added to its player's officers' limit, as a starting
unit's is (the skirmish's starting starbase's 20 over the 100 chosen)
*(inferred)*. Its
cancel gives the site up, paid back if paid. The worker bees and the
station's model coming bit by bit aren't drawn yet.

## Sources and checks

- **Where the facts come from:** the original's frames every second and
  its draws at 46.5, 60, 75, 95, 99, 101 and 103 seconds; the
  definitions; the computer player's build lists.
- **How it was checked:** `engine-shot` pressing the same buttons, set
  beside the original's frames: the menu to the pixel, and at 25 and 52
  seconds the counters, the buttons, the rail and the bar, and the new
  ship flying out the same way. The unit tests (`storm3d.unit.play`)
  check the menu, the costs and the launch point.

## Open questions

- The cells a placed station takes: the code's box where it falls, or
  the odd square the original's draws fit; Reluva keeps the square.
- What starts a queue's item again once it's paid for after a
  shortfall, and what the object flag 0x10000 leaves out of the
  placement check.
- Which code sends a ship built to its rally point, and how the queue
  is shown past its first; what the tooltips say.
- The rail's wipe's angle, a few degrees from the bar's share.
