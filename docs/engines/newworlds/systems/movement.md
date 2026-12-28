# Star Trek: New Worlds: movement and routing

> **Status:** done · **Code:** `src/engines/newworlds/game/world.cpp`, `src/engines/newworlds/game/ground.cpp` · **Checked against:** the exe's code, and recordings of play (F1's pass and detour, Klingon tanks; November 2026) · **Confidence:** from the code unless marked

## Overview

Ground units move on a grid of nodes over the map's tiles, planning a
two-level route (tile by tile, then node by node within two tiles), and
drive along it on a smooth curve, holding the nodes they pass so that two
units don't overlap. Flying units (the bees) fly their own legs
([bees.md](bees.md)). The starting vehicles park in groups by the hub.

## How it works

### Movement nodes

Units move on a grid of nodes 1024 units apart: 8 × 8 a tile, on up to
three walkable layers per tile. The data is in the map (.gmf), and the
exe's pathfinder reads it.

**Masks:** a tile record's flags bits 16–17 give its walkable layers k.
After its five 8 × 8 code layers come 8 bytes per walkable layer: rows from
the south, bit 7 − column set where the node is open, in map orientation.
- A cliff tile has two layers, its low and high ground. A bridge has three:
  the ground on either side and the deck.
- Facing nodes across tile edges agree on being open 94% of the time.
  The rest are walls along the edge.

**Link records (type 21)**, one per tile record:
- For each of three layers, six slots. Each slot is one of:
  - empty: `02 ff ff ff ff ff`;
  - an edge link: `00 edge segment u32cost`;
  - a link to another of the tile's layers: `01 layer u32cost`.
- Then for each edge (0 south, 1 east, 2 north, 3 west), two 5-byte
  segments of (layer, u32 cost), with layer 0x80 for one no layer reaches,
  or five ff for none.
- Segments are runs of open nodes along the edge, in order.
- The costs are 0x80, 0x100 or 0x200: the price of crossing there.

**Following a link (0x4fd4e0):** in memory a slot is 8 bytes, with the
cost at +4.
- A layer link changes the node's layer.
- An edge link moves into the neighbouring tile across that edge. The new
  layer is the facing edge's segment with the same number (no way if it's
  0x80), and the cost is added.
- On the release maps, the layer that rule picks is the one open at the
  facing node in 99.8% of crossings.

**Node test (0x4fa430):** a world point becomes a node, a 12-byte struct of
block x and y (u16 each), the tile in the block (u32), then layer, column
and row (u8 each). The node is open if its layer's row has its bit set and
no solid decor stands there (0x4fa2d0). Decor is solid when:
- its slot is 16–31, so groups 4–7;
- its bit 23 is set;
- its layer (bits 17–18; 3 for none) and position match.

The pathfinder (around 0x4fe870) works on these nodes, in a window of 16-bit
row masks. Points carry their layer (+0xc).

**Knocking decor down (0x4f55c0):** a cell's solid decor drops to
slot − 16, so the tree becomes its group's low piece and the node opens.
- Object placement (0x5c8800) calls it for classes 0x20001e, once the
  level has started. The flag is at +0xa5c and is set at 0x5862a5.
- So does the creation of the Taubat temple and of the colony hub of type
  150.

**Reluva's rules** (world.h), where the exe's code wasn't followed step by
step:
- **Within a tile:** a step stays on its layer, unless the tile's link
  record joins two layers.
- **Across an edge:** a step goes from the unit's segment to the facing
  segment with the same number, as 0x4fd4e0 does. The unit's segment is
  the edge's segment on its layer; where both are, the run of nodes it's in.
  Where the masks and segments disagree, it takes the layer open there.
- **Layers:** each unit keeps its layer as it moves, and its paths start
  on it.
- **Decor:** buildings placed in play knock down the solid decor of the
  block at their middle.
- **Costs:** the exe's planner sums link costs, so a tile crossing costs
  (link + facing segment): 256 on the flattest ground, up to 1024. Reluva
  keeps those proportions on its nodes:
  - a step costs 1, or 1.41 diagonally, so a tile's breadth costs 8;
  - an edge crossing adds (link + facing segment) / 32 − 8;
  - a layer link adds its cost / 32.
  Shortcuts that smooth a path are only taken where they cost no more than
  the path they replace.
- **Diagonals:** need both side nodes open.
- **Heights:** no height rule; the masks already close cliffs.

### Solid decor

Decor in slots 16–31 closes its node: the decor test (0x4fa2d0) finds an
object solid when its slot (word bits 12–16) is 16–31, its present bit
(23) is set and its node layer matches
([gmf.md](../formats/gmf.md#map-tiles-and-decor-words)). Decor never blocks
a line of fire.

### Routes

- **Ground units plan the game's two-level route (2026-11-21, traced: 0x4f6950,
  0x5f5410, 0x5f54c0, 0x5f5610, 0x5f5710, 0x5f5c20, 0x4fc910, 0x4fc600, 0x4fc510,
  0x4fcfd0, 0x4fd1b0, 0x4fd3c0, 0x4fd4a0, 0x4fc390, 0x4fbb30, 0x4fc310, 0x4fd050,
  0x4fce90, 0x4fe3c0, 0x4fe530, 0x4fe600, 0x4fecf0, 0x4ff1d0, 0x4fee10, 0x4fefe0,
  0x4fe870, 0x4fea20, 0x4fec50, 0x4fc100, 0x4fcb00, 0x4fe720, 0x4ff300, 0x4ff280):**
  a ground unit on a map's nodes no longer has Reluva's whole-map search for its move.
  Traced:
  - the planner (0x4f6950) makes a planner object per call by mode (its jump table
    0x4f6bf8: 1 0x4fc430, 2 the coarse 0x4fcfd0, 3 the fine 0x4fe3c0, 4 0x4fdeb0, 5
    the fine with the reservation hook 0x4ff300, 6 the coarse with shut crossings
    0x4fe1f0, 7 0x4fcfd0 again); with a hint it calls vt+0x10 with mask 0xffffff, else
    vt+0xc with the mask given (0xffffff for modes 2 and 4); the result's nodes become
    node middles (0x4f60a0). A point record: block x, y (16384 a block: 0x4f5ba0 is
    x / 16384 + W / 2), the tile in the block (0 (0,0), 1 (1,0), 2 (1,1), 3 (0,1)),
    layer, column, row; a key packs block | tile << 16 | layer << 20 | column << 24 |
    row << 27;
  - the search (0x4fc910): a start node from the start point (vt+0x18); a start whose
    key is the goal's is a path of the two; else nodes are taken from the head of an
    open list sorted by g + h, a new or bettered node put ahead of equal ones
    (0x4fc600); taken, done if (key & mask) == (goal key & mask) (the path built,
    vt+0x1c, the start first), else expanded (vt+0x14) only while the blocks touched
    (+0x3c) are under the budget (+0x3e), the open ones still taken after that;
  - the budget: +0x3e = (W x H) / 8 with W, H the map's size in blocks (the ctor's
    +0x1c / +0x1e from 0x4f6950's +0x28 / +0x2a); +0x3c counts the blocks whose node
    store a node was made in (0x4fd1b0), the fine planner's never;
  - the coarse planner (vtable 0x61cfac): nodes per (tile, layer) (0x4fd1b0's per-
    tile, per-layer store), the start's point its own node, an edge neighbour's (4,
    4), a layer link's the node it came from (0x4fd4a0); tiles refused off the map,
    with no layers, or under another side's intact building (0x4fc390 with 0x4fbb30:
    the block's building covers that tile, its slot not the mover's, not breached;
    no exception for the goal's); improving open nodes (0x4fc510), never the closed;
    its points (0x4fd050) each node's moved onto its layer (0x4fce90), then the goal
    unless the last node's key is it;
  - the spiral (0x4fce90): from the node, rings r = 0..7 round the corner point
    south-west of it, each starting at (+r, +r) and going 2r + 1 nodes south, west,
    north, east, the first open on the point's layer within its tile;
  - the fine planner (vtable 0x61d090): vt+0xc (0x4fe600) and vt+0x10 (0x4fe530,
    the hint) both snap start and goal (0x4fce90), build the window (0x4fecf0: 26
    rows of 32-bit masks: the start's tile on its layer at offset (9, 9), the goal's
    at (9 - dx, 9 + dy), its tile offset in nodes; 0x4ff1d0 fills a tile's 8 rows
    from its layer's node rows, or for a block with one's own or a breached building
    a fixed pattern by tile, 0x65e378), and move a start closed in its mask to the
    nearest open node straight along a row or column of its tile, 7 at most, the
    nodes on the way first (0x4fee10; at one distance east beats west beats north
    beats south); without a hint the goal likewise, the path then walking back into
    it (0x4fefe0, the steps after); with a hint the search's target (+0x10, the
    estimate's) is the hint and only then the goal. Its neighbours (0x4fea20): the
    eight, east to west, each south to north; a node in the start's mask takes the
    start tile's layer, else one in the goal's the goal's, else none; the single
    closed nodes (0x4fa2d0, the decor) and the hook (vt+0x20: 0x558a60 yes; mode 5's
    0x4ff280, the reservation boxes, 0x4fa0f0, each node, the start too in 0x4fe870,
    skipped when the start had to be moved) tested; g + 0x400 straight, 0x5a8
    diagonal, nothing more; a node reached is marked in the window (0x4fea07) and
    never reached again, nor bettered; the estimate the table 0x4fc100 (trunc of
    1024 x sqrt(dx^2 + dy^2), 24 rows of 32) read by 0x4fec50; the path (0x4fcb00)
    the start's lead-in, the search's nodes, the goal's lead-out (0x4fe720);
  - the follower: 0x5f5410 plans the coarse route (mode 2) and makes one empty leg
    per pair of points; 0x5f54c0 gives a node at a time, planning leg i when it's
    first needed (mode 3, from leg i - 1's last node, route point 0 for the first, to
    point i + 1, point i + 2 its hint, mask -1 for the last leg) and skipping a later
    leg's first node; a leg not found gives no node. Held up five spans (+0x74 from
    5, 0x5f5c20), 0x5f5610 backs up a leg if the held node was the last leg's last
    (+0x5c 0), plans that leg again in mode 5 from the front point (+0xb8) and takes
    its node 1 at once; failing that 0x5f5710: the route's own points freed; if the
    front's tile and layer is the leg end's, the move ends, else that pair is added
    to the move's shut list (+0xc8) and the route planned again in mode 6 from the
    front to the goal, its node 1 next (+0x5c = 1), the unit creeping this span.
  Reluva now does so (`World::routePath`, `coarseRoute`, `fineLeg`, `spiral`,
  `nextLeg`, the held-up branch of `splineBoundary`): a ground unit's path is its
  first leg's nodes, then the coarse route's points still ahead, each replaced by its
  leg's nodes as the leg before is used up; `Unit::pathStates` (each point's node and
  layer), `legLeft`, `legGoal` and `shutFor` are saved (state version 55). Reluva's
  three rules of 2f1524e (waiting up to 40 spans behind one driving on, the way round
  to the node two tiles ahead, no crossing shut within two tiles of the goal) are gone.
  Fliers, maps without nodes and the approach spot's reachability test keep the
  whole-map search (`plainPath`). Not followed or Reluva's own:
  - no route (out of reach, or the budget spent) routes to as near as the whole-map
    search gets, where the game's move does nothing; the budget is 8 blocks at least
    (made-up test maps of a few tiles); the coarse route lets the tile of the goal's
    own building in (approaches and captures end there);
  - the link records' slot order isn't kept (gmf.cpp), so a tile's neighbours are
    tried by edge and segment, then layers (ties may break otherwise); a tile with no
    link costs at all (test terrains) links by its segments' layers;
  - in the fine legs another side's intact building closes its footprint (the game's
    reads the plain node rows there, the coarse route keeping out of those tiles but
    at its ends), one's own or a breached one its footprint but the ring as before,
    not entered but from a node so closed; the goal's building is open on the last leg;
  - the goal is moved to an open node ring by ring as findPath's (not 0x4fefe0's walk
    back into it); the first leg's first node (where it stands) is still left out,
    and the move still ends on the point itself (both since as the game's: "Ground
    units set off from their node and end on one");
  - mode 5 doesn't test the start's node (the game's 0x4fe870 does): a unit braked
    onto a node beside another's (the brake tests nothing) would never find a way
    out; such a unit (`World::crowded`) also doesn't count, taking its next node or
    planning round others, the nodes held beside where it stands;
  - planned again five times over without taking a node the move ends (else a queue
    behind units gathered at a hunt's spot, or one behind a unit parked in a one-node
    way, goes round and round, a crossing more shut each time); and a move sent again
    to the goal of the last keeps the crossings that one found shut (an AI's hunt
    re-sends the same spot over and over);
  - the leg window holds two neighbouring tiles; a leg's goal further off fails.
  F1's first Klingon shot is now at 101.75 s (102.75 before; the original's
  100.0-100.7). The full play check (600 s): all 59 savestates the same at the end,
  no unit stuck (J4 (R)'s Metar dea, flagged before, gets through); C9 (F) lost where
  it ran, F8 (F), R9 (R), R12 (R) running where they were lost; more waiting in J7,
  J8 (K, R), fewer in J6. The check takes 3 min against about 5. At 900 s (K7, K8,
  R9, J3, J4, J6-J9, K2, C9, F14): J7's two builds never placed as before, and two of
  K7's Taubat tanks flagged on a long way round (crossings shut near a hunt's crowd),
  clear by 1000 s (none at 1000 or 1200 s). The page test's golden hashes are new
  (F1-end onward). Not checked against a recording of J4's Metar lanes.
- **F1's detour at 91 s, traced (2026-11-21):** the game's ground route is two-level:
  the coarse route over (tile, layer) (0x4f6950 mode 2) is nearly greedy (its
  heuristic 1024 a tile, 0x4fc310, against link costs of 0x80-0x200 and the facing
  segment's), so a dear tile edge hardly steers it; the fine legs (mode 3, within the
  two tiles) are an A* with a Euclidean heuristic in 1024ths of a node (the table
  0x4fc100, read by 0x4fec50), straight steps 0x400 and diagonals sqrt 2 times the
  sides' (0x4fdc30). Tank #22's tile route runs diagonally from tile (47, 101) by
  (48, 102) into (49, 103), the two last sharing only the corner node (391, 823) /
  (392, 824); the closed single nodes at (386-389, 819-822) leave as the shortest way
  to that corner the row 818 east then column 391 north, Reluva's path to within a
  node. So it isn't a departure of Reluva's costs: with the crossing costs dropped
  (an experiment, not kept) the first shot comes 0.6 s sooner, the jog the same.
  The remaining gap (the path's 81003 of pace against 73333 straight, about 2.5 s at
  the tank's pace) is the jogs round those nodes, which the game's B-spline (not
  drawn) would round off; left as it is.
- **The two-level route's own rules against the game's (2026-11-30, traced: 0x5f58e0,
  0x5f5410, 0x5f597a, 0x5f5953, 0x5c9950, 0x4fd1b0, 0x4fc390, 0x4fbb30, 0x4ff1d0,
  0x65e378, 0x4fe600, 0x4fe530, 0x4fce90, 0x4fefe0, 0x4fe720, 0x4fe870, 0x4ff280,
  0x4f9f00, 0x4fb5f0, 0x5f52c8):** the rules "Ground units plan the game's two-level
  route" added of Reluva's own, each against the exe:
  1. no coarse route: the game's move does nothing more. The follower's start (0x5f58e0)
     from rest plans the route (0x5f5410) and, given no node, gives up (returns false;
     for the local player's unit with the order sound pending, 0x5c9950 sounds the
     refusal), so the order's move fails where the unit stands; driving (vt+0x7c), its
     goal becomes the point its curve heads for (0x5f5953: +0x38 = +0xb8) and the
     route is planned again to it, so it runs on to that point and stops. Done:
     `routePath` returns no path standing, and driving a path to the point its curve
     heads for; Reluva's whole-map fallback (the nearest point the search reaches) is
     gone. (Callers: a player's or AI's order and an approach given no path don't move
     the unit; the approach's watchdog plans again after 5 still ticks; `noRoute_`
     answers the same ask at once.)
  2. the budget: (blocks wide x high) / 8, so 0 on a map of a few tiles, where nothing
     is expanded but a start already in the goal's tile and layer. Done as the game's;
     the bridge test now drives on a 16 x 16 tile map (budget 8).
  3. the goal's own building: the coarse planner refuses every tile another side's
     intact building covers (0x4fc390 with 0x4fbb30), the goal's too. Done. Its goal is
     now the goal's tile on the goal's layer (the mask 0xffffff), not any layer open at
     the goal's node.
  4. the fine legs' buildings (0x4ff1d0): another side's intact building leaves the
     plain node rows (its tiles are out of the coarse route but at its ends). Done.
     Traced besides: for a tile one's own or a breached building covers, the mask is a
     fixed pattern by the tile's place in its block (0x65e378: rows of 0xff / 0x80 /
     0x01), the block's outer ring open and the rest closed, whatever the ground. Taken
     as it is (with the lead-in it makes, below) it held up for good four Taubat APCs
     rolled out onto one spot in K1's hangar footprint and Metar deas in J4's blocks:
     standing on a node the pattern closes, the start's lead-in (0x4fee10) switches the
     reservation hook off (0x4ff280 returns true once +0x194 is set), the leg goes
     straight on through the unit beside, and the step's own test (0x4f9d50) refuses it
     again and again. Reluva keeps its own footprint-but-ring closure on the steps,
     not entered but from a node so closed, till the stacking (no room check for
     rolled-out vehicles, 0x601220, not done) and the Metar placements are settled.
     (Since: with the room checks K1's APCs no longer stack and the pattern holds no
     one up there; J4's Metar deas still are: kept, "Held nodes, room checks, capture
     docks and door sounds".)
  5. a closed goal: moved first onto the nearest open node of its tile's layer by the
     spiral (0x4fce90, which both fine planner entries and the coarse planner start
     with, the start too), then with no hint (the last leg) along its tile's row or
     column to the nearest node open in the leg's mask, 7 at most (0x4fefe0, the
     priority as the start's), the path walking back into it (the lead-out, after the
     search's nodes, 0x4fe720). Done (`fineLeg`; `routePath` no longer moves the goal
     ring by ring over the map: the spiral stays within the goal's tile).
  6. mode 5's start: the hook tests the start node too (0x4fe870 calls vt+0x20 on it),
     skipped only after a lead-in; there's no exception for a unit standing by
     another's node. Done; `World::crowded` is gone. (K2's unit braked onto a node by
     another's: no longer held up, at 600 or 900 s.)
  7. the move ending after five plans without a node: the game has none; a held-up
     unit plans its leg again, else shuts the crossing and plans the route again,
     till no route is left (then 0x5f585d: no node, the move ends). Removed.
  8. the shut crossings: the list (+0xc8) is the follower's, made empty in its
     constructor (0x5f52c8: vtable 0x626e10, count 0), one follower per move, so every
     new move starts with none. Kept Reluva's (a move sent again to the goal of the
     last keeps them): clearing them gave J3's Taubat artillery held up for good, an
     attack's approach planned again (187 times in J3) whenever its unit stood 5
     ticks (0x5fe010), which a unit creeping behind others does here, each time with
     no crossing shut; whether the game's still count runs while its follower creeps
     isn't settled.
  The boxes a reservation adds (0x4fb5f0) add to the object's others, none replaced.
  F1's first Klingon shot unchanged at 101.95 s. The full play check (600 s): all 59
  savestates the same at the end, no unit stuck; 2 min 34 s. At 900 s: J3, J4, J9, K1,
  K2, K7, K8, R9 no unit stuck. The F1 pass (passrun2): the meeting at y 759-765 at 12-16
  s; three of the south group stop for good mid-corridor (y 759.5, 761.5, 763.5) by
  26-28 s and two back out and go round at 26-28 s; two of the north group stop at the
  north mouth (766.5, 767.5) from about 40 s, the other two going round from 40 s (the
  recording: two mid-corridor and one at the south mouth stopping by 25-28 s, the south
  group backing out at 22-25 s). The page test's golden hashes are new (K2-mid onward).
- **The two routing rules kept as Reluva's, looked at again (2026-12-04, traced: 0x5fe010,
  0x5c9f80, 0x4ecf50, 0x5f7330, 0x5f58e0, 0x5f5ad8, 0x4ff280, 0x4fee10, 0x65e378):**
  - the attack order's watchdog (0x5fe010): with a target and no shot possible it asks
    the plan again (+0x1c cleared, the plan's +0x10 set) once its move task is over
    (0x5f7330: the plan's current task is the watchdog itself), else counts a still
    tick only while the object's way (+0x8c, 0x5c9f80 -> 0x4ecf50: its length over
    0.0001) is nothing, asking again past 5; so it does plan again while a move runs,
    but a unit creeping held up (0x5f5f80: the fourth point 0.49 of the way to the
    fifth, its curve still moving) isn't still. Reluva counted still ticks by the
    unit's place's change in a tick, which in floats at map positions (about 400000)
    reads 0 for a slow creep: now by `World::wayOf` (the curve's slope where it is, the
    brake's way, a flier's move), as the game's. With that, the shut crossings cleared
    per move (the follower's list, 0x5f52c8) left J3's Taubat tank held for good at
    900 s: carried by its brake (which tests nothing) onto a node beside another's
    two held nodes, its next node refused, so its curve stands (its first node offered
    again, +0x70, 0x5f5ad8), its approach plans again each 6 still ticks as the game's
    would, and with the list cleared each time it never gets round. Reluva keeps a move
    sent again to the goal of the last keeping its shut crossings.
  - the own building's mask (0x65e378) as it is: the room checks and the held brake
    nodes since cleared K1's rolled-out APCs, but J4's Metar patrols are held for good
    (two deas at 137:157 and 234:205 at 600 s, all three sides): a patrol waypoint lies
    in a pattern-closed patch (410,468 in the Metar security centre's footprint; 314,276
    in a Metar turret's tile), reached by the lead-out; two patrols meet head on there,
    each one's start closed, so its leg's lead-in turns the reservation hook off
    (0x4ff280 with +0x194 set), its held-up re-plan "succeeds" through the other and
    the step's test (0x4f9d50) refuses it again, never reaching 0x5f5710. The game's
    rules give the same unless its blocks' building records (+0x18, the tiles' bytes
    0x4fbb30 reads) cover less than Reluva's marks (leaving a quarter-size turret's tile
    out didn't clear it). Reluva keeps its footprint-but-ring closure.
  The full play check (600 s): all 59 savestates the same at the end; F3 (F) one stuck
  (transient, as before); 1 min 43 s. At 900 s: J3, J4, J9, K1, K2, K7, F3 no unit stuck.
  F1's first Klingon shot unchanged (101.95 s); the F1 pass as before. The page test's
  golden hashes are new (J1-end onward).

### Driving

- **Ground units step node to node in a set time (2026-11-21, "Klingon Tanks" and
  Original-Start: F1's assault fires 20.0-20.7 s after its message):** the ground
  mover runs one path node per 1/pace ticks however far apart (0x5fa2f0: a cubic
  B-spline span of four node points at the pace a tick, 0x5f9690; the points the
  planner's nodes, 0x5f5410 -> 0x5f54c0), so a diagonal step goes sqrt 2 faster than a
  straight one. Reluva's ground units now spend their pace on each segment's larger
  axis (`World::moveOne`), the first Klingon shot now at 104.6 s (111.7 s before; the
  rest Reluva's 1.1 s start and a detour). A step landing exactly on a corner of four
  nodes (a quarter-node pace on a diagonal) now enters the node its way goes into, not
  the one the floor picks (that had held J7's and J9's units against nodes beside
  their way). The path's B-spline rounding isn't drawn.
- **Ground units run the mover's B-spline (2026-11-21, traced: 0x5fa2f0, 0x5f9690,
  0x5f58e0, 0x5f5c20, 0x5f60a0, 0x5f99f0, 0x5f9040):** every ground move is a uniform
  cubic B-spline through the path's nodes, a span of it each 1/pace ticks. Traced:
  - the follower (0x5f58e0, from where the unit stands) sets all four of the mover's
    points (+0xd0 .. +0x100) to the unit's exact place, taking its node four times
    (0x5f5b88 .. 0x5f5c04, a failure let pass), and a fifth point, the one the curve
    heads for next (+0xb8), the leg's first node (taken if free; else the start again,
    the node offered once more, +0x70). The first span's points follow at once
    (0x5f6365 -> 0x5f60a0 -> 0x5f5c20), so a move starts from rest;
  - at each span's end (0x5f5c20) the next node (0x5f54c0) is taken if no other unit
    holds one within one of it (0x4f9d50); then the window moves on: the first point
    let go, the rest one back, the fifth the new fourth, the new node the fifth. So the
    unit holds its curve's five points' nodes (the "two behind, the two it's between,
    one ahead"). Held up, the fourth becomes a point 0.49 of the way from it to the
    fifth (0x5f5f80: 0.51 / 0.49), so it slows towards the fifth: five spans so
    (+0x71 / +0x74), then a re-plan from the fifth round the others (0x5f5610), then
    the shut crossing (0x5f5710);
  - span j starts 1/pace after span j-1 (0x5f60f0: +0x68 + (+0x60 - 1) / pace), and the
    mover's step (0x5fa2f0) evaluates s = (tick - start) x pace, done once s >= 1 -
    pace, so the curve runs at the pace without a break, a span 1/pace ticks however far
    apart its nodes (a disruptor tank's 0.16666: 6 or 7 ticks, 6.0002 on average);
  - the end: with no node left (0x5f5c4c), the last is repeated as the fifth three
    times (+0x64), the curve ending on it at rest with the span [n, L, L, L]; at the
    next span's end the unit is set on it (0x5f61f6, the third point) and its points
    let go; standing, it takes the node it's on (0x5f99f0 -> 0x4f9d50);
  - its facing is its velocity's (0x5f9de0 from +0x8c, the curve's slope, 0x5f9690's
    second output); a new route while driving starts from the fifth point, the curve's
    four kept (0x5f58e0: vt+0x7c, 0x5f9d80).
  Reluva now does so (`World::splineStep`, `splineBoundary`): ground paths are the
  search's nodes (`findPath`'s `nodes`, no longer the straight legs between smoothed
  corners), the curve's points and held nodes are saved (`Unit::ctrl`, `ctrlNodes`,
  `spanTicks`, `spans`, `tail`; state version 53), a ticks-held-up count became spans
  held up (`Unit::waited`), and a unit already driving plans from the point its curve
  heads for (`findPath(const Unit&)`, `World::takePath`). Fliers keep their straight
  legs. Its facing follows the curve's slope (it still snaps to its first way the
  tick it sets off, as before; 0x5f9de0's +0x140 term, which may ease it, not read;
  since: eased, "Ground units set off from their node and end on one").
  Not settled or departing:
  - whether the first leg's node list begins with the node the unit stands on (a
    later leg's first node is skipped as the leg before's end, 0x5f54c0): if so, a
    unit on its node's middle (where the game's moves end, 0x4f60a0 giving node
    middles) would stand a span still first, and an attack order's watchdog (5 still
    ticks, 0x5fe010) would plan it again and again before it set off; Reluva leaves it
    out. Reluva's moves still end on the point itself, not the goal node's middle
    (both since settled: "Ground units set off from their node and end on one");
  - a move dropped mid-way (stopped to fire, an approach over) stops the unit where it
    is; the game's stop (0x5f99f0) brakes over max(20, |v| / 5) ticks on the quintic
    or, at a span's end, runs out [P1, P2, P3, P3] and [P2, P3, P3, P3] (since done:
    "Ground units brake when their move is dropped");
  - the held nodes are tested on the unit's present layer;
  - the five held nodes reach further ahead than Reluva's three entered ones did, and
    three Reluva rules keep units from jamming (without them the play check held up 6
    units at 600 s in K7 and K8 and one in R9): one held up by a unit driving on, not
    held up by it in turn, waits on (to 40 spans) rather than going round it (two met
    head on in K8's one-node gap both went round, met again at the other gap, over and
    over); the way round is planned to the path's node two tiles on, the path kept
    from there (the game re-plans only the leg it's on, to the next route point,
    0x5f5610; to the goal, one going for a unit beside its goal never found one and
    was sent far round); and no crossing is shut within two tiles of the goal (the
    game ends the move if already in its leg's end tile), the move ending there.
    (Those three rules are gone since: "Ground units plan the game's two-level
    route".)
  F1's first Klingon shot is now at 102.85 s (102.6 before; the original's 100.0-100.7):
  a move now starts from rest, its first node reached about two spans on. The full
  play check (600 s): all 59 savestates the same at the end, no unit stuck (none at
  900 s in K7, K8, R9, J4, J9 either); F8 (F) and R9 (R) running at 600 s where they had
  been lost, J6 (R) lost where it had run; fewer waiting in F2, J7 (R), J8 (F, R), more
  in J6, J7 (K), J8 (K). The page test's golden hashes are new (F1-end onward).
- **Ground units brake when their move is dropped (2026-11-21, traced: 0x5f99f0,
  0x5f9040, 0x5f9790, 0x5f94c0, 0x5fa170, 0x5f6da0, 0x5f4db0, 0x5f7460, 0x5f58e0):** a
  ground unit whose move is dropped mid-way (stopped to fire: an AI's unit, or one told
  to attack once reach, arc and line pass; an approach given up; a script's or order's
  stop) no longer stands still the tick it's dropped. Traced:
  - the plans that stand a unit (the attack order's stand, 0x5fe62c and 0x5fee80; the
    order's at 0x5ff2da; a capture's, 0x5e5f81; a transport left idle, 0x5cac69)
    make a stop task (vtable 0x624b10, its tick 0x5f6da0), put beside the fire task in a
    parallel group (0x5f4db0 -> 0x5f7460 runs every task of its list each tick, a done
    one dropped): so it fires as it can while it brakes, firing never waiting for the
    brake (as 'Klingon Tanks.mp4' at 100.6-102 s: the lead tank fires still rolling, then
    drifts on). Only one plan uses the instant halt (vtable 0x6256c8, 0x5f9310: way
    and its change nothing at once), for a few object types (0x5c9dc6 -> 0x5c9f0c);
  - the stop task's first tick asks the mover to stop (vt+0x70, 0x5f99f0; +0x138), then
    steps it (0x5f9040) every tick till done. The stop: at rest (|v| within 0.0001,
    0x4ed7b0), nothing more (at a span's end, its points' nodes let go and the one it's
    on taken; Reluva's `splineStop` either way); at a span's end (+0x120: the mover's last step had
    s >= 1 - pace, the follower's next span not yet begun, 0x5f60a0 waiting for its start
    tick) its curve runs out from this tick: [P1, P2, P3, P3], the first point's node let
    go, P3's taken again, a span (s = ticks x pace, over at 1 - pace), then [P2, P3, P3,
    P3] from the next tick, the same, then it's set on P3 at rest, its points' nodes but
    P3's let go (0x5f91e1); else the mover's timed move (vt+0x68, 0x5f9790; mode +0x68 =
    1) from its place, way (+0x8c, a tick's) and the way's change (+0x98) to its place +
    20 x its way, way and change nothing there, in max(20, |v| x 0.2) ticks (0x6273b0,
    cut to a whole), a quintic (0x5f94c0 / 0x5f95a0), stepped a tick each (0x5fa170), done
    on its last tick, there. Its curve's five nodes are kept all through (no reservation
    call on that branch, nor at its end; the follower's destructor, 0x5f5370, lets none
    go);
  - its facing follows its way each tick (0x5f9de0, before the timed step, after a
    span's), as it drives;
  - a new move while it brakes: the new follower (0x5f58e0) keeps the curve only at a
    span's end (+0x120, vt+0x7c); braking it isn't, so its four points go where it
    stands and it sets off afresh (the old plan's stop task dropped).
  Reluva now does so (`World::splineBrake`, `brakeStep`; `Unit::brake`, `brakeTicks`,
  `brakeTick`, `brakeFrom`, saved; state version 54). A disruptor tank at its 170.7 a
  tick brakes over 34 ticks, 3413 on (its speed bulging to about 186 at first, its
  curve's bend carried into the quintic, then easing to rest); a fast scout's (61 ticks)
  turns back a little at the end. Settling (0x5f6880, `Unit::settle`) is a player's move
  arriving, its curve already at rest; the brake is a move dropped, so the two never run
  together. Not settled or departing:
  - the timed brake holds its five nodes to its end as the game's, but Reluva then lets
    them go but the one it's on (the game keeps them, nothing letting them go, and a new
    follower takes its own without letting any go: whether 0x4f9d50 replaces an object's
    reservation or adds one isn't traced) (since: kept to its next move, "Held nodes,
    room checks, capture docks and door sounds");
  - the game's facing turns at a limited rate (+0x140); Reluva's follows the way at once
    and keeps its facing while the brake's way turns back (a scout's last ticks), not to
    spin it round (since: eased as the game's, +0x24, the brake's way turning it too:
    "Ground units set off from their node and end on one");
  - the brake goes straight on along its way, through nothing it checks (as the game's:
    no reservation or ground test on that branch).
  F1's first Klingon shot is now at 102.75 s (102.85 before; the original's 100.0-100.7),
  the lead tank still rolling, its second 1.96 s later 2772 on. The full play check (600
  s): all 59 savestates the same at the end; one unit stuck, J4 (R)'s metar-dea, two
  Metar patrols meeting it head on in the corridors at 336-350, 512-527 in turn from
  560 s, each time going round the other way, till it gets through at 605 s (no unit
  braking among them: the run's timing moved); C9 (F), J6 (R), K12 (K) running at 600 s
  where they had been lost, F8 (F), J3 (F), J4 (F), R9 (R) lost where they had run. The
  page test's golden hashes are new (F1-end onward).
- **Ground units set off from their node and end on one (2026-11-29, traced: 0x5f58e0,
  0x5f5410, 0x5f54c0, 0x4ed7f0, 0x4f6950, 0x4f60a0, 0x4fcb00, 0x4fe720, 0x4fe600,
  0x4fefe0, 0x5f9de0, 0x514eb0, 0x4edb90, 0x4ecf50, 0x5fe010):** where a ground move
  starts and ends, and how the unit turns to set off. Traced:
  - the planner's points are nodes: 0x4f6950 makes point records of its start and goal
    (0x4f5ba0) and gives each output node's middle (0x4f60a0), the coarse route's goal
    too, so the last leg ends on the goal node's middle, never the point asked for; the
    end span [n, L, L, L] and the set-on-third-point (0x5f61f6) put the unit exactly
    there. (0x5f8420's within-10 snap is the timed move's, not the curve's.) A closed
    goal: the fine planner moves it straight along its tile's row or column to the
    nearest open node, 7 at most (east beats west beats north beats south), and the
    path then walks back into it (0x4fefe0's lead-out, after the search's nodes,
    0x4fe720);
  - a fine leg's nodes are the start's lead-in (from the start node itself, 0x4fee10),
    the search's from its start (0x4fcb00, the start first), the lead-out; the first
    leg's first node is given (0x5f54c0 skips only a later leg's, +0x5c). The
    follower's start from rest (0x5f58e0, vt+0x7c false) compares that node, at its
    middle and the unit's height, with the unit's exact place (0x4ed7f0, within 0.0001
    on x, y and z): equal, nothing more, and the node after is the one it heads for
    (+0xb8, the second 0x5f54c0 call); else +0x70 is set, the call gives the same node
    again, and it heads for its own node's middle first, the next node coming at that
    span's end. So a unit on its node's middle (where every move ends) sets off at once
    with [S, S, S, n1]; one off it (braked to a stop, a mission's start spot) eases onto
    its own node's middle, [S, S, S, n0]: neither stands a span still, so the attack
    watchdog's still count (0x5fe010: +0x1c counted while the object's way, +0x8c, is
    0.0001 or less, 0x5c9f80 -> 0x4ecf50) isn't fed. Driving (vt+0x7c), the first
    node is the point its curve heads for, kept, and skipped whatever it is;
  - the facing (0x5f9de0, ground case): only while its way and that way level are
    over 0.0001; the level facing (from the object's matrix) turned towards the level
    way by 0x514eb0 at 128 and 1 with the mover's spin +0x24: the angle between them
    (0x4edb90, a whole number of 65536ths) within 64 sets it on the way, the spin their
    cross; else the spin is aimed at sqrt(256 x the angle) about their cross, changed
    by at most 128 a tick, and the facing turned by the spin cut to a whole, less 64
    once 64 or more, unclamped. +0x140 is the pitch's rate (the angle from up clamped
    to 45-135 degrees, eased as MapViewer has it), not the turn's.
  Reluva now does so: `routePath` keeps the first leg's first node unless the unit
  stands on its middle (or is driving) and no longer ends on the point itself (nor
  do `nextLeg` and the held-up re-plans); `World::faceWay` eases the facing (`Unit::spin`,
  saved; state version 56) on the curve and on both brakes (the timed brake's way
  turning back now turns the unit as the game's). A tank setting off a quarter turn
  from its way takes some 16-20 ticks to face it, rolling meanwhile. Not followed:
  - the goal's walk back into a closed node (0x4fefe0): Reluva still moved a closed
    goal to an open node ring by ring and ended on that one's middle (since done: "The
    two-level route's own rules against the game's");
  - the height in the start's comparison (Reluva's units carry none): x and y only;
  - fliers' and the transports' noses ease the same way (0x5f9de0's other case, 0x514eb0
    on the full way); Reluva's fliers still turn at once on the world's side (since
    eased: "Small movement details and F1's first shot").
  F1's first Klingon shot is now at 101.95 s (101.75 before, the original's 100.0-100.7;
  102.05 with the facing snapped: the start and end change put it 0.3 s later, the
  eased turn 0.1 s back). The full play check (600 s): all 59 savestates the same at
  the end, no unit stuck; J3 (F), J4 (F) running where they were lost, R12 (R) lost
  where it ran; about one fewer waiting in J7, J8; 2 min 44 s (3 min 13 s before). On
  the way: an approach to a spot on a layer it can't reach (J9 (F)'s Federation tanks
  under the plateau, stopped off their node) was planned again every tick, each time
  through the whole-map fallback (`moveDone` with an empty path), J9 (F) taking 135 s
  in place of 7; a route not found is now remembered with everything it was found
  from (start, goal, layer, side, shut crossings, the ground's generation and the
  buildings) and the same ask answered empty at once (`World::noRoute_`, not saved,
  dropped with the path caches), the results unchanged. The F1 pass (harness passrun2): the
  same meeting at y 759-764 at 12-16 s and held-up re-plans from 14-15 s on, none through;
  two of the south group back out and go round at 26-28 s (three at 24-26 s before,
  the recording's group at 22-25 s), three stop mid-corridor at y 760, 762 and 764
  (two before; the recording's two mid-corridor and one at the south mouth), the north
  units backing out from about 40 s. The page test's golden hashes are new (F1-end
  onward).
- **Small movement details and F1's first shot (2026-12-04, traced: 0x5f9de0, 0x5fa0f6,
  0x514eb0, 0x5f6ef0, 0x5f6f70, 0x5f6d60, 0x5fa400, 0x5fa4d0, 0x5e8970, 0x601ff0, 0x602360,
  0x5f6310, 0x5f60a0, 0x5f61c5, 0x5f7350, 0x5f73b0, 0x5f7200, 0x5f9930, 0x5fa2f0, 0x5f9040,
  0x5f99f0, 0x5f52c8, 0x5f5321, 0x4fa6d0, 0x5f58e0, 0x5f5c20, 0x5f5f80, 0x4f9d00, 0x4f9e60,
  0x4fb730, 0x4fab80, 0x4fb5f0, 0x5fe010, 0x5ff500, 0x600150, 0x5c2e10, 0x5c2c40, 0x5c3320,
  0x5c3100, 0x5c2fc0, 0x4ed910, 0x5c20a7 .. 0x5c214a):**
  - **Fliers' and transports' noses.** The facing (0x5f9de0) has two cases by the
    mover's ground byte (+0x10): a ground unit's on its level way (as before), and the
    others' (0x5fa0f6) the same eased turn (0x514eb0 at 128 and 1, the spin +0x24) on its
    whole way. Which moves call it: the leg task (0x5f65e0, tick 0x5f6ef0) and the span
    task call it after each step; the climb task (0x5f6b50, tick 0x5f6f70) doesn't, it
    turns the object by a timed turn instead (0x5fa4d0 sets it, 0x5fa400 steps it before
    the move: a slerp at 3u^2 - 2u^3, u the ticks it had run before this one over its
    ticks, so 0 the first tick and (n - 1)/n the last, then dropped where it is).
    Reluva now: a flier's (and a node-less mover's) heading eases after each tick's step
    towards the way it went (`World::moveOne`, `faceWay`, now public; their level way, as
    they keep their height); a transport's take-off turn to its stop is that smoothstep
    (`MissionSim::runTransports`, case 3; it had a quintic of the ticks run), its cruise
    and a vertical dock's 2500-short leg (0x6026ed, the leg task) ease towards their way
    after each step. Not followed: the climb task's other turns, to the dock's poses
    (ARRIVAL, CAPTURE, LOCK frames, 0x5bd400 / 0x5bd5b0 / 0x5bd640, 0x601ff0 and
    0x602749 / 0x602c16): the model descriptions' point frames aren't read; the legs down keep the
    facing they have.
  - **A move's first tick stands.** The follower's first tick (0x5f6310) sets the move's
    start to the tick (+0x68, 0x5f6362), starts the follower (0x5f58e0) and the first span
    (0x5f60a0 -> 0x5f5c20; its start +0x68 + (+0x60 - 1) / pace, the tick itself), and,
    for the first span only (+0x60 == 1, 0x5f61c5), runs the span's plan at once
    (0x5f73b0 -> 0x5f7200 -> 0x5f9930 sets +0xcc, then 0x5fa2f0): s = (tick - start) x
    pace = 0, so the unit stands where it is that tick, its way nothing. The run-out's
    first span likewise (start the next tick, 0x5f91a0, and s = 0 there), as Reluva had
    it. Reluva's set-off had stepped s = pace at once, the whole curve a tick ahead: now
    `splineStep` starts its tick count at -1.
  - **A dropped move ends at its span's end.** A new plan for a unit (0x5caf60) or the
    attack order's watchdog (0x5fe0da) sets the running plan's stop flag (+0x10). The plan
    (0x5f7350, the parallel group 0x5f7460 alike) passes it down to a task's sub-plan and
    runs the task only once that sub-plan is done; the span task (0x5f7200) with the flag
    ends only once its step's s >= 1 - pace, and the follower (0x5f6310 -> 0x5f60a0 with
    the flag) then ends without a next span, leaving +0x120 set. So the stopping plan's
    stop task (0x5f6da0 -> 0x5f99f0) finds the mover at a span's end and runs its curve
    out ([P1, P2, P3, P3], [P2, P3, P3, P3]); the timed brake (0x5f9b87, 20 ticks of its
    way on) is for a stop asked with no span just ended, which a follower's move never
    meets. A new move given meanwhile replaces the pending stop plan (the last given
    only) and starts at that span's end with the curve kept (0x5f58e0, vt+0x7c). Reluva
    had braked a unit dropped mid-span over the timed brake at once (a disruptor tank 34
    ticks, 3413 on): now it drives the span it's on to its end (`Unit::brake` 3), then
    runs out from the next tick (`World::splineBrake`); sent on meanwhile, it keeps its
    curve, the point it heads for kept (`Unit::aheadX`, `World::aheadOf`) and planned from
    (`findPath`, `routePath`, `takePath`). The timed brake's code is kept, unused. A new
    move while it runs out still sets off afresh where it is, its nodes let go (Reluva's;
    the game's stop task runs on to its end first).
  - **Held nodes go only by releases at their nodes.** Traced: a take (0x4f9d50 ->
    0x4f9f00) tests the box round the node (others' boxes, its own passed) and appends a
    box to the block's list (0x4fb5f0); a release (0x4f9d00 -> 0x4f9e60 -> 0x4fb730)
    takes out the first box in that list on the node's middle and layer (0x4fab80: x, y,
    z and the layer byte), whoever's; the object's destruction lets all its own go
    (0x5c9510 -> 0x4fa680). Who releases: the follower's window shift, at its first
    point's node every time, whether or not it took that node (0x5f5f1f); a move's end
    (0x5f61f6, after one more shift), at its new first, second and fifth points (three at
    the last node, which the three repeats took: one left, the one it stands on); the
    run-out, its first point at each span's end (0x5f9112) and at its end its second,
    third and fifth points (0x5f923f .. 0x5f9285); the stop at rest at a span's end, all
    five points, then a take where it stands (0x5f9c46 .. 0x5f9d65; at rest elsewhere,
    nothing); put-there, its own node (0x5f8d2f). The takes: the follower's start takes
    the point it heads for (or where it stands, offered again), then its second to fourth
    points where it stands (0x5f5ad8, 0x5f5b88 .. 0x5f5c04: three there, against four
    releases as the window leaves); a follower made for a unit holding no box at all
    takes where it stands first (its constructor, 0x5f5321 -> 0x4fa6d0 counting them, then
    the mover's vt+0x94). So the counts balance: a move ends holding one box where it
    stands, and nothing lets a stopped unit's nodes go at its next set-off but those
    releases. Reluva now so (`World::releaseAt`, `Unit::holdSeq` for the lists' order,
    `World::holdClock_`; `ctrlNodes` now each point's node, taken or not; `curveOver`):
    no let-go at a set-off, the releases as above. The ghost boxes this could leave (a
    timed brake's five) don't arise, its moves stopping at a span's end. Two units' boxes
    share a node only where a brake carried one onto another's (it tests nothing) or
    across a block's diagonal; the release then takes the older. Kept Reluva's: put-there
    and a transport leaving the ground still let all its nodes go; a run-out cut short.
  - **The turret's and gun's turn (0x5c2fc0).** Angles in 65536ths, 0 straight ahead,
    allowed within [0, lo] and [hi, 65536): the target clamped into that, the shorter way
    unless it crosses the dead part; within its speed of the target it's set there, speed
    0, on target if that's the target unclamped; else speed = min(trunc(sqrt(2 x rate x
    angle left)) (0x4ed910), speed + rate), turned by that. Rates every weapon's: 128 the
    turret (+0xf8), 64 the gun (+0x106) (0x5c2115, 0x5c213a); the target from the
    turret's and gun's frames (0x5c2890, as the arc test), led by the target's way (not
    followed). Reluva's had braked to stop exactly and snapped only within 128 at a spin
    under 128, so it swung past and back (F1's #22 took 1.35 s to settle once the hull
    stopped turning): now the game's (`turnStep`; `World::turnTurret`, `turnGun`, the
    wants from `gunAngles` for a one-turret type; `turretSpin` / `gunSpin` in 65536ths).
  - **Aimed before in reach.** The fire tasks (0x5c2e10 the engage task's per weapon,
    0x5c2c40 an assigned target's) aim (vt+0x4c, 0x5c3320) first and test reach (vt+0x18)
    only before the shot; the hunt's and the attack order's approach plans run the engage
    task (0x600150) beside the follower (0x5ff8f4, 0x5fe6f7), which gives each weapon the
    nearest of its scan (the square its range plus the object's radius each way), in
    reach or not (0x5c2b80). So a unit comes into reach with its turret already on the
    target. Reluva had turned the turret only once in reach: now a unit approaching a
    target in that square aims at it meanwhile (`World::combatTick`, `aimAt`).
  - **F1's first Klingon shot** (#22, f1atk / f1trace): 101.95 s before; 101.50 with the
    first standing tick and the stop at a span's end (it stands at (432640, 879104) at
    100.90 s, in reach from 100.15 s); 100.80 s with the turret's turn and the aim from
    98.75 s (the hub in the scan's square), against the original's 100.0-100.7. Traced
    from the message: the group's release at 80.00 s, the hunt's first plan and set-off
    at 80.05 s (path at tick 1601), standing its first tick, easing onto its node's middle
    (251 west) then the route's diagonal at one node per 6 ticks, the turret turning from
    98.75 s, in reach at 100.15 s and stood (its span finished, then run out); the last
    0.65 s is the hull's turn as the route's last legs bend east (its heading 0.65 to 0
    over 100.0-100.75 s), which the turret can't follow at 128 a tick until it slows; the
    shot the tick it's on target (the muzzle line's count and the cooldown clear). Not
    determined: the 0.1-0.8 s left (the original's route end and approach spot aren't
    measurable from the recordings; the aim's lead; the engage task's pick among several
    in the square).
  - Tests: the braking test now checks the span finished, the run-out ending on P3
    holding one node, a set-off's standing tick and a resumed curve; the combat test
    holds the Federation tank's fire (it answers its attacker, and with the turret's turn
    it now wins the race); the cloak test waits for the aim before timing the fade. State
    version 61. The full play check (600 s): all 59 savestates the same at the end;
    stuck: F3 (F)'s cloaked tank as before, plus F1 (F)'s Taubat tank (a patrol in a crowd
    sent the long way round, 570-650 s, back by 660 s) and J4 (F)'s Metar nak (a patrol's
    detour, flagged at 600 s only, clear by 620 s); R12 (R) running where it was lost;
    fewer waiting in J4 (F), J6 (R), J8 (K, R), J9, three more in J7 (K); 1 min 46 s. At 900 s: J3,
    J4, J9, K1, K2, K7, F1 no unit stuck but J4 (K)'s two Metar patrols (clear at 1000 and
    1200 s). The F1 pass (passrun2) as before, a tick later. The page test's golden
    hashes are new (F1-end onward).

### Holding nodes

- **The blocking check, traced again against a recording (2026-11-29, F1 pass at cells
  x 383-384, y 752-767):** taking a node (0x5f5c20 -> 0x4f9d50 -> 0x4f9f00) and the
  planner's hook (0x4ff280 -> 0x4fa0f0) both test a box 512 either side of the node's
  middle against the block's reservation list (0x4fba00), inclusive on x, y and z, the
  unit's own entries skipped and nothing else (no side, ally or direction exception),
  the next block on x then on y read where the widened box crosses an edge, never the
  diagonal one. So two units can't use neighbouring node lanes at once: a 2-wide pass
  is one column at a time, as Reluva's holderNear / reservedNear already have it. The
  recording's other differences (Reluva shuffling between lanes about 15 s against the
  original's about 4; all five going round where some originals seem to carry on, one
  standing at the north mouth) need positions from a camera fit or a top-down take.
- **Held nodes, room checks, capture docks and door sounds (2026-11-30, traced: 0x5f99f0,
  0x5f9040, 0x5f9de0, 0x4f9d00, 0x4f9e60, 0x4fb730, 0x4fab80, 0x4fba00, 0x4fa680, 0x5c9510,
  0x5f58e0, 0x5f61f6, 0x601190, 0x601220, 0x602b0e, 0x602b81, 0x5d1720, 0x5cf390,
  0x5c8ae0, 0x5d19d0, 0x5e8970, 0x5e8b4c, 0x5fe440, 0x5fe4c9, 0x5fe9eb, 0x5bd010,
  0x5feabd, 0x5feb24, 0x5d86f0, 0x5d87b7, 0x5d89b0, 0x5d8a10, 0x64f458):**
  - The timed brake's nodes. Nothing on the stop's timed branch (0x5f99f0 -> 0x5f9790)
    or at its end lets the curve's five boxes go, nor the follower's destructor; a new
    follower (0x5f58e0, from rest) only adds its own (0x5f5b88 ..). A box goes only (a)
    with its object (the destructor 0x5c9510 -> 0x4fa680: every box it owns, block by
    block), or (b) by a release at its node (0x4f9d00 -> 0x4f9e60 -> 0x4fb730: the first
    box in the block's list on that node's middle and layer, 0x4fab80, whoever owns it;
    the test 0x4fba00 passes an object's own boxes). So the braked unit's five stand
    till it dies or something lets go at those nodes (its own next curve where it
    passes them, or a unit setting off from one: its start's releases are one more than
    its boxes there). Reluva now keeps the five held when the timed brake ends (and
    none taken where it stops); they go as it next sets off (`splineStep` lets go its
    holds, Reluva's stand-in for the releases by node) or dies. Not followed: their
    staying past its next move (since followed, and a dropped move found to end at a
    span's end: "Small movement details and F1's first shot").
  - Facing while braking: the stop step (mover vt+0x4c, 0x5f9040) calls the facing
    (vt+0x5c, 0x5f9de0, no mode test) before the timed step (vt+0x60, 0x5fa170) and after
    a run-out span (vt+0x64): the eased turn (0x514eb0) as driving. `World::faceWay` on
    both brakes is the game's; nothing changed.
  - The room task (0x601190 / 0x601220): a box round a point, (size, size, half the
    mover's radius) each way (0x500db0, then point minus and plus: 0x50fa50, 0x4ed0e0),
    size 1024 at the docks (0x602b81: 2048 across, not 1024 as noted before) and 1.5
    times the transport's radius for its take-off (0x5e8b2e). Looked in at once, then
    with its count set to 16, every 17th tick (0x601234); clear, the task ends; a mover
    of class 0x1000 is never given one (0x602b0e) and passes (0x601273). What it counts
    (0x5d1720 -> 0x5cf390, each object's vt+0x1c 0x5c8ae0: its origin within the box
    widened by its radius on x, y and z; then 0x5d19d0): objects of classes 0x4540f40
    (armed vehicles, the three bees 0x200 / 0x400 / 0x800, armed APCs, science
    vehicles, scouts ...), alive, not the mover: never a building (the dock's own
    among them), a transport (0x80) or a crew party. Reluva now (`MissionSim::roomTaken`):
    - bees at docks (`Economy::dockBee`, `waitsForRoom`; `Bee::roomAt`, `roomPoint`,
      `roomLook`): in, at ARRIVAL by CAPTURE; out, at LOCK by RELEASE before the door's
      leg, then at RELEASE by DEPARTURE; waiting where it is, its way and dock timer
      held, the dock kept taken meanwhile; the player's colony's and the AI colonies';
    - a yard's roll-out (`VehicleJob::roomPassed`, `roomLook`) and a native factory's
      (`AiSides::FactoryJob`, its door's pulse held with it): by RELEASE before the
      door's leg, by DEPARTURE after it;
    - transports: at a vertical dock's points as before but in the box 1024 each way
      (it had looked 512 each way), and before rising round the spot by its stop where
      its cruise ends (twice the stop's radius short of its middle, at the stop's
      height), 1.5 times its radius each way, not round where it stands; looked every
      17th tick (16 before); the classes and heights as the game's (it had counted every
      ground unit on x and y).
    Mostly nothing is in the way: in F1 a passing Klingon tank holds one up 17 ticks.
    On the way: an AI colony's vehicle handed to a group still gathering had stood
    where it rolled out, in its yard's way out (J6's yards each held up the rest of the
    game by the first one out); a delivered one now joins as an idle one does
    (`AiSides::deliver`: put on the first waypoint in modes 3, 5 and 6, else the move
    given again to every member, 0x5f1d50 -> 0x5e6200).
  - The fine legs' own-building pattern (0x65e378) tried again with the room checks in:
    K1's rolled-out Taubat APCs no longer stack and no one is held up there (600 s); J4
    still holds up Metar deas for good (1 to 3 a side, as before). Reluva's own closure
    kept.
  - Capture teams (0x5fe440): its state 2 (0x5fe9eb) marks the target and waits, asked
    each tick, while any of the building's ten dock slots is held (0x5bd010: either
    list's), then makes the team (state 3, 336 ticks, 0x5feaaa); a new order is put
    off (0x5fe4c9 ends the plan at once only in states 0 and 1): in state 3 it's
    acted on once the count is out (0x5feb24), the team taken in and let out the same
    tick. Reluva now waits at the dock (`CaptureOrder` state 4, `FieldWork::setDockBusy`,
    `AiSides::dockBusy`: an AI colony's dock turn, a native factory's roll-out, a team's
    or party's pulse) and puts a cancel off (`cancelled`) till the team is in, then lets
    it out. Not followed: the APC's own new order isn't held back meanwhile (it drives
    off at once; its team's timer doesn't need it). (Since done: "Cargo asks, pod
    hand-overs and held APC orders".)
  - Door sounds: the door component (constructor 0x5d86f0, its ninth argument) makes a
    3-D sound of the handle its building's maker passes (0x5d87b7, volume 127, its +4
    0.4), by race in the makers: fedactor's fvdopn (0x0b000112, handle 0x857628),
    kliactor's khdopn (0x0c0000da), romactor's rvdopn (0x0d0000c5), forbuild's mporopn
    (0x12000064) for the natives' (the table 0x64f458). One sample: played on the first
    open step (0x5d89bd, not again till a shut step finds the door shut) and on the
    first shut step after any other (0x5d8a43). Reluva now plays it from the building
    as its door is shown stepping (`Mission::doorSound`, the player's and the
    others' buildings in view), through `playAt` at full gain. (Since followed: the
    emitter's 0.4 and the transports' own doors, "Door sounds' range and the
    transports' doors" below.)
  State version 57. The full play check (600 s): all 59 savestates the same at the end;
  one unit flagged, F3 (F)'s Romulan cloaked tank handed to its gathering patrol and
  driving a long way round to the patrol's first waypoint (not nearer for the check's
  while at 600 and 650 s, on its way, clear by 700 s and at 900 s); F8 (F), R2 (R)
  running where they had been lost, J3 (F) lost where it had run; more waiting in J8
  (K, R), fewer in J7; 2 min 32 s. At 900 s: K1, J3, J4 no unit stuck. The page test's
  golden hashes are new (F1-end onward).

### Parking

- **The starting vehicles' parking** (the colony's Field Marshal, colonies[slot]+4 → +0xc0, vtable 0x626714). Every vehicle made at the level's start (mode 1) is offered to its slot's colony at once, from its constructor (0x588495 and the 56 like it); so are yard-built and imported ones (0x5f08d7, 0x5f0ed0). The offer handler (0x5e5040) gives it first to a request waiting for one (0x5f1d50), a defensive gun to its own group commander, and otherwise to the first parking group ("LAGER AGENT", 0x5e6c80) that takes it (one of its equipment components active, 0x5c9b80, and fewer than 16 members, 0x5e73a0); none, a new group.
  - **The group's block** (0x4f8800), chosen once and reserved (byte 8): from the hub's block, rings 0–19 of a square half a block off it, each walked from (+r, +r) 2r + 1 steps down (−y), left, up and right. The first block that is within 440000 of the map's middle, not in the outer ring, has a surface, has no building of the slot's on it or beside it four ways (0x4fbc00), has no unit in the way (0x4fa0f0), and is open ground on all four tiles with no pad or building ground and no other reservation (0x4fbe30). It also wants a way from the block to the hub of under 40 nodes (0x4f6950 with mode 2, the tile planner 0x4fc840: an A* over the tiles' links, from the block's middle to the hub's point as the slot, a tile another side's building stands on closed; its count the nodes on the path, the links followed + 2, not a cost; none found within its budget, (grid width x height) / 8 nodes, counts as none): the first ring block that passes wins (traced since; Reluva counts the tiles its own path crosses + 2). Its decor is knocked down (0x5e51dc).
  - **Places:** 16, rows of four along x, 4096 apart from 2560 inside the block's low corner; a vehicle takes the first free one (0x5e7080) and, at the start, is put there at once (0x5e73d0). Within 4096 of it, it's parked and holds (0x5e7240). A request takes one out and frees its place (0x5e7120).
  - **Reluva** keeps the groups (`World::laagers`, `joinLaager`), with the walk, the tests (but the path cost and the surface sample), the reservation (mines and containment devices refuse it), the first free place, a second group after 16 and the decor. Every starting vehicle of a side with a colony parks, wherever its record stands, but for those an order going at the start takes first: the offer handler gives a vehicle to a waiting request before the parking groups (0x5f1d50), and an order armed at the start (a patrol, sweep or guard, whatever its delay: its request waits from then) is one. Reluva gives each such order its type's vehicles in the records' order (`StartClaims`) and stands them straight on its first waypoint, spread as its group gathers. Recordings: J2 (the ten on or by the hubs parked south of the colony), F1 (all eight in a 4+4 group), F3 (all seven, 4+3), and R8, recorded side by side with Reluva: its four prepositioner orders (the side's own, run for the player too) take the scout, the three supply APCs, the four cloaked tanks and one artillery, which stand at the abandoned base's posts from the start, and the other five, the four cloaked APCs and the second artillery, park by the hub in a row of four and one. J6's briefings (recorded from the Federation and Romulan sides) show the Klingon base with its vehicles single round its buildings, not in a group: the Klingons' seven patrols take four disruptor tanks and two artillery to their posts, leaving four tanks and the scout to park; the Romulans' patrols take twelve of their fourteen. A Federation recording shows its own eleven parked in rows of four, as Reluva has them. The anchor is the slot's personnel manager's hub (+0x48), set only by the barracks task (0x5e9900) of the slot's own hub type; the abandoned base's inert hub (216, 0x5a55dc) has none. (An earlier rule here, parking only within 16 blocks of the hub, was fitted to R8 before its prepositioners were seen, and is gone.) C1's armed APCs leave the colony gate the script watches, so the trainee has to drive one there, as its lines ask. The play check's trainee does, and in C1 also builds what the script waits for (a building on the first spot that fits round the hub, an upgrade on its building, a vehicle from the yard) and attacks the enemy kinds it waits to see gone once one comes within 8 blocks of the hub; C1 is won at 477 s. (Its earlier "won" came from those APCs shooting the Romulans where they stood, with no colony built.) Parked vehicles don't defend the colony: nothing passes a building's damage to the Field Marshal or its groups (the damage routine 0x5c4b20 tells only the damaged object's own agent; every building task's handler is empty, 0x548690), and a parked vehicle's order is the engage behaviour 0x5fff70 with no mover, firing from its place at what comes within its own weapons' reach (scanned every 8 + id mod 4 ticks, 0x600150), for every slot alike. A member whose order ends goes back to its place unless within 4096 of it (0x5e7240); Reluva sends one still on its way there that has stopped short (held up and given up) again, once a second (`World::backToPlaces`), and a vehicle given any other move since is off that errand. Its parked vehicles already hold their places: a target one picked for itself is dropped once out of reach, so none chases. A busy vertical dock makes the colony transport wait 80 ticks first (0x5e7e92), as Reluva now does.

## In Reluva

`World` (`src/engines/newworlds/game/world.cpp`) plans and drives ground
units (`World::placeNear`, `World::laagers`, `joinLaager`); the nodes,
layers and heights are read by `src/engines/newworlds/game/ground.cpp`.
Two routing rules are kept as Reluva's own (see [Routes](#routes) and
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)). Tests:
`tests/engines/newworlds/unit/world.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given in each
  item, traced 2026-11-21 to 2026-12-04
  ([research/traces-2026-11-21.md](../research/traces-2026-11-21.md),
  [research/traces-2026-11-29-to-12-04.md](../research/traces-2026-11-29-to-12-04.md)).
- **How it was checked:** against recordings named in each item; the full
  play check (`reluva-tool newworlds play-check`), every savestate loading
  the same.
