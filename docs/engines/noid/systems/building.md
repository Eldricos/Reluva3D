# Avoid the Noid: doors, keys, trap doors and phones

> **Status:** partial · **Code:** `src/engines/noid/game/building.cpp`, `game.cpp` · **Checked against:** the original in DOSBox, film frame by film frame · **Confidence:** confirmed unless marked

## Overview

What stands on the building's floors: doors that need keys, keys to pick up,
trap doors that open underfoot, and phones that may help or go off. With it,
what a pizza and a game end by.

## How it works

Positions, screens and storeys are as on [the player's page](player.md).
Where everything stands is in the
[program's tables](../formats/program.md#layout). Keys taken, doors unlocked
and phones used stay so for the rest of the game, on every visit. A new game
puts them back (`0601:0808`, `068b:0440`, `086a:0ef5`).

### Doors

`068b:0001`. Every screen but the street and the roof has one at each side
of each storey, open or shut. A shut one [stops the
player](player.md#moving).

- **Enter** unlocks it (`0069:129b`), with a key, standing at 12 or less, or
  280 or more, and facing it. That takes 24 frames; the door opens, and the
  key is gone, at the eighteenth (`068b:03ad`).
- **Noids** go through shut ones too, which then show open: from 281 to 309
  on the right, and from -17 to 11 on the left.
- **Floor 29's left door** has a lock no key opens. It shows its two
  pictures by turns, only on the screen that's visible.

### Keys

`0601:01ac`. The player takes one when its top left corner is within their
sprite's rectangle, whatever they're doing. It's worth 100 points.

### Trap doors

`04d2:000f`. One opens under a player who isn't jumping, knocked down or
blown up, while their left side is 2 to 22 pixels right of its own.

The player stops, and flails for four frames. Then they fall 10 pixels a
frame to the storey below, still flailing until 35 above the floor
(`06d2:000b`). It costs only the way back up. The trap door shuts as they
land (`04d2:0327`), and opens again the next time.

### Phones

A phone rings while the player is on its storey, and ends the ring it's at
when they leave (`086a:000a`). Its two rings, by turns, tell its kind:

| Kind | First: frames, then pause | Second | Answered |
|---|---|---|---|
| 1 | 10, 15 | 10, 15 | The Noid's bomb |
| 2 | 10, 15 | 2, 5 | The bomb, after two rounds of laughs |
| 3 | 10, 15 | 20, 25 | The bomb, after three |
| 4 | 2, 5 | 2, 5 | A key, and 100 points |
| 5 | 4, 4 | 2, 5 | A clue |
| 7 | 2, 4 | 2, 5 | 1,000 points, two pizzas and two Noid Avoiders |

- **Enter** answers it (`086a:0423`): not running, from less than 10 pixels
  left of it to 9 right, and 10 further left when facing left.
- **After its key or bonus,** a phone is a bomb of kind 1. A clue can be
  had again.
- **A clue** is one figure of floor 29's access code, and which: the first
  on floors 16 to 18, the second on 19 to 21, the third on 25 to 27
  (`086a:0e46`). The code is a game's first random number, 0 to 999
  (`0299:0201`).
- **A bomb** shows the hand that takes the phone, and the caller's face
  beside it laughing, then blowing up the player (`086a:05e1`). It costs the
  pizza.
- Kinds 6 and 8, floor 29's computer and floor 30's last door, are used as
  phones are but never ring.

The boxes for the others come up in the middle of the screen by
[a fade](screens.md#the-fades), and wait for a key (`0069:1907`).

### The clock

`07b5:0877`. It starts at 30:00, and four frames are a second of it: 0.44 of
a real one, so half an hour is 13 minutes and 11 seconds. It stands still
with the game, for boxes, effects and the Noid's laughter. When it runs out,
the pizza is lost and so is the game, however many are left.

### Losing a pizza

`0069:062e`. After a second, the Noid laughs
([its scene](screens.md#the-title)), unless a key was pressed since. The
player starts again on the same screen, on storey 1 at 30, with the Noids
gone.

A game starts with five. When the last is lost there's a box, *Game Over*,
low on the screen for up to 10 seconds, and then the title.

## In Reluva

- `noid::Game` does it, in `building.cpp`, and the clock and the end in
  `game.cpp`. Its `Host` shows what stops the game: `noid::Session` has the
  boxes, the bomb's scene and the waits.
- **Not done yet:** floor 29's computer and floor 30's last door, so floor
  29's left door stays shut ([PLAN.md](../PLAN.md), phase 5).

## Sources and checks

- **Where the facts come from:** the program at the addresses given, and
  films of it made by DOSBox 0.74-3.
- **How it was checked:** films compared as
  [the Noids'](noids.md#sources-and-checks) were, with keys sent at planned
  times. Each matched Reluva from its first frame to its end:
  - Floors 1 to 4: both keys taken, both doors unlocked, two Noid Avoiders
    used.
  - From the street up to floor 2, and down again through its trap door;
    and the same from floor 5 to 4.
  - Phones of kinds 1, 2, 3, 4, 5 and 7, each answered.
  - Five pizzas lost on floors 22 to 24, *Game Over* and the title.
  - The clock running out, on a copy that starts it at 14 seconds.
- `noid.unit.dangers` tests the rules on made-up data. The `play` step of
  `noid.gamedata` climbs from the street to floor 28 on the game's, by every
  door that has to be unlocked, and loses five pizzas in another run.

## Open questions

None now.
