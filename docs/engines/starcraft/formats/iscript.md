# StarCraft: animations (`iscript.bin`)

> **Status:** decoded · **Code:** `src/engines/starcraft/formats/scripts.cpp` · **Checked on:** the files of 1.00, 1.04 and 1.05, 4 of them · **Confidence:** from the code unless marked

## Overview

`scripts\iscript.bin` says what every picture does, a step at a time: its
frames, how long each is shown, and the sounds, shots and other pictures
that go with it. A row of [`images.dat`](dat.md) has the number of its
script. With Brood War the file is the same. `scripts\iscriptx.bin` isn't
used: the program never names it, and its scripts don't follow this
layout to the end.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the list is |
| 4 | | Headers and scripts, mixed |
| | 4 a row | The list: a script's number and its header's place, 2 bytes each, up to a number of 0xffff |

In the CD's version, 1.00's, the list is at 0, with nothing before it.

### A header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `SCPE` |
| 4 | 1 | The highest animation's number |
| 5 | 3 | 0 |
| 8 | 2 each | Where each animation starts; 0 for one it hasn't |

### The animations

What each is for: from where the program starts it (calls to 0x410c80), and
which units have it.

| Number | When |
|---|---|
| 0 | When it's made |
| 1 | Its death |
| 2 | An attack on the ground |
| 3 | An attack on the air |
| 4 | Not used |
| 5 | The attack on the ground again |
| 6 | The attack on the air again |
| 7 | A spell |
| 8 | After an attack on the ground |
| 9 | After an attack on the air |
| 10 | Not used |
| 11 | Starts to move |
| 12 | Stops moving |
| 13 | Its own: a siege tank's, for example *(inferred)* |
| 14 | A second of its own *(inferred)* |
| 15 | A building nearly built |
| 16 | A building built |
| 17 | Landing |
| 18 | Lifting off |
| 19 | A building at work |
| 20 | Its work ends |
| 21 | Warping in |
| 22 | Not used |
| 23 | When it's made in the map editor *(inferred)* |
| 24 | Disabled |
| 25 | Burrowing |
| 26 | Coming up |
| 27 | Enabled again |

### The commands

A byte, then its operands; 0x40a38c carries them out. The operands: `b` a byte, `w` two bytes, `g` two bytes, a place in the
script to go to, and `n`
a byte that counts the sounds after it, of 2 bytes each. The names are
those `reluva-tool` prints.

| Code | Name | Operands | What it does |
|---|---|---|---|
| 00 | frame | w | Shows this frame |
| 01 | frame of terrain | w | The same, plus the ground's number (0 to 7), if there are enough frames |
| 02 | move x | b | Moves the picture to x |
| 03 | move y | b | Moves the picture to y |
| 04 | move | b b | Moves the picture to x, y |
| 05 | wait | b | Waits so many steps |
| 06 | wait between | b b | Waits a number of steps at random between the two |
| 07 | go to | g | Goes on elsewhere |
| 08 | picture over | w b b | A new picture (its row in `images.dat`) over this one, at x, y |
| 09 | picture under | w b b | The same, under it |
| 0a | picture over at special place | w | The same, over it, where the special overlay says |
| 0b | picture under at special place | w | The same, under it |
| 0c | nothing | – | Nothing; not in the file |
| 0d | picture over at place | w b b | A new picture over this one, at an overlay's place: which overlay, which place |
| 0e | picture under at place | w b b | The same, under it |
| 0f | sprite above | w b b | A new sprite (its row in `sprites.dat`) a level above this one, at x, y from it |
| 10 | sprite below | w b b | The same, a level below; not in the file |
| 11 | sprite on ground | w b b | The same, on the ground's level |
| 12 | moving sprite | w | A new moving sprite (its row in `flingy.dat`); not in the file *(inferred)* |
| 13 | sprite facing same | w b b | A new sprite on this one's level, facing the same way, unless this one is cloaked |
| 14 | sprite below facing same | w b b | The same, a level below |
| 15 | sprite above at place | w b | A new sprite at a place of the attack's overlay, facing a way of its own |
| 16 | end | – | Removes the picture |
| 17 | mirror | b | Shows it mirrored, or not |
| 18 | sound | w | Plays a sound (its row in `sfxdata.dat`) |
| 19 | sound of | n | Plays one of these sounds |
| 1a | sound between | w w | Plays one of the sounds from the first to the second |
| 1b | hit | – | The weapon does its harm to the target |
| 1c | hit with sound of | n | The same, with one of these sounds |
| 1d | same frame as main picture | – | Shows the frame the sprite's main picture does |
| 1e | maybe go to | b g | Goes there by chance, so many times in 256 |
| 1f | turn left | b | Turns left, in 32nds of a turn |
| 20 | turn right | b | Turns right, in 32nds of a turn |
| 21 | turn right without target | – | Turns right by one, if there's no target |
| 22 | turn either way | b | Turns by so many 32nds, left or right by chance |
| 23 | step ahead | b | Puts the point the unit walks to so far ahead *(inferred)* |
| 24 | set sprite flags | b | Sets flags of the sprite |
| 25 | attack with | b | Fires: 1 the weapon against the ground, else the one against the air |
| 26 | attack | – | Fires the weapon that suits the target |
| 27 | cast | – | Casts what the unit was told to |
| 28 | use weapon | b | Fires this weapon (its row in `weapons.dat`) |
| 29 | move ahead | b | Moves the unit ahead; an upgrade of its speed counts |
| 2a | can attack again | – | The unit may attack again |
| 2b | frame facing as main picture | b | Shows this frame, facing as the main picture |
| 2c | frame set as main picture | b | Shows a frame of this set of frames, the one the main picture shows of its own |
| 2d | clear a flag | – | Clears a flag nothing was seen to read |
| 2e | start uninterrupted | – | What follows can't be broken off by an order |
| 2f | end uninterrupted | – | It can again |
| 30 | wait while attacking | – | Waits, while there's a target |
| 31 | attack from distance | b | Fires the weapon against the ground, from so far in front |
| 32 | hide | – | Hides the picture |
| 33 | show | – | Shows it again |
| 34 | face | b | Faces a way, in 32nds of a turn |
| 35 | call | g | Goes there, to come back |
| 36 | return | – | Comes back |
| 37 | set speed | w | Sets the unit's top speed |
| 38 | flame at place | b | A flame or a shot's flash, at the special overlay's place |
| 39 | go to unless main picture | g | Goes there, if this isn't the sprite's main picture |
| 3a | go to if target within | w g | Goes there, if the target is within so many pixels |
| 3b | go to if target towards | w w g | Goes there, if the target is that way, give or take the second |
| 3c | go to if facing | w w g | Goes there, if the unit faces that way, give or take the second |
| 3d | shadow | b b | A new picture under this one, of the next row: its shadow; at x, y |
| 3e | nothing | – | Nothing; not in the file |
| 3f | go to if in the air | g | Goes there, if the unit is in the air |
| 40 | set picture's number | w | Sets a number kept with the picture; what for isn't traced |
| 41 | clear sprite flags | b | Clears flags of the sprite |
| 42 | sprite above if it fits | w b b | A new sprite a level above, if there's room for it |
| 43 | nothing | – | Nothing; not in the file |
| 44 | hit | – | As 1b |

An overlay is one of the picture's five, in this order: attack, damage,
special, landing and lifting off ([overlay.md](overlay.md)).

## In Reluva

`ScriptFile` reads the file, following each script from where it starts.
Only `reluva-tool` and the tests use it: the game runs its own.
`reluva-tool starcraft describe` prints the scripts, with the names above.

## Sources and checks

- **Where the facts come from:** the program that carries the commands out,
  in 1.05's `StarCraft.exe`.
- **How it was checked:** every script was followed to its end: 398 with
  9,763 commands in 1.05's file. No command is unknown, none shares bytes
  with another, and only unused bytes are left. The older file does the same
  *(confirmed)*. `starcraft.unit.formats` (`animations`) reads files made in
  code.

## Open questions

- What the number set by 40 is for.
