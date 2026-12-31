# Rogue Squadron 3D: unconfirmed items

What was seen or taken for granted in the survey and the trial
([PLAN.md](PLAN.md#the-gate)), and hasn't been checked against the
running original.

## Read from the code, not seen running

- **The joystick's choice.** The game looks for the registry's
  `JoystickGUID` among the controllers found, and takes the first without
  a match (`0x468f07`). A run with two controllers would confirm it.
- **A frame of no measured time counts as 1/60 of a second** (`0x431c20`).

- **When most force feedback effects play**
  ([force-feedback.md](systems/force-feedback.md#open-questions)): only
  the guns', the ground's and the crash's were seen to.

## Seen running, not traced in the code

- **The menus don't end when their window is closed**, and flight does.

## Inferred

- **What the fields of some files mean**, where their pages in
  [formats/](formats/) say so: the songs, the recorded flights and the
  medals' table the most.
- **New pilots lost their mouse settings only on some versions of
  Windows.** It depends on where a thread's stack begins
  ([controls.md](systems/controls.md#a-new-pilots-setup)). A pilot made on
  Windows 98 and one on Windows XP, their files compared, would settle it.
- **Flight the same at any frame rate.** One path was, at six rates from
  20 to 138 ([widescreen.md](systems/widescreen.md#the-time-of-a-frame)).
  Other craft, the enemies, and flying low over the ground weren't
  compared. A mission flown by hand at 30 and at 144 would settle it.
- **Nothing's missing at the sides in widescreen**
  ([widescreen.md](systems/widescreen.md#open-questions)). Flying past
  the edge of a town would show it.
- **The samples, the speech and the movies are as the game plays them.**
  The waveforms and the pictures have been looked at; nobody has listened
  to the sounds, or seen the movies beside the game's own.

## Guessed

- **Battle for Naboo has the same engine.** A look at a copy's program and
  files settles it.
- **The cursor's colours** ([bm.md](formats/bm.md)): blue first. The
  cursor seen in the game beside Reluva's reading settles it.

## Settled

- **The hard bank to the left** with mouse control on and nothing moved:
  a setting of the pilot's lost as the pilot was made
  ([controls.md](systems/controls.md#a-new-pilots-setup)).
- **A controller that's polled but doesn't steer:** a pilot made with none
  connected has it turned off, with nothing set on it.
- **The pointer off the screen** in the menus: the game puts its pointer
  where it likes, and Reluva took it to have started in a corner.
