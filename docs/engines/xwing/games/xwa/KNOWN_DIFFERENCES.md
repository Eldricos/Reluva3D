# X-Wing Alliance: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No CD to change:** an import holds both CDs' speech and movies.
- **A joystick is always there**, and the original's needn't be: the
  mouse or the arrow keys fly where there's no controller
  ([systems/controls.md](systems/controls.md)).
- **A controller's triggers fire and roll** instead of moving the
  throttle.

## Bugs fixed

None yet.

## Not yet as the original

- **Multiplayer over TCP/IP only,** and only between copies of Reluva;
  not by IPX, modem or serial cable
  ([systems/multiplayer.md](systems/multiplayer.md)).
- **No centring spring** from a pad's rumble, whose motors only shake; a
  force feedback stick is given it
  ([systems/controls.md](systems/controls.md#its-forces)).

## Additions outside the game

- **Every command of flight can be moved** to any key, mouse or
  controller input ([systems/controls.md](systems/controls.md#changing-the-controls));
  the original's keys are fixed.
- **The 3D on the graphics card**, off unless chosen: drawn up to four
  times as large, smoothed, and in widescreen
  ([systems/hosting.md](systems/hosting.md#on-the-graphics-card)). It's
  drawn half a pixel of the game's further up and left than Direct3D
  would, so that text stays sharp.
