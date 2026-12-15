# The Mystery of the Mummy: hot spots (`.tst`)

> **Status:** decoded · **Code:** `src/engines/phoenixvr/formats/hotspots.cpp` · **Checked on:** the English release's `.tst` files · **Confidence:** layout confirmed; meaning inferred from the values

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
| 8 | 4 | One pitch it reaches: radians from straight up (0) to straight down (π), about π/2 at the horizon |
| 12 | 4 | The other; most records give the lower one first |

## In Reluva

`src/engines/phoenixvr/formats/hotspots.cpp` reads the records
(`parseHotSpots`) and says whether a direction is in one
(`HotSpot::contains`). `reluva-tool phoenixvr hotspots <file.tst>` prints
them in degrees.

## Sources and checks

- **Where the facts come from:** every `.tst` is a whole number of 16-byte
  records, each four floats. Their values (yaws 0 to 6.28, pitches 0.05 to
  2.2, the pitches about 1.57 where the scripts' hot spots are doors and
  people) and the hot spots' count against the scripts' tests make the
  meaning *(inferred)*.
- **How it was checked:** every file read; the unit tests
  (`phoenixvr.unit.script`).

## Open questions

- Whether yaw 0 is the first face's left edge or its middle, and the
  pitches' zero exactly: settled when the panorama is drawn and its hot
  spots line up with what's under them.
- What a still picture's `.tst` measures: its records hold angles too.
