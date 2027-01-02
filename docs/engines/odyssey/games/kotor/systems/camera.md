# Knights of the Old Republic: the camera

> **Status:** partial · **Code:** `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, the 1.0 release's `camerastyle.2da` and `end_m01aa`'s area, and a recording of the game · **Confidence:** the style's fields from the code, where the camera stands guessed

## Overview

In an area the camera follows the player from behind and above. How far
back, how high and at what tilt is the area's camera style: the ARE's
`CameraStyle`, a row of `camerastyle.2da`. Pan Camera Left and Right
(A and D at first, [controls.md](controls.md)) turn it about the player.

## How it works

### The styles

`camerastyle.2da` has 9 rows: `DEFAULT`, `EbonHawk`, `OutDoor`,
`Manaan`, `E3test`, `Highview`, `Chess`, `QAVis` and `Combat`, each with
`distance`, `pitch`, `height`, `speed`, `tiltup`, `tiltdown`,
`tiltspeed`, `rotation`, `viewangle`, `maxturnrate`, `minturnrate` and
four `fl_` columns. `end_m01aa`'s area has `CameraStyle` 0, `DEFAULT`:
distance 3.2, pitch 83, height 0.45 and view angle 55.

0x630870 sets the player's camera to a style's row *(from the code)*:

- `DISTANCE` goes to +0x110, `SPEED` to +0x114, `PITCH` to +0x11c,
  `HEIGHT` to +0x120 and `TILTSPEED` to +0x134; `TILTUP`, `TILTDOWN`
  and `ROTATION` to the globals 0x7991d0, 0x7991d4 and 0x7991d8.
- `VIEWANGLE` is the camera's field of view, through its slot 0x44;
  one of 0 is 55.
- With no table, it's distance 6.25, speed 20, pitch 80 and height 3.5,
  and the row -1.
- A row past the table's last is left alone.

0x630bc0 reads the `FL_` columns of another row, chosen elsewhere,
`FL_LOOKUP` and `FL_LOOKDOWN` giving the bounds the camera's tilt is
kept in (0x630ced).

### Where it stands

What's traced: 0x632430 places the camera `DISTANCE` along the
direction from what it follows (0x632492, 0x632497), and raises it by
`HEIGHT` and +0x6c (0x6324e8 to 0x6324f4). The pitch is moved within
`PITCH` and the tilt's bounds as `TILTSPEED` allows (0x631ff0 to
0x632077). That `PITCH` is degrees from straight down is
*(inferred)*: its values, 60 to 83, would look up from below if
measured from the level. The camera eases into its place, and what
+0x6c holds, a height given as the camera is made (0x633611), isn't
traced.

### Kept out of walls

The follow camera's update (0x6344b0, the class whose table is at
0x748de4) hands the place it has worked out to 0x633850 (at 0x6346c0),
and takes the place it gives back *(from the code)*:

- It starts from F, the followed object's position raised by +0x6c
  (0x633996), and C, the place given.
- The area's own line test from F to C comes first (0x4ae430, at
  0x633a06, into the area's 0x4bf0c0); a point it gives becomes C. That
  test gathers the area's objects within 3 m of the line (0x506cc0) and
  meets them by circles on the ground, of a radius each object keeps
  (+0x340, then +0x4 and +0x10); which objects they are isn't traced.
- Four points are made about C, 0.35 m away: left and right, across
  the level way from F to C (crossed with up, (0, 0, 1) at 0x798928),
  and above and below. The 0.35 is in the program's data at 0x7991cc,
  which no code writes.
- The scene's test (0x456840, through slot 0x38) is tried from F to
  each, skipping the followed object. With none met, C is kept.
- Otherwise the most any line falls short of its point, from where it
  met something to the point, is m (0x633e3d to 0x6340a6). C comes m
  in, towards F (0x4a8ff0 at 0x6340f6), and up along the followed
  object's up, taken from its orientation, by m over C's distance from
  F times 0.35 + 0.15 (0x6341f2). It's done once; the loop around it
  runs one pass (0x633968).

So a camera with a wall or a closed door behind the player comes in
close at their back, a little higher *(from the code)*, as a recording
of the game shows after `end_room5`.

## In Reluva

- `Area` (`render/area.h`) reads the ARE's `CameraStyle` and its row,
  as `Area::CameraStyle`; with none, the program's own values.
- `followCamera` (`game/area_play.h`) puts the camera `DISTANCE` back
  from a point `HEIGHT` and a metre above the player's feet, tilted
  `PITCH` from straight down, looking at it *(guessed: the metre, and
  turning about that point)*. `VIEWANGLE` is the height's angle of view
  *(guessed)*.
- `AreaPlay` (`game/area_play.h`) plays a module: its area loaded and
  drawn by `AreaView` (`render/area_view.h`, which the data viewer's
  area page draws with too), the camera behind where the IFO puts the
  player and facing the IFO's way. Pan Camera Left and Right turn it
  `ROTATION` degrees a second *(guessed)*.
- `keptOut` (`game/area_play.h`) keeps the camera out of walls so,
  after `followCamera`, from the point it turns about less the style's
  `HEIGHT`. `Area::lineHit` stands for the scene's test: the rooms'
  drawn faces, and a shut door where the line crosses its walkmesh seen
  from above *(guessed: which of the scene's models, and which of their
  meshes, the program's test meets isn't traced)*. The area's own test
  before it isn't tried.
- After character creation's Play and the loading screen, the game
  plays `end_m01aa` so ([loading.md](loading.md)), the player standing
  there ([creatures.md](creatures.md)), and the camera follows them as
  they move ([moving.md](moving.md)).

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x630870, 0x630bc0,
  0x631f60, 0x632430, 0x633850, 0x4bf0c0); the game's files above.
- **How it was checked:** `odyssey.unit.areas` places the camera for a
  level style, one turned, and one looking straight down, and keeps one
  out of a wall; the game-files test's `enter` step plays from New Game
  into the area, and the frame was drawn with `reluva-tool odyssey
  mainmenu` and looked at. The camera kept out of the door after
  `end_room5` was set beside a recording of the game.

## Open questions

- Which objects the area's line test before the camera's four lines
  meets (0x4bf0c0), and which of the scene's models, and which of their
  meshes, the four meet.

- What +0x6c holds: how high above the player's feet the camera's
  point is.
- How the camera eases into its place, at `SPEED`, and turns, at
  `MAXTURNRATE` and `MINTURNRATE` or `ROTATION`.
- Whether `VIEWANGLE` is the angle across the height or the width.
- When the `FL_` row and the tilt (`TILTUP`, `TILTDOWN`) come in.
