# Galaxy Angel: the battles

> **Status:** partial · **Code:** `src/engines/ikusa/tools/autoplay.cpp` · **Checked against:** the program, run in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

Each of the 22 battles is a
[table](../formats/tables.md#a-battle-mp01_1_1tbl), started by
[a scene](../formats/scripts.md#leaving-the-scripts), fought in 3D against a
clock that runs down from 15 minutes in those seen. The player gives the orders, to the
Elsior, the mother ship, and the five pilots' ships. The rules are in
`GA.exe`; this page has how it's controlled, and what of its state Reluva's
tools use.

## How it works

### Ships and orders

A ship is picked by its icon at the left, or by 0 to 5 on the keyboard: 0 is
the Elsior. Its panel, bottom right, has its pilot, hull (HP), energy (EN)
and spirits (SP), and its present order. A right click on the icon opens the
orders' menu, and the clock stops till it's closed:

| Order | Key | |
|---|---|---|
| 待機 | H | waits |
| 移動 | M | goes to a place |
| 攻撃 | A | attacks an enemy |
| 必殺技 | F | the pilot's special attack; grey until she can |
| 護衛 | G | guards a ship |
| 補給 | S | goes back to the Elsior, which mends its hull and fills its energy |
| 行動設定 ▸ | | whether it looks for enemies, and fires back, by itself |
| 情報 ▸ | | about it |

One that needs a target shows the battle as a map, its clock stopped, until
an enemy, ship or place is clicked. A ship's icon at the left does for the
ship. Esc or a right click calls it off.

A special attack can be made once the spirits are full. Vanilla's needs no
target: it mends the ships around her, the Elsior too.

### What decides them

Left without orders, the pilots fight by themselves, which is enough for
many of the battles, but not for all. What matters most is
[their mood](../formats/saves.md#a-pilot), which comes of the answers given in
the story just before. One battle of chapter 9 (922) was fought from the same
saved game with one number changed at a time, for all five:

| Changed | Enemies destroyed | |
|---|---|---|
| nothing, their mood being 0 | 6 of 11 | lost |
| their mood, to 40 | 11 of 11 | won, the Elsior at 82% |
| how much they like the player, from 28 to 58, to 90 | 7 of 11 | lost |
| number 1, to 40 | 3 of 11 | lost |
| number 6, to 90 | 2 of 11 | lost |

The others make no difference beyond chance. After their mood come their
special attacks, and going back for repairs before they're
lost.

### The other keys

From the code (0x4176e0), each tried but those marked:

| Key | What it does |
|---|---|
| P, Pause | stops the clock, and starts it again |
| Esc | closes what's open; else [a menu](running.md#the-screens), for going back to the title screen |
| Page Up, Page Down | choose the ship before, and the one after, and look at it |
| Space | looks at the ship chosen |
| C | the map of all, and back |
| Arrows | turn and tilt the view |
| Keypad 4, 6, 8, 2 | move it *(from the code)* |
| Keypad +, − | bring it nearer, and take it further |
| Home, End | bring it as near, and take it as far, as it goes |
| W | changes the small map, top right |
| I, O | the page about the ship chosen, and the one about the battle: what wins and loses it. The clock stops |
| F2, F3 | the view moves smoothly or not, and turns with the ship or not |
| F4 | the view moves by itself, or not |
| F5 | which ships have their names and hulls shown |
| F6, F7, F8 | show and hide the small map, the buttons, and the marks on targets |
| Enter | not seen to do anything; goes on with something (0x44fbd0) *(inferred)* |
| R | an order by its number, 7 (0x44f8d0); not seen to do anything |

F2 to F8 each say what they've done at the left of the picture.

Most are on the panel at the bottom: the two views, turning, nearer and
further, moving, and the ship before and after.

### How it ends

Won, with the results' page and then the story going on; or lost, with GAME
OVER and a button back to the title screen. What wins and loses each is in
[its table](../formats/tables.md#a-battle-mp01_1_1tbl), and
`reluva-tool ikusa battles` lists them.

### Its state

The battle's screen (number 2, [running.md](running.md#the-screens)) has,
from its start:

| Offset | What |
|---|---|
| 0x398c, 0x31cc | both other than 0 once it can be given orders |
| 0x31c8, 0x224 | 0 while it can (0x31c8: it's over *(inferred)*) |
| 0x50 | the battle itself |

And the battle:

| Offset | What |
|---|---|
| 0x1f0, 0x1f4 | the table of its objects, and of the number each slot has |
| 0x1ac4 | for each of 15 kinds, the first object: 4 is ships of the player's side, 5 is enemies |
| 0x2f8c | the player's ships by number, the Elsior first |
| 0x2fe4 | the ship chosen |
| 0x292c | the camera |
| 0x2fdc | the orders' menu |
| 0x2a8 | what the mouse goes to first, and the clock waits for: that menu, or the map an order's target is clicked on |

A ship has its full hull at 0x31c and its present one at 0x320, then the same
of its energy, at 0x324 and 0x328. The Elsior's hull is 80,000, and the five
ships' 7,000 to 15,000.

An object is named by a handle of two numbers: the low 12 bits of the first
are its slot, and the low 20 of the second have to be the slot's number
(0x43b290). Each object has its kind in bits 4 to 7 of 0xc, the next of its
kind at 0x28, and its place, x, y and z, at 0x58. The camera's matrix is at
0xdc, a point times it being where it's seen from the camera, 30 degrees from
the picture's top to its bottom. In the battles with a flagship seen, it's the
first of the enemies *(seen, not traced)*.

## In Reluva

The game's own code runs the battles, by
[the player's own controls](controls.md#in-reluva). `reluva-tool ikusa run
-play` gives orders in them, every 1,500 frames: a ship whose hull is under half goes back
for repairs, and the others make their special attacks when they can, at the
enemy nearest them. Where that lost a battle, it loads the game, and sends all
five at the first enemy, then at the one nearest the Elsior.

## Sources and checks

- **Where the facts come from:** the code of version 1.00's `GA.exe`, at the
  addresses given, and the battles as they ran.
- **How it was checked:** each order and key not marked was given in a
  battle, by mouse and by keyboard, and its picture looked at. The places
  worked out for ships were within three pixels of where they were drawn.

## Open questions

- How hits and damage are worked out, and what the liking does to them.
