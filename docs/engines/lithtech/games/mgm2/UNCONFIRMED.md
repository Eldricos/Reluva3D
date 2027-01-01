# Mini Golf Master 2: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The original holds a ball at a corner too.** Its code does so at 60
  frames a second in the emulator. Straight putts at the wedge of Wood Ridge
  A's eighth hole, on Windows with a 60 Hz display, would settle it
  ([running.md](systems/running.md#a-ball-held-at-a-corner)).

## Seen running, not traced in the code

- **The pointer's speed,** which is the emulated mouse's: a count to a pixel
  of the window. The original beside it would settle it
  ([running.md](systems/running.md#the-pointer)).
- **The software renderer's sky shows its edges:** straight seams where two
  sides of its box meet. The original with `Soft.ren` would show whether
  it has them ([running.md](systems/running.md#the-two-renderers)).

## Inferred

- **The engine is KISS: Psycho Circus's version.** That game's names are
  all through this one's files. A copy of its programs would settle it
  ([files.md](formats/files.md#leftovers)).
- **The original can lose a request between its threads too,** and stop as
  a hole loads. The code allows it on any machine. A report of it, or many
  starts on Windows, would settle it
  ([running.md](systems/running.md#a-request-lost-between-two-threads)).
- **A ball can bounce for ever in the original too,** on a machine that draws
  some 9 frames a second. The same putts on one that slow would settle it
  ([running.md](systems/running.md#a-ball-that-bounces-for-ever)).
- **`Music.rez` and the movies aren't missed.** They're named but not on
  the CD. The original running would show whether anything is lost
  ([files.md](formats/files.md#named-but-not-there)).

- **A model moves evenly between two keys** in the data viewer. The flag
  of a hole beside the original's, frame by frame, would settle it
  ([abc.md](formats/abc.md#behaviour)).

## Guessed

- **`MEDIEVILLE-10.DAT` is one of the Lost Holes.** It belongs to no
  course. A Random course that shows it would settle it
  ([dat.md](formats/dat.md#open-questions)).

## Settled

- **The ball's roll at 60 frames a second** is the original's, and so are the
  power meter's speed, the music's and the balance of the sound: the same
  putt measured in a recording of the original
  ([running.md](systems/running.md#beside-the-original)).
