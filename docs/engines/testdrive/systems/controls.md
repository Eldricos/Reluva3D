# Test Drive: controls

> **Status:** partial · **Code:** `src/engines/testdrive/game/driving_keys.cpp`, `journey.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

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

With O on, the joystick's button and direction take the lever from one of
16 places to the next, by the car's own list
([car-bin.md](../formats/car-bin.md)).

### How keys are read

The program asks the BIOS for keys typed (`0x5c24`), on each step of the
driving ([driving.md](driving.md#the-clock)). It takes the last one typed
and drops the rest, and never learns that a key was let go. A direction
held down works by the keyboard's own repeat: once, a wait, then many
times a second. With no key typed, it reads the joystick.

## In Reluva

`DrivingKeys` makes a step's `Controls` of the keyboard. All the keys above
work but those for the sound and the joystick, which aren't there yet, and
these differ ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)):

- **The directions,** by the arrows, the keys round them and the number pad
  whatever Num Lock says, count for as long as they're held, and two at
  once. One let go before the next step counts for that step.
- **A gear key** counts once each time it's pressed, for one step, as one
  typed does. The direction held with it counts again from the next.
- **Any other key** goes to the driving as the original would have it, for
  the mistake in neutral.
- **P** pauses, and any key goes on.
- **Esc** leaves the game, as there are no menus to go back to yet.

## Sources and checks

- **Where the facts come from:** the program. The arrows, A, Z, D and P
  are also given by
  [DOS Days](https://dosdays.co.uk/topics/Games/game_td.php).
- **How it was checked:** the up arrow, held in DOSBox until the engine
  blew. Every direction, A, Z, the numbers, O and Esc, and the joystick's
  lever, were given to the original's driving run alone
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-driving-compared))
  *(confirmed)*.
