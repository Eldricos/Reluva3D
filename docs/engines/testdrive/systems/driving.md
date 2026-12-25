# Test Drive: driving

> **Status:** partial · **Code:** `src/engines/testdrive/game/driving.cpp`, `src/engines/testdrive/game/traffic.cpp` · **Checked against:** the original's driving run alone · **Confidence:** confirmed unless marked

## Overview

From the car's seat, up a cliff road with traffic both ways, five stages
long with a gas station between each. There's no gearbox to help, an
engine that's revved too far blows, and radar traps send a police car.

## How it works

### The clock

The timer chip is set to 100 ticks a second (divisor `0x2e97`) *(from the
code)*, and while driving each tick goes to `0x3b1f`:

- It passes the tick on to the sound ([sound.md](sound.md)).
- On every tick the engine's note moves towards the revs, by up to 64.
- On every eighth, 12.5 times a second, everything else moves: a step.
- Nothing moves while the game is paused, or once the car is wrecked.

The screen is drawn by a loop of its own (`0x1e22`) from a copy of the
state (`0x2013`), as often as the computer can, without waiting for the
screen *(from the code)*.

A step goes in this order: the controls and the engine (`0x3c10`), the car
along the road (`0x3fe8`), oncoming cars (`0x428d`), cars going our way
(`0x42f1`), the police (`0x438a`), cars left behind (`0x455f`), and the
radar (`0x45e2`).

### Numbers

All are whole, most in 16 bits.

| What | In |
|---|---|
| Speed (`DS:0x927`) | 1/256ths of a mile an hour. The Corvette's dashboard shows the high byte beside `mph` (`0x385d`) |
| Revs (`DS:0x91b`) | A minute; 800 at the least |
| Along the road (`DS:0x906`, `DS:0x912`) | A stretch, and how far into it, of 90. In a step a car goes on by its speed in miles an hour, rounded, so at 90 it passes a stretch a step |
| Across the road (`DS:0x910`) | 0 in the middle, below it in our lane. A stage starts at -117 |
| Steering, curve, heading | 1/256ths of a degree, to the left above 0 |

### The controls

The keys give a direction, and a button held or not
([controls.md](controls.md)). Without the button, forwards is the
throttle, back is the brake, and left and right steer. With it, forwards
and back change gear. While the lever moves, or the button is held,
neither pedal nor wheel does anything.

**Steering** goes by 230 a step as far as the angle that follows the
curve, and by 115 beyond it, up to 3,776 (14.75 degrees). The wheel stays
where it's left.

### Gears and the clutch

- The button pushes the clutch down. The lever then moves 6 pixels a step:
  to neutral's row, along it, and into its place (`0x3de5`). The button
  has to be let go before it moves the lever again.
- A stage's time starts with the first change of gear.
- In gear the revs are the speed times the
  [gear's ratio](../formats/car-bin.md), over 65,536. In neutral, or with
  the clutch down, they fall by 300 a step.
- **As the clutch comes up,** the revs jump to what the speed asks for. If
  that's more than 2,500 up, the car loses 5 miles an hour, and its tyres
  chirp. If it's more than 3,500 down, the car jerks, and in first gear
  spins its wheels and gains 30 miles an hour. A jerk after a change of
  gear also costs a step's braking (`0x3e55`).
- Revs over the red line blow the engine, which counts as a wreck: by the
  throttle in neutral, by speed in a low gear, or by changing down too
  soon.

### Speed

At a step, one of these (`0x3eaa`):

- **Skidding:** 48 less, whatever the pedals do.
- **Braking:** 772 less, 3 miles an hour.
- **The throttle in gear:** the engine's torque at these revs, times the
  ratio over 256, half as much again in first gear, all over 64, less the
  air's drag. In neutral it adds 800 revs, and that drag slows the car.
- **Clutch down, or in neutral:** the air's drag.
- **No pedal, in gear:** nothing. The car neither pulls nor slows.

The air's drag (`DS:0xac5`) is the square of a quarter of the speed in
miles an hour, over 22, with the fraction dropped each time.

The sum is of 16 bits with a sign. The Lotus's push at 4,864 to 4,991 revs
in first gear, 32,917, is over what they hold, so that at those revs its
throttle slows it down.

### Grip

Each time the car comes to a new stretch (`0x4021`), its pull to the side
is twice the sine of its steering, times 256, times the speed in miles an
hour, and twice the step's change of speed. If five quarters of it reach
the car's [grip](../formats/car-bin.md), it skids until the next
stretch. A wheel within a degree of straight never skids.

The sines are a table for whole degrees at `DS:0x2297`, 256 times the
sine, with the angles between worked out from two of them. That sum is of
16 bits too, and so at high speeds a sharp enough turn holds again.

### Along and across the road

A stretch ([tdega-exe.md](../formats/tdega-exe.md#the-roads)) gives its
curve, times 64. The car's heading is its steering and the curve, and at
each stretch it goes across the road by twice 256 times the heading's
sine. In a skid it goes by half the steering and the whole curve, and
points further round by the car's own slide.

Below 0 the original turns the heading's two bytes over one at a time
(`0x4157`), and so takes it for up to a degree more: a car drifts to the
right a little faster than to the left.

Past 612 to the left the car hits the cliff or the drop, and past -566 to
the right, and is wrecked.

### Speed limits

A sign sets the limit from there on: 30, 55 or 65 miles an hour, by its picture. A stage
starts at 30. It sets two things:

| Limit | Traffic's speed (`DS:0xa1b`) | Radar's (`DS:0xa15`) |
|---|---|---|
| 30 | 25 | 35 |
| 55 | 50 | 65 |
| 65 | 60 | 75 |

### Traffic

What the road says may stand or drive somewhere is brought into play 40
stretches ahead, if a random number allows
([tdega-exe.md](../formats/tdega-exe.md#what-stands-or-drives-there)).
Cars start 55 ahead.

- **Oncoming cars:** two at the most, and none while there are police. One
  that passes with our car at 37 or more across wrecks it.
- **Cars going our way:** five at the most, 6 stretches apart. Running
  into one with our car at 108 or less across wrecks it. One that's been
  passed never passes us. There are none in a demonstration, and no new
  ones between the radar and the police car's coming, or while we're
  pulled over.
- A car more than 40 stretches behind is forgotten, and one going our way
  more than 60 ahead.
- **When the furthest ahead is forgotten** (`0x45c9`), the original moves
  up twice as many things as there are cars left, and with them what
  comes after in its list. With four left, the radar trap is taken to
  where the obstacle was; with three, there's none any more.

### Potholes and the like

An oil patch, a pothole, gravel or a rock is only a picture. Nothing in
the program looks whether the car goes over it *(from the code)*: its
place is used by the drawing (`0x2c57`), and by the step only to put it
there and take it away.

### Police

- **The radar** sees 8 stretches back from where it stands. A car at its
  speed or more there is caught, and once it has passed the trap a police
  car starts 10 stretches behind, at 60 miles an hour.
- **It chases** (`0x438a`) by 2 miles an hour more a step, up to 118. It
  goes round a car between us, when no car is oncoming.
- **Three stretches behind us** it stays for 120 steps, or until we stop,
  then passes. From there our car pulls over by itself, whatever the
  controls: across to between -150 and -100, without throttle.
- **In front** it waits 60 steps and then slows by a mile an hour a step.
  When it has stopped, so have we: that's the ticket. After 60 more steps
  it drives off.
- **Running into it** ends the game: whatever cars are left, it's the last
  one (`0x44a8`).
- Leaving it more than 36 stretches behind loses it.
- **While it waits for us in front** the original compares the speeds as
  bytes with a sign, so that at 128 miles an hour and more it speeds up to
  ours.

### The end of a stage

`DS:0x929` is 0 while driving, 1 when the player leaves, 2 at the road's
end, and 3 when the car is wrecked.

- As the road's end comes 40 stretches near, the car drives itself: it
  brakes, changes down below 3,000 revs, pulls over, and the time stops.
  This takes the place of a wreck in the same step.
- The player starts with 5 cars (`DS:0x78e6`). After a wreck the next one
  starts where the last was wrecked, in our lane, in neutral, and the
  time is 240 steps more, 19.2 seconds.

### The demonstration

It drives itself: throttle always, the next gear 1,000 revs below the red
line, and the wheel along the road.

### Random numbers

They come from a table of 256 bytes in the program, read from its end to
its start and round again (`0x8baf`). Each is changed as it's used: its
bits go round by one, and the one that goes round is turned over.

The step takes one for a radar trap or a car that may be there (`0x4693`,
`0x46c6`, `0x472b`), and the drawing loop one for each picture it draws
(`0x1e50`). So which cars come depends on how fast the computer draws
*(from the code)*.

### The original's own mistakes

Besides those described with what they affect:

- **A key typed in neutral as the button is let go** is taken for the
  revs the car should have (`0x3c3c`), as what was in a register is left
  over. Most keys' numbers are high enough for the car to lose 5 miles an
  hour, and a standing car's speed goes round to 251. Q is one.
- **A car wrecked after the road's end came into sight** doesn't find the
  end again, as only the one stretch is looked for (`0x4246`), and drives
  on into the next stage's road.
- **The police car's count** of the cars between us isn't put right when
  the furthest of them is forgotten, and it may then go round a place in
  the list with no car, and be lost.

## In Reluva

`Driving` does all of this, but for the picture
([road-drawing.md](road-drawing.md), [dashboard.md](dashboard.md)) and the
sound. Its numbers are the original's at every step, with these differences
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)):

- One random number is taken a step for the drawing, so that the same
  keys at the same steps are the same drive, however fast it's drawn.
- After a wreck within sight of the road's end, the end is found again.

`Journey` plays it: a tick each hundredth of a second, the five stages one
after another, in the first car of `CARS.TXT` as there's no choosing one
yet. Ticks that come late are made up for, up to a fifth of a second.
`reluva-tool testdrive drive` drives by a script, and `reluva-tool testdrive
drive-run` has made-up drivers take every car over every stage. The sines and the drag are worked
out, not read from the program; the random numbers and the roads are read
from the player's copy.

## Sources and checks

- **Where the facts come from:** the program from `0x3b1f` to `0x4792`,
  and `0x1ec0` to `0x2013` for a stage's start and a new car.
- **How it was checked:** the original's code, run alone in an emulator,
  and Reluva's were given the same keys, and every number of the state
  compared after every step
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-driving-compared)):
  - every car over every stage, by four kinds of driver: 333,031 steps,
    no differences;
  - 32,000 made-up states and a few steps from each, for what the drives
    seldom reach: 249,092 steps, no differences.
- **Not compared:** how the ticks fall in time, and what the original's
  drawing takes of the random numbers.

## Open questions

- How many pictures a second the original drew on a computer of its time,
  and so how many random numbers went between two steps.
