# Star Trek: New Worlds: scans, captures and the missions' watches

> **Status:** done · **Code:** `src/engines/newworlds/game/field_work.cpp` · **Checked against:** the exe's code, and recordings of the missions' scans (R9, J4; November 2026) · **Confidence:** from the code unless marked

## Overview

Much of a mission is field work: a science vehicle or ground scout scans
a site, an armed APC captures a building, and the mission's watches on
these turn them into its script's events. The officers aboard make a scan
strong; who they are and where they start is on [crew.md](crew.md).

## How it works

### Scans and captures

- **What the player can order** on another side's object, by the player's
  stance towards it: on a hostile one, scans (scouts and science vehicles)
  or attacks, and a building's capture (armed APCs); on a neutral one only
  the scans; on a friendly one nothing (as the ground). Props offer
  nothing.
- **A scan:** a ground scout or science vehicle drives into sensor range of
  its target and scans it for as long as it stays there; nothing ends it
  but another order or the target's loss. In range means the 3-D distance
  is under the scan range (18000 the science vehicles', 60000 the scouts')
  plus the target's bounds radius, tested each tick where the scanner
  stands (0x5c3580, 0x5ff360), no tolerance besides. It is strong when an
  officer aboard has the scan's speciality (science 4, medical 3,
  engineering 1; a command officer for engineering at a quarter less) at a
  skill of at least a half.
- **A capture:** an armed APC fires on a building until it's down to 80 %
  of its hit points, drives up to it and sends its away team in; 16.8 s
  later the building is held by the APC's side (its hit points full; its
  owner unchanged) for as long as the APC keeps that order. Every object
  has a dock record (0x5bcb80), its points bound by name; there's no
  fallback for a model without them (the capture order's tick 0x5fe440).
- **Taking officers aboard:** a vehicle must be near the officer's
  building's entry to take them aboard, and carries a few.

- **A capture with no dock** (the capture order's tick 0x5fe440): there's no fallback. Every object has a dock record (0x5bcb80), its points bound by name, and a model without them binds index -1, read unchecked (0x5090b0), so the APC drives for some fixed but unknown point (it needs the game running to see where) and closes to under 1000 of it on x and y; once there the handover runs on a 336-tick timer whatever the team does. Scripted captures all target buildings with docks (the Taubat temple, hangar). Without docks: the natives' Hubrin fortress, containment devices, Taubat gun and Metar turret, every power generator, defence and artillery piece, and (no model description found) the security centre, shield generators, storage and food stores. A recording since: the game's order menu offers no capture at all on those buildings (generators, defences, shield generators), so a player never sends one (the order's own test, 0x563380, takes anything; the menu is what limits it). Reluva's menu and capture key now offer it only on a building with a dock (`FieldWork::capturable`); its placeholder (7000 from the middle) stays for a script's capture only.

### Raids

The mission's watches on these (its raid script nodes, [mission-scripts.md](mission-scripts.md#the-script-engine))
turn them into the scripts' events, by the group's label, the target's
names and the sites near it: scan-started, scanned and scan-lost
`<kind> <name>` (kind science, medical, engineering, strong-science, …);
scanned-nothing `<kind>` for a scan no handler wants; entered, captured,
capture-lost and vacated `<name>`, and held `<name> <seconds>` each second
it's held. A raid that can no longer succeed sends the futile message
(0x5b6a08; the raid update 0x5b64d0). The escape pods are scan raids:
destroying one only sends "lost" and doesn't fail the mission.

### Rival watches

The other sides' watches run too. The computer's sides never capture or
scan actively, so theirs succeed only when the group is destroyed (by
anyone) or their own buildings and vehicles mark its block scanned:
captured-by `<race> <name>` (a capture or destroy watch) or scanned-by
`<race> <name>`. One side's success tells the others' watches on the
group: the player's, if under way, is beaten `<name>`; otherwise its later
success is futile `<name>` instead. And captured `<name> <percent>`: the
share of a colony the player's teams hold (small buildings 1, large 3, of
the colony's size at the start).

## In Reluva

`FieldWork` (`src/engines/newworlds/game/field_work.cpp`) runs scans,
captures, officers and the watches; the orders a double click offers are
in `src/engines/newworlds/ui/mission_input.cpp`. Two placeholders of
Reluva's own: how near a site counts as the target's, and a watch for a
scan no raid covers (the game has none; the scripts' own targets need one:
its reply 2 ticks after the scanner comes in range, as the game's routine
reply, 8 s to finish). Tests: `tests/engines/newworlds/unit/scripts.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given; the
  missions' raid records ([exe-tables.md](../formats/exe-tables.md#levels)).
- **How it was checked:** every mission's scripts run headless
  (`reluva-tool newworlds script-check`) and the full play check
  (`reluva-tool newworlds play-check`).
