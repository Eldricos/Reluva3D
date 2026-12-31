# Knights of the Old Republic: moving in an area

> **Status:** partial · **Code:** `src/engines/odyssey/game/area_play.h`, `src/engines/odyssey/game/paths.h`, `src/engines/odyssey/world/world.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `creaturespeed.2da`, `appearance.2da`, `surfacemat.2da`, `end_m01aa` and its `m01aa.pth` · **Confidence:** the move rates and the path points' reading from the code; how the player moves, and the way planned, guessed

## Overview

The player moves with Move Forward, Move Backwards, Move Left and Move
Right (W, S, Z and C at first, [controls.md](controls.md)), on the
walkable faces of the rooms' walkmeshes, at their move rate, playing
the body's run.

## How it works

### Move rates

`creaturespeed.2da` has 12 rows, each a `2daname` with a `walkrate`
and a `runrate` in metres a second: row 0 `PLAYER` 3.2 and 5.4, row 4
`NORM` 1.7 and 5.4, row 7 `DEFAULT` the same as `NORM`. 0x5a5100 takes a
creature's rate: with the rate 7 it reads the appearance's `MOVERATE`
and looks for the row whose `2DANAME` it is, then reads its `WALKRATE`
and `RUNRATE` *(from the code)*. That the player takes row 0 is
*(inferred)*, by its name.

`appearance.2da`'s `walkdist` and `rundist` (1.813 and 3.96 for the
player's bodies) are taken as how far the walk and the run go in a loop
of their animations, by their values and names *(inferred)*.

### Doors and placeables

A door's or a placeable's walkmesh is in its own coordinates, placed as
its model is, judging by `plc_footlker`'s, a 0.6 by 1.2 square about its
middle, and `dor_lda010`'s, across the doorway *(inferred)*.

- A placeable's lies flat, at its feet: `plc_footlker`, `plc_bench` and
  `plc_chair1` each have two faces at height 0, of material 7, which
  can't be walked on.
- A door's three are upright walls 2.88 high: `dor_lda010` across the
  doorway, 2.19 wide, and `dor_lda011` and `dor_lda012` thin walls
  where the door leaves each way open, a metre either side, by what
  they cover *(inferred)*.

### Path points

Each area has a PTH, a GFF named as the area (`m01aa.pth`, type 3003),
in the module's `_s.rim` *(confirmed)*. Its root has two lists:
`Path_Points`, each a struct of `X` and `Y` (FLOATs), `Conections` and
`First_Conection` (DWORDs); and `Path_Conections`, each a struct of
one DWORD, `Destination`, a point's index. A point's joins are its
`Conections` entries from `First_Conection` *(confirmed)*. 0x5081a0
reads them into the area as it loads, the points at +0x23c and their
count at +0x238, the joins' destinations at +0x244 and their count at
+0x240 *(from the code)*.

`end_m01aa` has 77 points and 164 joins, and `end_m01ab` 26 and 54; in
both, the points' runs of joins follow one another in order, and every
join goes both ways *(confirmed)*. So they're a graph of places on the
floor, each joined to those it can be run to straight *(inferred)*.
How the program plans a way over them isn't traced.

### The ground

A walkmesh face can be walked on if its material's row of
`surfacemat.2da` has `walk` 1 ([bwm.md](../formats/bwm.md)). Where a bed
or a console stands, the room's walkmesh has a face that can't be walked
on over where the floor would be.

## In Reluva

- `Area::groundAt` (`render/area.h`) finds the face of a room's walkmesh
  above or below a point that's nearest the height asked, at most 0.6
  above it, and gives its height if it can be walked on; every face is
  tried, as how the program finds it isn't traced *(guessed)*.
- `AreaPlay` moves the player along the camera's way for Move Forward
  and Backwards, and across it for Move Left and Right, at the `PLAYER`
  row's run rate, turned at once to the way they go. A step onto no
  walkable face is tried along x and along y alone, and else not taken.
  The run plays a loop each `rundist`, `pause1` at rest. The camera
  follows. The program's moving isn't traced, so all of it is
  *(guessed)*.
- `Area::blocked` stops a step that ends on a door's or a placeable's
  walkmesh face, seen from above, or crosses one of its edges, within
  half a metre below its faces and two metres above them; the player is
  taken as a point *(guessed)*. A door's walkmesh is its model's name and
  `0` closed and `1` open *(inferred)*; doors open as
  [doors.md](doors.md) says.
- `PathPoints` (`game/paths.h`) reads an area's PTH. A run to a place
  goes straight if the way is clear; else from the path point nearest
  by the joins of those in clear sight, the shortest way along the
  joins, to the one in clear sight of the place for the least way in
  all; with no way by the points, straight at it *(guessed)*. A way is
  clear if every quarter metre of it is on a walkable face and no step
  ends in a door or a placeable, as the player's steps are tested
  (Reluva's own test). Each place on the way is passed within a
  quarter metre.
- A click on the floor runs the player there: where the click's ray
  first comes down to a walkable face, by steps of a tenth of a metre
  for 60 metres, walls not looked at *(guessed)*. Running to a door or
  a placeable goes the same way. A movement key ends the run.
- A creature a script sends with `ActionMoveToObject`,
  `ActionMoveToLocation` or their `Force` forms walks or runs there
  as the player's runs are planned, by the path points from the height
  it stands at, playing `walk` or `run`, else a beast's or droid's
  `cwalk` or `crun`, `pause1` when it's there *(guessed)*. Its rate is
  its template's `WalkRate` row, and for row 7 the row its appearance's
  `MOVERATE` names, as 0x5a5100 takes it *(from the code)*; the
  appearances name theirs in capitals, `WEE_FOLK` where the table has
  `Wee_Folk`, so the names are matched in either case *(confirmed)*.
  Every creature the Endar Spire places has the rate 7. It stops within
  the range asked of it, a centimetre over allowed, or when a step
  can't be taken; a forced move gives up after its timeout, any other
  after twice the time the way should take and a second more
  *(guessed)*. Until it's there its next action waits, as the
  program's queue would *(inferred)*. The player and the party
  aren't walked by scripts yet: a move sent to one ends at once.
- The render tool's `walk:<x>,<y>` runs the player to that place as a
  click there would, and prints the places on the way.
- `reach` (`game/reach.h`) finds every place the player could run to
  from a module's entry, by steps of half a metre along x and y each
  tested as the player's are, and the rooms they stand in by the room
  whose walkmesh face is under them (`Area::roomUnder`): `M01aa_08d`,
  the doorway to `end_m01ab` at that module's entry, has a walkmesh but
  an empty model, so it has no box to be found by. It's Reluva's own
  check, not the program's.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x5a5100); the game's files
  above.
- **How it was checked:** before the conversation screen, the
  game-files test's `enter` step ran the player right into the bunk
  room's closed door, which stopped them at x 20.55 where without the
  door they reach 31.62, then opened the door and ran through it
  ([doors.md](doors.md)). It now goes through Trask's conversation
  first, which locks that door
  ([conversations.md](conversations.md#in-reluva)); runs in the Endar Spire's first
  room drawn with `reluva-tool odyssey mainmenu ... key hold:w:<ms>` and
  looked at, the player stopped by the wall and kept off the beds and
  benches. The game-files test's `reach` step walks both of the Endar
  Spire's modules: with their doors as placed the player stays in the
  first room of each, 472 and 1,530 places; with every door opened all
  14 rooms of `end_m01aa` and all 5 of `end_m01ab` are reached, 7,267
  and 2,995 places. `odyssey.unit.areas`' "path points" case reads a
  small PTH, drops a join to no point, and plans round a wall by the
  shorter of two ways, straight where it's clear, by one point
  unjoined, and none where there's no way. `reluva-tool odyssey mainmenu
  ... key walk:18.89,27.75 ms:6000`, at 800 by 600, runs the player
  from the first room's entry across it by the path point at (18.88,
  21.36), round the bunks, to (18.88, 27.51); `click:250,480` runs them
  to the floor clicked. The same with `key ms:<n>` at 300 to 12,000
  prints `moving:` with the welding droid past the bunk room between its
  two waypoints, `wp_end_weld01_01` and `wp_end_weld01_02`, welding at
  each in between, round and round. `odyssey.unit.scripts`' "world
  moves" case sends a creature running to a waypoint. Not yet set
  beside the game.

## Open questions

- Whether the player walks or runs by default, and how fast they turn.
- How a creature a script sends turns, avoids others, and gives up.
- How the program keeps a creature on the walkmesh: its faces'
  neighbours (the adjacency) and edges, sliding along a wall.
- What Move Backwards does: backing away or turning round.
- How the program meets a door's and a placeable's walkmesh, and how
  wide it takes a creature to be.
- How the program plans a way over the path points, and finds the
  floor a click is on.
