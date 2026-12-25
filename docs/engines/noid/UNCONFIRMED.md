# Avoid the Noid: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The joystick held part of the way over**
  ([controls.md](systems/controls.md)). DOSBox works its joystick by keys all
  the way over; a real one, or a controller DOSBox can see, would settle it.
- **AdLib drums, bends and songs without percussion.** This game's songs
  have none, so only other games' could settle it
  ([adlib-song.md](../../common/audio/adlib-song.md#sources-and-checks)).

## Seen running, not traced in the code

- **How fast a stopped song's notes die away.** In DOSBox 0.74-3 they take
  about twice as long as in Reluva. The game writes the same to the card's
  chip in both, so it's the two emulated chips that differ; Reluva's,
  [Nuked OPL3](../../common/audio/fm.md), is worked out from the real one's
  die. A recording of a real AdLib would settle it.

## Inferred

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

- **F6, and how long the game waits in place of a sampled sound**
  (2026-12-25): seen in the original's memory, and in a film
  ([sound.md](systems/sound.md#sources-and-checks)).
- **Ctrl-J and the cheats Reluva has** (2026-12-25): seen in the original's
  memory ([controls.md](systems/controls.md#sources-and-checks)).
- **What each sampled effect is for** (2026-12-25): heard in films of the
  original, each where the code plays it
  ([sounds.md](formats/sounds.md#behaviour)).
- **How often Noids come in** (2026-12-25): in films of the original with a
  known seed, the same Noids come at the same frames as in Reluva
  ([noids.md](systems/noids.md#sources-and-checks)).
- **What the Noids' rarer animations are** (2026-12-25): read in the code
  that picks them, and seen, the plane's and the balloons' too
  ([noids.md](systems/noids.md#what-each-does)).
- **What each of the player's animations is** (2026-12-25): read in the code
  that picks them, and those of walking and leaping seen running
  ([player.md](systems/player.md#animations)).
- **The fades' speed** (2026-12-25): measured in DOSBox
  ([screens.md](systems/screens.md#the-fades)).
