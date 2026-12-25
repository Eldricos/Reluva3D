# Test Drive: unconfirmed items

What Reluva does that hasn't been checked against the running original.
While the game can't be played, this also lists what its pages say that
the engine will rest on.

## Read from the code, not seen running

- The driving's clock: 100 ticks a second, the simulation on every eighth
  ([driving.md](systems/driving.md)). A recording with a stopwatch, or a
  trace of the timer, would settle it.
- The roads and their kinds
  ([tdega-exe.md](formats/tdega-exe.md#the-roads)). Drawing a stage and
  comparing it with the original's would.
- How the picture on a car's page moves, and drives off
  ([car-text.md](formats/car-text.md)). A recording of the page would.
- Ctrl-S and Ctrl-Q for the sound, and O for the joystick's gear lever
  ([controls.md](systems/controls.md)). Trying them would.

## Seen running, not traced in the code

None yet.

## Inferred

- That the release is 1.1, and that a copy with its disk check whole is
  recognised as it ([README.md](README.md#the-release)). A listing of
  1.0's files, and the size and hash of an unaltered `TDEGA.EXE`, would
  settle both.

## Guessed

None yet.

## Settled

| Date | What | How |
|---|---|---|
| 2026-12-25 | The mirror's shape is an outline, seen through where it's 15 ([pes.md](formats/pes.md#ways-of-drawing)) | The program's drawing, and all 447 pixels of its frame the same on the original's screen |
| 2026-12-25 | The speed's high byte is miles an hour ([driving.md](systems/driving.md#speed-and-revs)) | The Corvette's digits show it as it is |
