# Knights of the Old Republic: moving in an area

> **Status:** partial · **Code:** `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `creaturespeed.2da`, `appearance.2da`, `surfacemat.2da` and `end_m01aa` · **Confidence:** the move rates from the code; how the player moves guessed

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
- **How it was checked:** the game-files test's `enter` step runs the
  player right into the bunk room's closed door, which stops them at x
  20.55 where without the door they reach 31.62, then opens the door and
  runs through it ([doors.md](doors.md)); runs in the Endar Spire's first
  room drawn with `reluva-tool odyssey mainmenu ... key hold:w:<ms>` and
  looked at, the player stopped by the wall and kept off the beds and
  benches. The game-files test's `reach` step walks both of the Endar
  Spire's modules: with their doors as placed the player stays in the
  first room of each, 472 and 1,530 places; with every door opened all
  14 rooms of `end_m01aa` and all 5 of `end_m01ab` are reached, 7,267
  and 2,995 places. Not yet set beside the game.

## Open questions

- Whether the player walks or runs by default, and how fast they turn.
- How the program keeps a creature on the walkmesh: its faces'
  neighbours (the adjacency) and edges, sliding along a wall.
- What Move Backwards does: backing away or turning round.
- How the program meets a door's and a placeable's walkmesh, and how
  wide it takes a creature to be.
