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
| 0 | 4 | The yaw where it starts: a `float`, radians, 0 to 2π |
| 4 | 4 | The yaw where it ends; less than the start when it goes past 2π back to 0 |
| 8 | 4 | One pitch it reaches: radians from straight down (0) to straight up (π), π/2 at the horizon |
| 12 | 4 | The other; most records give the lower one first |

## In Reluva

`src/engines/phoenixvr/formats/hotspots.cpp` reads the records
(`parseHotSpots`) and says whether a direction is in one
(`HotSpot::contains`). `reluva-tool phoenixvr hotspots <file.tst>` prints
them in degrees.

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
  (`phoenixvr.unit.script`).

## Open questions

- What a still picture's `.tst` measures: its records hold angles too.
