# Star Wars: Starfighter: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The original's launcher** (`Starfighter.exe`) and controller set-up
  (`Mapper.exe`) aren't run: Reluva's own launcher starts the game, and its
  *Game Controls* changes the keys and buttons
  ([controls.md](systems/controls.md)).
- **3D drawn by the GPU** differs from the processor's drawing by rounding
  ([directx.md](../../common/x86/directx.md#drawing-on-the-gpu)). Which is
  nearer to a graphics card of the time isn't known.
- **Losing focus pauses the game**, unless Reluva's setting is off.

## Bugs fixed

None yet.

## Not yet as the original

- **Rolling, boosting and braking by a stick or trigger** are all or
  nothing. The original's set-up could give each an axis (`AxisRoll`,
  `AxisBoostBrake`); how the game numbers those isn't known.

## Additions outside the game

- **More inputs for an action:** several at once, the mouse's wheel, a key
  with Ctrl, Shift or Alt, and a direction of a stick or the mouse.
- **Widescreen, larger pictures and smoothing**, and menus and movies as
  large as the missions ([graphics.md](systems/graphics.md#in-reluva)).
  *Resolution* at 640x480, with the other two off, is the game's own.
- **Pause/Break** stops the game anywhere, where it's turned on in Game
  Settings.
