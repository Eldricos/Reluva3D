# Battleship: Surface Thunder: the scripts' commands

> **Status:** partial · **Code:** none: the game's own program runs its scripts · **Checked against:** the code only, but for `MAX RESCUE`, `GATE OPEN` and `GATE CLOSE`, seen in the second mission · **Confidence:** from the code unless marked

## Overview

Arcade's missions, Classic's computer player and Arcade's order of
missions are all small scripts ([gle.md](../formats/gle.md)): graphs
of commands, each answering 1 or 2. This page is what each command
does, read in the program: four tables of them, 187 commands, every
one bound to its code by name. Some don't do what their own
descriptions say, and a few have plain mistakes; those are noted where
they are.

## How it works

### The four tables

Each table is a `.sai` file in `Data.mgf` ([sai.md](../formats/sai.md)),
loaded by 0x4401e0, its commands then given their code by name
(0x440660). Seven commands come with every table (0x440110): `FLIPFLOP`,
`RANDOM`, `COUNT`, `GOTO`, `FLAG IF`, `FLAG SET` and `FLAG CLR`.

| Table | Commands | Kept at | Loaded at | What runs its scripts |
|---|---|---|---|---|
| `supreme.sai` | 122 | 0xbb3420 | 0x433ff7, as a mission starts | Arcade's objects' scripts, 375 of the `.gle` files |
| `classic.sai` | 29 | 0xcd9de4 | 0x401005 | Classic's computer player: `classicnew.gle` and `classicAdmiral.gle` |
| `mission.sai` | 15 | 0xb379e4 | 0x4370c5 | Arcade's order of missions: `missionflow.gle`, or `missionflowCheat.gle` |
| `femake.sai` | 21 | 0xcd9df0 | 0x4394d4, at start | Nothing in 1.0 (below) |

Every command the program gives code to is in its own table's file.
Some in the files have none: `ZIGZAG`, `FIREPOWER` and `HIDEFLIP` of
Arcade's, and `START`, `END` and `LABEL` everywhere. Any command with
no code of its own has 0x44cb30, which the run takes as answering 1
without calling it (0x44070a).

### How a command is called

The run (0x4406b0) calls a command's code with pointers to the node's
two numbers, `code(&number1, &number2)` (0x440719 to 0x440721), and the
code pops them (`ret 8`). So a command can keep a count in its own
node: `DELAY`, `ECOUNT`, `ITERATE`, `COUNT` and `FLIPFLOP` do. Each
object loads its own copy of its script (0x405710, through 0x440400,
which reads the file into memory of its own each time), so those counts
are the object's, not shared by every object running the script.

A command answers 1 (the node's first way, "Y" in the descriptions) or
2, or -1 when it has moved the script itself (`GOTO`, `KILL`). A
command whose table entry has flag 4 (Classic's `FIRE LOC`, flags 5)
marks the script (0x44076f), so the run ends after it and the next
run goes on from the node after. Flag 2 stops the run before the
command, as [gle.md](../formats/gle.md#how-a-script-runs) has it:
`END` has it, which sends the script back to its start, and of
Arcade's, `GAMEWIN`, `GAMELOSE`, `KILL`, `NXTCHKPT` and `SINK`, which
then run first in the next frame.

In what follows, "the unit" is the script's own object, the first
object table's entry 0xc104e8 + 0x2f0 × its state's +0x170. A
variable *n* is the script's unit variable *n* (state +0x178 + 4*n*)
or waypoint variable *n* (+0x1c8), as the command's number says
([sai.md](../formats/sai.md#the-commands)). "Alive" is an object's
flag 0x1; "hidden" its flag 0x2. Several commands end by copying the
script's flags and variables to the other scripts of the unit's group
(0x4057e0): "copied to the group".

### Arcade's commands: flow, time and counters

| Command | What it does |
|---|---|
| `FLIPFLOP` | Flips its number 1 between 0 and 1, answering 1 on 1: 1 the first time, then 2, 1 and so on (0x440860) |
| `RANDOM` | 1 when `rand() % 100` is below number 1 (0x440880) |
| `COUNT` | If its number 2 is 0, copies number 1 into it and answers 1, else answers 2; nothing counts it down, so after the first time it always answers 2 (0x4408b0). No script uses it |
| `GOTO` | To its label's node (the label table, state +0x10), or the start if there's none; answers -1 (0x4408e0) |
| `FLAG IF`, `FLAG SET`, `FLAG CLR` | Test, set and clear the script's own flag *n* (0x440920, 0x440940, 0x440960) |
| `DELAY` | Answers 1 at once, then once every number 1 milliseconds of the game's clock, keeping the last time in its number 2 (0x4069b0) |
| `ECOUNT` | The same without the start: 1 when more than number 1 ms have passed since its number 2, then starts again (0x407720) |
| `ITERATE` | Counts up in its number 2: 1 while the count is up to number 1, then 2 once and back to 0; so number 1 + 1 times 1, one more than its description says (0x407750) |
| `LIFETIME` | 1 when more than number 1 ms have passed since the unit's +0x1e0, which is set when it's shown or comes on (0x407120) |
| `GTIME` | Sets the mission's countdown to end number 1 ms from now (0xc74400) (0x406290) |
| `GTLESS` | 1 when the countdown has run out, or less than number 1 ms of it is left (0x4062b0) |
| `GL IF`, `GL SET`, `GL CLR` | Test, set and clear global flag *n*, words at 0xc74404 that every script shares (0x406300, 0x406320, 0x4062e0) |
| `GC SET`, `GC INC`, `GC DEC` | Set global counter *n* (words at 0xc74454) to number 2, add 1, take 1 (0x4082f0, 0x408310, 0x408330) |
| `GC LESS` | 1 when global counter *n* is below number 2 (0x408350) |

### Arcade's commands: finding units

| Command | What it does |
|---|---|
| `GETSELF` | The unit into variable *n* (0x4067d0) |
| `GET PLR` | The player's ship (0xbb41e8) into variable *n* (0x407a10) |
| `GET SHIP` | The first alive object whose id (+0x4) is number 1 into variable number 2, copied to the group; answers 1 even when there's none, the variable left as it was (0x406340) |
| `SEARCH` | The nearest other ship within the unit's search radius (+0xe4), by the table of distances between objects (0xb73420), of another side (+0x8, neither side 100) and not ruled out (0x402bb0: alive, none of flags 0x4085002, kind not 0xd0 or 0xd1); into the unit's target (+0xfc) and variable number 2, copied to the group; 1 if found (0x405880) |
| `ENCOUNTER` | The same within the encounter radius (+0xe8), by a quick distance (0x43c180, 0.9604 of the larger of the two differences plus 0.3978 of the smaller); ignores number 1 (0x406810) |
| `SEARCH DOCK` | The nearest object of another side, closer than 50 and than the search radius, with any flag set but none of 0x80202; into variable number 2 only if found. Nothing checks that it is a dock (0x405940) |
| `GETTRG` | The nearest alive object with flag 0x2000, triggers *(inferred)*, into variable *n*, 0 if none; the unit itself isn't left out (0x406c90) |
| `GETTRACK` | The first unit variable of the script of the unit in variable number 1 (its first script, +0x108), into variable number 2; 1 if there was one (0x406f80) |
| `IS ALIVE` | Answers 2 only when the variable holds an alive object that is sinking or sunk (flags 0x40000 or 0x80000); an empty variable, or a unit removed by `KILL` (its entry cleared), answers 1 (0x406790) |
| `IDALIVE` | 1 when an object with id number 1 is alive and neither hidden nor sinking (none of 0xc0002), in either table (0x4081e0) |
| `GRPDEAD` | 1 when no object of group number 1 (+0xc8) is alive, not hidden and not sinking, in either table: a hidden group counts as dead (0x408160) |
| `ANYSHIP` | 1 when any alive ship of side number 1 (+0x8) is left, not sinking (0x4061c0) |
| `ANYTAG` | 1 when any alive object has tag (+0xc) number 1 (0x406b10) |
| `ANYMSN` | 1 when any object is a mission object (+0xd4 bit 0x4) and alive, in either table (0x406a10) |
| `MSNOBJ` | 1 when the unit in variable *n* is alive and a mission object (0x406aa0) |
| `ISCLASS` | 1 when the unit in variable number 1 is alive and of class (+0x18) number 2 (0x406ad0) |
| `ISTAG` | 1 when the unit in variable number 1 has tag number 2 (0x406b80): its description has number 1 as the tag |
| `INSEARCH` | 1 when the unit is within the search radius of the unit in variable *n* (0x406d30) |
| `INMYSEARCH`, `INENCOUNTER` | 1 when the unit in variable *n* is within the unit's own search or encounter radius (0x406e10, 0x406da0) |
| `INSUBSEARCH` | As `INMYSEARCH`, by the table of distances; the "submerged range" it names is the search radius itself (0x406e80) |
| `RNGSHIP` | 1 when any other ship of class 0 to 5, alive and not sinking, is within the search radius, whatever its side (0x407c10) |
| `LOS` | 1 when the unit in variable *n* lies within 15° of the unit's heading; nothing checks range or what's between (0x4073c0) |
| `COLLIDE` | 1 by a test of the unit against the unit in variable *n* (0x4252a0) (0x4074e0); that it is a collision is by the name *(inferred)* |
| `ISMOVING` | 1 when the unit in variable *n* has a throttle (+0x19c); an empty variable would crash it (0x4076e0) |
| `DAMAGE` | 1 when the object with id number 2 has less health (+0x4c) than number 1 percent of its most (+0x50, and for the player's ship the armour crates' share) (0x406590) |

### Arcade's commands: moving

The unit's way of moving is its byte +0xdc, its target +0xfc.

| Command | What it does |
|---|---|
| `ATTACK` | Mode 1, at the target already set (by `SEARCH` or `ENCOUNTER`): the unit in its variable isn't stored (0x406120) |
| `FOLLOW` | Mode 3, following the unit in variable *n* (0x406180) |
| `PATROL` | Mode 5, round four points 0.75 of the waypoint's radius (+0x18) from the unit, at 0°, 90°, 180° and 270°: round where the unit is, not the waypoint (0x4060c0, 0x405320) |
| `GO WPT` | Mode 6, to the waypoint in variable *n*; 1 when the unit is within the waypoint's radius (0x405ff0) |
| `ATTRACT` | Mode 15; ignores its number (0x4070f0) |
| `GUIDETO` | Mode 17, at the unit in variable *n* (0x407d40) |
| `ALLSTOP` | Sets the unit's +0x1a4 to 0, its wanted speed *(inferred)* (0x4064b0) |
| `SET SPEED` | Sets the throttle (+0x19c) and +0x1a4 of the unit in variable number 1 to number 2 (0x406750) |
| `SET HEADING`, `INC HEADING` | Sets the heading (+0x34) of the unit in variable number 1 to number 2, or adds number 2 to it (0x406720, 0x4066f0) |
| `MOVE` | Moves every alive object of group number 1, in both tables, by as much as puts its first on the unit, and plays `Transporter` (0x407d80) |
| `SUBMERGE` | A sub (class 3) dives or surfaces: flags 0x100, 0x200 and 0x400 by number 0, 1 or 2 (0x406670, 0x4025f0) |
| `SLUG FIRST`, `SLUG NEXT` | The unit goes on to its first script, or its next that it has, of its three (+0x104) (0x406fd0, 0x407000) |
| `CALL HELP` | Every object of the unit's group, the unit too, goes on to its next script, and that script's variable number 2 is set to this one's variable number 1 (0x407030) |

### Arcade's commands: waypoints

Waypoints come in groups, listed from 0xbb3a40 +4 (each group's number
at +4, its first waypoint at +8, the next group at +0xc); a waypoint
has x and z at +0x10 and +0x14, a radius at +0x18, its number at +8
and the next at +0x194.

| Command | What it does |
|---|---|
| `GET WPT` | The nearest waypoint into variable *n*, copied to the group (0x4064e0) |
| `NEXT WPT` | The variable's waypoint becomes the next in its group, after the last the first (0x405f60) |
| `LAST WPT` | 1 when the variable's waypoint is its group's last (0x405fc0) |
| `WPT GRP` | Group number 2's first waypoint into variable number 1 (0x405e10) |
| `WPT ORD` | The waypoint numbered number 2 in the variable's group (0x405e70) |
| `WPT SLUG` | The first waypoint of the group the unit's current script names (+0x114) (0x405ef0) |

### Arcade's commands: firing and damage

| Command | What it does |
|---|---|
| `MAIN FIRE` | Fires the unit's first weapon (+0xc0) at the unit in variable *n* when it's within range (+0xe0) and not sinking. A ship fires the broadside the target, led by its speed, lies on, ahead, abeam or astern within 10° (0x405480, 0x433010); a sub with flag 0x200 surfaces instead, and others fire within the mission's `AdvancedSubFireAngle` once reloaded (0x405a40) |
| `SEC FIRE` | Fires the second weapon (+0xc4) at the unit in variable number 1, not 2 as its description says, within +0xec, led; by the weapon's kind (+0x24), only ahead, only at subs, or 32 shots at most (0x405c40) |
| `CREATE` | Once its first weapon (+0xc0) has reloaded, makes a new entry of kind 0x13 at the unit, along its heading (0x430680); ignores both its numbers, a class and a subtype by its description (0x406930). That this fires the weapon is *(inferred)* |
| `GIVEDAMAGE` | Takes from the unit in variable *n*, unless it is invincible (flag 0x4000), as much as the unit's own most health, and sinks it at 0 (0x407a30) |
| `RHEALTH` | The unit in variable *n* back to full health (0x4066b0) |
| `NFIRETAG` | Lets every object of tag number 1 fire, or not: flag 0x1000000, which stops firing (0x4326e0), cleared when number 2 isn't 0 (0x406bc0) |
| `INVINGRP` | Group number 1 made invincible, or not by number 2; its table gives number 2 no kind, so in a script it always makes it so (0x408480). No script uses it |
| `SINK` | Sinks the unit, as running out of health does (0x427410) (0x407160) |
| `KILL` | Takes the unit out of the game at once, no sinking (0x4270e0), and answers -1 (0x4063c0) |

### Arcade's commands: showing, gates and the like

| Command | What it does |
|---|---|
| `SHOWGRP` | Shows (number 2 not 0) or hides every alive object of group number 1, in both tables; shown, each plays `Spawn_Enemy_Ship` and its +0x1e0 is set (0x407ae0) |
| `SHOWTAG` | The same by tag, without the sound (0x406c20) |
| `SETTAG` | Meant to give the unit in variable number 1 tag number 2, it writes the variable's own number as the tag (0x406b6c): number 2 is never read (0x406b50). No script uses it |
| `SHOWME`, `HIDEME` | Shows or hides the unit (0x407780, 0x4078a0) |
| `SHOWRNG` | Shows hidden objects near the unit: in the second table those within its encounter radius; in the first, those not of side 1, but its distance is that from the unit to itself, so all of them *(inferred)* (0x407ff0) |
| `GATE OPEN`, `GATE CLOSE` | Sets or clears flag 0x8000000, open, on the unit if it's a gate, else on every alive object of its group, gate or not; plays `Gate_Open` or `Gate_Close` (0x407580, 0x407630) |
| `IS OPEN` | 1 when the unit is a gate and open (0x407530) |
| `SwitchON`, `ISSWITCH` | Sets the unit's flag 0x8000000 by number 1 and plays `Toggle_Switch`; 1 when it's set (0x407800, 0x407870) |
| `MAKECRATE` | Up to 30 crates by the unit (number 1); unless number 2 forces them, each only by the mission's `PowerupSpawnPercentage`, of a kind picked by chance (0x407f80, 0x426aa0) |
| `ONWATER` | 1 unless the map's cell under the unit is of a kind other than 0 to 2 (0x406970, 0x43a6b0) |
| `INAIR` | 1 when the unit is above the map's height there (0x406f50) |
| `BLASTHGT` | 1 when the unit's z (+0x20), not its height (+0x24), is below 3 (0x406f10). No script uses it |
| `EXPLODE`, `WARPFIELD`, `FIREWORK`, `SHARK` | Effects at the unit: an explosion and `Small_Explosion`, two warp particles, two fireworks (number 1, a kind by its description, ignored), sharks and their music (0x406410, 0x407ee0, 0x407ca0, 0x4072e0) |
| `CALL WHALE`, `BRCHWHALE`, `KILLWHALE` | The whale power-up: brought beside the player's ship for 13 seconds with `Whale_Call`; stopped, with `Blowhole_Extinguish`; and a word cleared, 0xcd91a4, that no code reads by its address (0x407190, 0x407440, 0x4074c0) |
| `DOWHIRL` | Sets bit 0x10000000 of 0xbb4180 and the player's ship's flag 0x1000000, plays `Checkpoint` and starts an effect at the unit (0x42d620) (0x4078d0); that this is the whirlpool taking the ship is by its name *(inferred)* |
| `LIGHTON`, `LIGHTOFF`, `LIGHTKILL`, `ISLIGHTON` | The unit's light (+0xd0): made, at `DetailLevel` 2 or more, of colour number 1 (0xRRGGBB) and radius number 2, then switched on or off, removed, tested (0x408370, 0x407f40, 0x408260, 0x4082b0) |
| `RNDCAM` | Sets the camera (0x41c070), with nothing random seen, and answers 2 though it has one way (0x407eb0). No script uses it |

### Arcade's commands: the mission

| Command | What it does |
|---|---|
| `MAX RESCUE` | 1 when more rafts than number 1 have been delivered (0xbb4204) (0x4079f0) |
| `RAFT LESS` | 1 when fewer than number 1 are aboard (0xbb4200) (0x407fd0) |
| `TEXT` | Shows text number 1 with `Msg_Ingame` (0x407960) |
| `MSNBRIEF` | The same with `Msg_Msn_Brief`, and keeps it (0xbb4190) to be shown again (0x4079a0) |
| `MSNREM` | The unit stops being a mission object (0x407aa0) |
| `GAMEWIN`, `GAMELOSE`, `VICTORY` | Set bits 0x2, 0x4 and 0x8000000 of 0xbb4180 (0x406230, 0x406250, 0x407d20) |
| `MSNLOSE` | No ships left (0xbb41fc), and the player's ship sunk (0x406270) |
| `NXTCHKPT` | Clears bit 0x10000000 of 0xbb4180 and sets 0x400 (0x4070d0) |
| `SPEED`, `MAPVIEW` | Nothing: answer 1 (0x401d20) |

### Classic's computer player

`classic.sai`'s scripts have states of their own, four of 0x308 bytes
from 0xcd91c0, one for each player (+0x170), run by 0x401300 for each
player still in the game. Their variables are of two kinds: spots, a
player and a cell (+0x178, 12 bytes each), and players (+0x268). A
player's record is 0xdc4 bytes from 0xc70060: its grid's size at +4,
its cells at +0x698, 16 bits each, and its five ships from +0x770. A
cell with none of 0x300f set hasn't been fired at; 0x1000 is a hit and
0x2000 a sunk ship's *(inferred)*.

The computer's level (0xc70054) picks the script: Ensign
`classicnew.gle`, Captain and Admiral `classicAdmiral.gle` (0x40e53b).
That 0 is Ensign, 1 Captain and 2 Admiral is by the setup screen's
help text, "Ensign (Easy), Captain (Normal), or Admiral (Hard)", and
the level starting at 1 *(inferred)*.

| Command | What it does |
|---|---|
| `RND PLR` | Picks the player to fire at into variable number 1: on Ensign at random, on Captain and Admiral the one with most to find, by a score of its cells (0x40a010) (0x401650) |
| `RND SPOT` | Picks a cell of that player into spot number 2: a hit cell, not yet sunk, beside a cell not fired at, if there is one; else on Ensign a cell not fired at, at random, and on Captain and Admiral one among the best scored (0x40a2c0) (0x401350) |
| `FIRE LOC` | Fires at the spot in variable number 1, as a player's shot (0x409aa0); 1 on a hit. It ends the run (flag 4) (0x4015a0) |
| `IS HIT`, `IS SUNK`, `IS BLANK` | 1 when the spot is a hit not yet sunk, a sunk ship's, or not fired at (0x4016b0, 0x4017b0, 0x401820) |
| `IS MISS` | 1 when the spot has any bit but 0x1000 and 0x2000, so any cell fired at, hit or not *(inferred)* (0x401730). No script uses it |
| `CAN SPAN` | 1 when a cell beside the spot hasn't been fired at (0x4018a0) |
| `CPY SPOT` | Spot number 1 copied to spot number 2 (0x401900) |
| `WP UP`, `WP DOWN`, `WP LFT`, `WP RGT` | The spot moved a cell, if that stays on the grid: 1 if it did (0x4019d0 to 0x401a30) |
| `CAN FIT` | Meant to count the cells along the spot that could still hold the ship (number 1, or the longest left); its count starts at 10 (0x401ab1), more than any ship's length, so it always answers 1 (0x401aa0) |
| `DEAD SHP` | 1 when the ship at the spot is sunk, or would be with this cell hit (0x401c60) |
| `IS DEAD` | 1 when the player in variable number 1 is out (flag 0x8) (0x401c30) |
| `SRCH HORIZ`, `SRCH LEFT`, `SRCH UP` | Always 2, always 1, always 1 (0x401cd0, 0x401d20). No script uses them |

On Ensign, `RND SPOT` and `RND PLR` try at random until they find one,
so a grid with no cell left unfired would hold the game there; the
level's button only cycles 0, 1 and 2 (0x417341, 0x418f50).

Captain and Admiral run the same script but pick differently. As
Classic starts (0x40e4a0), the level sets three values for the picks
from the tweaks files' `[ClassicCaptainAI]` and `[ClassicAdmiralAI]`
(read at 0x42f157 to 0x42f1e5; every one of the game's tweaks files,
`BattleClassicShipTweaks.ini` and each mission's, has the same):

| Setting | Captain | Admiral | Ensign | What it does |
|---|---|---|---|---|
| `Choose1stToKthBestPosition` | 16 | 8 | 100 | `RND SPOT` picks among this many best-scored cells (0xc744b4) |
| `ChoosePositionValueRange` | 34 | 10 | 0 | ... those within this much of the best score (0xcd9198) |
| `ChoosePlayerValueRange` | 1000 | 0 | 500 | `RND PLR`'s range from the best (0xc744b0); never counts, as `RND PLR` sets it to 0 first (0x40a01a) |

The program's own defaults are the files' values. Ensign's are set in
the code, and its random picks don't use them. So Admiral fires among
fewer, higher-scored cells than Captain, and both fire at the player with
most to find.

### The order of missions

`mission.sai`'s commands work on the officer's career, the record at
[0xb379e8]: its flags at +0x10c, and its missions, 0x1c bytes each
from +0x11c, the count at +0x118.

| Command | What it does |
|---|---|
| `MISSION` | Marks mission number 1 (its flag 0x2), adding it to the list if it isn't there (0x4379d0) |
| `MSN DONE` | 1 when mission number 1 is over, won or lost (its flag 0x4 or 0x8) (0x437910) |
| `MSN GOOD` | 1 when it was won (0x4) (0x437970) |
| `WIN`, `LOSS` | Set the career's flag 0x2 or 0x4 (0x4378d0, 0x4378f0) |

How the program uses them is in
[running.md](running.md#missions-past-the-twentieth).

### The menus' commands

`femake.sai`'s commands work on the menu screen shown (0x49d868) and
its items by number: `CHECK` ticks one (a radio item clearing the
others of its set), `DISABLE` and `SHOW` set its flags 0x8 and 0x2,
`SETFRAME` its +0xb90, and `ISCHECKED`, `ISGRAYED`, `ISOVER`,
`ISPRESSED` and `ISVISIBLE` test flags 0x100000, 0x8, 0x200, 0x4 and
0x2 (0x44cb40 to 0x44cd30). `ACTIVATE` has the do-nothing code and
`GETSPOT` finds its item and keeps nothing.

None of them runs in 1.0: an item's script would be one of the states
from 0xcd9e00 (0x1c8 bytes each, by the item's +0x20), run by 0x44caf0,
but the only code that names those states (0x44ca02, 0x44ca86,
0x44cac6, 0x44cb06) clears them or runs them; nothing ever loads
one.

## In Reluva

The game's program runs its scripts itself. `parseScript` reads a
script's nodes for the data viewer's *Scripts* page
([gle.md](../formats/gle.md#in-reluva)); nothing reads the command
tables yet.

## Sources and checks

- **Where the facts come from:** the program's code, read
  disassembled: the tables' loaders and the code each command is given,
  every handler followed into the helpers it calls; the tables' own
  files and their descriptions; `BS_Text.mgText` for the levels' names.
- **How it was checked:** `MAX RESCUE`, `GATE OPEN` and `GATE CLOSE`
  against the second mission run
  ([gle.md](../formats/gle.md#sources-and-checks)); the calling of the
  code, `COUNT`, `ITERATE`, `IS ALIVE`, `SETTAG`, `CAN FIT` and the
  run's flag 4 read a second time. The rest is from reading the code
  once.

## Open questions

- What the scores behind Captain's and Admiral's picks (0x409ce0)
  weigh.
- What reads bits 0x400, 0x8000000 and 0x10000000 of 0xbb4180, which
  `NXTCHKPT`, `VICTORY` and `DOWHIRL` set, and the career's flags that
  `WIN` and `LOSS` set.
- What `SHARK`'s attacks do with the end times it gives them: it adds
  a random number between 4294964224 and 3000, -3000 written as
  unsigned, so about half end past 2^31 ms.
