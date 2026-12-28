# Star Trek: New Worlds: building, upgrades, demolishing and repairs

> **Status:** done · **Code:** `src/engines/newworlds/game/placement.cpp`, `src/engines/newworlds/game/economy.cpp`, `src/engines/newworlds/game/repairs.cpp` · **Checked against:** the exe's code, and recordings of each race's builds (November 2026) · **Confidence:** from the code unless marked

## Overview

The player places a building's hologram where it may stand; the colony's
construction bees build it piece by piece; upgrades and add-ons go on a
building of their kind; a building can be razed for half its cost back;
and damage mends, from the side's repair pool or a point at a time.

## How it works

### Building placement

Where a building may go is the game's one test, for the player's
hologram and the computer's build orders alike. Each type has a
footprint: a whole block (16384 units across), one of its four tiles, or a
quarter of a tile (turrets, shield and power generators); mines take a
block of open ground. The spot snaps to its footprint's middle. A
containment device, the test's third kind (0x4f9100), takes a block of its
own, wholly empty, on any ground but not beside a colony's. What may stand
on each tile is its map flags (the tile record's bytes 15-17: the
colonies' pad ground, building ground, open ground;
[gmf.md](../formats/gmf.md#map-tiles-and-decor-words)). The computer's
build orders test the middle of their waypoint's tile the same way; not
clear, the order waits for its next turn (no other spot is tried).

- **The player's hologram** (0x5414fc–0x54159c) switches on the placement kind:
  - a block building: 0x4f7fb0 → 0x4f7ff0, whose ground test (0x4fbfa0) wants pad or building ground on all four of the block's tiles;
  - a mine (kind 8): 0x4f8c00 → 0x4f8c30, then 0x4f95c0. Its ground test (0x4fbe30) wants the block free and all four tiles open ground with no pad or building ground.
  - 0x4f8c30 also wants the point within ±440000, the block out of the map's outer ring, the block not taken (0x4fbc00, 0x4fa0f0), and the slot's bit (table 0x65e348) in the block's +0x10 flags.
- **AI build orders:** NPC orders are dispatched at 0x58373a (jump table 0x583c75, by task − 1). Task 3 makes task 0x5e1140, task 9 task 0x5e14d0.
  - The spot is the order's location record (block x, block y, node) as a world point (0x4f61f0), fixed at the start.
  - Each tick from the order's start time (0x5e1260; 0x5e15f0 for task 9) tests that spot with the hologram's test for its kind. A failed test returns 0 and is tried again next tick, for good: no other spot is searched (the ring search 0x4f8800 belongs to other tasks).
- J6's Klingon mining-station order (slot 1, block 32,32) never places in the game either: one of its block's tiles isn't open ground.
- **The order of the tests** (0x4f7ff0, block, tile and quarter buildings): within 440000 of the map's middle both ways (0x61cf70, 0x61cf74; on a 64-block map blocks 5–58); a surface under the spot (0x4f7490); not the outer ring; the ground (0x4fbfa0; quarters skip it); the slot's bit in block +0x10, the fog's seen-now channel (written only by the fog stamp 0x4f9760 from each object's fog update 0x5c4640, cleared with each residue, mode 8; all six channels set to one value at the start by 0x4f96b0, normally 0), as Reluva's `Fog::Seen`; a block building not on a block the slot has taken (0x4fbc00); no unit in the way (0x4fa0f0); its cells free (0x4fbb50: a block all four, a tile its own with the block the slot's or no one's, a quarter its bit, 0x65e354). Mines add the deposit (0x4f95c0: block +0x20, amount and kind both set) and refuse a block reserved for parking.
- **Units in the way** (0x4fa0f0, each block's list 0x4fba00): a box of the footprint's half-width (8192 a block, 4096 a tile, 2048 a quarter, its middle 512 short of the quarter's) against each listed reservation's box (every one 512 half-size round a node's middle, at the node's surface on the layer it was taken on, 0x4f60a0: the lists hold the movement reservations alone, added by 0x4f9f00 -> 0x4fb5f0 when a test passes), on x, y and z, touching counting; the footprint's box centred at its node's height on its own layer, its half-width used on z too. Only the spot's block and one beside it each way are looked at, the side the footprint reaches nearer (a block's: −x and −y); no diagonals. The lists hold class 0x4540100 only (tanks, artillery, the armed APC, the science vehicle…): buildings, bees and the unarmed APC never block.
- **Containment devices** (types 118, 207, 208; class 0x200000, the third kind 0x4f9100): no ground test and no slot bit for its own block, but none of the eight round it may be a colony's (all pad or building ground); its block wholly empty, parking reservation included; units as a tile's (4096).
- **Reluva** follows these (`placementTest`), but for the surface sample and the parking reservation.

### Construction

A building is built tile by tile, in four sections.

- **Sections:** every actor body (base vtable 0x6259b4) has four 0x120-byte construction sections from body +0x34. Each holds the tiles built so far (+0x34) and a state (+0x150; 1 means done).
- **Tile counts:** each section's total comes from the model's section records (16 bytes each; +8 is the total), reached through the model at body +0x30. Reluva doesn't parse them yet.
- **Body methods:**
  - slot 15 (0x5d6f50) builds one tile in a section and reports when the section is full;
  - slot 19 (0x5d78d0) tests whether a section is full;
  - slot 14 (0x5d7910) tests whether all four are done;
  - slot 16 (0x5d7860) gives a tile's transform, which is where the bee flies to.
- **The site (0x5f26e0–0x5f2b25):** at most four construction bees work on a site, one per section, and free bees take the free sections that still have work. The bee type is 0xe for the Federation, 0x2e for the Klingons and 0x5b for the Romulans (0x5f2969).
- **One tile (task 0x6036e0, tick 0x6038e0):** the bee flies its "polygon_grab" point to the tile, then steps its "manipulate" animation (component +0xc4, 0x5bee60) out to frame 3 and back to 0, one frame a tick.
- **No fixed build time:** the cost table's build value is 0 for every building, and nothing else times construction. A build takes about the most tiles in any section times one tile's cycle (a flight plus the arm), after the bees' flight to the site. The cycle depends on where the tiles lie in the model, so there is no single constant.

**The sections in the files:** a tile is one face of the building's deconstructed model.
- **Which model:** the building model description's "deconstructed" state, embedded in the .mdl beside "constructed".
  - It's `<stem>_d.geo`, or `<stem>d.geo` for a stem ending `_a` (fvpy_ad). prostor's is prost_d and landpad's landpd_d.
  - Upgrades have their own: `<stem>_bd` improved and `<stem>_cd` advanced (fch_bd, rcy_bd).
- **Where the table is:** after the parts in every .geo comes a u32 0 and the faces' BSP tree, in pre-order:
  - tag 2: a plane (a point, a normal × 4096, a u32), then its two children;
  - tag 3: a leaf (u32 n, n face indices);
  - tag 5: a deconstructed model's leaf (the same, then n pairs of u32: order in its section, section);
  - tag 7: an empty leaf (one u32).
- **The table itself:** after the tree, a u32 section count, a u32 1, then per section a u32 n and n face indices in build order. Built models have none; deconstructed ones have four, covering every face once (fcy_d: 6, 9, 13, 7).

**Timing:** a bee keeps its section to the end, then takes the next one with work left.
- **A cycle carries one grid cell of a face, not the face.** Placing face k (0x50a7a0) grids it in its own plane (0x504d90) into cells 800 by 1200 (constants 0x61d5cc, 0x61d5c8; rounded up).
  - The plane: "across" is the normal × (0, 0, −1), or the first edge for a level face; "up" is across × the normal.
  - Each non-empty cell is one cycle (0x502350), and a section adds two more: the bee's first task and an empty last.
- **The hop:** a hop to the next cell isn't flown by physics. It takes max(10, distance / 1000) ticks (0x5f7dd0, the hop speed 1000 from the start-up table 0x5c1228), so in a building it's always 10.
- **The arm:** steps its "manipulate" animation a frame a tick out and back (17 frames; the Klingons' 16), alongside the hop.
- **Per cycle:** with a tick for the report, 18 ticks (0.9 s), the Klingons' 17.
- **The physics flight** (thrust 1000 against drag 0.001 v²) is only for the bee's way from the hub to the site.
- **How well it fits:** the largest section's cycles × 18 ticks is about 5 s over the recorded times on average, scattered by 10 s. A free fit is about 0.65 s a cycle plus 11 s, rms 5–7 s. So something in the cell grid or the cycle is still off, and the recordings also carry each bee's flight from the hub.

**In Reluva** (`GeoModel::sections`, `Economy::setSections`):
- Each building has four sections, weighed by their cycles (`constructionCycles`). The longest takes the type's build time; the others take their share of it.
- Each bee at work advances one of the first unfinished sections, so fewer than four leave sections waiting. One bee on the Federation yard takes 45 × 35 / 13 ≈ 121 s, not four times 45.
- The timed buildings keep their recorded times.
- **A recording of the game** (the Federation on the ice world, all four bees) timed eight builds, from the site's first piece to the last face textured: construction yard 37.5 s (65 cycles in its largest section), vehicle yard 59.3 (91), sickbay 32.4 (47), improved hub 34.7 (50), transporter pad 57.4 (71), accommodation 114.0 (165), farm 55.2 (81), storage facility 43.9 (66). The click to the first piece took 4–8 s (the bees out of the hub one by one, then their flight).
  - So a cycle takes about 0.69 s (13.8 ticks), not the 18 ticks read above (rms 4.2 s through zero): something in the hop or the arm is shorter than read.
  - The earlier training-mission times (45 s, 65 s for the yards) ran from the click.
- **Four power generators** in the same recording (largest section 28 cycles) took about 27.5 s each from the bees' arrival. Ordered while one was going up, a new site got its first bee as soon as one of the old site's bees had finished its section with none left for it, then the rest one by one: **bees move on section by section**, not all at once when a building is done.
- **Across the races:** the Klingon and Romulan Let's Play times (less the trip) fit the same line as the recording: 3.5 s + 0.67 s × the largest section's cycles (rms 4.3 s over both sources). No Klingon factor shows.
- **A second recording** timed the two that didn't fit: the Romulan power generator (rps1_d, 24 cycles) 29.2 s from the bees' arrival, as its Let's Play time had it (generators run above the line: the Federation's +5 s, this +10 s); the Klingon improved hub (kch_bd, 85 cycles) 52.2 s, where the Let's Play's had been 12 s short. Reluva's models for both were right. A third recording timed the Klingon hubs again: the improved 45.2 s (so 49 s, the two's mean, a bee short in one, likely) and the advanced (kch_cd) 26.2 s, against the line's 25: the Let's Play's 45 s was wrong.
- **A fourth recording** (F1, five construction bees): a lab (fss_bd, C 19) 14.7 s from the bees' arrival (24–27 s from the click, as the training missions' 21–35 s: no conflict); the Federation's shield generator (fsg_d, C 45) 26.7 s, the rule's 26.9, its Let's Play 27 s having run from the click; the advanced generator (C 69) 41.2 s. With five bees and two sites, the first took four, the second one, the rest joining as the first's sections finished: a site takes at most four, the oldest waiting first, as Reluva's. Reluva now gives every defence and security centre the rule's time (the Let's Plays' fell short), the filmed ones theirs.
- **Faces cost as much as cells:** over the eleven filmed builds, a section's time is 4.3 s + 0.525 s × (its cells + its faces), within 1.5 s of every one (cells alone: 5.5 s, the generators 5–10 s long). Generators are many small faces, a cell or so each; the yards and the accommodation few and large. Fitted apart, a face and a cell weigh the same, about 10.5 ticks (the hop's 10 and a report tick). Traced since (the yard's slot 15, 0x5d6f50; the piece tasks 0x6036e0, 0x603470): a bee cycle builds one non-empty cell of a face (0x502320, 0x502350); moving on to the next face (0x50a7a0, empty faces skipped) costs nothing in itself, and a section takes its cells + 1 pieces (the last returns "not done" once more). A face's cost is a separate turn hop (0x5f6c60, max(10, d / 1000) ticks to a halfway waypoint) that a piece after a section's first queues when the face's normal differs from the last by more than about 1.15 degrees ((1 - dot) / 2 > 1e-4, 0x61cd60). Reluva's count of every face stands for those turns: against the fifteen filmed builds it fits better (1.46 s rms) than the traced turns counted from Reluva's normals (1.99 s), and the game's own tick costs at 20 a second (a piece about 11 ticks, a turn 10) fit worse still (2.1 s counting faces, 2.4 counting turns): the exact ticks of a piece and a turn (their task changes and reports) aren't pinned down. The Let's Plays' defences and shield generators fit it less well (7–13 s long), but they were timed from the click, and the one since filmed fits the rule.
- **One piece in the exe** (the construction yard's handler 0x5f2700–0x5f2959): a bee reporting in places a cell (slot 15, 0x5d6f50) and is given the next piece task (0x603470, base 0x6036e0, tick 0x6038e0) and a one-tick report (0x603a50). The piece task runs the hop (max(10, distance / 1000) ticks, 0x5f7dd0) and the arm ("manipulate", a frame a tick, out to frame 3 and back to 0) side by side, and ends when both are done: max(hop, arm frames) + 1 ticks. The arm's animation is the model description's "manipulate" state, 7 frames (the Klingons' 6; the .mdl's animation block, fconbee.mdl at 0x2e0, conbee.mdl at 0x328, read by 0x509a30 and 0x5002c0; the 17 .arf frame files aren't it), run once round: so a piece is max(10, 7) + 1 = 11 ticks, 0.55 s, for both races, as the recordings' 10.5. Empty cells cost nothing (0x502350 clips the face to each cell's planes, 0x5184c0) and a new face is set up within the same cycle (0x50a7a0), so the recordings' cost per face isn't in this path: perhaps the 3D clip keeps cells a face only touches, which the 2D count drops (not checked). Reluva keeps the recordings' line.
- **The site as a recording shows it** (the Federation construction yard): nothing before the bees begin; then the deconstructed model's faces appear in their sections' build order, each dark grey (about 70, 73, 70, half a finished face's brightness) once begun and textured cell by cell (in rows, 800 by 1200) as its cells are done; finished, the built model. The builder in the exe holds one face in progress a section, its cells counted in rows (0x502320, 0x502350). Reluva draws a site so (`MapViewer`, `constructionFaces`, `faceGrid`), cell by cell.
- **One face's cells, checked again** (0x504d90, 0x502350, 0x5184c0, 0x5d6f50, 0x5f2796):
  - **The grid:** the face's own frame. Across is normal × (0, 0, −1), or the first edge where the face lies level; up is normal × across, so on a wall rows fill from the ground. The origin is the first vertex, and nx = ceil(width / 800), ny = ceil(height / 1200), the cells stretched to the face's box. The clip keeps a cell if any of the face survives its four planes (boundary inclusive, no epsilon).
  - **The count:** a face costs exactly its non-empty cells; a degenerate or empty face costs nothing. A section's reports are the sum of its faces' cells. Nothing in these paths costs a cycle per face, or two per section, and cells that only touch a face don't add one per face either.
  - **So the recordings' extra cycle a face has no source in the code read.** (The hop between faces is max(10, distance / 1000) ticks, more than 10 only across 10000.) Reluva's count matches the exe's, cells for cells. Its timing keeps the recordings' rule, 4.3 s + 0.525 s × (cells + faces), and its rows now fill from the ground, as the exe's do.
- **Add-ons and upgrades are built so too:** every lab, ward, plant and upgrade (class 0x80000) has a body with four sections from its own model description's deconstructed state (the type → model description table at 0x65b51c). Labs: the Federation's all fss_b; the Klingons' kss_b (shield buffer, tracking), kss_c (disruptor matrix, special weapons), kss_d (sensor, trooper); the Romulans' all rsb_b. Wards: fsb_b; ksb_b, ksb_c; ruh_b. Plants: frps_b, frps_c; krps_b; rrpp_b. The upgrade table gives both stages one type for the Romulans' yards (176, rcy_b) and the Klingons' and Romulans' vehicle yards (183 kvy_b, 177 rvy_b): their advanced stage builds the improved one's model again. No type is without a model or built on a timer.
- **In Reluva** (`kTimed`, `kCycles` in `economy.cpp`; `constructionCycles` counts faces): a build's time runs from the bees' arrival. The recordings' are taken as timed; the other recorded times, timed from the click, less 5.5 s for the bees' trip; the rest 4.3 s + 0.525 s × (C − 2), C the largest section's cycles, labs and the shared-model upgrades included. The training missions' lab (21–35 s from the click) doesn't fit its model (fss_b, about 13 s); the exe builds labs as it does wards, which fit. A bee whose section is done with none left for it goes on at once, and a site takes no more bees than it has sections left (`Economy::buildTick`, `beeTick`).
- **Traced tick by tick since** (the site handler 0x5f26e0, run only when a bee's report task ticks, 0x603aa0; the piece 0x6036e0, tick 0x6038e0; the turn trip 0x5f6c60, tick 0x5f6f70): a piece is exactly 10 ticks (the hop's 10 ticks inside a building; the arm out to frame 3 and back, done within them; no extra tick), its report 1 tick, the next piece starting the tick after: 11 ticks a cell. A section is its first piece (no cell advanced), a piece for each further cell and each move on to the next face, and one empty last: cells + 1 pieces. A face costs no piece of its own; what costs is a turn trip, 10 ticks with no arm, queued before a bee's piece whenever the piece's axis is off the bee's by more than (1 - dot) / 2 = 1e-4 (0x603470; never on a section's first piece): so on moving to a face in another plane. A section is 11 (cells + 1) + 10 turns ticks; the bee's first trip to the site, an altitude trip and a timed flight (0x5f3170), comes before. A bee with no section left waits 80 ticks (0x5f7950) and reports again. Scored against the fifteen filmed builds (from the bees' arrival), the largest section's ticks plus a fixed 4.6 s fit to rms 2.4 s (the construction yard 4.8 s under, the Romulan generator 5 s over), and with the bees arriving one by one no better; Reluva's fitted rule (4.3 s + 0.525 s a cycle) fits them to 1.7 s, so it keeps that. The fixed part's source isn't found, nor why generators (many small faces) run long. Traced further since: the turn's axis is the face's world normal (from the face frame 0x504d90: normal, across = normal x (0, 0, -1), up = normal x across; flipped only for a face pointing straight up), the same for every cell of a face, so only a face in another plane turns the bee; a cell's target is its clipped polygon's centroid with the bee's polygon_grab point on it; every hop and turn in a building is 10 ticks (the longest cell-to-cell hop, accom_d's, 6447); the empty last piece goes to the last cell again; a face's set-up and empty faces cost nothing; the finish is at once (no timer); a bee's start is an altitude trip and a timed flight, each at least 10 ticks, before its first piece. Each rotation (a smoothstepped slerp) ends 97.2% of the way, which can add turns; simulated, it fits the films worse (rms 3.0 s), and the yard's (4.8 s under) and the Romulan generator's (5 s over, predicted 21 s, filmed 29.2) misfits stay unexplained. Reluva keeps its fitted rule.

### Upgrades and add-ons

Upgrades and add-ons are each building's own: each is fitted once to a
building, so a second sickbay or processor takes a whole set of its own.
One goes on its building at once, its model (where it has one) on the
building: the building selected if it can take it, else the first of its
kind still without it; one the stock can't pay for is refused, with
Engineering's report. Each is destroyed with its host. The resource
processor's plants are one a material, each doubling what the processor
makes of it; the Federation's are its types 166 and 167 by turns, the
others' one type each. They're built by bees on the processor, as the
labs, wards and other add-ons are (their times by their models' pieces).

- **Upgrades and add-ons** are never in the build menu: the race lists hold buildings alone. Each building class builds its own list when made (0x5fd080; 0x28-byte records: a lock count, the upgrade table index, a sibling's name, four prerequisite types at +0x18-+0x24), shown on its "<NAME> UPGRADE" pages when its locks are all open (`<Race>_Upgrade_DB`, 0x5fd6b0; every level's start tables, 0x651c90/0x651cc0/0x651cf0, use up the hub and yard ones, so in practice none gates), it isn't ordered on that building yet, and each prerequisite is counted (0x5b8e60). Prerequisites (Federation / Klingon / Romulan types, besides the host): improved hub the construction yard (77/53/78); advanced hub the improved hub and improved yard; improved yard the improved hub; advanced yard the advanced hub and improved yard; extended yard the improved yard; specialist yard the advanced hub, advanced yard (the Romulans' improved: their two yard stages are one type, 176) and extended yard. Labs: shield buffer the improved yard (Romulans' also the improved hub); tracking the advanced yard (Romulans' improved yard and advanced hub); phaser coil the improved hub and shield buffer; disruptor matrix the improved yard and shield buffer (Romulans' also the improved hub); energy the advanced hub and tracking; special weapons tracking and the advanced yard; sensor nothing; away team, trooper centre, infiltration lab the sensor lab. At F1's start the Federation has no construction yard, so no hub upgrade shows. Reluva now offers upgrades on their building's pages only, with these prerequisites.

### Demolishing

A building may be razed when it's built and isn't the hub or a storage
facility, nor already evacuating. The order gives half its type's cost
back at once (upgrades not), sends its officers to the hub and its crew
and the people housed in it out; a yard's job waits with it, paused, and a
vehicle still rolling out finishes first. Once it's empty, it's
destroyed. With transports, an unarmed APC comes for its people and takes
them to the hub's pool; with no hub to go to they wait in it for good and
die with it (0x5e83c0). The game's searches pass a building being razed
over (no worker bee is sent to it). A building or upgrade still going up
can be cancelled from the colony's details: a yes / no, then gone. At most
10 constructions can be ordered at once.

### Repairs

Every tick, in battle too; a building still going up isn't repaired. A
vehicle (and a native's building) mends itself a point at a time: after
each point it waits 6400 / its full hit points ticks, a third of that with
a skilled engineer aboard (divided by 2 × skill + 1), and uses no power. A
colony's building draws on its side's repair pool, which only
construction yards fill (8192 a tick each): it takes up to 2048 a tick
until it holds 16384, then spends that on 2 × skill + 1 points. The pool
serves its buildings by priority class (1 first; each type's class 0 a
point at a time, 1-3 from the pool, 4 a construction yard, which fills
it). A building that holds nothing mends at the vehicles' rate.

## In Reluva

The placement test is `src/engines/newworlds/game/placement.cpp`, used by
the player's hologram (`src/engines/newworlds/ui/mission_play.cpp`) and the
computer's build orders (`src/engines/newworlds/game/ai_sides.cpp`);
construction, upgrades and demolishing are in `Economy`
(`src/engines/newworlds/game/economy.cpp`), the construction sites drawn
by `src/engines/newworlds/render/world_view.cpp`; repairs are
`src/engines/newworlds/game/repairs.cpp`. A cancelled site gives its cost
back, as an aborted build order's (the game's refund not traced). Tests:
`tests/engines/newworlds/unit/economy.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** each race's buildings and add-ons timed in
  recordings, four bees to a site, from each first piece (November 2026;
  [research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md)).

## Open questions

- The recordings' extra cycle a face, which the code read doesn't explain
  ([Construction](#construction)).
