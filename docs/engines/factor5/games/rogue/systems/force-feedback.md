# Rogue Squadron 3D: force feedback

> **Status:** partial · **Code:** `src/engines/factor5/host/force_library.cpp`, `src/emulation/x86/directx/dinput_forces.cpp` · **Checked against:** the retail `Rogue Squadron.EXE`, version 1.3, and its `IFORCE2.DLL`: their code, and both runs in Reluva · **Confidence:** from the code, unless marked

## Overview

The game shoves a force feedback joystick when it fires, is hit, crashes
and more. The effects are in [`BUNDLE.003`](../formats/force-effects.md);
Immersion's `IFORCE2.DLL` makes them on DirectInput's device, and the game
starts them. Reluva stands in for the library and the device, and gives
the forces to the player's pad as rumble or to a wheel's motor. Nobody
has felt it yet.

Addresses are release 1.3's.

## How it works

### Whether it's on

- As it starts, the game takes each joystick exclusively and asks for its
  effects (`0x585230`). One without force feedback turns them off
  (`0x7acfa8`, `0x4da20b`).
- With one, the pilot's own setting decides: the last of the controller's
  six ([controls.md](controls.md#what-does-what)), *Force Feedback* in the
  *Controls* menu.
- A new pilot has it on if the joystick has force feedback, off
  otherwise (`0x4dcd24`). *(confirmed)*: pilots made in Reluva with and
  without.

### The library

| Function | What it does |
|---|---|
| `_IFLoadProjectFile@8` | Reads a file for a device; 0 if it can't |
| `_IFCreateEffects@12` | Makes a named effect, a compound's several: a list of them ended by 0, and how many; 0 if one can't be made |
| `_IFReleaseEffects@8` | Lets such a list go; 1 |
| `_IFReleaseProject@4` | Lets the file go, and all that was made of it; 1 |

### When each plays

As a craft begins a mission the game makes the first effect of each of six
kinds (`0x4de0e0`), and changes one for another of its kind when it needs
it. One of a kind plays at a time. It sets an effect's strength, direction
or time as it starts it (`0x4de1dd`).

| Number | Effect | When |
|---|---|---|
| 0 | `GForce` | While flying, a pull to the middle (`0x41a1c5`) |
| 1, 2 | `Acceleration2` | Speeding up and slowing down |
| 3, 4, 5 | `StartSpecial`, `EndSpecial`, `Special_Y` | The craft's *special*: its wings opened, a burst of speed |
| 6, 7 | `StartSpecial_V`, `EndSpecial_V` | The same in another craft: the V-wing *(guessed)* |
| 8 | `PrimaryWeapon` | A shot *(confirmed)* |
| 9 | `SecondaryWeapon` | A shot of the secondary weapon |
| 10, 11 | `ActivateTow`, `ReleaseTow` | The tow cable (`0x41bdc4`) |
| 12 | `EnemyFire2` | Hit by a shot, the stronger the more it harms (`0x413cd9`) |
| 13 | `GndCollision` | The ground hit, the stronger the faster (`0x40fee1`) *(confirmed)* |
| 14 | `ObjCollision` | Something else hit (`0x40fea9`) |
| 15 | `DevSuck` | Drawn in, at three strengths (`0x411244`) |
| 16 | `Shockwave` | A blast (`0x4144f1`) |
| 17 | `Crashing` | Falling, shot down (`0x412d15`) |
| 18 | `Exploding` | The end, 1.2 seconds of it (`0x412896`) *(confirmed)* |

`EnemyFire` and `Acceleration` are never asked for. The file's other six
are parts of compounds.

### The stick held

A shoved stick would steer the ship. So while some effects play, for up to
3 seconds, the game limits how far the stick steers (`0x4de6de`). Its log
calls that IDF, and its command line's `-i` turns it off (`0x46c0f2`).

## In Reluva

- **The library** (`addForceLibrary`) reads the file and makes each effect
  by the device's own `CreateEffect`, as `IFORCE2.DLL` does.
- **The device** is DirectInput's, with force feedback of X and Y
  ([directx.md](../../../../../common/x86/directx.md)). It has it whatever
  is connected, as [there's always a controller](controls.md#in-reluva):
  the game asks only as it starts.
- **To a pad** goes the whole of what's playing, whichever way it pushes:
  a rumble has no direction, and most effects, the guns' among them,
  push along Y. **To a wheel** goes what's along X (`GameProcess::force`).
- **The stick isn't held:** the game is given `-i`. A rumble moves no
  stick, so holding it would only be felt as the ship not answering.
- **The engine** passes the force on as it changes, and stops it when the
  window loses the player, the game is paused or it's left.
- **Off** (*Force Feedback* in the launcher's options), the game finds a
  joystick without it. A pilot made then has it off, as has one made
  before Reluva had it: the game's *Controls* menu turns it on.

## Sources and checks

- **Where the facts come from:** the code of both programs at the
  addresses given, and `BUNDLE.003`.
- `reluva-tool factor5 host <install> -forces` prints what a pad would be
  given. In the first mission, December 2026: each shot 50 ms of a 30 ms
  vibration at 0.18; the ground hit at three speeds, 0.85 to 1; and a
  crash, 1.2 seconds of square waves at full strength. Those are the
  file's numbers for the three.
- `reluva-tool factor5 play` ran the whole engine with the option on, and
  off, when nothing was given; the forces had ended when it was left.
- `factor5.unit.forces` checks the library, `common.unit.force_effects`
  the device and what the effects add up to.

## Open questions

- **How it feels:** whether a pad's rumble is too weak for the guns, or
  too strong for the rest. A person has to say.
- **The other effects** weren't seen to play: no scripted flight was hit
  by a shot, or used a secondary weapon, a special or a tow cable.
- `GForce` wasn't seen either. A pad can't give a pull to the middle in
  any case, and a wheel would.
