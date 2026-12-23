# The Mystery of the Mummy: hot spots (`.tst`)

> **Status:** decoded · **Code:** `src/engines/phoenixvr/formats/hotspots.cpp` · **Checked on:** the English release's `.tst` files · **Confidence:** layout confirmed; meaning confirmed from game.exe's code and the drawn view

## Overview

Each warp's hot spots, the parts of its view a click does something on,
are in a `.tst` file beside its picture, named in the script's `[warp]`
line ([script.md](script.md#marks)). The *n*th hot spot is the script's
`[test]:n`.

## Layout

The file is a list of 16-byte records and nothing else:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | One yaw it reaches: a `float`, radians, 0 to 2π |
| 4 | 4 | The other, in either order |
| 8 | 4 | One pitch it reaches: radians from straight down (0) to straight up (π), π/2 at the horizon |
| 12 | 4 | The other; most records give the lower one first |

A direction is in a hot spot when its yaw is between the two yaws and its
pitch between the two pitches, each pair taken the shorter way round:
the lesser to the greater, or, more than π apart, the greater to the
lesser past 2π (0x44a690). Which comes first doesn't matter. Level 5's
`warpAi.vr` has one from 351° to 334°, 17° wide, and its next a little
one inside the turn the other way would cover; most that go past 0 give
the greater first, as 352° to 31°.

A still picture's records are angles too, tested as a panorama's: going
to a still puts the view at yaw 0 and pitch π/2, the zoom kept, and the
pointer's angles are found as for a panorama's view
([panorama.md](../systems/panorama.md#the-pointers-modes), 0x438d1f to
0x438d45).

The game reads every warp's `.tst` once the script is read (0x43aa5f,
0x44a3f0): as many records as there are whole 16 bytes, the rest left
(0x446c80). A file it can't open gives the warp no hot spots and no
message, as for the menus' warps, whose `.tst` isn't there; their
buttons are the program's panels ([menus.md](../systems/menus.md)).

## In Reluva

`src/engines/phoenixvr/formats/hotspots.cpp` reads the records
(`parseHotSpots`) and says whether a direction is in one
(`HotSpot::contains`). `reluva-tool phoenixvr hotspots <file.tst>` prints
them in degrees. It turns down a file whose size isn't a whole number
of records, which the game reads up to its last whole one; no file of
the release has a part record. A warp whose `.tst` isn't there has no
hot spots, as in the game.

## Sources and checks

- **Where the facts come from:** every `.tst` is a whole number of 16-byte
  records, each four floats. The angles are the view's: `game.exe` turns
  the pointer into a yaw, π/2 less the atan of its ray's y over x, and a
  pitch, the acos of its ray's −z (0x44b320), the terms the camera is
  turned by ([panorama.md](../systems/panorama.md)) *(confirmed)*.
- **How it was checked:** every file read; level 1's hall
  (`warpaf.vr`) drawn with its hot spots over it (`reluva-tool phoenixvr
  vr-view ... --spots`): they lie on the sphinx's plinth, the cabinet,
  the doorway and the way on down the hall. The unit tests
  (`phoenixvr.unit.script`); level 5's `warpAi.vr` played, its small
  hot spot clicked.
