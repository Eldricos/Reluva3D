# Star Trek: Armada: saved games (`save\s<n>.sav`)

> **Status:** partial · **Code:** `src/engines/storm3d/formats/saved_game.cpp`, `src/engines/storm3d/formats/program_save.cpp` · **Checked on:** a save the program made in Reluva's emulator, 61 seconds into Federation 1 · **Confidence:** from the code, checked on that save but for the shots, explosions and effects it hadn't; Reluva's own form after the head

## Overview

A game saved in play is a file in the install's `save` folder, named
`s<n>.sav` (`s0.sav` first). The program writes it with the same writer
as a mission's map ([bzn.md](bzn.md)), with more in it: everything the
game is doing, and the mission's scripts' variables. Reluva writes the
same head, so its lists read both, but its own form after it.

## Layout

The program's, *(from the code)* with no save there to check it on:

- **The head,** in text whatever the rest is: `version [1] =` and 2051
  (0x803) on the next line; `saveGameDesc = ` and the description's
  128 bytes in hex, 256 digits; `binarySave [1] =` and `true`. The lines
  end in CR LF (0x543be0).
- **The description** is what the player typed in the Save Game
  screen's box, or the mission's name without, with the time saved
  after it: `" %b %d %I:%M:%S %p"`, as "Premonitions Nov 28 03:15:42
  PM". A list reads only this of a file: its first 512 bytes, the
  version, and from version 0x7fa on the description (0x543ab0).
- **The fields:** each a type byte, three bytes of whatever was on the
  writer's stack (zeros will do), its size as 32 bits, then its bytes;
  no names nor lengths above a field's (0x4b0040 on). The types: 0 a
  block, 1 bools, 2 characters (the whole buffer), 3 shorts, 4 ints (an
  array as one field), 5 floats, 6 doubles, 7 an eight-letter definition
  name, 8 a pointer, 9 points, 10 pairs, 11 a 3 × 4 matrix. A pointer is
  the object's address when saved, and is linked again on loading, so
  any id unique in the file will do. The reader is strict: each field
  must be the type and size it asks for, or the whole load fails; nothing
  can be passed over (0x4b15f0 and the like).
- **In order** (0x543be0): the settings, a map's with, in a save,
  `missionSave` 0, `campaignNumber`, `missionNumber` and `runType` after
  the map's name, and `start_time`, the game's clock (the float at
  0x6629c4, 0x4fb810), before its tech tree; the objects' count and the
  objects; `[Teams]`, nine players' records (dilithium, officers, crew,
  colours, then relations and the allies' attack counts) and who sees
  whose; `[AiMission]`, the AI processes' records; the areas of
  interest; the paths; the shots in flight, explosions and effects;
  `[Global AI]`, the nine computer players; the shroud (one word a cell,
  a bit a player); the special flags' next id; `[CCA_Scripts]`, the
  scripts' variables; `[Ghosts]`; and `[ScriptUtils]`: the difficulty,
  the scripts' camera (`cameraReady`, `cameraCallCount`), the
  Ctrl-number groups and the objectives' file. Where the player's view
  was isn't kept.
- **An object:** the seven fields a map's starts with (its definition,
  handle, place, side, name, address, matrix), then its class's own
  save: the most derived class's fields first and its base's after, down
  to the game object's: its place and motion, health, special energy,
  its two orders, who shot it, its special flag, its weapons' states (as
  many as its definition has `weaponN`) and its race. Which class an
  object is goes by its definition's `classLabel` (ships are `wingman`),
  25 classes in all, each read as written for version 2051. Some counts
  aren't in the file but in the definitions: the weapons, a research
  station's `podHardpoints` (a pointer each, to the pod on that node, 0
  for none *(inferred)*; the pod has one to its station), and whether a
  shipyard has a
  `repairFacility`, which decides whether two of its queues are written:
  on for a shipyard unless its definition says otherwise (the class sets
  it, 0x45409f), off for a starbase *(from the code)*; Vendetta's derelict
  shipyard, `fyard` with no `repairFacility` line, has them *(confirmed)*.
- **Not saved:** the computer players' goals, squads and paths, made
  again after a load *(inferred)*; the fog, rebuilt within a second.
- **What a unit is doing** *(from the code)* is its AI process's, which
  every craft has, a Borg turret without a crew too *(confirmed)*: its
  `AlertStatus` (0 red, 1 yellow, 2 green), its `PrimaryCommand` (the
  orders' codes: 2 stop, 3 go, 5 attack, 7 the computer's attack, 0x18
  mine, 0x1c build, and the rest; a wormhole's legs, 0x26 and 0x27, go as
  3; a freighter is 0x18, mining, through its round but near its
  station with its load, then 8, docking, with 0x18 its
  `ReturnToCommand` and its station its `QueueDestination`: in a
  Premonitions run saved every 7.5 seconds it was 8 at its station and
  97 from it, coming back, but 0x18 at 298, coming back too, and at its
  moon and on the way there; Sto'Vo'Kor's the same *(confirmed)*. Where
  between it turns, Reluva's 150, is *(guessed)*; a script's
  `AI_Attack` is 7 (0x425f2e), as Premonitions' Borg cruisers sent at
  the Premonition are; a ship with no crew is 0, none, freighters too,
  as Dark Omens' crewless fleet is *(confirmed)*), its `CommandedTarget` and `GotoObject` (handles, 0 none; `GotoObject` is the process's
  +0x7c, what it last went to, [movement](../systems/movement.md)), and its
  `CurrentCommandInfo`: the order's kind, code and target, then the last
  point of its way, its destination, at byte 12 (0x4255f0). The process
  names its unit by the address the unit's header saved. The unit's own
  two order records aren't what it's doing: the second is an order not
  yet taken up, the first the last one taken, even one refused
  (0x425480, 0x46aa20). `CurrentGoal` is only the point it steers for on
  its way.
- **The shroud** *(from the code)*: `ScannerResolution` (128) cells
  across the map's longer side, each a word, bit n team n's, row 0 along
  the map's far edge (0x444120). Only what's been seen; the fog isn't.
- **Seen in a save** *(confirmed)*: the program, run in Reluva's
  emulator into Federation 1 and saved from its game menu after 61
  seconds of the mission's clock (`save\s0.sav`, 567,199 bytes, 20,069
  fields), read field by field as above to its last. Its settings name
  `fad1.bzn`, campaign 0 and mission 0, so the program counts both from
  0; its 333 objects are 9 ships, a construction ship, 155 asteroid
  fields, 162 nebulae, 2 moons, a planet and 3 background objects; then
  the nine players, `EmptyMission` with 10 AI processes, 41 paths, no
  shots, explosions or effects, nine computer players, 82 fields of the
  scripts' values, no ghosts, difficulty 2 and `F1OB1.txt`. Where it
  differs from the code as first read: of the background objects only
  the directional light (`dlight`, its class's light set) writes its
  three colours, a planet none; a path without a name has no field for
  it; and a computer player's lists with nothing in them have no field
  for their data, none having any *(inferred)*.
- **Seen in a second save** *(confirmed)*: the program played by a
  script into Federation 1, its starbase and mining station built and
  the Jem'Hadar's reinforcements come, saved at 237.91 seconds (580,503
  bytes): its 338 objects now with the starbase, the mining station and
  a freighter, each read whole by its class; 15 processes, two of the
  patrol and both reinforcements attacking (5) the Enterprise's handle,
  the freighter mining (0x18), the stations stopped; 51 paths; the
  shroud with 794 cells seen by the player. Its shots, explosions and
  effects were none: the fight hadn't begun. Saved again 50 seconds
  into the fight (576,913 bytes): 336 objects, two ships gone, 13
  processes, two shots in flight and four ghosts, read whole; its
  explosions and effects were none at that moment.
- **A slip in the program:** an Ultritium beam in flight, loaded, writes
  its last flag rather than reading it (0x4e2660), so a game saved while
  one fires shouldn't load, not tried *(inferred)*.
- **The scripts' variables** are what each of the mission's DLLs'
  save functions writes (the program's `save_scripts` list), through
  `out()`: a `hot_int` its value, a `timer_int` its value and seconds
  left, an array its bytes, its size given in bytes, 4 an int and 12 a
  point, as one field; binary, no names *(confirmed: Federation 1's 17
  `hot_int`s, 12 `timer_int`s, 40 ints and a point are the save's 82
  fields)*. Loading starts the DLLs afresh and gives the values back
  through their load functions and `in()`, each `hot_int` marked
  changed; the rules and the scripts running aren't saved.

Reluva's, a form of its own: the same head, then `reluvaSave [1] =` and
`1` where the program's says `binarySave`, so the program stops there.
After that: the campaign's and the mission's numbers and the map's
name, then the mission's state as Reluva keeps it
([systems/saved-games.md](../systems/saved-games.md)).

## In Reluva

`SavedGame` writes and reads Reluva's files, reads any file's
description for the lists, and names a new one one past the highest
`s<n>.sav` there, a name not of that form counting as 0 (0x53ea20).
`ProgramSave` reads the program's own whole, each field the type and
size the program's reader asks for, in its order, failing where it
would: the settings, every object by its class (its health, special
energy, its address and, for a craft, its crew and systems kept), the
players' records, the mission and its processes (each one's unit,
alert, command, targets and destination kept), the areas, paths, shots,
explosions and effects, the computer players (their personality's file
kept), the shroud (kept), the scripts' values as written, the ghosts and
`[ScriptUtils]`.
The scripts' values have no count of their own, each mission's DLL
writing its own: they're what lies between the scripts' count and the
ghosts, found from the file's end. `reluva-tool storm3d program-save`
reads one and says what's in it, each process's unit and order too;
`-fields` lists every field by the name the reader gives it, and
`-rewrite <file>` writes the save again from what was kept.

Writing walks the same fields in the same order, each value from what
was kept or else from a table of the values the program's own saves
hold for it *(confirmed)* on the saves read:

- `fOwner` is the unit's own address and `fMission` the mission's; a
  path's name counts no nul and is written without one.
- A ship's process is `CraftProcess`, every station's
  `StarbaseProcess`. `craftSpeedState` is 1 for a station, 2 for a ship
  at rest and 0 for one under way (a ship at rest keeps a speed near
  1e-18; above 1e-3 it's under way).
- A system's `AdjustedHitPercent` is its ODF's `<sys>HitPercent`,
  `ModifiedRepairTime` its `<sys>RepairTime` over its hit points (at
  least 1); a system the craft hasn't is written inactive.
- `warpSpeedMultiplier` is the physics file's `warpSpeed` over
  `impulseSpeed`; `name` the ODF's `unitName`; `avoidMe` the ODF's, else
  0 for nebulae, backgrounds and planets and 1 for the rest.
- An order's two records both give its argument's kind (1 a point, 2 an
  object, 0 none), the first its command too; `TargetRelation` is 0
  with a target, else 2. Paths without names are orders' routes: kind 0
  with one point, kind 4 for planned legs.
- The freighter's `station` is 0 even while it mines; the station it's
  docked at is its `QueueDestination`.

Rewritten, the program's two saves read field for field the same but
for scratch the program makes again (steering, the shot timer, spin and
acceleration, the computer players' counters, a station's rally point,
the exploration grid and the title's padding); the second, loaded in
the hosted original, played the same fight as the save it was made
from, frame for frame *(confirmed)*.

Reluva writes its own play in that form too (`engine-shot
-save-program-at <ms> <file>`): the map's scenery as it was put, the
units living, each craft's process from its order, the players, the
computer players, the shroud and the scripts' values, their handles
turned back into the program's. Two things the program needs that its
reader doesn't check *(confirmed: without them the hosted original
failed)*:

- An object is found by its handle's low 15 bits, a slot in a table
  (0x469030); a unit made in play needs a handle in a slot no map
  object has, or its weapons, made as it loads, find no owner.
- Every process has a route, even one standing: an idle unit keeps to
  the last point of its route (0x428db4).

Federation 1 saved so by Reluva 5 seconds after loading the program's
second save loaded in the hosted original, and played on: the
Enterprise's fight with the Jem'Hadar went on, a destroyer lost, the
counters and scene as in the run from the program's own save
*(confirmed)*.

An asteroid field on a belt is written where it is now, its matrix's
place and its own with it, and with its belt's values: `have_belt`, its
offset (`m_closest_offset`), where it was put (`m_closest_t_on_path`),
its time (`m_asteroid_belt_time`), its speed and its path's name; a
path's own `asteroid_belt_speed` after its points. Read back, a belt
goes on from its time.

Shots in flight, explosions and effects aren't written: the program's
records name its own projectiles, by their class and definition, with
their hardpoint, weapon and matrix, which Reluva's shots aren't made
as; a shot lives under two seconds, so a save loaded in the original
lacks only those in the air as it was made. The view isn't in the
save; loaded in either game it's put the same way, as the frames of
both runs from the same save showed *(confirmed)*.

## Sources and checks

- The program's writer and reader (0x543be0, 0x5431d0), its list
  (0x53e750, 0x543ab0) and its `in()` and `out()` (0x4b0010 on), read in
  the disassembly.
- The unit tests (`storm3d.unit.player`) write a save and read it back,
  read a description from a head of the program's form, and name new
  saves.

## Open questions

- Saves with explosions and effects and more kinds of shots, to check
  those records on.
- What orders 0x1d, 0x24 and 0x27 are.
