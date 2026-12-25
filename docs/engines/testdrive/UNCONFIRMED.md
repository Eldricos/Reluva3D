# Test Drive: unconfirmed items

What Reluva does that hasn't been checked against the running original, and
what its pages say that the rest of the engine will rest on.

## Read from the code, not seen running

- The driving's clock: 100 ticks a second, the simulation on every eighth
  ([driving.md](systems/driving.md)). A recording with a stopwatch, or a
  trace of the timer, would settle it.
- That potholes, oil, gravel and rocks do nothing
  ([driving.md](systems/driving.md#potholes-and-the-like)). Driving over
  one in the running original would.
- How long the windscreen takes to break
  ([road-drawing.md](systems/road-drawing.md#after-a-wreck)): as long as the
  computer takes to draw it seven times. A recording from a computer of
  the time would.
- How long the changes of picture took at the gas station and after the last
  car ([screens.md](systems/screens.md#the-originals-own-mistakes)): as long
  as the computer took to draw them. The same recording would.
- How the sound came out of a real speaker
  ([sound.md](systems/sound.md)): only what the program gives it has been
  compared. A recording would.

## Seen running, not traced in the code

None yet.

## Inferred

- That the release is 1.1, and that a copy with its disk check whole is
  recognised as it ([README.md](README.md#the-release)). A listing of
  1.0's files, and the size and hash of an unaltered `TDEGA.EXE`, would
  settle both.

## Guessed

- That the wheel's way of following the player's, and what's bound to a pad to
  begin with, suit the hand ([controls.md](systems/controls.md#in-reluva)).
  They've been tested only with made-up controllers. Driving with real ones
  would settle it.

## Settled

| Date | What | How |
|---|---|---|
| 2026-12-25 | The mirror's shape is an outline, seen through where it's 15 ([pes.md](formats/pes.md#ways-of-drawing)) | The program's drawing, and all 447 pixels of its frame the same on the original's screen |
| 2026-12-25 | How the car drives, and how the traffic and the police decide ([driving.md](systems/driving.md)) | The original's code, run alone, gives the same numbers as Reluva's at each of 582,123 steps |
| 2026-12-25 | O has the joystick move the gear lever itself ([controls.md](systems/controls.md)) | The same |
| 2026-12-25 | The roads' slopes, and what signs stand where ([road-drawing.md](systems/road-drawing.md)) | The original's drawing, run alone, gives the same pictures as Reluva's at each of 339,995 steps |
| 2026-12-25 | D keeps the gear lever in sight ([dashboard.md](systems/dashboard.md#the-gear-lever)) | The same |
| 2026-12-25 | How the picture on a car's page moves, and drives off ([screens.md](systems/screens.md#a-car-driving-off)) | The original, run in an emulator, shows the same pictures at the same ticks as Reluva |
| 2026-12-25 | The screens around the driving, the points and the names ([screens.md](systems/screens.md)) | The same, over 60 runs by a made-up player |
| 2026-12-25 | What the speaker plays, and that Ctrl-Q turns it off and Ctrl-S on ([sound.md](systems/sound.md)) | The original's own code gives the speaker the same notes as Reluva's at every tick, on the screens and over all 100 drives |
| 2026-12-25 | The speed's high byte is miles an hour ([driving.md](systems/driving.md#numbers)) | The Corvette's digits show it as it is |
