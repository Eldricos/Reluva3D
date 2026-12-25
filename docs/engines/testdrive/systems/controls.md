# Test Drive: controls

> **Status:** partial · **Code:** `src/engines/testdrive/game/driving_keys.cpp`, `player_driver.cpp`, `display.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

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
times a second. With no key typed, it reads the joystick.

## In Reluva

`DrivingKeys` makes a step's `Controls` of the keyboard, and `Display` gives
the other screens their keys. All the keys above work but those for the
joystick, which isn't there yet, and these differ
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)):

- **The directions,** by the arrows, the keys round them and the number pad
  whatever Num Lock says, count for as long as they're held, and two at
  once. One let go before the next step counts for that step.
- **A gear key** counts once each time it's pressed, for one step, as one
  typed does. The direction held with it counts again from the next.
- **A direction held since before a drive** counts in it, once the keyboard
  repeats it.
- **Any other key** goes to the driving as the original would have it, for
  the mistake in neutral.
- **P** pauses, and any key goes on, but for Ctrl-Q and Ctrl-S.
- **Ctrl-P in a pause** ends it, as any key does. In the original it takes two
  keys more, and the sound is back after the first.
- **On the other screens** the number pad's arrows, Insert and Delete are those
  keys whatever Num Lock says; in a name it types its digits.

## Sources and checks

- **Where the facts come from:** the program. The arrows, A, Z, D and P
  are also given by
  [DOS Days](https://dosdays.co.uk/topics/Games/game_td.php).
- **How it was checked:** the up arrow, held in DOSBox until the engine
  blew. Every direction, A, Z, the numbers, O, Esc, Ctrl-Q and Ctrl-S, and the
  joystick's lever, were given to the original's driving run alone
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-driving-compared))
  *(confirmed)*.
