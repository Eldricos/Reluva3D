# X-Wing Alliance: flying it

> **Status:** partial · **Code:** `src/engines/xwing/host/flight_controls.cpp`, `src/engines/xwing/host/flight_stick.cpp`, `src/engines/xwing/xwing.cpp` · **Checked against:** the retail program run in Reluva, and its code · **Confidence:** from the code unless marked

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

The game's own *Game Controller Options* change them. Fire and roll are
held as long as their buttons are; the other buttons' commands happen
once, as they're pressed (`0x4323a3`).

### The game's keys

The keys of flight are fixed. They come from DirectInput: the keys
pressed since the last frame, in order, each looked up by its scan code
in one of four tables of the codes `JOYSTICK.TXT` lists (`0x4292c0`).

| Held | Table |
|---|---|
| Nothing | `0x59f640` |
| Shift | `0x59f840`, before the next two |
| Ctrl | `0x59fa40`, before Alt's |
| Alt | `0x59fc40` |

- A command is given once for a key's press; it doesn't repeat, and its
  release does nothing.
- A few keys are read as held instead, by the state of the whole keyboard:
  the keypad's 8, 2, 4 and 6 turn the pilot's head and 5 puts it straight
  (`0x4f3c33`), and its 1 and 3 are the rudder hard over (`0x43248d`).
  `JOYSTICK.TXT` leaves out the 1, 3 and 5. That 1 is the left
  *(inferred)*: it's the low end of the rudder's axis.

### Force feedback

As each flight starts, the game looks for a joystick that gives forces,
if its options have them on (`ff_enabled` in `config.cfg`), and makes ten
effects on both axes (`0x433780`) *(from the code)*:

| Effect | What it is |
|---|---|
| 0 | A spring to the centre, there all through the flight |
| 1, 5 | A push from ahead, 150 and 40 ms long |
| 2 | A push from any side, 150 ms: its direction and strength given each time (`0x435010`) |
| 4 | A push from any side, a second or longer, dying away (`0x435750`) |
| 3, 8 | A shake of 50 ms' period for 150 ms, 8 the stronger |
| 9 | The same for 300 ms |
| 6 | A shake that grows for two seconds and goes on |
| 7 | A shake that dies away in a second |

`ff_strength` is the gain of them all, and `ff_center` the spring's
strength, each of eight steps. The spring starts at its strongest whatever
the pilot's file says of `ff_center` (0 for a new pilot): each flight
starts it from the program's own number (`0x5a031c`, read at `0x43367f`),
which only a change in the options sets (`0x4f5aa5`, `0x50382a`)
*(from the code)*; two scripted flights, with 5 and 10 in the file, asked
for the same.

## In Reluva

`FlightStick` is one joystick, always there, so the game finds it
whatever is plugged in later. What moves it:

| From | Steer | Fire, roll | The rest |
|---|---|---|---|
| Controller | Left stick; right stick's X is the rudder | A or the right trigger; B or the left trigger | X, Y, the shoulders, Back, Start and the sticks' clicks are buttons 3 to 10; the D-pad is the hat |
| Flight stick | The stick; its twist is the rudder | The first two buttons | Buttons 3 to 10 are its own; its hat is the hat |
| Mouse | Moved; the stick goes back to its middle once the mouse rests | Left button; right button | - |
| Arrow keys | Held | - | - |

- **The throttle axis is never moved.** A controller's triggers spring
  back, which would put the ship at half throttle each time. A flight
  stick's own throttle does nothing either.
- **The mouse steers** where there's no controller, or always or never
  (*Fly with the Mouse*, `mousestick` in `reluva.ini`: `auto`, `always`,
  `never`). Where it doesn't, it's the game's, for its mouse look
  (Scroll Lock).
- **What's changed in Game Controls** goes through `FlightControls`
  first; the rest is as in the table.
- **The arrow keys** are also passed to the game, whose hangar menu uses
  them.
- **Whether the player flies** is told by the routine above being called
  (`GameProcess::flying`). In the game's screens, the hangar and its
  menu in flight (Escape), the mouse is the pointer again, which the game
  draws itself.

### Its forces

A controller that can be given forces is the joystick the game finds for
them; its own options turn them on, and for a new pilot it does so itself
if there was one. In flight only: they stop in the game's screens and
while paused.

- **A force feedback stick** is given them all, both ways: the spring to
  the centre, and the pushes and shakes from where they come. While the
  game asks for no spring, as in its screens, the stick's own centring
  holds it, so that it's never limp. *Vibration* in the controller's
  profile is the strength of the game's forces, the spring too.
- **A pad's rumble** gives the pushes and shakes, whichever way they come
  from, and not the spring: its motors only shake, and can't pull a stick
  back.

### Changing the controls

*Game Controls* in the launcher lists steering and every command of
`JOYSTICK.TXT`, each with the game's own key and a new pilot's button as
its defaults, and the keypad's five keys above. Any of them can be any
key, mouse or controller input. The game's files and program aren't
changed: `FlightControls` holds back the input a command was given, and
the one it had, and gives the game its own key for the command, with
Shift or Alt put as the command needs them and then back.

- **Fire and roll** press the joystick's first two buttons, since the
  game's keys for them (Alt+2, Alt+3) can't be held.
- **Steering** by a stick is as far as the stick; by the mouse, as the
  mouse steers; by a key or button, as the arrow keys do. The rudder by a
  key is the game's own.
- **Two commands on one input** both happen.
- **Only in flight:** the game's screens and its menu in flight keep
  their own keys, and Escape stays the menu's.
- **The mouse's left and right buttons and its movement** are commands
  only where the mouse steers; elsewhere they're the game's pointer's.
- **Not changed, a controller's button** stays the joystick's button,
  and does what the game's *Game Controller Options* say.
- **F12** is Reluva's screenshot unless that's moved in Settings, so
  *Power Preset 2* needs another input, or the screenshot another key.
- **Not offered by Add Binding:** `;`, `'`, `\`, `` ` `` and Scroll Lock,
  which it doesn't take for any game. As defaults they work.

The mouse's reach, how fast it lets go, and the arrow keys' speed are
Reluva's own.

## Sources and checks

- **Where the facts come from:** the executable at the addresses given,
  `JOYSTICK.TXT`, and the `config.cfg` the game writes for a new pilot.
- **How it was checked:** `xwing.unit.flight_stick` and
  `xwing.unit.flight_controls`; and by `reluva-tool
  xwing play` and in Reluva's window with a mouse and keyboard, each of
  steering, firing and rolling seen in the pictures. The forces: by the
  code, `common.unit.windows` (`force feedback`), what a scripted
  flight asked for (`-forces`), and what SDL is told of them,
  `common.unit.sdl_controller` (`flight stick`, `stick forces`). No
  controller was used by hand, only its unit tests and one at rest, and
  no force feedback stick was there to try.

## Open questions

- Whether steering by mouse feels right: nobody has flown with it by
  hand.
- What each force is for, beyond what's above, and how the forces feel:
  no controller was used by hand. Whether a force feedback stick's spring
  pulls as hard as the game meant isn't known.
