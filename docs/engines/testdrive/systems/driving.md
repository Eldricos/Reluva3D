# Test Drive: driving

> **Status:** not started · **Code:** none yet · **Checked against:** the original's driving run alone · **Confidence:** from the code unless marked

## Overview

From the car's seat, up a cliff road with traffic both ways, five stages
long with a gas station between each. There's no gearbox to help, and an
engine that's revved too far blows.

## How it works

### The clock

The timer chip is set to 100 ticks a second (divisor `0x2e97`), and while
driving each tick goes to `0x3b1f`:

- It passes the tick on to the sound ([sound.md](sound.md)).
- On every tick the engine's note moves towards the revs, by up to 64.
- On every eighth, 12.5 times a second, everything else moves: the keys,
  the gears, revs and speed, the car's place, the traffic and the police.
- Nothing moves while the game is paused, or once the car is wrecked.

The screen is drawn by a loop of its own (`0x1e22`) from a copy of the
state (`0x2013`), as often as the computer can, without waiting for the
screen. How fast that is doesn't change the driving.

### Speed and revs

The speed's high byte (`DS:0x928`) is miles an hour: the Corvette's
dashboard shows it as digits, beside `mph` (`0x385d`). The revs
(`DS:0x91b`) are a minute's.

### The road

The car's place is a stretch of the stage's road and how far into it, of
90 ([tdega-exe.md](../formats/tdega-exe.md#the-roads)). A new stretch gives
its curve, which pushes the car across the road, and what stands or lies
there.

### The end of a stage

`DS:0x929` is 0 while driving, 1 when the player leaves, 2 at the road's
end, and 3 when the car has crashed or its engine has blown. The player
starts with 5 lives (`DS:0x78e6`).

### Random numbers

They come from a table of 256 bytes in the program, read in order
(`0x8baf`), so a drive with the same keys at the same ticks is the same
drive.

## In Reluva

Not done yet.

## Sources and checks

- **Where the facts come from:** the program from `0x3b1f`.
- **How it was checked:** the original's own tick, run alone with scripted
  keys, gives the same gears, revs, speed and place each time
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)).

## Open questions

- How the police and the traffic decide.
