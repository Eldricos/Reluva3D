# Avoid the Noid: controls

> **Status:** done · **Code:** `src/engines/noid/game/controls.cpp`, `player.cpp` · **Checked against:** the original in DOSBox, film frame by film frame · **Confidence:** confirmed unless marked

## Overview

The game is played on the keyboard or a joystick with two buttons. Its keys
are fixed in its program; Reluva's Game Controls puts any of them, and the
joystick, on whatever the player likes.

What each key does is on [the player's page](player.md#keys), and the keys
for the sound on [the sound's](sound.md#the-keys).

## How it works

### The joystick

`0525:08fd`, once a frame, between the clock and the keys.

| Joystick | Does |
|---|---|
| Left, right | Walk (4 a frame) past a third of the way from its middle, run (8) past two thirds |
| Middle | Stand |
| Up, down | At a [door](player.md#keys), run to the stairs up or down, past two thirds of the way. They win over left and right |
| Button 1 | Jump the way the player faces. With the stick down past a third, roll |
| Button 2 | Enter: use the phone or door there |
| Both | Use a Noid Avoider |

- **Speed** is set at once, not by steps as the keys do, and only while the
  player stands, walks or runs. Let go in a jump, the player lands and
  stops.
- **One leap after another:** with button 1 held, a roll follows a jump, or a
  jump a roll, at the ninth step, by how the stick is held then.
- **Where a key is waited for,** a button does as well (`0525:0d47`,
  `0525:0da1`).

The walking third is *(from the code)*: DOSBox's own joystick, worked by
keys, is only ever in its middle or all the way over.

### Turning it on

`0525:0b62`. As it starts, the game asks whether there's a joystick, unless
its command line says: a word starting with `Y`, or `JOYSTICK`, for yes, with
`N` for no. Then it has the player hold the stick to the upper left and press
button 1, and to the lower right and press button 2 (`0525:0bca`). What it
read there is all the way over, and the thirds are of that. Ctrl-J turns the
joystick on and off in play (`0525:07a9`).

### Cheats

For a game started with the word `SYZYGY`:

| Key | Does |
|---|---|
| Alt-K | One more key, and 100 points (`0525:039f`) |
| Alt-M | One more pizza (`0525:03c9`) |
| Alt-N | One more Noid Avoider (`0525:03d9`) |
| 000 | At [the computer](building.md#floor-29s-computer), as good as the code (`0299:01a9`) |
| F, T, C, digits | Blow the player up; slow the game; show the picture behind it; wait each frame *(from the code)* |

Esc doesn't stop the game then.

A word that's a number and `FF` starts the game on that screen: `11FF` on the
roof.

## In Reluva

- `noid::Controls` turns what the player does into the game's keys and the
  joystick, by the shared [bindings](../../../gameplay-integration.md#shared-action-resolver).
  The game's steps are the same with either.
- **Game Controls** has each of the game's keys, and each way and button of
  the joystick, for any key, mouse button or controller. A controller is the
  joystick, by its left stick or D-pad and its two lower buttons (A and B, or
  cross and circle). It also has X to roll, Y for a Noid Avoider, Start to
  pause and Back for the help.
- **The joystick is always on.** It needs no question and no setting up:
  the launcher's controller profiles have that. In its middle, it stands a
  player still only if it set them going, so the keys work beside it.
- **A button pressed and let go between two frames** counts in the next one.
- **A key taken from a control** counts as any other key: it ends a box, and
  types a figure at the computer. The code can be typed on a keyboard only.
- **Held, a key, button or mouse button** bound to one of the keys repeats as
  a held key does ([screens.md](screens.md#keys)).
- **Pause/Break** stops all of it, sound and clock too, once Manual Pause is
  on in Game Settings. So does leaving the window.
- **Developer settings,** in Game Settings with developer mode on: *Cheat
  Keys* for Alt-K, Alt-M, Alt-N and 000, and *Start At* for any screen but
  the street. The other cheats aren't there.

## Sources and checks

- **Where the facts come from:** the program at the addresses given, and
  films of it made by DOSBox 0.74-3.
- **How it was checked:** four films of the original played by DOSBox's
  joystick, by keys pressed and let go 44 times in a minute and a half, on
  the street and floors 1 to 3: each way, each button and both, one held for
  leap after leap, and the stairs up and down. Reluva's game, given the same,
  shows the same pictures in order and in time, 509 of them, with no pixel
  wrong. Passed over were 160 that lasted only a moment, in a fade or half
  drawn. One film was followed only until a pizza was lost.
- **Ctrl-J and the cheats** were given to the original in DOSBox, and what they
  changed was read from its memory. Of the cheats, F, T, C and the digits
  weren't tried. 000 was typed where the code was 151: it opened the lock with
  the cheats on, and blew the player up without them.
- `noid.unit.controls` tests the bindings and a start by controller, and
  `noid.unit.game` what the joystick and cheats do in play.

## Open questions

None.
