# Knights of the Old Republic: a module's objects

> **Status:** partial · **Code:** `src/engines/odyssey/world/objects.h` · **Checked against:** the 117 modules' files · **Confidence:** confirmed in the game's files unless marked

## Overview

A module's objects come from three of its files and the blueprints they
name ([gff.md](../formats/gff.md#the-kinds)). The IFO is the module: its
scripts and the area it starts in. The area's ARE has the area's own
scripts, and its GIT places everything else: creatures, items, doors,
triggers, encounters, waypoints, sounds, placeables and stores. A placed
object's blueprint (`UTC`, `UTD` and so on) gives its tag, its
conversation and its scripts. This page is about what the scripts need
of them first: what each object is, where, and what it runs. How they're
drawn is the data viewer's ([drawing.md](drawing.md)).

## How it works

### The GIT's lists

The program reads the lists in this order (`0x50dc70`), one reader each.
A reader takes an `ObjectId` from each entry, 0x7f000000 if it has none,
as no module's GIT does (`0x509f0f`); a save's would. The counts are of
the 117 modules' GITs; every GIT has `UseTemplates` 1.

| List | Entries | Reader | Blueprint | Placed by |
|---|---|---|---|---|
| `Creature List` | 1,619 | `0x504830` | `TemplateResRef`, a UTC | `XPosition` to `ZPosition`, `XOrientation` and `YOrientation` |
| `List` | 50 | `0x504ba0` | `TemplateResRef`, an item's UTI | as creatures |
| `Door List` | 724 | `0x509e80` | `TemplateResRef`, a UTD | `X`, `Y`, `Z` and `Bearing` |
| `TriggerList` | 996 | `0x50a0f0` | `TemplateResRef`, a UTT | as creatures, with `ZOrientation`, and `Geometry` |
| `Encounter List` | 51 | `0x504e20` | `TemplateResRef`, a UTE | `XPosition` to `ZPosition`, `Geometry` and `SpawnPointList` |
| `WaypointList` | 4,064 | `0x505120` | `TemplateResRef`, a UTW | as creatures |
| `SoundList` | 1,103 | `0x505320` | `TemplateResRef`, a UTS | `XPosition` to `ZPosition` |
| `Placeable List` | 3,214 | `0x50a550` | `TemplateResRef`, a UTP | as doors |
| `StoreList` | 36 | `0x505560` | `ResRef`, a UTM | as creatures |

After them come the area's effects (`AreaEffectList`, in no module's
GIT), its properties, its map and its cameras (`CameraList`, 1,137
of them). A camera has a number, not a tag or scripts. The creature
reader asks for a `ZOrientation` as well, which no creature has.

A `Geometry` entry is a point, `PointX` to `PointZ`, from the trigger's
or encounter's position. Waypoints have their tag, name and map note in
the GIT; doors their `Tag`, `LinkedTo`, `LinkedToModule`, `LinkedToFlags`
and `TransitionDestin`, and 43 triggers the same.

### The scripts

Every field naming a script is a ResRef labelled `Script…` or `On…`
(`Mod_On…` in the IFO), and no other ResRef is. Of the fields the
blueprints have, the files name a script in these:

| File | Fields naming a script, and how many name one |
|---|---|
| IFO | `Mod_OnPlrDeath` 65, `Mod_OnPlrDying` 63, `Mod_OnSpawnBtnDn` 63, `Mod_OnModLoad` 13, `Mod_OnAcquirItem` 11, `Mod_OnClientEntr` 7, `Mod_OnHeartbeat` 2, `Mod_OnActvtItem` 2, `Mod_OnClientLeav` 1; and 5 never |
| ARE | `OnEnter` 97, `OnHeartbeat` 13, `OnUserDefined` 9, `OnExit` 8 |
| UTC (1,753) | `ScriptSpawn` 1,542, `ScriptHeartbeat` 1,445, `ScriptAttacked` 1,435, `ScriptDialogue` 1,434, `ScriptOnNotice`, `ScriptDamaged` and `ScriptEndRound` 1,432 each, `ScriptUserDefine` 1,414, `ScriptOnBlocked` 1,413, `ScriptDeath` 1,404, `ScriptSpellAt` 1,395, `ScriptDisturbed` 1,381, `ScriptEndDialogu` 730, `ScriptRested` 1 |
| UTD (525) | `OnOpen` 132, `OnFailToOpen` 117, `OnUserDefined` 87, `OnHeartbeat` 5, `OnDeath` 2; 9 others never |
| UTP (1,467) | `OnHeartbeat` 304, `OnUsed` 234, `OnUserDefined` 37, `OnInvDisturbed` 13, `OnOpen` 12, `OnClosed` 9, `OnMeleeAttacked` and `OnSpellCastAt` 8, `OnDeath` 6, `OnEndDialogue` 3; 5 others never |
| UTT (1,100) | `ScriptOnEnter` 733, `ScriptHeartbeat` 177, `ScriptOnExit` 35, `OnClick` 1; 3 others never |
| UTE (68) | `OnEntered` 11; 4 others never |
| UTM (38) | `OnOpenStore`, never |

The blueprints' counts are of those in the modules' `_s.rim` files; UTW
and UTS have none of these fields. UTC, UTD and UTP also name a
`Conversation`.

Of the 1,390 scripts named, the install has all but four. The IFOs'
`Mod_OnPlrDeath`, `Mod_OnPlrDying` and `Mod_OnSpawnBtnDn` name
`nw_o0_death`, `nw_o0_dying` and `nw_o0_respawn` in 63 modules, which
no archive of the install has. And
a placeable of `danm13`, tagged `dan13_cort`, names `k_pdan_cort07` as
its `OnUserDefined`.

## In Reluva

- `ModuleObjects` (`src/engines/odyssey/world/objects.h`) builds a
  module's objects from its IFO, the ARE and GIT of the area the IFO's
  `Mod_Area_list` names first, and a reader of blueprints. The module
  comes first, then the area, then each list in the program's order.
- A placed object has its blueprint's tag, conversation and scripts,
  and over them those the GIT's entry has, an empty script clearing the
  blueprint's *(inferred: the GIT's doors and waypoints have their own
  tags, the only reason for them to be there)*. Its position and facing
  are the GIT's, kept as the file gives them: a door's or placeable's
  bearing, the rest's orientation.
- The objects are numbered from 1 in that order, Reluva's own numbering:
  how the program numbers new objects isn't traced. An object whose
  blueprint is missing is left out, and said why; none is in the game.
- Cameras, the area's effects, its map and its properties aren't
  objects, and aren't read.
- `reluva-tool odyssey objects <game folder> [-module <name>]` loads every
  module's objects through the search, with the module loaded, and looks
  for each script they name: 12,091 objects in all, the four scripts
  above not found. With `-module` it lists one module's objects.
- `odyssey.unit.objects` builds an IFO, ARE and GIT, and checks the
  order, the numbers, a GIT's fields over its blueprint's, an empty
  script, a missing blueprint, a trigger's outline and a store's `ResRef`.

## Sources and checks

- **Where the facts come from:** the 117 modules' IFO, ARE and GIT
  files and the blueprints in their `_s.rim` files; `swkotor.exe` of US
  1.0, read only, for the order and the default `ObjectId`, at the
  addresses given.
- **How it was checked:** every module loaded by the objects command,
  its counts matching the GITs' own; the unit test.

## Open questions

- How the program numbers the objects it makes.
- Whether a GIT's fields go over its blueprint's in the program as they
  do in Reluva, and which.
- What the program does with a script that isn't there.
