# Mini Golf Master 2: unconfirmed items

What Reluva does that hasn't been checked against the running original.
Reluva doesn't play the game yet, so what's here is what the pages say and
the coming phases rest on.

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

- **The panels under the course flicker** between an older picture and the
  latest, in the emulator. A trace of what the renderer copies as it flips
  would settle whose fault it is
  ([running.md](systems/running.md#open-questions)).
- **The menu's pointer stays near the screen's left edge,** in the emulator
  ([running.md](systems/running.md#open-questions)).

## Inferred

- **The engine is KISS: Psycho Circus's version.** That game's names are
  all through this one's files. A copy of its programs would settle it
  ([files.md](formats/files.md#leftovers)).
- **The original can lose a request between its threads too,** and stop as
  a hole loads. The code allows it on any machine. A report of it, or many
  starts on Windows, would settle it
  ([running.md](systems/running.md#a-request-lost-between-two-threads)).
- **`Music.rez` and the movies aren't missed.** They're named but not on
  the CD. The original running would show whether anything is lost
  ([files.md](formats/files.md#named-but-not-there)).

## Guessed

- **`MEDIEVILLE-10.DAT` is one of the Lost Holes.** It belongs to no
  course. A Random course that shows it would settle it
  ([dat.md](formats/dat.md#open-questions)).

## Settled

None yet.
