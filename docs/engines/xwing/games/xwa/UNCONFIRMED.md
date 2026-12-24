# X-Wing Alliance: unconfirmed items

What was seen or taken for granted in the survey and the trial
([PLAN.md](PLAN.md#the-gate)), and hasn't been checked against the
running original.

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

- **Blue striped bars** in flight, drawn by the software renderer at
  1024 by 768 and larger. The black gaps beside them are the game's own
  ([systems/hosting.md](systems/hosting.md#drawing)); the original drawing
  in software at such a size would settle whether these are.
- **The panels stay purple in software** whatever *HUD Color* is chosen,
  where Direct3D's take the colour. The same picture would settle it.
- **Empty space is a very dark blue in patches** (0, 0, 8 of 255), by both
  renderers, where a recording of the original shows black. The game's
  own drawing in 16 bits, lost in the recording, or the emulator's: a
  screenshot of the original would settle it.

## Inferred

- **The keypad's 1 as the rudder hard left, and its 3 as hard right**
  ([systems/controls.md](systems/controls.md#the-games-keys)). Flying with
  them settles it.
- **What's marked so in the pages of [formats/](formats/)**, each with
  what would settle it there or in the program's code that uses it.

## Guessed

None yet.

## Settled

By a recording of the original ([TESTING.md](TESTING.md#against-a-recording)):

- **Lines spreading from the ship** in the briefings, and the black box
  left for a moment as it goes, are the game's own.
- **The briefings' button labels** follow the pointer and are whole, in
  the original and in Reluva.
- **The target display is an empty panel** with no target chosen.
- **Direct3D's picture is darker** than the software renderer's
  ([systems/hosting.md](systems/hosting.md#drawing)).

By running and tracing:

- **CD 2 is put in the drive as a battle asks for it:** battle 1's first
  mission opens the speech of its briefing and of its flight, which only
  CD 2 has, and the game never asks for a disc (December 2026,
  `xwing.gamedata.campaign`).
- **White surfaces through Direct3D** came from the emulator: a texture
  set again after a draw without one was left out, once a program had
  chosen how textures blend. The textures' size had no part in it, as
  tracing each draw's render states showed
  ([directx.md](../../../../common/x86/directx.md)).
