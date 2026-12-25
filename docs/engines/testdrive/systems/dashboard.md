# Test Drive: the dashboard

> **Status:** done · **Code:** `src/engines/testdrive/game/dashboard.cpp` · **Checked against:** the original's drawing run alone, picture by picture · **Confidence:** confirmed unless marked

## Overview

The car from inside, round the [view](road-drawing.md): each of the five
cars has its own, with needles, but for the Corvette's bars and digits. On
it move the steering wheel, the instruments, the gear lever and the radar
detector.

## How it works

The dashboard and the roof are drawn once, at a stage's start (`0x1e00`).
After that each part is drawn over what's there, all from the car's own
`.PES`. Shapes' names are at `DS:0xefd`, and the Corvette's others at
`DS:0xf62`.

### The radar detector

At `0x35c6`. For 8 steps of 16 it's dark (`radb`). For the others it shows
`rad0`, or with a radar trap ahead one of `rad5` to `rad1`, a light fewer
for each 16 stretches it's further away.

### The wheel

At `0x3615`. It's straight, or turned left or right, whatever the angle:
`whl1` and `whl3` are what's different from straight, drawn by XOR. From
one side to the other it goes through straight, a picture longer.

A mark on its rim shows how far it's turned (`0x3655`): 90 pixels from the
point the car's file has ([car-bin.md](../formats/car-bin.md)), at 4 times
the steering's angle, up to 59 degrees. What it's drawn over is kept, and put back.

### Needles

At `0x36e8`. The instruments, `inst`, are drawn in a picture of their own:
the speedometer's needle and the tachometer's as lines, to ends listed in
the car's file, and then the wheel's rim over them (`ina1` to `ina3`, `inl1`
to `inl3`, by how it's turned). The speed's is by miles an hour, up to 160,
from 18 in the 911, whose dial starts there (`0x371a`). The revs' is by 64,
no further than the red line.

### Digits

At `0x37dd`. The Corvette's speed is a bar, `spdo`, that rises by 2 rows
for each 5 miles an hour up to 86, and the number, with no 0 in front. Its
revs are a bar in nine parts of 800: `tac1` to `tac3` at every second one,
and `tach` cut short between them; and hundreds of revs as a number, 99 at
most. The wheel isn't drawn over them (`0x38ca`).

They're drawn only when the speed or the revs have been worked out, which
they aren't at a step that does something else (`0x36e0`).

### The gear lever

At `0x351a`. It comes into sight as it's used: a box, `gbox`, with the knob
on it where the lever is, moving from place to place. 13 pictures after
the button is let go, or a car is started, it's hidden again by `gbo0`; in
the demonstration after 10. D keeps it in sight, or hides it ([controls.md](controls.md)).

### The original's own mistakes

- **Over 199 miles an hour** the Corvette's tens aren't a digit: the tens go
  on past 9 (`0x3870`), and what's drawn is the next shapes in the list, its
  bars, partly over other things. Only a mistake in the driving takes a car
  there ([driving.md](driving.md#the-originals-own-mistakes)).

## In Reluva

`Dashboard` draws all of it at every step, from the driving's state, some of
whose numbers are only for this: whether the lever has moved, for how long
it's in sight, and whether the instruments have. The Corvette's speed is
shown as it is, over 199 too ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** the program, `0x1dc0`, `0x351a` to
  `0x38ea`, and `0x4792`.
- **How it was checked:** with the view, as its page says
  ([road-drawing.md](road-drawing.md#sources-and-checks)).
