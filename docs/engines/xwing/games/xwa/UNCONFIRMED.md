# X-Wing Alliance: unconfirmed items

What was seen or taken for granted in the survey and the trial
([PLAN.md](PLAN.md#the-gate)), and hasn't been checked against the
running original.

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

- **A clipped label at the bottom left of the briefings**, only its end
  showing. A screenshot of the original's briefing would settle whether
  it's the game's own.
- **Lines spreading from the ship** in the briefing's wireframe
  animation: the game's own, or a fault of the emulator's. The same
  screenshot would settle it.
- **The target display is an empty purple panel** with no target chosen.
- **Direct3D's darker picture**: the hangar's floor averages 78 of 255
  where the software renderer's averages 104, at the same brightness
  setting ([systems/hosting.md](systems/hosting.md#drawing)). A screenshot
  of the original drawing by Direct3D would settle whether it's the
  game's own.

## Inferred

- **The keypad's 1 as the rudder hard left, and its 3 as hard right**
  ([systems/controls.md](systems/controls.md#the-games-keys)). Flying with
  them settles it.
- **What's marked so in the pages of [formats/](formats/)**, each with
  what would settle it there or in the program's code that uses it.

## Guessed

None yet.

## Settled

- **CD 2 is put in the drive as a battle asks for it:** battle 1's first
  mission opens the speech of its briefing and of its flight, which only
  CD 2 has, and the game never asks for a disc (December 2026,
  `xwing.gamedata.campaign`).
- **White surfaces through Direct3D** came from the emulator: a texture
  set again after a draw without one was left out, once a program had
  chosen how textures blend. The textures' size had no part in it, as
  tracing each draw's render states showed
  ([directx.md](../../../../common/x86/directx.md)).
