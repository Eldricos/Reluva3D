# Strata: unconfirmed items

Strata has no original to check it against: what its pages say is what
its code does, and the tests check it ([TESTING.md](TESTING.md)). What's
listed here is what hasn't been tried by hand, in a window, yet.

## Read from the code, not seen running

- **Sound and music.** The mixer gets every sound at its place in the
  world, and each map's music is composed or loaded
  ([content.md](systems/content.md)); the tests run with no sound out, so
  they haven't been listened to. A playthrough by hand with speakers
  would settle it.
- **A gamepad.** Its sticks and buttons are bound
  ([interface.md](systems/interface.md#controls)), but no pad has been
  tried.
- **The launcher's focus pause.** The game is timed by the system's
  clock, so it should stop and go on cleanly; it hasn't been tried.

## Seen running, not traced in the code

None: every view the tests and the tour draw comes from code of Reluva's
own.

## Inferred

None.

## Guessed

- **How hard the skills are.** Monsters' health, damage and reaction
  times, and the ammunition on the demo's maps, are first tries; a few
  playthroughs at each skill would settle them
  ([gameplay.md](systems/gameplay.md#skills)).

## Settled

None yet.
