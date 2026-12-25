# Commander Keen: the menus, episodes 4 and 5

> **Status:** done · **Code:** `src/engines/keen/galaxy/control_panel.cpp` · **Checked against:** both episodes running, by their screens · **Confidence:** confirmed unless marked

## Overview

Keen's wrist computer: a new game, saving and loading, the settings, and a game
of its own, Paddle War. Any key at the title opens it, as do Escape and F2 to
F7 in a level. Addresses are episode 4's; episode 5's program has the same code
elsewhere.

## How it works

### Going about

Up and down go from line to line, a letter goes to its line, and Enter, jump or
pogo choose it. Escape goes back; from the first menu it asks whether to leave
for DOS. The icon of the line blinks every 35 ticks. F1 is the help. F2 to F7
all open the first menu (`0x1cbe5`).

| Menu | Lines |
|---|---|
| The first | New Game, Load Game, Save Game, Configure, Return to Game or Demo, End Game, Paddle War, Quit |
| New Game | Easy, Normal, Hard; it starts at the second |
| Load Game, Save Game | six places |
| Configure | Sound, Music, Options, Keyboard, two joysticks, a gamepad |
| Sound | none, the PC speaker, AdLib, a quiet AdLib |
| Music | none, AdLib |
| Options | the score box, shooting with two buttons, smoother scrolling on slow machines, SVGA |
| Keyboard | movement, eight keys; buttons, three |

- **A new game, loading and ending** ask first if a game goes on that hasn't
  been saved since the panel opened.
- **A key** that another line has is refused.
- **With two buttons** chosen, the key to shoot with can't be set.
- **A quiet AdLib** plays sounds at three quarters of their level (`0x1899a`).
- **Settings** are [written](../formats/galaxy-saves.md#settings) when the
  panel closes.

### Paddle War

Keen's paddle is below, the computer's above, and the first to 21 wins
(`0x1c241`). It goes by single ticks:

- Keen goes 2 pixels, the computer 1 and rests at every third tick.
- The ball starts at three quarters of a pixel down or up, and 70 ticks after
  the last point. After each ten hits of Keen's it's a quarter faster, up to
  3 pixels.
- Where it hits a paddle decides how it goes on across.

## In Reluva

- **Joysticks and gamepads** are the launcher's, so their three lines are off.
- **SVGA and smoother scrolling** can be chosen and are kept, but change
  nothing: they're for the card and slow computers.
- **The launcher's controls** press the keys that the game starts with, and
  those chosen here work besides.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE` and `KEEN5E.EXE`, at the
  addresses given.
- **Checked** against both in DOSBox: the first menu, the options, the
  settings and a loaded game's message match pixel for pixel.
- `keen.engine` goes through it in a made-up game.
