# Elite Force: force feedback

> **Status:** done · **Code:** `src/engines/idtech3/raven/feel_forces.cpp`, `src/common/gamepad_effect.cpp`, `src/backends/platform/sdl3/sdl_controller.cpp` · **Checked against:** `stvoy.exe` 1.10's and `jk2sp.exe` 1.02a's code · **Confidence:** from the code unless marked

## Overview

Elite Force's single player (`stvoy.exe`) gives forces to a force
feedback joystick or mouse as the player fires, runs out of ammunition,
and so on, and holds the stick centred with a spring. Jedi Outcast's
single player has the same code until 1.02a; its 1.03 patch replaced it
([jk2's page](../../jk2/systems/force-feedback.md)). Holomatch has none.

The engine talks to Immersion's `FFC10.dll` (its FEELit classes, whose
exported names give the methods). The effects aren't files: the engine
builds 32 from numbers in its own code. Addresses below are Elite
Force's, then Jedi Outcast 1.02a's.

## How it works

### Starting and stopping

- **Started with input** (`IN_Init`, 0x430be0 / 0x43f770): at start-up
  and on `in_restart`; shut down at the end of `IN_Shutdown`. Nothing
  happens at level changes or pauses, and there's no work each frame.
- **Start** (0x441090 / 0x44ecc0) prints
  `\n^5------- Force Feedback Initialization -------\n`, registers the
  commands below, then, with `use_ff` 0, `...inhibited, not
  initializing\n\n` and stops there. Otherwise `Creating feedback
  device:\n`, the FEELit mouse looked for first, then a DirectInput
  device: `...no feedback devices found`, `...found FEELit Mouse` or
  `...found feedback device`; then `...device return spring ok` or
  `...(no device return spring)`.
- **Shutdown** (0x441430 / 0x44f050), if there was a device or spring:
  `\n^5------- Force Feedback Shutdown -------\n`, `...closing return
  spring`, `...closing feedback device`.

### Cvars and commands

| Name | Default | |
|---|---|---|
| `use_ff` | `"0"`, archived | 0 (read as a float) mutes play; looked at each call |
| `ff_defaultTension` | `"1"`, archived | the spring's tension, 0-3 |
| `js_ffmult` | `"3.0"`, archived | every magnitude's multiplier, read as an effect is made (registered by `IN_Init`, 0x430b7d / 0x43f70d) |

- **`ff_usejoy`** and **`ff_usemouse`** are commands, not cvars: they
  start force feedback again, the joystick alone or the mouse first.
- **`ff_tension <0..3>`**: the wrong count prints
  `ff_tension <tension [0..3]> (default = 1)`, out of range
  `ff_tension <tension [0..3]>`, no spring `No spring device`; else
  `Setting tension %d`, kept in `ff_defaultTension` and applied.
  Tensions are stiffnesses 0, 1000, 5000, 10000.
- **`ff_spring <0..10000>`**: sets the stiffness (not kept):
  `ff_spring <0..10000>`, `No spring device` or `Setting spring to %d`.
- **`ff_play <n>`** or **`ff_play name "fxname"`**: plays an effect by
  number or (ignoring case) name, printing `Playing FFFX # %d...(%s)`.
  A wrong count prints
  `ff_play <n> (where n = 0..31)\t||\tff_play name "fxname"`; `name`
  with the wrong count prints the same with `0..0`, as the original
  gives 0 and 31 to a single `%d`. Unknown names do nothing.

### The spring

The return spring (0x4417c0 / 0x44f3d0) centres the stick on both
axes. A stiffness other than 0 starts it if it isn't running, else
changes it; 0 stops it. The "started" mark isn't cleared at shutdown,
so after a restart a running spring is changed, never started again.
Each play sets the tension again from `ff_defaultTension`.

### Slots and play

Four slots (0x9c7424 / 0x12dbe98), each holding one effect of up to
three parts; 33 marks an empty one.

- **Play** (0x441560 / 0x44f180, then the tension): needs a device, an
  effect 0-31 and `use_ff`. The slot already holding it is started
  again from the start; else the first slot whose effect has ended is
  emptied and used, else the first empty one, else slot 1's is stopped
  and replaced. A part the device can't make leaves the slot empty
  (0x450c54 in Jedi Outcast). Each part plays once.
- **Ensure playing** (0x4414f0 / 0x44f110): nothing if its slot is
  playing; started again (without the tension) if it's held but ended;
  played if no slot holds it.
- **Stop** (0x441780 / 0x44f390) stops the slots holding it, which keep
  it; it doesn't look at `use_ff`. **Stop all** (0x441750 / 0x44f360)
  stops every slot.
- A slot is playing while any part's status says so.

### The client game's calls

Elite Force's 34-37, Jedi Outcast 1.02a's 35-38: play, ensure playing,
stop, stop all; each returns 0
([sp-interface.md](sp-interface.md)). What the client games play:

- **Elite Force** (play 0x20032d70): on weapon fire (0x20036f80), for
  **every** entity firing, not only the player; out of ammunition (24)
  for the player alone. The phaser, the Dreadnought's primary fire, the
  assimilator and the drill play nothing while their beam is on, but
  the Dreadnought ensures 20. Its Pmove stops all (0x20011759) when
  attack isn't held, or there's no ammunition, if the tetrion or
  Dreadnought is held or a firing flag was set.
- **Jedi Outcast 1.02a** (play 0x20045a40): fire and alt fire for the
  player alone (0x2004d690); the saber not while its beam flag is set;
  out of ammunition (24).

### The effects

Made with FFC10's periodic and constant classes, polar directions.
Magnitudes 0-10000 times `js_ffmult`, made whole and not limited;
periods and durations in ms; angles in hundredths of a degree, from
north; envelopes as attack level / attack µs / fade level / fade µs.
Sine (Sin), square (Sq), sawtooth down (SawD), constant (Const).

| # | Name | Parts: kind magnitude, period, duration, angle (offset; envelope) |
|---|---|---|
| 0 | RandomNoise | Sq 7500, 95, 10000, 0; SawD 8300, 160, 10000, 9000; Sq 8300, 34, 10000, 31000 |
| 1 | AircraftCarrierTakeOff | Const 10000, 2500, 0 (0/600000/0/750000) |
| 2 | BasketballDribble | Const 5000, 150, 18000 (0/40000/0/30000) |
| 3 | CarEngineIdle | Sin 2500, 50, 10000, 0 |
| 4 | ChainsawIdle | Sq 3600, 60, 1000, 9000; Sq 4000, 100, 1000, 18000 (4000) |
| 5 | ChainsawInAction | Sq 6700, 60, 1000, 9000; Sq 5000, 100, 1000, 18000 (5000); Sq 10000, 340, 1000, 18000 (4000) |
| 6 | DieselEngineIdle | SawD 2000, 250, 10000, 18000; Sin 4000, 125, 10000, 18000 (1500) |
| 7 | Jump | Sq 5000, 500, 300, 18000 |
| 8 | Land | Sq 1000, 750, 250, 0 (6000/200000/3000/50000) |
| 9 | MachineGun | Sq 3500, 70, 1000, 0 (2500) |
| 10 | Punched | Sq 8000, 130, 70, 0 (0/0/0/50000) |
| 11 | RocketLaunch | Const 10000, 400, 18000 (0/200000/0/0); Const 10000, 1000, 0 (0/300000/0/100000) |
| 12 | SecretDoor | Const 10000, 400, 0 (0/400000/0/0) |
| 13 | SwitchClick | Const 7000, 50, 18000 |
| 14 | WindGust | Sin 6000, 1000, 500, 18000 |
| 15 | WindShear | SawD 10000, 80, 2000, 0 (0/1500000/0/500000) |
| 16 | Pistol | Sq 8500, 130, 50, 0 |
| 17 | Shotgun | Sq 6000, 100, 100, 18000; Const 7000, 300, 0 (0/100000/0/100000) |
| 18 | Laser1 | Sin 6000, 25, 1000, 18000 (2000) |
| 19 | Laser2 | Sin 5000, 25, 1000, 0 (3000) |
| 20 | Laser3 | Sin 5000, 25, 1000, 9000 |
| 21 | Laser4 | Sin 7000, 25, 1000, 9000 |
| 22 | Laser5 | Sin 5000, 25, 1000, 0 |
| 23 | Laser6 | Sin 5000, 25, 1000, 0 (2000) |
| 24 | OutOfAmmo | Const 6000, 10, 18000 |
| 25 | LightningGun | Sin 1500, 250, 1000, 18000; Sin 6000, 50, 1000, 0 |
| 26 | Missile | Const 10000, 250, 0 (0/500000/0/200000) |
| 27 | GatlingGun | SawD 6000, 100, 1000, 0 (1000) |
| 28 | ShortPlasma | Const 0, 250, 0 (7000/250000/0/0); Sin 5000, 30, 250, 0 (0/0/0/250000) |
| 29 | PlasmaCannon1 | Sq 5000, 500, 400, 18000 (-5000); Sin 6000, 30, 250, 0 (0/250000/0/0) |
| 30 | PlasmaCannon2 | Sq 4000, 1000, 800, 18000 (-4000); Sin 8000, 35, 500, 0 (0/500000/0/0) |
| 31 | Cannon | Sq 8000, 100, 100, 18000; Const 10000, 300, 0 (0/100000/0/100000) |

A constant's columns are magnitude, duration, angle. The builder is
0x4418c0 / 0x44f4d0 (one case each, 0x441901-0x442f5f /
0x44f511-0x450b34); the names' table is at 0x4a0f90 / 0x4e0ba0.

## In Reluva

`raven::FeelForces` does it for Elite Force and Jedi Outcast 1.02a,
with the same slots, commands, messages and table. The single player
page starts it as it's shown and on `in_restart`, and the game host
passes the client game's calls to it.

The device is the controller `System::readGamepad` gives, when it can
take forces; there's no FEELit mouse. Each part becomes a
`GamepadEffect` (`src/common/gamepad_effect.h`): its levels over 10000,
limited to the device's most *(inferred)*. The SDL backend plays them
as SDL haptic effects where the device has that wave; a pad that only
rumbles feels their strength instead, and has no spring. The spring
goes through `System::setGamepadForce`.

## Sources and checks

- **Where the facts come from:** `stvoy.exe` 1.10's and `jk2sp.exe`
  1.02a's code at the addresses above; their client games' DLLs;
  `FFC10.dll`'s exports for the methods' names.
- **How it was checked:** the effects' table read from both programs'
  code (Land checked by hand against Jedi Outcast's); unit tests
  (`idtech3.unit.input`, "feel forces"). Not checked on a force feedback
  device against the original.

## Open questions

- How a device takes magnitudes over 10000 (`js_ffmult` 3 takes most
  past it); Reluva takes them as its most.
