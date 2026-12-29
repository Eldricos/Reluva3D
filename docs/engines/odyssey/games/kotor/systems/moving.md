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
- Placeables' and doors' walkmeshes aren't used yet: the player goes
  through them.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x5a5100); the game's files
  above.
- **How it was checked:** the game-files test's `enter` step runs the
  player forward a second and a half; runs in the Endar Spire's first
  room drawn with `reluva-tool odyssey mainmenu ... key hold:w:<ms>` and
  looked at, the player stopped by the wall and kept off the beds and
  benches. Not yet set beside the game.

## Open questions

- Whether the player walks or runs by default, and how fast they turn.
- How the program keeps a creature on the walkmesh: its faces'
  neighbours (the adjacency) and edges, sliding along a wall.
- What Move Backwards does: backing away or turning round.
- Placeables' and doors' walkmeshes (PWK, DWK).
