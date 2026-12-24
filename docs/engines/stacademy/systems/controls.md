# Star Trek: Starfleet Academy: controls

> **Status:** partial · **Code:** `src/engines/stacademy/game/controls.cpp`, `src/engines/stacademy/host/command_keys.cpp`, `src/engines/stacademy/host/game_process.cpp` · **Checked against:** `sfa.exe` (1.00), its code and scripted runs · **Confidence:** confirmed unless marked

## Overview

On the bridge a key gives a command, a number from 0 to 155. Which gives
which is in a [key file](../formats/kbf.md), changed on the Keyboard page of
the game's Settings. Reluva's Game Controls have the same commands, for any
key, mouse button or controller, and some the game has no key for.

## How it works

### Commands

Once a frame in play, the program:

1. runs the command of each of the joystick's four buttons that is down
   (`0x42efa0`);
2. looks up the last key typed (`0x42eda1`), in the topmost of the key tables
   open. The bridge's is the first; a menu of the bridge's, such as Alert
   Status, opens another with its own keys;
3. each 100 ms, runs the commands of the keys held (`0x42eb29`). Between
   those times the ship keeps the turn it has.

All three go through one function, with the command in ECX (`0x42ea60`),
which takes no account of what gave it.

The commands, their numbers and default keys are listed by
`reluva-tool stacademy keys <game folder>`. Seven have no key in
`default.kbf`: green, yellow and red alert, shield energy, the phasers' and
the photons' targeting mode, and the next subsystem. Commands 136 to 143
(F5 to F8, alone and with Shift) are network play's messages *(from the
code)*.

### The Keyboard page

It gives each command one key. It lists those that have one, of a set it
knows: 41 with `default.kbf`'s, and Red Alert once Reluva had given it a
key. A command left without a key isn't there to be given one again but by
*Reset to Defaults*, or in Game Controls. It doesn't take Escape, F1 to F10
alone or with Shift, or Shift with a digit (`0x4626a0`). For Home, End, Page
Up and Page Down given to a command that is held it writes `???`, though
they work: seen for Home, in a file changed by hand; the others
*(inferred)*.

### The mission's opening

As the first mission opens, commands do nothing for a while, whether from
the game's own keys or Reluva's: turning works before zooming and alerts,
which don't 24 seconds in but do by 47 *(seen, not traced)*.

## In Reluva

### Game Controls

Every command but the network messages is an action of the *Bridge*. An
action left at its default is the game's own business: its key goes to the
program as it would, by the player's `custom.kbf`. One that's changed is
Reluva's: the key it had in the game does nothing, and what's bound to it
gives the command.

`GameProcess` finds the functions above by their first bytes, the same in
`sfa.exe` and `sfad3d.exe`, and puts its own code before them. Commands are
handed over where the game takes the joystick's buttons, so they come at the
moment its own would, and those held at its own 100 ms. A program in which
they aren't found still runs, with only its own keys.

- **In a menu of the bridge's** a bound key does what the game has for that
  key there, or nothing. Other inputs do nothing until the menu is closed,
  but for those held.
- **Outside play**, in films and the main menu, every input is the
  game's: Escape there is always Escape.
- **Ctrl and Alt** are held to fire, so a bound key works with either down
  unless a binding has them.

### Keeping the two in step

With synchronization on in Game Controls, and whose keys to start from
chosen there, `custom.kbf` and the launcher's bindings are made to agree as
the game starts and once it has closed. A binding the Keyboard page wouldn't
take, or a key another command has, isn't written, and stays Reluva's. The
joystick's buttons in the file are left alone.

## Sources and checks

- `sfa.exe` at the addresses given.
- Scripted runs of the first mission, bound beside native keys: a second's
  turn came to 59.7° and 61.6°, a step of 100 ms apart; the same speed was
  reached; a press of zoom gave the same picture.
- Seen to work by commands with no key of their own: the three alerts,
  shield energy and phaser targeting. Photon targeting, disabling weapons and
  the next subsystem ran, with nothing seen to change.
- By a controller's button and stick, and a mouse button. `sfad3d.exe` with
  the same bindings and script did the same.
- In Reluva's window, on a virtual display: keys changed in the launcher were
  on the Keyboard page and worked; one changed there was in the launcher's
  settings after leaving; a key let go while paused didn't stay down.
- Tests: `stacademy.unit.controls`, `stacademy.unit.commands`, and
  `stacademy.gamedata.controls` with the game.

## Open questions

- What the three commands with no effect seen do
  ([UNCONFIRMED.md](../UNCONFIRMED.md)).
