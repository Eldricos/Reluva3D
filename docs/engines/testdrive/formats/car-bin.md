# Test Drive: a car's figures (`<car>.BIN`)

> **Status:** partial · **Code:** `src/engines/testdrive/game_files.cpp` (its size only) · **Checked on:** 1.1's EGA disk, all five · **Confidence:** from the code unless marked

## Overview

How a car drives, and where its needles and gear lever are on the screen.
The program reads it as it is to `DS:0x268f` (`0x10d9`), so its fields are
found by the addresses that use them.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Forward gears: 4 or 5 |
| 4 | 2 | The revs above which the engine blows: 7,100 to 9,200 |
| 8 | 2 | Its hold on the road *(inferred)* |
| 18 | 2 each | A ratio for each gear, from the second word on |
| 32 | 4 each | Where the gear lever is on the screen, across and down: in neutral, then in each gear |
| 124 | 144 | Where the joystick moves the gear lever to: 16 bytes, by the place it's at, for each of 9 directions, none first |
| 268 | 16 | The gear at each of the lever's 16 places, 0 being neutral |
| 284 | 80 | The engine's torque, for each 128 revs |
| 364 | 2 | 1 if the dashboard has needles, 0 if it has digits |
| 366 | | With needles, the ends of each at each position |

Four cars have needles, and files of 1,238 bytes. The Corvette's dashboard
is digital, and its file 816 bytes.

## In Reluva

Verify Game Files checks that a file is long enough for what it says it
has. Nothing else reads them yet.

## Sources and checks

- **Where the facts come from:** the five files compared, and the
  program's driving from `0x3b1f`.
- **How it was checked:** the engine blowing above the red line was seen in
  the running original with the Countach *(confirmed)*, and in its driving
  run alone with the Countach (9,157 revs over 9,100) and the Corvette
  (7,173 over 7,100).

## Open questions

- The words at 2, 6, 10 to 16, and after the needles' positions.
