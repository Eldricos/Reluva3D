# Knights of the Old Republic: modules kept

> **Status:** partial · **Code:** `src/engines/odyssey/world/module_save.h`, `src/engines/odyssey/world/world.h`, `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `modulesave.2da` and the Endar Spire's modules · **Confidence:** the table's reading from the code; what a module keeps, and what runs on coming back, guessed

## Overview

A module the player leaves is kept as it was left, when
`modulesave.2da` says to, so coming back finds its doors open, its
containers emptied and its scripts' variables as they were. Entering
some modules drops the kept ones of a group, as the story leaves a
planet behind. The table also says which modules save on entering,
which is phase 11's.

## How it works

### The table

`modulesave.2da` has a row for each module, labelled by its name, with
the columns `ModuleName`, `IncludeInSave`, `AutoSaveOnEnter`
(`no`, `yes` or `force`), `AreaName` (a `dialog.tlk` string),
`SaveGroup` and `DeleteSaveGroupOnEnter` *(confirmed)*. The program
names the table at 0x73d0e0 and the columns at 0x73d0d0, 0x73d0f8,
0x73d114 and 0x73d450 *(from the code)*.

### Kept or not

0x4b1970 opens the table and reads `IncludeInSave` from the module's
row, by its label. With no table, or no such row or cell, the module
is kept; otherwise it's kept if the cell isn't 0 *(from the code)*.

Its caller at 0x4b2748, when the module is kept, writes it into the
save in progress under `GAMEINPROGRESS:`, the folder the game builds
its saves in. Its caller at 0x4b9212, on entering a module that's
kept, looks for the module there to load it from *(from the code)*.
What the program writes of a module isn't traced; phase 11 writes the
game's own save format.

### Save groups

0x4b1c10, called at 0x4ba546 as a module is entered, reads that
module's `DeleteSaveGroupOnEnter`. If the cell has a number, it goes
through every row, and deletes `GAMEINPROGRESS:<ModuleName>` (resource
type 0x809, `.sav`) for each whose `SaveGroup` is that number *(from
the code)*. So `danm13` drops group 2's modules, and `ebo_m40aa` drops
group 3's, Dantooine's *(confirmed)*. Whether this comes before or
after the module entered is found kept isn't traced.

In the 1.0 release both Endar Spire modules are kept, in group 1, and
save on entering (`force`) *(confirmed)*. Neither has a door or
trigger back to the other, so in the Endar Spire a kept module is
never come back to *(confirmed)*.

## In Reluva

- `moduleSaveRow()` and `dropSaveGroup()` (`world/module_save.h`) read
  the table by the rules above.
- When a module is left, `AreaPlay::kept()` adds the module's state to
  what goes on to the next one, if it's kept: for each of the module's
  own objects, the module's, the area's and the GIT's, its local
  Booleans and numbers, its items, whether it was destroyed, and a
  door's being open. The modules kept go from one module to the next
  with the party ([party.md](party.md#in-reluva)), in memory only.
- Entering a module drops its save group's kept modules, then finds
  the module kept, if it is; the order isn't traced *(guessed)*. A
  module come back to is loaded from its files, then its objects are
  put as they were left. Neither its `Mod_OnModLoad` nor its creatures'
  `ScriptSpawn` runs again, as its objects are already made; the
  area's `OnEnter` and the module's `Mod_OnClientEntr` run as the
  player enters *(guessed)*. Its open doors are shown open, their
  opening not played *(guessed)*.
- The render tool's `go:<module>[@<tag>]` goes to a module at once, as
  an opened door to it would, arriving at the tag, or at the module's
  entry with none.
- Not yet: creatures' places and facing, their queued actions, and the
  objects scripts make, kept; `AutoSaveOnEnter` (phase 11); the kept
  modules written into a saved game.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the 1.0 release's `modulesave.2da`, and `end_m01aa`'s and
  `end_m01ab`'s GITs for their links.
- **How it was checked:** `odyssey.unit.scripts`' "module save" case
  reads a small table: a row kept, one not, one missing, and a group
  dropped by its `ModuleName`s; its "world module kept" case leaves a
  module with a variable set and a door open, comes back to it, and
  finds them so, with its load script not run again.
  `reluva-tool odyssey mainmenu ... key use:end_locker01 ms:3000
  click:396,382 ms:300 open:end_door01 ms:500 go:end_m01ab ms:300 key
  ms:1000 go:end_m01aa ms:300 key ms:1000 use:end_locker01 ms:3000`,
  at 800 by 600, empties the footlocker, opens a door, goes to
  `end_m01ab` and back, and finds the footlocker empty
  (`container: Footlocker, 0 items`) and the door open.

## Open questions

- What the program keeps of a module, and whether coming back runs
  any of its start-up scripts again.
- Whether entering a module drops its group before or after finding
  the module kept, when it's in the group it drops.
