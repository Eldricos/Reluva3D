# Test Drive: a car's figures (`<car>.BIN`)

> **Status:** partial · **Code:** `src/engines/testdrive/formats/car.cpp` · **Checked on:** 1.1's EGA disk, all five · **Confidence:** from the code unless marked

## Overview

How a car drives, and where its needles and gear lever are on the screen.
The program reads it as it is to `DS:0x268f` (`0x10d9`), so its fields are
found by the addresses that use them.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Forward gears: 4 or 5 |
| 4 | 2 | The revs above which the engine blows: 7,100 to 9,200 |
| 8 | 2 | Its grip: the pull to the side above which it skids (`0x4021`) |
| 10 | 1 | How far a skid turns the car (`0x4126`), in eighths of a degree, 0 to 30 |
| 12 | 2, 2 | The middle of what the mark on the steering wheel goes round (`0x367e`) |
| 18 | 2 each | A ratio for each gear, neutral first: the revs for 256 miles an hour. 0 for neutral, and for gears the car hasn't |
| 32 | 4 each | Where the gear lever is on the screen, across and down: in neutral, then in each of six gears |
| 60 | 4 each | Where it is at each of the 16 places the joystick can move it to |
| 124 | 144 | Where the joystick moves it to: 16 bytes, by the place it's at, for each of 9 directions, none first |
| 268 | 16 | The gear at each of the 16 places, 0 being neutral |
| 284 | 80 | The engine's torque, for each 128 revs |
| 364 | 2 | 1 if the dashboard has needles, 0 if it has digits |
| 366 | 1, 1 | Where the speedometer's needle turns, across and down |
| 368 | 1, 1 | Where the tachometer's does |
| 378 | 2 each | The end of the speedometer's needle at 215 positions, across and down |
| 808 | 2 each | The tachometer's |

Four cars have needles, and files of 1,238 bytes. The Corvette's dashboard
is digital, and its file 816 bytes; what's in it from 366 on isn't used.

- **The speedometer's position** is the speed in miles an hour, up to 160
  (`0x3714`). The third car's, the 911's, is 18 less (`0x371a`): by its
  place in `CARS.TXT`, not by its name.
- **The tachometer's** is the revs up to the red line, divided by 64
  (`0x3759`).
- **The Corvette's digits** are the speed in miles an hour and the revs in
  hundreds. Its bars lengthen by two fifths of the speed up to 86
  (`0x37dd`), and by the revs up to 7,200 (`0x3810`).
- **The torque** stops at its 80th value (`0x3f40`), so above 10,239 revs
  the original takes the word after it, at 364, for one. No car's engine
  lasts that far *(inferred)*.

## In Reluva

`readCar` reads a file, and refuses one that's cut short, or has a gear or
a place there can't be. The data viewer's page for cars shows the
dashboard with its needles and lever, and the torque;
`reluva-tool testdrive export` writes the figures as text. The driving goes by
them ([driving.md](../systems/driving.md)).

## Sources and checks

- **Where the facts come from:** the five files compared, and the
  program's driving from `0x3b1f` and drawing from `0x351a`.
- **How it was checked:** the engine blowing above the red line was seen in
  the running original with the Countach *(confirmed)*, and in its driving
  run alone with the Countach (9,157 revs over 9,100) and the Corvette
  (7,173 over 7,100). Reluva's driving gives the original's numbers by
  these figures, with all five cars. In the viewer the needles turn about the dials'
  middles, pointing at the speeds and revs painted there.

## Open questions

- The words at 2 (15,000, the Corvette's 20,000), 6 (0 or 1), 16 (76 to 96)
  and 370 to 376: no address in the program reads them directly.
