# Avoid the Noid: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **How often Noids come in.** The chances and speeds of the program's
  table are read as `0258:0145` uses them
  ([program.md](formats/program.md)). Counting them in the original over a
  few minutes would settle it; phase 4 of the [plan](PLAN.md) needs it.
- **What each effect is for,** but for effect 2, which was heard
  ([sounds.md](formats/sounds.md#behaviour)). Playing on into each would
  settle it.
- **AdLib drums, bends and songs without percussion.** This game's songs
  have none, so only other games' could settle it
  ([adlib-song.md](../../common/audio/adlib-song.md#sources-and-checks)).

## Seen running, not traced in the code

None yet.

## Inferred

- **What the Noids' rarer animations are,** by their pictures
  ([program.md](formats/program.md#animations)). The code that picks each,
  read in phase 4, settles it.
- **A held key repeats** as an AT keyboard's does by itself, after half a
  second and 10.9 times a second
  ([screens.md](systems/screens.md#open-questions)). DOSBox passes on the
  repeats of the computer it runs on. A real PC of the time would settle it.
- **Other releases hold the same kinds of files.** One that isn't listed is
  recognised by `NOID.EXE`, `MAN.XXZ` and `NOID.XXZ`, and the last two are
  taken to be packed as version 1.1's are ([packed.md](formats/packed.md)).
  A copy of another release would settle it.
- **This copy is as it was sold.** Its version 1.1 matches published notes
  on that version at every address compared
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#methods)), and its
  packed files their CRC-32s. The other four files, among them the program,
  were only compared with this one copy. A second copy would settle it.

## Guessed

None yet.

## Settled

- **What each of the player's animations is** (2026-12-25): read in the code
  that picks them, and those of walking and leaping seen running
  ([player.md](systems/player.md#animations)).
- **The fades' speed** (2026-12-25): measured in DOSBox
  ([screens.md](systems/screens.md#the-fades)).
