# Rogue Squadron 3D: recorded flights (`_DEM`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/recording.cpp` · **Checked on:** English 1.3, all 6 files · **Confidence:** inferred unless marked

## Overview

Six recordings of 34 to 51 seconds in `data/demo/`, named after missions
(`c1_l1_DEM`): what the player pressed, played back when the title is left
alone.

## Layout

900 steps of 8 bytes, **big-endian**:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How long it lasted, in seconds: a float |
| 4 | 2 | The buttons held, a bit each |
| 6 | 1 | The stick across, signed |
| 7 | 1 | The stick up and down, signed |

## In Reluva

`factor5::parseRecording`; `reluva-tool factor5 formats` gives their
lengths.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** each step's time is a frame's length, 1/30 to
  1/10 of a second, and every value is in range. `factor5.unit.formats`
  reads one built in the test.

## Open questions

- Which button each bit is.
