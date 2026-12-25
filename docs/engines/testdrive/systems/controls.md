# Test Drive: controls

> **Status:** not started · **Code:** none yet · **Checked against:** the code only · **Confidence:** from the code unless marked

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
leaves.

### How keys are read

The program asks the BIOS for keys typed (`0x5c24`), on each step of the
driving ([driving.md](driving.md#the-clock)). It takes the last one typed
and drops the rest, and never learns that a key was let go. A direction
held down works by the keyboard's own repeat: once, a wait, then many
times a second. With no key typed, it reads the joystick.

## In Reluva

Not done yet. Keys are to count for as long as they're held.

## Sources and checks

- **Where the facts come from:** the program. The arrows, A, Z, D and P
  are also given by
  [DOS Days](https://dosdays.co.uk/topics/Games/game_td.php).
- **How it was checked:** the up arrow alone, held in DOSBox until the
  engine blew.
