# StarCraft: computer players' scripts (`aiscript.bin`, `bwscript.bin`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/scripts.cpp` · **Checked on:** the files of 1.00, 1.04 and 1.05, 4 of them · **Confidence:** from the code unless marked

## Overview

`scripts\aiscript.bin` has the plans the computer plays by: what to build
and when, and when to attack. A town runs one; a map's
[trigger](trigger.md) can start one by its name. Brood War adds
`scripts\bwscript.bin`, with those of its own missions.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the list is |
| 4 | | The scripts |
| | 16 or 8 a row | The list, up to a row that starts with 0 |

In the CD's version, 1.00's, the list is at 0, with nothing before it.

### The list

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The name: four letters |
| 4 | 4 | Where the script starts; 0 if it's in `bwscript.bin` |
| 8 | 4 | What the map editor calls it: a text of `stat_txt.tbl`; 0 for none |
| 12 | 4 | Flags; what for isn't worked out |

`bwscript.bin` has the first two fields alone.

### The commands

A byte, then its operands; 0x4930da carries them out. The operands: `b` a byte, `w` two bytes, `g` two bytes, a place in the
script to go to, `s` two
bytes, a place where another script starts, and `d` four bytes. The names
are those `reluva-tool` prints. The area is the one the trigger names.

| Code | Name | Operands | What it does |
|---|---|---|---|
| 00 | go to | g | Goes on elsewhere |
| 01 | go to if it has no | w g | Goes there, if the player has none of this unit |
| 02 | wait | w | Waits so many steps |
| 03 | start town | – | Starts a town at the player's start |
| 04 | start town in area | – | Starts a town in the area |
| 05 | expand | b s | Starts this script for a new town, if there are at most so many |
| 06 | build | b w b | So many of this unit are to be built, with this priority |
| 07 | upgrade | b w b | This upgrade to this level, with this priority |
| 08 | research | w b | This technology, with this priority |
| 09 | wait until built | b w | Waits until so many are built |
| 0a | wait until begun | b w | Waits until so many are begun |
| 0b | clear attack | – | Empties the attack's list |
| 0c | add to attack | b w | Adds so many of this unit to it |
| 0d | prepare attack | – | Gathers the attack |
| 0e | attack | – | Sends it, and waits for it to be on its way |
| 0f | wait for flag 1 | – | Waits until flag 1 of the player's is set: the town is safe *(inferred)* |
| 10 | reset regions | – | Looks through the regions anew *(inferred)* |
| 11 | build bunkers | – | Bunkers in every region that needs them |
| 12 | wait for bunkers | – | Waits for them |
| 13 | defence 1: build | b w | Adds so many of this unit to what's built against an attack: ground units against the ground |
| 14 | defence 2: build | b w | The same: ground units against the air |
| 15 | defence 3: build | b w | The same: air units against the ground |
| 16 | defence 4: build | b w | The same: air units against the air |
| 17 | defence 1: use | b w | Adds them to what is sent, of the units there are: as 13 |
| 18 | defence 2: use | b w | As 14 |
| 19 | defence 3: use | b w | As 15 |
| 1a | defence 4: use | b w | As 16 |
| 1b | clear defence 1 | – | Empties the lists of 13 and 17 *(inferred)* |
| 1c | clear defence 2 | – | Of 14 and 18 *(inferred)* |
| 1d | clear defence 3 | – | Of 15 and 19 *(inferred)* |
| 1e | clear defence 4 | – | Of 16 and 1a *(inferred)* |
| 1f | attack with every unit | b | Every unit attacks: 0 the places that matter, 1 any |
| 20 | make enemies of players here | – | Players with units in the area become enemies |
| 21 | make allies of players here | – | And allies |
| 22 | set least guard | b | The fewest units a region is guarded by *(inferred)* |
| 23 | set flag 4 | – | What 36 clears; a unit is then built without being asked for *(inferred)* |
| 24 | stop | – | Ends the script |
| 25 | give units to rescuers | – | Gives every unit to whoever may rescue it |
| 26 | send dark templars here | – | Dark templars go to the area |
| 27 | debug message | g | Goes on elsewhere; a text follows, which isn't shown |
| 28 | fail | – | Stops the game with an error; not in the files |
| 29 | enter bunkers here | – | Units in the area enter the nearest bunkers |
| 2a | value this area more | – | The area counts for at least 200 to the computer |
| 2b | set flag 8 | – | Not traced |
| 2c | clear flag 8 | – | Not traced |
| 2d | set minutes between nukes | b | Minutes between two nuclear strikes |
| 2e | set largest attack | w | The most an attack may weigh |
| 2f | clear combat data | – | Forgets the fights there were in the area |
| 30 | maybe go to | b g | Goes there by chance, so many times in 256 |
| 31 | go to after minutes | b g | Goes there after so many minutes |
| 32 | set flag 16 | – | Not traced |
| 33 | clear flag 16 | – | Not traced |
| 34 | build turrets | – | Missile turrets in every region that needs them |
| 35 | wait for turrets | – | Waits for them |
| 36 | clear flag 4 | – | The other way from 23 |
| 37 | weigh attack | w | Not traced; its number is one of a list of units' |
| 38 | set flag 32 | – | The rules of the campaigns' missions, not of a custom game *(inferred)* |
| 39 | go to by enemy's race | g g g | Goes to the first if the nearest enemy is Terran, the second if Zerg, the third if Protoss |
| 3a | go to if area smaller than | b g | Goes there, if so little ground can be reached that a unit would be stuck *(inferred)* |
| 3b | move workers here | b | Takes so many workers from another town |
| 3c | go to if enemy is near | g | Goes there, if a unit of the player's can be reached over the ground from the area *(inferred)* |
| 3d | guard here | w b | So many of this unit stand guard here |
| 3e | train and wait until built | b w | As 09, and has them built |
| 3f | guard resources | w | This unit guards every field of minerals and every geyser |
| 40 | call | g | Goes there, to come back |
| 41 | return | – | Comes back |
| 42 | go to if attack is weaker | g | Goes there, if the enemy's units near the area are stronger than the attack |
| 43 | set gas workers | b | How many workers gather gas *(guessed)* |
| 44 | set default script | s | The script a town starts with, when it isn't told another *(inferred)* |
| 45 | build now | b w | As 06, with priority 80 |
| 46 | train | b w | As 3e, without waiting |
| 47 | wait for flag 1024 | – | Waits until flag 1024 of the player's is set; when isn't traced |
| 48 | start beside | s | Starts another script beside this one |
| 49 | go to unless enemy suits | b g | Goes there, unless the enemy's army is one the attack can beat *(inferred)* |
| 4a | nothing | w | Nothing |
| 4b | set most | b w | The player is to have at most so many of this unit |
| 4c | train and wait until begun | b w | As 3e, counting those begun |
| 4d | set flag 2048 | – | Not traced |
| 4e | wait until it has | b w | Waits until it has so many |
| 4f | set number 79 | b | A count that 4d's flag makes use of; not traced |
| 50 | set target area | – | Keeps the area for 51 |
| 51 | patrol to target area | – | Units in the area patrol to the one kept |
| 52 | give resources if poor | – | Gives 2,000 minerals and gas, if there are fewer than 500 |
| 53 | add spare to attack | b b w | Adds to the attack what the player has of this unit but for the first, at most the second |
| 54 | go to if it has resources | w w g | Goes there, if there are so many minerals and so much gas |
| 55 | enter transports here | – | Units in the area enter transports |
| 56 | leave transports here | – | Transports in the area let them out |
| 57 | share sight with | b | Shares what the player sees with this player |
| 58 | stop sharing sight with | b | Stops sharing it |
| 59 | nuke here | – | A nuclear strike on the area |
| 5a | nothing | – | Nothing |
| 5b | clear lone regions | – | Frees regions of guards that nothing needs *(inferred)* |
| 5c | guard where units are | – | Guards the regions its units are in *(inferred)* |
| 5d | go to if enemy has | w g | Goes there, if an enemy has this unit |
| 5e | go to if enemy exists and it has resources | w w g | The same, if there are so many minerals and gas too |
| 5f | go to by start's number | b b g | Goes there, by comparing a number kept as the first towns start |
| 60 | add to attack at first start | b w | Adds to the attack, if that number is 0 |
| 61 | stop the scripts that may be stopped | – | Ends the player's scripts that have done 62 |
| 62 | may be stopped | – | This script may be ended by 61 |
| 63 | wait for regions | – | Waits until the regions have what they need *(inferred)* |
| 64 | prepare attack at once | – | As 0d, without waiting for units still to be built *(inferred)* |
| 65 | guard dogs here | – | Units in the area get the order the texts call *Junk Yard Dog* |
| 66 | start time between nukes | – | Counts the minutes of 2d from now |
| 67 | web here | – | A corsair's disruption web on the area |
| 68 | recall here | – | An arbiter's recall to the area |
| 69 | set random seed | d | Sets what the game's random numbers start from |
| 6a | go to if it has | w g | Goes there, if the player has this unit |
| 6b | fill nuclear silo | – | Puts a warhead in a nuclear silo |
| 6c | make unit at | w w w | Makes this unit at x, y |
| 6d | nuke at | w w | A nuclear strike at x, y |
| 6e | help allies | – | What a region counts for comes from allies and enemies too *(inferred)* |
| 6f | expand to | b s | Starts this script for a town at this base |
| 70 | go to if towns are | b g | Goes there, if the player has so many towns |

## In Reluva

`ScriptFile` reads both files, following each script from where it starts.
Only `reluva-tool` and the tests use it: the game runs its own.
`reluva-tool starcraft describe` prints the scripts, with the names above.

## Sources and checks

- **Where the facts come from:** the program that carries the commands out,
  in 1.05's `StarCraft.exe`. The names the map editor shows say what many of
  the one-command scripts do, such as *Enter Closest Bunker*.
- **How it was checked:** which operands a command has was seen by running
  each in the Unicorn emulator. Then every script was followed to its end:
  15,281 commands in 1.05's `aiscript.bin` and 7,691 in `bwscript.bin`. No
  command is unknown, none shares bytes with another, and only unused bytes
  are left. The older files do the same *(confirmed)*.
  `starcraft.unit.formats` (`computer`) reads files made in code.

## Open questions

- The commands marked as not traced, and the flags of the list.
