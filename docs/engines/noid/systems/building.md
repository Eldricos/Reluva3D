# Avoid the Noid: doors, keys, trap doors, phones and the ending

> **Status:** done · **Code:** `src/engines/noid/game/building.cpp`, `game.cpp` · **Checked against:** the original in DOSBox, film frame by film frame · **Confidence:** confirmed unless marked

## Overview

What stands on the building's floors: doors that need keys, keys to pick up,
trap doors that open underfoot, phones that may help or go off, and the
computer that opens the way to the last door. With it, what a pizza and a
game end by, lost or won.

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
- **Floor 29's left door** has a second lock, which only [the
  computer](#floor-29s-computer) opens. Until then the door shows two
  pictures by turns, only on the screen that's visible (`068b:01d8`), and no
  key fits it.

### Keys

`0601:01ac`. The player takes one when its top left corner is within their
sprite's rectangle, whatever they're doing. It's worth 100 points.

**On the roof** there's one at a time, three in all (`0601:01f9`,
`0601:066f`):

- It stays for 10 frames, then goes to another place at random: 0 to 240
  across in steps of 8, 120 to 169 down. It draws again until that isn't
  from 50 left of the player to 72 right.
- Once it's taken, the next is at 25 across and 110 down, unseen until it
  first moves, 51 frames later.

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
- Kinds 6 and 8, [floor 29's computer](#floor-29s-computer) and
  [floor 30's last door](#the-last-door), are used as phones are but never
  ring.

The boxes for the others come up in the middle of the screen by
[a fade](screens.md#the-fades), and wait for a key (`0069:1907`).

### Floor 29's computer

It shows its screen, `COMPUTER.XYZ`, for the
[access code](screens.md#typing-the-access-code) (`0299:000b`). Giving up
with Esc changes nothing. What a code does (`0299:01a9`):

- **The right one** gives the storey's phone, which was a bomb, a key. The
  lock on the left door opens in 28 frames, for 2,500 points
  (`068b:01d8`). Then the door is a shut one like the others, which that key
  unlocks, and the computer has no more use.
- **A wrong one** blows up the player.

### The last door

`086a:0be5`. Floor 30's has three locks. Enter opens one, with a key; any
will do. After the first a box, `FINALD.XYZ`, says there are two to go. The
keys are the roof's.

### Winning

`086a:0c0d`, as the third lock opens:

1. The door opens, in `FINAL.XYZ`'s first two pictures, for 48 and 52 ticks.
2. Its third, the last scene, comes by a fade, over the status bar without
   its score.
3. The time left is counted down, a second each 10 ms, for 10 points each.
   The score climbs to them as it does in play, but it's behind when the
   clock gets to zero, and stays so: by 77 in one film, at 17,573.
4. After a second, *Game Over* is shown beside the scene until a key is
   pressed. One pressed before counts. Then there's the title.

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

- `noid::Game` does it, in `building.cpp`, and the clock and Game Over in
  `game.cpp`. Its `Host` shows what stops the game: `noid::Session` has the
  boxes, typing the code, the bomb's scene, the last door's and the waits.
- What the phones, the lock and the last scene sound like is on
  [the sound's page](sound.md).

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
  - Floor 29's computer: the code given up, taken back, wrong and right;
    then its key, the door, floor 30 and the roof.
  - From the roof to the end: its three keys taken, the last door's three
    locks, the last scene, the count and *Game Over*. Of the count's 944
    pictures, 519 are Reluva's, and all but 6 of the others are between two
    of them, with a digit half drawn.
  - The access code and the roof's keys were read from DOSBox's memory while
    it ran, by [a program that played](../REVERSE_ENGINEERING.md#playing-by-program).
  - A whole game, from the title through all 30 floors to the last scene, by
    the same seed and [the same keys in the same
    frames](../REVERSE_ENGINEERING.md#playing-by-program). The game's state was
    the same at the end of each of its 2,008 frames, and so was the final
    score, 19,180. Of the 2,304 pictures Reluva held for 45 ms or longer, the
    film has 2,242, in order and to the pixel. The other 62 were each looked
    at: 41 are the title giving way to the street, and 19 the computer's box
    closing, with the blank blinked the other way, since those keys came a
    little sooner or later; one is a frame more before the last key, and one
    is after the film's end.
  - The same game as a CGA's: the same 2,008 frames and score, and 2,240 of
    2,302 pictures, the other 62 for the same reasons. For the keys to come
    in the same frames, Reluva kept the EGA's 16 ms there.
  - Nine more films as a CGA's: pizzas lost on floors 19 to 24 and the roof,
    with nobody at the keys; phones of each kind; doors, keys, Noid Avoiders
    and the help box. Every picture was Reluva's.
  - Seven films as a Hercules's, dot for dot: pizzas lost on floors 19 to 21
    and the roof; phones, doors, keys, Noid Avoiders and the help box. Two
    with boxes were compared with the original's [status
    bar](../KNOWN_DIFFERENCES.md#bugs-fixed) put into a copy of Reluva. An
    eighth has the last door, the last scene, the count and *Game Over*: the
    player and a key were put at the door in both.
- `noid.unit.dangers` and `noid.unit.ending` test the rules on made-up data.
  The `play` step of `noid.gamedata` wins a game from the title on the game's,
  and loses five pizzas in another run, once with each card.

## Open questions

None now.
