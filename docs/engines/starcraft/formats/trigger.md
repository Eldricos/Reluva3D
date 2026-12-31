# StarCraft: triggers and briefings (`.trg`, `TRIG`, `MBRF`)

> **Status:** decoded · **Code:** `src/engines/starcraft/formats/trigger.cpp` · **Checked on:** the 201 maps installed with Brood War, the 64 of the two CDs, and all the `.trg` whose names are known · **Confidence:** published unless marked

## Overview

A trigger says what happens in a game, and when: these conditions, then
these actions. A [map](chk.md) has its own in `TRIG`, and its briefing in
`MBRF`. `triggers\*.trg` have those of the [kinds of custom game](got.md),
used in place of the map's *(inferred)*.

## Layout

A list of triggers of 2,400 bytes, and nothing else.

| Offset | Size | Field |
|---|---|---|
| 0 | 16 × 20 | Conditions |
| 320 | 64 × 32 | Actions |
| 2368 | 4 | Flags the running game keeps; 0 in every file *(confirmed)* |
| 2372 | 28 | 1 for each player or group it runs for |

### A condition

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Location, from 1; 0 for none |
| 4 | 4 | Group |
| 8 | 4 | Number |
| 12 | 2 | Unit |
| 14 | 1 | 0 at least, 1 at most, 10 exactly; for a switch, 2 set and 3 not |
| 15 | 1 | Kind |
| 16 | 1 | Resource, score or switch |
| 17 | 1 | Flags: 2 turned off, 16 the unit is used |
| 18 | 2 | The running game's |

### An action

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Location |
| 4 | 4 | A text of the map's; 0 for none |
| 8 | 4 | A sound's name, the same way |
| 12 | 4 | Time: thousandths of a second, or seconds for the countdown |
| 16 | 4 | Group |
| 20 | 4 | A second group or location, a number, a script's name, a switch, or a new unit's settings |
| 24 | 2 | Unit, score, resource or alliance |
| 26 | 1 | Kind |
| 27 | 1 | How many, 0 for all; or 4 on, 5 off, 6 the other way, 7 set to, 8 add, 9 take away, 11 by chance; or an order: 0 move, 1 patrol, 2 attack |
| 28 | 1 | Flags, as a condition's; 4 its text is shown even with subtitles off |
| 29 | 3 | The running game's |

### What the numbers stand for

| | |
|---|---|
| Groups | 0 to 11 players; 13 the trigger's own; 14 foes; 15 allies; 16 neutral; 17 all; 18 to 21 the forces; 26 those without an allied victory |
| Units | A row of `units.dat`; 228 none, 229 any, 230 people, 231 buildings, 232 factories |
| Resources | 0 minerals, 1 gas, 2 both |
| Scores | 0 total, 1 units, 2 buildings, 3 both, 4 kills, 5 razed, 6 both, 7 a map's own |
| Alliances | 0 enemy, 1 ally, 2 with an allied victory |

### Conditions' kinds

The names are those `reluva-tool` prints.

| Kind | Name | When it's so |
|---|---|---|
| 0 | none | – |
| 1 | countdown | The countdown is at a number |
| 2 | commands | The group has a number of a unit |
| 3 | brings | The same, in a location |
| 4 | accumulates | It has gathered so much |
| 5 | kills | It has killed so many of a unit |
| 6 | commands most | It has more of a unit than anyone |
| 7 | most at | The same, in a location |
| 8 | most kills | It has killed the most of a unit |
| 9 | highest score | It has the best of a score |
| 10 | most resources | It has the most of a resource |
| 11 | switch | A switch is set, or not |
| 12 | elapsed time | So many seconds have passed |
| 13 | briefing | In a briefing, always |
| 14 | opponents | So many opponents are left |
| 15 | deaths | It has lost so many of a unit |
| 16 | commands least | It has the fewest of a unit |
| 17 | least at | The same, in a location |
| 18 | least kills | It has killed the fewest |
| 19 | lowest score | It has the worst of a score |
| 20 | least resources | It has the least of a resource |
| 21 | score | It has so much of a score |
| 22 | always | – |
| 23 | never | – |

### Actions' kinds

| Kind | Name | What it does, where the name doesn't say |
|---|---|---|
| 0 | none | – |
| 1 | victory | – |
| 2 | defeat | – |
| 3 | keep trigger | The trigger runs again |
| 4 | wait | – |
| 5 | pause | – |
| 6 | unpause | – |
| 7 | transmission | A unit, its portrait, a sound and a text |
| 8 | play sound | – |
| 9 | show text | – |
| 10 | centre view | – |
| 11 | create units with settings | `UPRP` has the settings |
| 12 | set objectives | – |
| 13 | set switch | – |
| 14 | set countdown | – |
| 15 | run script | A [computer player's](aiscript.md), by its name |
| 16 | run script at | – |
| 17 | board: units | The leader board shows how many of a unit each has; it has one line of these at a time |
| 18 | board: units at | – |
| 19 | board: resources | – |
| 20 | board: kills | – |
| 21 | board: score | – |
| 22 | kill units | – |
| 23 | kill units at | – |
| 24 | remove units | – |
| 25 | remove units at | – |
| 26 | set resources | – |
| 27 | set score | – |
| 28 | ping minimap | – |
| 29 | show portrait | – |
| 30 | mute units | – |
| 31 | unmute units | – |
| 32 | board: computer players | – |
| 33 | goal: units | The same, with a goal to reach |
| 34 | goal: units at | – |
| 35 | goal: resources | – |
| 36 | goal: kills | – |
| 37 | goal: score | – |
| 38 | move location | A location moves to a unit |
| 39 | move units | – |
| 40 | board: greed | The board of the game kind *Greed* |
| 41 | next scenario | – |
| 42 | set doodad | – |
| 43 | set invincible | – |
| 44 | create units | – |
| 45 | set deaths | – |
| 46 | order units | – |
| 47 | comment | Does nothing: a note for the map's maker |
| 48 | give units | – |
| 49 | set hit points | – |
| 50 | set energy | – |
| 51 | set shields | – |
| 52 | set resources left | – |
| 53 | set hangar | – |
| 54 | pause countdown | – |
| 55 | unpause countdown | – |
| 56 | draw | – |
| 57 | set alliance | – |
| 58 | disable debug mode | – |
| 59 | enable debug mode | – |

### Briefings' kinds of action

0 none, 1 wait, 2 play sound, 3 show text, 4 objectives, 5 show portrait, 6 hide portrait, 7 talk, 8 transmission, 9 allow skipping.

## In Reluva

`readTriggers` reads a list of them, and `Scenario` a map's. Only
`reluva-tool` and the tests use them: the game reads its own.
`reluva-tool starcraft describe` prints a `.trg`'s or a `.chk`'s.

## Sources and checks

- **Where the facts come from:** the
  [Staredit Network's description of `scenario.chk`](http://www.staredit.net/wiki/index.php/Scenario.chk),
  read in [StarCraft AI's copy](https://starcraftai.com/wiki/CHK_Format).
- **How it was checked:** every trigger was read, and none has a kind that
  isn't above.
  `starcraft.unit.formats` (`triggers`) reads one made in code.
