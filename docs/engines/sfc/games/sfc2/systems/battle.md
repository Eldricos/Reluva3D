# Star Trek: Starfleet Command II: a battle in memory, and the pilot

> **Status:** partial · **Code:** `src/engines/sfc/host/battle.cpp` (reading it), `src/engines/sfc/host/pilot.cpp` (flying the player's ship), `src/engines/sfc/tools/host.cpp` (`-survey`, `-pilot`) · **Checked against:** English retail 1.0, in Reluva's x86 emulator: campaign battles surveyed, and the readings checked against the HUD · **Confidence:** from the code where marked, seen otherwise

## Overview

A mission's battle is kept in the program's memory as objects by
number: the ships, the planets and bases, and the smaller things around
them. Reading them lets a test see what the game sees, and the pilot
uses that to fly the player's ship by the game's own keys and clicks,
for testing missions headless. Inputs fixed in advance can't answer an
enemy: they win easy fights and lose the rest
([hosting.md](hosting.md#its-missions)). This page says where the
battle is kept and how the pilot plays it.

## How it works

### The world and its objects

- **The world** is at 0x83fea0, the object the battle's code works on.
  The player's object's number is at +0x24 (0x422404), and its objects,
  by number, are pointers from +0x30; it takes numbers below 0x4000
  (0x422172) *(from the code)*.
- **Ships** are numbered from 1024 in the battles seen, each object
  starting with the ships' class's table of methods, 0x71bd3c. The
  others below 1024 (0x71b664, 0x73072c, 0x73080c) aren't ships, and
  sit at 0,0 but for two *(seen, not traced)*.
- **A ship's object:**

  | Offset | What |
  |---|---|
  | +0x18 | Flags: bit 0 set on what moves, 3 on ships, 0xb on Organia *(seen, not traced)* |
  | +0x1c | Its own number |
  | +0x28 | The number of the object it has targeted, -1 for none; the player's own is the HUD's target, changed by the targeting keys *(seen, not traced)* |
  | +0x34, +0x38, +0x3c | Where it is (floats), as 0x4221ab takes it *(from the code)*; +0x40 on, where it was a moment before *(seen, not traced)* |
  | +0x60 | Its slot among the mission's teams, as 0x4a7b2c takes it *(from the code)* |
  | +0x98, +0xa0 | The way it faces, a unit vector in the plane, the way it moves *(seen, not traced)* |
  | +0x13c | Its name ("USS Berlin", "IKV Glory", "Organia") |
  | +0xac8 | Its systems' object, which the HUD asks for its attack shift (0x49886d) *(from the code)* |

- **A ship's systems** (the object at +0xac8), by the names the game's
  own serializer gives its fields (0x443bec) *(from the code)*, checked
  in battle *(seen, not traced)*:

  | Offset | Name | What |
  |---|---|---|
  | +0x6fc | `fPhaserCapacitor` | The phasers' charge, a float: emptied by a volley, filling again over seconds |
  | +0x700 | `fMaxPhaserCapacity` | The most it holds: 4 on a frigate, 3 on a raider |
  | +0x754 | `fCurrentSpeed` | A record: the speed at +0x18, the most the ship makes at +0x1c (31 on a frigate) |
  | +0x8bc | `fHealth` | A record: how whole the ship is at +0x18, 1 undamaged, 0.6 near a frigate's loss |

  The hull's boxes (`fForwardHull`, `fCenterHull`, `fAftHull`, 0x408ca1)
  belong to the ship's specification, not its state; the shields'
  (`fReinforcementCapacitor`, 0x43a008) are another object's, not
  found.

- **Range** as the HUD shows it is a tenth of the distance between two
  objects' places (0x71be90, 0.1) *(from the code)*.
- **Sides:** the HUD's "Allied" over a target comes from the target's
  slot (+0x60) and a table of how the teams stand (0x4a7b43). The teams
  object (pointer at 0x8872d4) holds the player's slot at +0x6200
  (0x4bf781); the table (pointer at 0x86a758) has a row for each of 20
  slots from +0x54, each row's entries from +0x10, and a slot stands 1
  to itself (0x424fbf) *(from the code)*. The values seen: 1 the
  player's, 2 allied (a convoy), 5 neutral (the peace conference's
  delegates in Peace In Our Times), 6 enemy (raiders, the ISC).

### The pilot

Each frame it reads the battle and gives one input, a key or a click
(the game drops presses that come together: six presses of S in one
frame left the speed at 1):

- At the start of a battle, and whenever the game moves the player to
  another ship when theirs is lost, red alert, the speed raised, and the
  game's nearest enemy chosen (the backquote). It chooses again when its
  target isn't an enemy, and every 120 frames.
- It follows the target with the helm's own steering (the keypad's *,
  pressed every 60 frames so that it holds on whatever the target now
  is), and presses S every 90 frames.
- It reinforces the shield facing the target (the keypad: 8 forward, 9,
  3, 2, 1, 7 round to the right).
- It fires with the target within 90 degrees of the bow, at any range
  (the game fires what bears, is ready and reaches): when its phasers
  are three-quarters charged or more, and every 240 frames whatever
  their charge, for the photons.

What it did, played, as it was changed:

| Battle | Fixed inputs | The pilot |
|---|---|---|
| Convoy Escort, the frigate alone | Won each time (Astounding Victory) | Steering by clicks, turning away inside range 3, firing inside range 8: lost at 4:18, 228 damage done. Following with the helm, firing whenever ahead: undecided at 40 minutes, the raider repairing as fast as it was hurt. With volleys: lost at 18:19, 605 damage done, the convoy unharmed |
| Convoy Escort, a frigate and a destroyer | Lost three times in four | Lost each version; once both raiders destroyed (enemy losses 188) before the frigate went, the destroyer flown on |
| Peace In Our Times, a frigate, after the delivery | Lost | Lost: the ISC destroy it on arrival |
| Peace In Our Times, a light cruiser (F-NEC) | Not tried | Lost at 5:23: it lived through the arrival, 146 damage taken and 126 done |
| Peace In Our Times, a light and a heavy cruiser (F-NCL, F-CAR), turned away from Organia as the diplomat went | Not tried | Won at 4:41 ("Victory"), no ship lost |
| Peace In Our Times, a destroyer (F-DD+), turned away the same way | Not tried | Lost at 3:47, two minutes after the ISC came |

What didn't help: breaking off when hurt (raiders are faster, and
followed), steering itself rather than by the helm (raiders sat off the
beam as often), holding fire for range 8 or for full phasers.

### A stronger ship before the story

Peace In Our Times is offered on the first move after 800 prestige. The
campaign was replayed from its first win's save with that in mind:
Convoy Escort won at the base (650), the move back onto the base offers
it again, won as a "Victory" (875); there, SHIPYARD's F-NEC light
cruiser (826) bought and the frigate traded in (170), leaving 219, and
Peace In Our Times was offered at once. The shipyard's list scrolls by
itself a moment after it opens (to the selected class); a class clicked
within that moment, and BUY three times over 120 frames, buys it. The
auto-save is made before what's bought after a mission, so a fleet
changed is saved by hand (SAVED GAMES, SAVE).

## In Reluva

- `reluva-tool sfc host <game> ... -survey <frame>` lists the world's
  objects at a frame: number, address, class, flags, place, slot,
  relation, name, and each one's first 3 KB as words, and a ship's systems'
  first 4 KB, to tell fields apart.
- `-target <frame> <name>` presses T from that frame until the player's
  target is the object of that name ("Organia"): with a fleet, the order
  T goes through the targets in changes, so a count of presses doesn't
  reach the same one. Given more than once, each waits for the one
  before. `-follow <frame> <name>` does the same and then presses the
  keypad's * (the helm's follow): pressed before anything is targeted,
  the follow steers at whatever the game has chosen, a planet in the
  way as like as not. T reaches only what's near: Organia at range 88,
  not freighters 130 away.
- `-pilot <frame>` lets the pilot fly from that frame on, logging what
  it sees ("pilot: ship 1024 health 0.98 phasers 3/4, target 1025 health
  0.80 at range 8 bearing 30, 2 hostile").
- `sfc.unit.battle` lays a battle out in memory as the game does and
  checks the reading and the pilot's first inputs.

## Sources and checks

- **Where the facts come from:** the program's code where marked, by
  following the HUD's target panel (0x4983f5: the range and speed it
  prints) and its "Allied" label (0x4a7b7d) back to the data they read;
  the rest from surveys of campaign battles, compared object by object.
- **Checked:** the systems' fields against the HUD (the phaser
  capacitor's bar, the speed) and against damage taken in battle; the
  relations against the HUD's labels and the debriefing
  (the convoy allied, raiders enemy); the heading against each ship's
  movement; the bearing's sign against the screen (a target the pilot
  put 30 degrees to the right showed right of the middle); the range
  against the HUD's.
- **Not checked:** the meaning of the classes below 1024, and the
  relations other than 1, 2, 5 and 6.

## Open questions

- The shields' strength by facing: the pilot reinforces the one facing
  the enemy without knowing how strong any is.
- How the AI's ships fight: the raiders keep off the frigate's bow, and
  repair as fast as it hurts them; a pilot that won would need to read
  what they do.
- Which ranges each of a ship's weapons need, from `shiplist.txt`, to
  fire each as it bears rather than all at once.
