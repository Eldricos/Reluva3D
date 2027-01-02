# Knights of the Old Republic: the camera

> **Status:** partial · **Code:** `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `camerastyle.2da` and `end_m01aa`'s area · **Confidence:** the style's fields from the code, where the camera stands guessed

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
- After character creation's Play and the loading screen, the game
  plays `end_m01aa` so ([loading.md](loading.md)), the player standing
  there ([creatures.md](creatures.md)), and the camera follows them as
  they move ([moving.md](moving.md)).

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x630870, 0x630bc0,
  0x631f60, 0x632430); the game's files above.
- **How it was checked:** `odyssey.unit.areas` places the camera for a
  level style, one turned, and one looking straight down; the
  game-files test's `enter` step plays from New Game into the area, and
  the frame was drawn with `reluva-tool odyssey mainmenu` and looked at.
  Not yet set beside a screenshot of the game.

## Open questions

- How the camera is kept out of walls. A recording of the game has it
  pulled in close behind the player with a closed door at their back,
  as `end_room5` leaves them; Reluva's stays `DISTANCE` back, behind the
  door, and so it is arriving in `end_m01ab` from `end_m01aa`. What
  0x632430 tests for it isn't traced.

- What +0x6c holds: how high above the player's feet the camera's
  point is.
- How the camera eases into its place, at `SPEED`, and turns, at
  `MAXTURNRATE` and `MINTURNRATE` or `ROTATION`.
- Whether `VIEWANGLE` is the angle across the height or the width.
- When the `FL_` row and the tilt (`TILTUP`, `TILTDOWN`) come in.
