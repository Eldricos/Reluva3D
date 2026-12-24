# X-Wing Alliance: flying it

> **Status:** partial · **Code:** `src/engines/xwing/host/flight_stick.cpp`, `src/engines/xwing/xwing.cpp` · **Checked against:** the retail program run in Reluva, and its code · **Confidence:** from the code unless marked

## Overview

The game's screens take the mouse and the keyboard. Flight takes the
keyboard for its commands (`JOYSTICK.TXT`, in the install, lists them)
and a joystick to steer: without one it doesn't let a pilot fly
*(confirmed)*. Reluva gives it one made of whatever the player has.

## How it works

### The game's joystick

The game looks for joysticks as it starts (`0x540830`), and flight takes
the first of two that answers (`0x507760`). What it has is asked once,
as flight first reads it (`0x504dd0`), never again.

Each frame of flight reads it by one routine (`0x507820`):

| Part | What it does |
|---|---|
| X, Y | Turn and pitch; nothing within a twentieth of the range's middle |
| Z, the throttle | Sets the ship's as it moves, in sixteenths (`0x43240e`): left alone, the keys' throttle stands. Nothing within a twentieth of the middle |
| R, the rudder | Used past a tenth of its range from the middle, if the joystick has one and `rudder_enabled` is 1 in `config.cfg`, as it is for a new pilot |
| Buttons | The key set for each, `joybutton1` and on in `config.cfg`, by the codes `JOYSTICK.TXT` lists |
| Hat | Four more buttons, 17 to 20 |

A new pilot's buttons, by those codes *(confirmed)*:

| Button | Command |
|---|---|
| 1 | Fire |
| 2 | Roll, while held; or target the ship in the sights |
| 3 | Nearest fighter |
| 4 | Padlock view |
| 5 | The next fighter targeting you |
| 6 | Nearest incoming warhead |
| 7, 10, 8 | A third, two thirds, full throttle |
| 9 | The target's speed |
| Hat | Look around the cockpit |

The game's own *Game Controller Options* change them.

## In Reluva

`FlightStick` is one joystick, always there, so the game finds it
whatever is plugged in later. What moves it:

| From | Steer | Fire, roll | The rest |
|---|---|---|---|
| Controller | Left stick; right stick's X is the rudder | A or the right trigger; B or the left trigger | X, Y, the shoulders, Back, Start and the sticks' clicks are buttons 3 to 10; the D-pad is the hat |
| Mouse | Moved; the stick goes back to its middle once the mouse rests | Left button; right button | - |
| Arrow keys | Held | - | - |

- **The throttle axis is never moved.** A controller's triggers spring
  back, which would put the ship at half throttle each time.
- **The mouse steers** where there's no controller, or always or never
  (*Fly with the Mouse*, `mousestick` in `reluva.ini`: `auto`, `always`,
  `never`). Where it doesn't, it's the game's, for its mouse look
  (Scroll Lock).
- **The arrow keys** are also passed to the game, whose hangar menu uses
  them.
- **Whether the player flies** is told by the routine above being called
  (`GameProcess::flying`). In the game's screens, the hangar and its
  menu in flight (Escape), the mouse is the pointer again, which the game
  draws itself.

The mouse's reach, how fast it lets go, and the arrow keys' speed are
Reluva's own.

## Sources and checks

- **Where the facts come from:** the executable at the addresses given,
  `JOYSTICK.TXT`, and the `config.cfg` the game writes for a new pilot.
- **How it was checked:** `xwing.unit.flight_stick`; and by `reluva-tool
  xwing play` and in Reluva's window with a mouse and keyboard, each of
  steering, firing and rolling seen in the pictures. No controller was
  used by hand, only its unit test and one at rest.

## Open questions

- Whether steering by mouse feels right: nobody has flown with it by
  hand.
- Force feedback, which the game has through DirectInput, isn't given.
