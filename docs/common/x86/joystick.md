# Joysticks

## What it is

`src/emulation/x86/joystick.cpp`: WINMM's joystick functions, for
programs run in the [x86 emulator](README.md) that read their joysticks
the way most Windows 95 games did, before DirectInput's: up to two
joysticks, whose state the engine sets from the players' controllers
(`System::readGamepad(index)`: the first controller, and the next pad
connected or else a racing wheel).

## What Reluva supports

- `joyGetNumDevs` (16, as Windows 95's driver says), `joyGetDevCapsA`
  and `joyGetDevCapsW` (its strings in 16-bit characters), `joyGetPos`
  and `joyGetPosEx`. A joystick not plugged in answers
  `JOYERR_UNPLUGGED`; one past the sixteen, `JOYERR_PARMS`.
- **Axes** X, Y, Z, R, U and V, each 0 to 65535 with 32767 in the middle,
  X increasing to the right and Y down; the caps say which a joystick
  has (`JOYCAPS_HASZ` and on). **Buttons:** up to 32, as bits, and how
  many are held. **The hat:** in hundredths of a degree clockwise from
  ahead (`JOYCAPS_HASPOV` and `JOYCAPS_POVCTS`), `0xffff` when it isn't
  pushed.
- **A game controller as a joystick** (`Joysticks::fromGamepad`, `stateOf`),
  Reluva's choice, as an Xbox-style pad is usually laid out for an old
  game:

  | WINMM | The controller |
  |---|---|
  | X, Y | The left stick |
  | Z | The triggers: the right less the left |
  | R, U | The right stick |
  | Buttons 1 to 10 | A, B, X, Y, left and right shoulder, Back, Start, the left and right stick's click |
  | The hat | The D-pad, eight ways |

  A racing wheel comes as a pad does (`GamepadState`): the wheel as X,
  the pedals as Z (the accelerator less the brake), its buttons as the
  pad's in order, its hat as the D-pad. Its pedals are found as they rest;
  an engine names them where they aren't
  (`System::setWheelPedals(index, accelerator, brake)`, for either
  controller).

- **Thresholds and capture:** `joySetThreshold` and `joyGetThreshold`
  (0 to start with, Reluva's choice), and `joySetCapture` with
  `joyReleaseCapture`: a window gets the joystick's `MM_JOY1MOVE`,
  `MM_JOY1ZMOVE`, `MM_JOY1BUTTONDOWN` and `MM_JOY1BUTTONUP` (joystick 2's
  one more each), at most once a period of 10 to 1,000 ms; with its
  *changed* flag, a move only when X or Y moved past the threshold. Their
  `wParam` holds buttons 1 to 4, and for a button message
  `JOY_BUTTON1CHG` and on for those that changed; `lParam` X and Y (Z for
  a Z move). The engine has `Joysticks::update` post them as the program
  runs, on the emulator's thread. A second capture of a joystick
  captured answers `JOYERR_NOCANDO`; one for a window that isn't, or a
  joystick past the second, `JOYERR_PARMS`; unplugged, the capture ends.
- **The registry**, as Windows 95 keeps a joystick's settings: the caps'
  `szRegKey` is `Reluva`, and once a joystick is connected
  `Joysticks::update` writes, under
  `HKEY_LOCAL_MACHINE\System\CurrentControlSet\Control\MediaResources\Joystick\Reluva\CurrentJoystickSettings`,
  `Joystick1OEMName` (the controller's name) and
  `Joystick1Configuration` (a `JOYREGHWCONFIG`: its axes, buttons and
  hat, and calibrated ranges of 0 to 65535 centred on 32767, which never
  need calibrating); and under
  `...\MediaProperties\PrivateProperties\Joystick\OEM\<the name>`
  its `OEMName` and `OEMData`.
- **No forces:** WINMM's joysticks have none, so a program reading them
  gives the controllers none. Each controller can be given forces apart
  (`System::setGamepadForce(index, ...)`: a wheel's or stick's motors
  through SDL's haptics, a pad's rumble), for an engine with force feedback of its own.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of the WINMM
  joystick functions, and `mmsystem.h`'s structures (`JOYCAPSA`,
  `JOYCAPSW`, `JOYINFO`, `JOYINFOEX`), messages, flags and error codes;
  `regstr.h`'s joystick keys and values (`REGSTR_PATH_JOYCONFIG`,
  `JOYREGHWCONFIG` and its flags). Jedi Knight's code
  confirms what it uses: `JOYCAPSA`'s ranges, `wMaxButtons` and `wCaps`,
  `JOYINFOEX`'s positions and `JOY_RETURNPOVCTS`
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- `testJoysticks` (`common.unit.windows`): none plugged in, then a
  controller as the first: its caps, a stick, a trigger, a button and the
  D-pad as `joyGetPosEx` and `joyGetPos` give them; a second, read apart
  from the first; a third not there; `joyGetDevCapsW`; the registry's
  settings after `update`; thresholds; a capture's button and move
  messages, none within a period, no move within the threshold, and none
  after its release; and the first unplugged again.
- Jedi Knight turned and walked with a controller scripted through
  `reluva-tool sith host -pad`, and turned with a second one bound in its
  *Setup*
  ([TESTING.md](../../engines/sith/games/jk/TESTING.md)).
- **Confidence:** published for the API; Reluva's own for the controller's
  layout.

## Used by

- **`legoisland`**: LEGO Island's joystick, when its settings use one:
  two axes, four buttons and a hat, from the host's joystick's events
  ([running.md](../../engines/legoisland/systems/running.md)).
- **`sith`**: Jedi Knight's joysticks
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
