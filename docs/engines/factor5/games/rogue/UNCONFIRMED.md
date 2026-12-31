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

- **The menus don't end when their window is closed**, and flight does.

## Inferred

- **What each kind of file holds**, where
  [data-dat.md](formats/data-dat.md) and [bundle.md](formats/bundle.md)
  don't mark it confirmed. Reading every file of a kind settles it.
- **New pilots lost their mouse settings only on some versions of
  Windows.** It depends on where a thread's stack begins
  ([controls.md](systems/controls.md#a-new-pilots-setup)). A pilot made on
  Windows 98 and one on Windows XP, their files compared, would settle it.
- **Flight the same at any frame rate.** The game measures each frame's
  time, which suggests it; flying one path at two rates would settle it.

## Guessed

- **Battle for Naboo has the same engine.** A look at a copy's program and
  files settles it.

## Settled

- **The hard bank to the left** with mouse control on and nothing moved:
  a setting of the pilot's lost as the pilot was made
  ([controls.md](systems/controls.md#a-new-pilots-setup)).
- **A controller that's polled but doesn't steer:** a pilot made with none
  connected has it turned off, with nothing set on it.
- **The pointer off the screen** in the menus: the game puts its pointer
  where it likes, and Reluva took it to have started in a corner.
