# Rogue Squadron 3D: unconfirmed items

What was seen or taken for granted in the survey and the trial
([PLAN.md](PLAN.md#the-gate)), and hasn't been checked against the
running original.

## Read from the code, not seen running

- **The joystick's choice.** The game looks for the registry's
  `JoystickGUID` among the controllers found, and takes the first without
  a match (`0x468f07`). A run with two controllers would confirm it.
- **A frame of no measured time counts as 1/60 of a second** (`0x431c20`).

## Seen running, not traced in the code

- **The hard bank to the left** with mouse control on and nothing moved.
  Turning it off with Ctrl-M ends it. The game asks for the mouse's
  relative movement, and gets none, so the turn comes from somewhere else.
- **A controller that's polled but doesn't steer**, with Ctrl-J or
  without. The pilot was made with no controller there, which may matter.
- **The pointer off the screen** in the menus after the mouse moves.

## Inferred

- **What each kind of file holds**, where
  [data-dat.md](formats/data-dat.md) and [bundle.md](formats/bundle.md)
  don't mark it confirmed. Reading every file of a kind settles it.
- **Flight the same at any frame rate.** The game measures each frame's
  time, which suggests it; flying one path at two rates would settle it.

## Guessed

- **Battle for Naboo has the same engine.** A look at a copy's program and
  files settles it.

## Settled

None yet.
