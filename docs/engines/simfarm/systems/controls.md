# SimFarm: controls

> **Status:** partial · **Code:** `src/engines/simfarm/controls.cpp` · **Checked against:** the program running in Reluva · **Confidence:** confirmed by running it, unless marked

## Overview

The game has no settings for its keys: they're fixed in its program. Game
Controls lists them, and Reluva gives the program the key or button it knows
for whatever the player has bound.

## How it works

### The game's keys

From its accelerators and the *Edit* window's keyboard routine (5:3ce8).

| Keys | What they do |
|---|---|
| Left button | Select, use the tool, press |
| Right button, on a building of the farm | Take its roof off, to see what's stored in it, or put it back (5:2c2c, 25:0728) |
| Ctrl+0 to Ctrl+4 | Pause, *Slow*, *Normal*, *Fast*, *Ultra* |
| Ctrl+N, L, C, S, A | New Game, Load Game, Load Crop, Save, Save As |
| Ctrl+M, Ctrl+O | Music, Sound |
| Ctrl+F6, Ctrl+F4 | Next window, close it |
| F1, Alt+F1 | [Help](help.md), help on the window in front |
| Digits, Enter | In the *Bank*, the sum and *OK* |

The arrows don't scroll the map. The right button does nothing on a field,
or on the town's buildings.

### The airplane

*Buy* has a *Crop Duster*, $6000, once the town has an airport, one of the
things it votes on at the new year. It waits there: the magnifying glass on
it opens *Airplane*, to fill its tank, buy one of three sprays, mend it, and
fly. *FLY!* does nothing while the game is paused (49:0b17), and without gas
it falls at once.

| Keys | In flight (5:2d34, 5:3ce8) |
|---|---|
| Left, Right | Turn, an eighth of a circle |
| Page Up, Page Down | Climb, descend |
| Home | Start or stop spraying |
| End | Come down. It's wrecked anywhere but at the airport *(from the code)*; a safe landing hasn't been seen |

### Words

The *Edit* window's routine also knows words typed letter by letter, then
Enter: `ALIEN`, `LLAMA`, `FUND` and `CORN`. What each does wasn't looked
into.

## In Reluva

`src/engines/simfarm/controls.cpp` lists the controls and the program's key
for each; what the player has bound reaches it as
[every such program's](../../../common/x86/win16-host.md#how-it-works) does.

- **In a menu, a dialog or a box for text** every key and button is itself,
  so a farm's name can be typed whatever is bound.
- Turning, climbing and descending repeat while held, as a keyboard repeats.
- **Pause/Break** stops all of it, music and help too, once Manual Pause is
  on in Game Settings. The game's own Ctrl+0 stops only the farm.

## Sources and checks

- **Where the facts come from:** the program's tables and code, at the
  addresses above, and running it.
- `simfarm.unit.controls`, and the `controls` and `airplane` steps of the
  [game-files test](../TESTING.md#the-game-files-test).

## Open questions

- T and V in the *Edit* window choose tools (numbers 0x2b and 0x46) that
  aren't in the toolbox. Nothing was seen to change; they aren't in Game
  Controls, and reach the program as they are.
