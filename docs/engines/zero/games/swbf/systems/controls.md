# Star Wars Battlefront: the controls

> **Status:** partial · **Code:** `src/engines/zero/swbf/player_controls.cpp`, `src/engines/zero/swbf/shell_controls.cpp` · **Checked on:** English 1.0 · **Confidence:** confirmed unless marked

## Overview

The game has 43 actions, and three sets of keys for them: on foot, in a
vehicle and in a flyer. Each player's profile holds its own. *Options*,
*Controls* changes them.

## How it works

### The keys

- An action has up to two keys. A key is a DirectInput key code, or in the
  high byte a mouse's or joystick's part, from 1 (0x6d55b8).
- Giving an action a third key replaces its two in turn, and a key does one
  thing in a set: it's taken from what had it (0x424a00).
- The keys a new player has are at 0x6faca8. In a flyer, A and D turn, which
  on foot step aside.
- The mouse's speed is 0.5 to 10, 5 at first, and up and down can be
  exchanged, as they are for flyers at first (0x5672f0).

| Action | Keys at first |
|---|---|
| Move | W, A, S, D, the arrows |
| Fire; the other weapon | Left button; right button, Right Alt |
| Next weapon, last weapon (in a vehicle, seat) | F, wheel up; wheel down |
| Next other weapon | G |
| Reload | R, Enter |
| Zoom | Z, middle button |
| Jump (a flyer takes off and lands) | Space |
| Crouch, held lie down | C, Right Ctrl |
| Get in and out | E, keypad 0 |
| The view; the map | Q; M |
| With others: players, chat, the side's chat | Tab; T; Y |

### In the menus

The mouse points and clicks, Enter confirms, Escape goes back, and the
wheel and the arrows scroll ([interface.md](interface.md#keys)).

## In Reluva

**Game Controls** in the launcher lists every action that does something, by
what the player is in (*Soldier*, *Vehicle*, *Flyer*), those that are the
same everywhere (*Battle*) and the menus'. Any can be given any input Reluva
knows, a controller's among them.

- What's set there counts for every player of the game, and the key the
  player's profile has for that action does nothing. Everything else keeps
  the profile's keys.
- An input given to an action does nothing else.
- Moving, turning and looking go as far as a stick is held. Held all the way
  they turn as fast as the keys do.
- A key counts whatever Shift, Ctrl or Alt is held, unless it was set with
  one.
- With a controller, *Pointer Left / Right* and *Pointer Up / Down* move the
  menus' pointer, and *Select* clicks.
- While something's written in a battle, keys only write. In the menus' own
  boxes a letter given to a menu's action does that too.

**The game's own menu is Limited** in the launcher: its keys and Reluva's
aren't kept the same, as each player has their own and who plays is chosen
only once the game runs.

Actions that do nothing yet: the four orders to the squad, the eight short
messages, the picture taken (F12 is Reluva's), and the game's own joystick
settings.

## Sources and checks

- The program, where addresses are given, and the scripts of the *Controls*
  screen.
- `zero.unit.controls` checks that what Game Controls shows at first is what
  the game's own keys do, key by key, and the rules above.

## Open questions

- What the original does with a joystick's axes: its settings are kept, but
  what turns them into movement hasn't been read.
