# Star Trek: Armada: saved games (`save\s<n>.sav`)

> **Status:** partial · **Code:** `src/engines/storm3d/formats/saved_game.cpp` · **Checked on:** none of the program's own: the install has no saved game · **Confidence:** from the code; Reluva's own form after the head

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
  the map's name, and `start_time`, the game's clock, before its tech
  tree; the objects' count and the objects; `[Teams]`, nine players'
  records (dilithium, officers, crew, colours, then relations and the
  allies' attack counts) and who sees whose; `[AiMission]`, the AI
  processes' records; the areas of interest; the paths; the shots in
  flight, explosions and effects; `[Global AI]`, the nine computer
  players; the shroud (one word a cell, a bit a player); the special
  flags' next id; `[CCA_Scripts]`, the scripts' variables; `[Ghosts]`;
  and `[ScriptUtils]`: the difficulty, the camera, the Ctrl-number groups
  and the objectives' file.
- **An object:** the seven fields a map's starts with (its definition,
  handle, place, side, name, address, matrix), then its class's own
  save: the most derived class's fields first and its base's after, down
  to the game object's: its place and motion, health, special energy,
  its two orders, who shot it, its special flag, its weapons' states (as
  many as its definition has `weaponN`) and its race. Which class an
  object is goes by its definition's `classLabel` (ships are `wingman`),
  25 classes in all, each read as written for version 2051. Some counts
  aren't in the file but in the definitions: the weapons, a research
  station's `podHardpoints`, and whether a shipyard has a
  `repairFacility`, which decides whether two of its queues are written.
- **Not saved:** the computer players' goals, squads and paths, made
  again after a load *(inferred)*.
- **A slip in the program:** an Ultritium beam in flight, loaded, writes
  its last flag rather than reading it (0x4e2660), so a game saved while
  one fires shouldn't load, not tried *(inferred)*.
- **The scripts' variables** are what each of the mission's DLLs'
  save functions writes (the program's `save_scripts` list), through
  `out()`: a `hot_int` its value, a `timer_int` its value and seconds
  left, a list of integers, floats or points their values; binary, no
  names. Loading starts the DLLs afresh and gives the values back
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
`ProgramSave` reads what it can of the program's own: its settings
(the map, campaign, mission, run's kind, clock, tech tree and race) and
each object's header, found by the seven fields it starts with, as a
map's are. The program's own saves list, but can't be loaded: that
wants each class's record, the players, the AI processes and computer
players, the shots, effects and the scripts' variables read in full,
and writing one the program could load wants the blocks it copies back
unread, whose layouts aren't known.

## Sources and checks

- The program's writer and reader (0x543be0, 0x5431d0), its list
  (0x53e750, 0x543ab0) and its `in()` and `out()` (0x4b0010 on), read in
  the disassembly.
- The unit tests (`storm3d.unit.player`) write a save and read it back,
  read a description from a head of the program's form, and name new
  saves.

## Open questions

- A save of the program's own to check this against: none has been
  made yet; one made in the emulator would do.
- The layouts of the blocks the program copies back unread (the orders,
  the processes' command records, the computer players' data), which
  writing a save it can load wants.
