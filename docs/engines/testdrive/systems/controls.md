# Test Drive: controls

> **Status:** done · **Code:** `src/engines/testdrive/game/player_input.cpp`, `driving_keys.cpp`, `player_driver.cpp`, `display.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

The game is played from the keyboard, or with a joystick chosen at its
start. It has no way to change its keys.

## How it works

### While driving

| Key | What it does |
|---|---|
| Up arrow | Accelerates |
| Down arrow | Brakes |
| Left, right arrows | Steer |
| Home, Page Up, End, Page Down | Two of these at once |
| A, or 7, 8 or 9 | The next gear up |
| Z, or 1, 2 or 3 | The next gear down |
| D | Shows or hides the gear lever (`0x3bb4`) |
| O | With a joystick, has it move the gear lever itself, from place to place, or stops that (`0x3bcb`) |
| P, Ctrl-P | Pauses |
| Ctrl-S, Ctrl-Q | The sound on, off |
| Ctrl-J, Ctrl-K | The joystick, after setting it up; the keyboard |
| Esc | Leaves the drive |

A gear is changed by a direction with the joystick's button held, which is
what A, Z and the numbers stand for (`0x5c67`, `0x5c77`, `DS:0x63c4`), so
the number pad steers only with Num Lock off. In the demonstration any key
leaves. Any other key does nothing, but for
[a mistake in neutral](driving.md#the-originals-own-mistakes).

### On the other screens

| Key | What it does |
|---|---|
| Up, Down | The next car and the one before; one of two answers |
| Enter | Takes it |
| Esc | Asks whether to leave the game: Y does |
| Any other | Goes on |
| Letters, Left, Right, Backspace, Insert, Delete | A name for the score table |
| Ctrl-J, Ctrl-K, Ctrl-P, Ctrl-Q, Ctrl-S | As while driving |

What each screen does with them is in [screens.md](screens.md).

### The joystick

With O on, the joystick's button and direction take the lever from one of
16 places to the next, by the car's own list
([car-bin.md](../formats/car-bin.md)).

### How keys are read

The program asks the BIOS for keys typed (`0x5c24`), on each step of the
driving ([driving.md](driving.md#the-clock)). It takes the last one typed
and drops the rest, and never learns that a key was let go. A direction
held down works by the keyboard's own repeat: once, a wait, then many
times a second. With no key typed, it reads the joystick: a direction of
eight and either button (`0xa12f`). On the other screens the joystick's
directions are the arrows, and its button is Enter, once each time it's
moved or pressed (`0x6906`).

## In Reluva

Every control is in Game Controls, for any key, button, stick, wheel or
shifter. `PlayerInput` makes the game's acts of what's bound to them;
`DrivingKeys` makes a step's `Controls` of those, and `Display` gives the
other screens their keys. The keys above are what each has to begin with,
and the pad's are Reluva's own:

| Driving | Pad | Other screens | Pad |
|---|---|---|---|
| Accelerate, brake | Right and left triggers, or the direction pad | Up, down, left, right | Left stick, direction pad |
| Steer | Left stick, or the direction pad | Select | A, Start |
| Gear up, down | Right and left shoulder buttons | Leave | B, Back |
| Hold to move the gear lever | A | Answer yes | Y |
| Show the gear lever; joystick gear lever (O) | Y; X | | |
| Pause; leave | Start; Back | | |

The buttons are named as on an Xbox pad. How it goes:

- **An input has one control,** but for the directions: one can accelerate or
  brake and steer too, as Home does. Game Controls refuses the rest, and says
  which control has it.
- **The directions** count for as long as they're held, by whatever holds
  them, and two at once. One let go before the next step counts for that step.
- **A gear up or down** counts once each time it's pressed, for one step, as a
  key typed does. The direction held with it counts again from the next.
- **The button for the gear lever** is the original joystick's: while it's
  held, the clutch is down, and a direction moves the lever, from place to
  place with O on.
- **A stick** steers as the original's joystick did, left, right or not at
  all, from halfway. A pedal, too, is down from halfway.
- **A racing wheel** is followed: at each step the car's wheel is steered
  towards where the player's is, by the original's own steps, so it gets
  there at the speed a key would. A key or button that steers takes over until
  the wheel is turned again.
- **An H-pattern shifter** sends the lever straight to its gear, through
  neutral. The engine meets the car's speed once, in the new gear. It counts
  once it has been in neutral, in each stage and with each car, and a gear the
  car hasn't got does nothing. With *Require Clutch* a change without the pedal
  goes to neutral.
- **A key whose control is moved** to another is any key from then on. One
  that never had a control goes to the driving as the original would have it,
  for the mistake in neutral.
- **A direction key held since before a drive** counts in it once the keyboard
  repeats it; a pad's at once.
- **P** pauses, and anything pressed goes on, but for the sound's keys. So
  does Ctrl-P, which in the original takes two keys more, with the sound
  back after the first.
- **Pause/Break,** the launcher's *Manual Pause*, stops the game whole, its
  clock and sound with it.
- **On the other screens** the number pad's arrows, Insert and Delete are those
  keys whatever Num Lock says. While a name's typed, keys are letters and what
  they always were; a pad moves the cursor and ends it, but types nothing.
- **Ctrl-J and Ctrl-K** do nothing: a controller works once it's connected, and
  is calibrated in the launcher.

## Sources and checks

- **Where the facts come from:** the program. The arrows, A, Z, D and P
  are also given by
  [DOS Days](https://dosdays.co.uk/topics/Games/game_td.php).
- **How it was checked:** the up arrow, held in DOSBox until the engine
  blew. Every direction, A, Z, the numbers, O, Esc, Ctrl-Q and Ctrl-S, and the
  joystick's lever, were given to the original's driving run alone
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-driving-compared))
  *(confirmed)*. The pad, the wheel and the shifter are tested with made-up
  ones (`testdrive.unit.input`), the shifter also in each of the game's five
  cars, from every gear to every other. No real one has been tried.
