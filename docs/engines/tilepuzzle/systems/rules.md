# Tile Puzzle: the rules

> **Status:** done · **Code:** `src/engines/tilepuzzle/game/world.h` · **Confidence:** Reluva's own

## Overview

The player walks a level from above, collects gems until the exit opens, and
gets to it. Boulders, doors, water and ice are in the way, and creatures.
Nothing is random: the same moves always end the same way.

## How it works

### Time

The game goes in ticks, 60 to a second. Everything moves from one cell to
the next, and is in the new cell from the moment it sets off.

| Step | Ticks |
|---|---|
| The player, and a boulder pushed | 10 |
| Sliding on ice, or carried by rollers | 5 |
| Beetle | 10 |
| Spider, scorpion | 14 |
| Mummy | 20 |
| Venom | 4 |
| A snake, between one spit and the next | 90 |

The player moves first in a tick, then boulders and creatures from the
level's top left to its bottom right, then venom, then the gates.

### Ground

| Ground | The player | A boulder | Creatures | Venom |
|---|---|---|---|---|
| Floor, flagstones, stepping stone | Yes | Yes | Yes | Yes |
| Walls: stone, brick, idol, torch | No | No | No | No |
| Water | Drowns | Fills it: it becomes a stepping stone | No | Yes |
| Sand | Yes | Yes | No | Yes |
| Ice | Slides on until stopped | Slides on until stopped | No | Yes |
| Rollers | Carried along | Carried along | No | Yes |
| Door | With a key of its colour, which is used up | No | No | No |
| Gate | While open | While open | While open | While open |
| Switch, plate | Yes | Yes | Yes | Yes |
| Sign | Yes, and reads it | No | No | No |
| Exit | Once it's open | No | No | No |

- **On ice** the player can't turn. Stopped by something, they can set off
  any way that's free.
- **Rollers** carry the player even against what's held. If their end is
  blocked, the player can walk off to a side.
- **A sign** shows its own message, or the level's hint if it has none.
- **A gate** that shuts on something in it does it no harm: it can leave.

### Link colours

Gates, switches and plates each have one of six colours: red, blue, green,
yellow, purple or cyan. They work only what has the same colour.

- **A switch** swaps the gates of its colour, open ones shut and shut ones
  open, each time the player, a boulder or a creature steps on it.
- **A plate** swaps them for as long as something rests on it. Two held plates
  of a colour are the same as one.

Keys and doors have colours of their own, which link nothing.

### Things

- **Gems** open the exit once the player has as many as the level asks for.
- **Keys** each open one door.
- **Boulders** are pushed one at a time, and never pulled. A gem, a key or a
  creature stops one.
- Gems and keys stop creatures and boulders, not venom.

### Creatures

| Creature | How it moves |
|---|---|
| Spider | Keeps the wall on its left: tries left, ahead, right, then back |
| Scorpion | Keeps the wall on its right: tries right, ahead, left, then back |
| Beetle | Goes ahead, and turns back when stopped |
| Mummy | Comes towards the player, first along the longer way across or down, else along the other; it doesn't look for a way round |
| Snake | Stays, and spits when the player is on its row, the way it faces, with nothing solid between |

Touching a creature or venom ends the level, from the moment either sets off
into the other's cell. Boulders stop creatures, so one can be used to shut a
creature in or to hide from a snake.

### The end

The player wins on reaching the open exit, and loses by drowning, being
caught, being hit by venom, or running out of time. A lost level starts
afresh.

## In Reluva

`World` holds a level being played, one `tick` at a time. `solve` searches
for a way to beat a small level: `reluva-tool tilepuzzle solve <level file>`.

## Sources and checks

- **Where the facts come from:** the rules are this engine's own.
- **How it was checked:** `tilepuzzle.unit.rules` has a small level for each.
