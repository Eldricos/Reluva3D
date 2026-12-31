# Rogue Squadron 3D: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No CD to change:** an import holds the CD's files the game reads.
- **Force feedback without a direction:** a pad's rumble has the strength
  of the game's pushes, not where they come from. And the game doesn't
  hold the stick while it shoves it, since it doesn't
  ([force-feedback.md](systems/force-feedback.md#in-reluva)).
- **No Glide:** the program finds no 3dfx card, and draws through Direct3D
  ([PLAN.md](PLAN.md#decisions)).

## Bugs fixed

- **A new pilot has every setting.** The game fills them in from its
  defaults by a routine that can lose them, the mouse's sensitivity among
  them, and the ship then banks hard to the left. In Reluva it doesn't
  ([controls.md](systems/controls.md#a-new-pilots-setup)).
- **A controller can be connected later.** A pilot made without one has it
  turned off and nothing set on it, so to the game Reluva always has one
  connected.

## Not yet as the original

- Nothing known.

## Additions outside the game

- **The 3D on the graphics card**, larger and smoothed, as the player
  chooses. A few pixels in ten thousand differ from software's at the same
  size ([widescreen.md](systems/widescreen.md#in-reluva)).
- **Widescreen:** flight on a wider screen, its gauges at the edges. The
  menus stay 4:3. Only for version 1.3.
- **Flight's frame rate:** 30, 60, 120 or 144 a second at most.
- **The launcher's pause** stops the game anywhere, its menus too.
- **Game Controls:** any of the flight's actions on any key, mouse or
  controller input, for every pilot, in place of the pilot's own
  ([controls.md](systems/controls.md#in-reluva)). The game's *Controls*
  menu still shows the pilot's.
- **F12 is Reluva's screenshot.** It was the game's own, which wrote a
  `snap_000.bmp` in its folder. With Reluva's on another key, F12 is the
  game's again, and the picture goes to the save folder.
