# Mixed-Up Mother Goose: running the scripts

> **Status:** partial · **Code:** `src/engines/agi/game/interpreter.cpp`, `src/engines/agi/game/actions.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

The game is its scripts, and the interpreter runs them in a cycle, several
times a second: it takes what the player did, runs logic 0, and then moves
and draws the figures. Logic 0 calls the script of the room the player is
in, and others. What a script says stays in 256 variables, 256 flags and 24
strings, some of which the interpreter sets or reads itself.

This page has the cycle, how a script is followed, and changing rooms. What
each command does is in [commands.md](../formats/commands.md); the figures
are in [figures.md](figures.md), the player's keys in [input.md](input.md)
and the menus in [menus.md](menus.md).

## How it works

### Time

The original has the computer's clock interrupt it 60 times a second. Every
third time is a *tick*, 20 to a second (`0x7e21`). It goes on ticking while
a message or a menu is open.

Variable 10 is the least number of ticks from one cycle to the next. The
Speed menu sets it:

| Speed | Variable 10 |
|---|---|
| Fastest | 0: as fast as the computer can |
| Fast | 1 |
| Normal, and at the start | 2 |
| Slow | 3 |

Variables 11 to 14 count the seconds, minutes, hours and days
*(from the code)*.

### The cycle

In this order (`0x15b`):

1. Wait until enough ticks have gone by.
2. Forget the controllers of the last cycle, and reset flags 2 and 4.
3. Take what the player did ([input.md](input.md#what-the-game-takes)). If
   the player walks the child, the child's direction is then variable 6. If
   the scripts do, variable 6 is made the child's direction.
4. Choose where each figure goes
   ([figures.md](figures.md#where-a-figure-goes)).
5. Run logic 0. If it changed rooms, variables 4, 5 and 9 and flag 2 are
   cleared, and logic 0 is run again from its start, until it ends without
   changing rooms.
6. The child's direction is variable 6. The status line is written again if
   the score or flag 9 has changed since before step 5.
7. Clear variables 4 and 5 and flags 5, 6 and 12.
8. Animate, move and draw the figures, unless the text screen is shown.

At the start (`0xf4e`) every flag and variable is 0, but for what the
computer is, and flag 5; flag 9 is set once logic 0 is loaded.

### What the interpreter shares with the scripts

| Variable | What it is |
|---|---|
| 0, 1 | The room, and the one before it |
| 2 | The edge the child is at: 1 the top or the horizon, 2 the right, 3 the bottom, 4 the left |
| 3, 7 | The score, and the highest there is |
| 4, 5 | Another figure at an edge, and which |
| 6 | The child's direction |
| 9 | Which of the words typed isn't known, from 1 *(from the code)* |
| 10 | Ticks from one cycle to the next |
| 11-14 | The clock |
| 16 | The child's view |
| 19 | The key pressed |
| 20 | The computer: 0 a PC |
| 21 | Half seconds a message stays by itself; 0 for until a key *(from the code)* |
| 22 | How many voices sounds have: 1 or 3 |
| 23 | How much quieter they are than written, 0 to 15 *(from the code)* |
| 24 | How many letters can be typed: 41 |
| 26 | The display: 3 an EGA |

| Flag | What it says |
|---|---|
| 0 | The child stands on water |
| 1 | The child is drawn, but wholly behind something |
| 2, 4 | Something was typed; and `said` has had it |
| 3 | The child stands on a mark of priority 2 |
| 5 | It's the first cycle in a room |
| 6 | The game was started again |
| 9 | Sound is on |
| 12 | A saved game was loaded *(from the code)* |
| 14 | The menus can be opened |
| 15 | The next message stays, and doesn't wait for a key |

### Following a script

A script is followed from its first instruction (`0x293a`) until `return`,
or until a room is changed, which ends every script that is running.

`call` runs another script and then goes on. One that isn't loaded is loaded
only for the time of the call (`0x12ae`). Each time anything is loaded that
wasn't, or let go, every figure is drawn again on the canvas. So one that
isn't being updated can change its look then
([figures.md](figures.md#drawing)).

A sum over 255, or under 0, goes round. `increment` and `decrement` stop at
255 and at 0 instead.

`random` gives *low* + *roll* % (*high* - *low* + 1). A roll takes the last
seed (`0x70e5`): the new seed is the old times `7C4D` (hexadecimal) plus 1,
in 16 bits, and the roll its two bytes combined by exclusive or. The first
seed is from the computer's clock.

### Changing rooms

`new.room` (`0x1792`) does this at once:

- stops the sound, and forgets what the player pressed;
- takes every figure off, with its times and its step set to 1, the horizon
  to 36 and no block;
- lets go of everything loaded but logic 0;
- gives the child back to the player;
- sets variable 1 to the old room and 0 to the new one, 4 and 5 to 0, and 16
  to the child's view;
- loads the room's own script, the logic of the same number;
- puts the child at the edge opposite the one in variable 2, and clears it;
- sets flag 5, and writes the status line.

### Sounds

A sound sets its flag when it ends: a sixtieth of a second after its last
note, or when another starts, `stop.sound` is called, the room changes or
flag 9 is off (`0x5109`, `0x7ebb`). On a PC only its first part is played,
and says how long it is *(from the code)*.

### The end

`quit` with 1 ends the game. With 0 it asks first, in a message of the
interpreter's own: *Enter* ends the game, and *Esc* goes on.

## In Reluva

`Interpreter` is all of this, and `actions.cpp` what each command does. It
asks its `Host` for each tick, handing it the screen: `AgiEngine` in the
game, and the tests' own.

- **A cycle takes at least a tick.** *Fastest* is then as fast as *Fast*.
  The original's depends on the computer.
- **No sound is heard yet.** Sounds take their time and set their flags, by
  the PC speaker's part.
- **`save.game`, `restore.game` and `set.simple` do nothing yet.** So the
  way to a new child goes on as in the original when *Esc* is pressed at its
  list of saved games.
- **The scripts are told** that the computer is a PC with an EGA and its own
  speaker.
- **An action that isn't used by this game** stops it, with the action's
  number.
- **A script that goes back 10,000 times in a tick** lets the tick pass, so
  that the window can still be closed. None here does, but to wait for a
  key.

`reluva-tool agi play` plays the game from a list of keys, without a window
([TESTING.md](../TESTING.md#playing-from-a-list-of-keys)).

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given, and the
  tables of the commands
  ([commands.md](../formats/commands.md#the-interpreters-tables)).
- **How it was checked:** the original was recorded in DOSBox with the same
  seed and the same keys at the same times, and its frames compared with
  Reluva's: from the title to a new child, through the child's dream and
  Mother Goose's speech, walking to another room and back, and through the
  menus and prompts. What came of it is in
  [TESTING.md](../TESTING.md#against-the-original).
- 95 of the 117 actions and 8 of the 11 tests were gone through in it. The
  rest are listed in [UNCONFIRMED.md](../UNCONFIRMED.md).
- `agi.unit.interpreter`, on made-up scripts.

## Open questions

- What the scripts do differently on other computers and displays, but for
  the menus ([menus.md](menus.md)).
