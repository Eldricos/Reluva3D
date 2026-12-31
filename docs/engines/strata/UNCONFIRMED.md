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
  ([gameplay.md](systems/gameplay.md#skills)). Merciless's 12 seconds
  before a monster comes back, and its bolts half as fast again, too.
- **The classic items' numbers.** A push wall's 60 units a second and
  128 back, the goggles' two minutes and the cloak's one, how wide a
  cloak throws aim, the pistol's cell of five shots a second, and the
  face's stages every 20 health are first tries, set by feel
  ([gameplay.md](systems/gameplay.md#items),
  [interface.md](systems/interface.md#the-status-bar)).
- **Crouching's, ladders' and swimming's numbers.** The crouch's 32
  high and half speed, the ladder's 150 units a second, its reach of 6
  and the third of the view looking down that climbs down, the swim's
  0.6 of the speed, its slow sinking and drag, and the 20 seconds of
  breath and 10 health a second without it, are first tries, set by
  feel ([gameplay.md](systems/gameplay.md#the-player)).
- **The marks' sizes.** A hole's 3 units, a scorch's quarter of the
  blast's reach and 48 at most, its darkness and ragged edge, and the 256
  kept, are set by eye ([gameplay.md](systems/gameplay.md#marks-on-the-walls)).
- **What breaks, and how easily.** The lamp's 10, the plant's 15 and the
  crate's 30 damage are set by feel, as the break sound is
  ([gameplay.md](systems/gameplay.md#what-breaks)).
- **The pack's sizes.** 8 kinds, 9 of each, and the field kit's 25
  health and shield charge's 10 seconds
  ([gameplay.md](systems/gameplay.md#the-pack)).
- **The script's limits.** 256 blocks, 256 variables, 65536 steps and
  a billion either way are set to be well past any map's script, not
  measured; an hour is the longest wait for the same reason
  ([script.md](formats/script.md#limits)).
- **Turrets' and drippers' numbers.** A turret's 1.5 radians a second
  and its health, a dripper's reach of 24 units, its acid's damage and
  its second and a half to fill again
  ([gameplay.md](systems/gameplay.md#monsters)).
- **Classic Rules' numbers.** Each monster's and treasure's points, a
  life each 40,000, 3 lives to start, the bonuses of 10,000 and of 500 a
  second under par, and the staff's 500 and −1000
  ([gameplay.md](systems/gameplay.md#score-and-classic-rules)).

## Settled

None yet.
