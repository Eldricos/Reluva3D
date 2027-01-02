# Star Trek: Legacy: the native game

> **Status:** partial · **Code:** `src/engines/stlegacy/game/` (`world.h`, `mission_host.h`, `game.h`, `game_view.h`), `src/engines/stlegacy/missions/interface_trace.h`, `src/engines/stlegacy/host/interface_trace.h`, `src/engines/stlegacy/tools/play.cpp` · **Checked against:** `Legacy.exe` 1.0; the English releases 1.0, 1.1 and 1.2, `STL12` · **Confidence:** from the code unless marked

## Overview

Phase 8 writes the game natively (way A, [PLAN.md](../PLAN.md#phases)):
Reluva's own objects, loop and interface, with only the missions' DLLs
run in the x86 interpreter, as the program runs them. The hosted program
(`reluva-tool stlegacy run`, [running.md](running.md)) and the mission
probe (`reluva-tool stlegacy mission`, phase 3) stay as they were: the
references the native game is measured against.

The first slice is the skeleton. A mission's map is made into the world,
an object for each of its objects whose definition names a class; the
mission's script and rules are loaded and started against a native
`ScriptInterface`; then game cycles of a fixed 20 ms run the missions'
inference engine as the program runs it, and the scene is drawn through
phase 7's renderer by a camera turned about the player's ship. Nothing
moves yet.

The second slice answers what the missions ask of the objects' state:
whether one is there, its team, where it is, how many of a kind are
near, a team's crafts, and the flags they set
([Objects' state](#objects-state), [Answered so far](#answered-so-far)).
It adds a trace of the interface, the hosted program's and the native
game's in one format, and a comparison of the two call by call
([The interface's trace](#the-interfaces-trace)). What the later slices
answer (movement, spawning, weapons, AI, camera, sound, the HUD) is
still given 0 and counted.

The third slice moves the ships the missions order, and films them: a
model's centre and scale as the program places it, the AI's paths read
from the map, crafts flown along a path or to an object by the
program's flight (slice 3b: its steering, turn rates, speeds and
braking, from their definitions), objects placed at a path's point and
turned to face one, and the cinematic's camera along a path until its
shot is done ([Movement](#movement), [The camera's shot](#the-cameras-shot));
the seventh, the cinematics' camera as the program moves it
([camera.md](camera.md)).
STL12's opening plays as the program's: its shuttle reaches its marker
and the mission goes on to its next shot.

It starts two ways: `reluva-tool stlegacy play <game folder> [mission]`,
without a window, the same way each run (the game-files test's `native`
step); and in developer mode, with the engine setting **Developer: Native
Game** (`native_game` in `reluva.ini`) on, from the launcher, in a window
(A/D/W/S and +/- turn the camera, Esc leaves). Without the setting the
engine says it can't play the game, as before.

## How it works

### The world

`World::spawn` makes the map's objects in the map's order
([formats/sol.md](../formats/sol.md)), as the map loader does (0x486a90):

- **The class** is the definition's `classLabel`, its quoted value of at
  most 32 bytes (0x62bd53, through 0x62c710), matched without regard to
  case against the registered factories' names (0x62bd84, `_stricmp`).
  A definition without one, or one not found, makes nothing (0x486b91).
  The install's definitions name `craft`, `starbase`, `planet`, `scrap`
  (the iceteroids among them), `nebula_obj` and `background_obj` (lights,
  markers, suns); the native game tells those apart (`ObjectClass`), and
  keeps any other's name.
- **The id** comes from the program's id table (`IdTable`, at 0x767038
  in 1.0: 0x4000 entries of 8 bytes from +0x24, the id at 0x76705c and
  the object at 0x767060). Its slot is an id's low 15 bits, and above
  them, bits 15 to 30, a count of the times the slot was given back;
  bit 31 marks an entry in use, so ids in use are negative. The table's
  start (0x4855a0) chains every entry in order, each counted once
  (`0x8000 | slot`), and keeps two heads: the low list's at slot 0
  (+0x2003c) and the high one's at 0x2000 (+0x20030, the split at
  +0x20024), with the count in use (+0x20034) and the most (+0x20038).
  Every object takes an id as it is made (0x486150, 0x4861b8): the high
  list's head when its flag byte (+0x30) is set (0x4858a0), else the low
  one's (0x485710), which stops where the high slots begin. One of the
  map's then gives its own back (0x485b30) and claims the map's EntityID
  (0x485e70, 0x4859c0): the slot is unlinked from the low list wherever
  it is in it, walking only that list (which goes on into the high
  slots, and leaves the high head as it was), and gets the EntityID's
  count with bit 31 set; a slot already in use gives 0 (0x485aa9), and
  the object no id. A map's 0 keeps the id it took. Given back (0x485b30
  through 0x4854d0), a slot's count goes up by one, from 0x7fff back to
  1, its sign is cleared and it heads its list. A lookup by id
  (0x485eb0) takes the low 15 bits as the slot, refuses a positive id
  (0x485ec7), and an object whose +0x2b is set is gone. The program also
  stamps a count on every free entry on one path (0x485660, 0x4856f0,
  from 0x5f4038, by the save's version), which no hosted run was seen
  to take: STL12's free entries at its first pass are each counted once.
  **Confirmed** by a simulation of the map's 390 objects in this order,
  which gives the hosted program's free list at pass 1 exactly (its head
  slot 0x13 counted 13 times, then 0x3c, 0x3e, 0x3f, 0x54 and on, each
  once), and its list at pass 2, the five removed in pass 1 at its head
  the newest first. Reluva's objects take the low list's only, as every
  one STL12 makes does; the high list, and a slot number past the
  table's 0x4000 (which the program, taking 15 bits signed at 0x485a36,
  reads before the table), aren't made.
- **The label**, team and transform are the map's, the transform as
  [scene.md](scene.md#placing-the-objects) has it. The second team
  (+0x130) is set to the team as the object is made (0x4c7e10), for the
  map's objects and those spawned alike.
- **The object list** ([[0x787084]+4]) has every object made, the newest
  first: the five objects STL12 removes in its first pass are deleted,
  and their ids given back, from the map's last (0x48c620), so the
  first of them heads the free list at pass 2. **Found by label**
  (`+0x344`, 0x409030 calling 0x48bb10) walks it and gives the first
  whose label (+0x6c) is the one asked, compared exactly, or 0; it
  doesn't skip a removed object, so one removed is found by its label
  until it is deleted. Of two with a label, the newer is found: STL12
  has no label twice, so this is by the list's order, not traced by a
  label of its own (**inferred**).

#### Spawning

`+0x358` (0x40c020; definition, team, path, n, dx, dy, dz) finds the
path by its name (0x4060c0) and its nth point (n under the path's count,
+0x14, else 0; an n under 0 reads before the points, which isn't
made: 0), adds the offset at the x87's precision, and makes the object
at a transform copied from 0x7a1a24: the identity, which 0x6a1250 sets
as the program starts, its position the point. 0x40bf60 normalises the
definition's name (0x6286c0: ".odf" added when it has no '.'), finds the
definition (0x4c78c0, none: 0, no id taken) and makes the object as the
map loader does (0x4c7d00) with no id of the map's, so it keeps the one
it took as it was made: the low list's head. Its label is its
definition's `label` (+0xf0, read by 0x4c8a20) or else `%.8s%d`
(0x6c2778) of the definition's name and a counter ([0x78e6cc], which
0x4c77c0 sets as a map loads; here from 0, as none of STL12's objects is
traced to take one, and the name lower case with ".odf", **guessed**).
Its team is set last (its class's +0x58: Craft's 0x4ad050 through
0x4aac10 to 0x4866c0), putting a craft last in its team's list, and its
second team too. The call answers the object's id (0x40c0c5, +0x2c), or
0. The program also casts the definition's class (0x67e636), whose
+0x2e8 byte picks the group a craft is given (+0x38: 0 or -1), gives the
new object to [0x762e10]'s +0x18 and calls its own +0xe0, and logs it
for a network game: none of which is made.

The trace tells each object spawned after its call's line (`spawned`, in
the object lines' form), the hosted program's read from the id table by
the id the call answered; the comparison takes them in turn.

#### Teams

- **The teams' values** (`+0x44c`, 0x4099c0 to 0x4802f0: the team's
  object [0x766ca4+4×team], +0x3c+4n) are their relations: the program's
  readers give the value (0x4802c0), the lesser of a team's for another
  and the other's for it (0x4802d0, by the team's own index +0x38), and
  whether either is 2, 1 or 0 (0x480300, 0x480320, 0x480340; of the
  lesser, 0x480360, 0x480390, 0x4803c0), through the interface's
  `+0x1ec` to `+0x1f8` (0x409900 on) and the AI's and the weapons' own
  calls. STL12 calls none of the readers; what the values start at, and
  the AI's use of them, are 5's and 6's.
- **The second team** (+0x130): `+0x0cc` (0x40c840) gives it for a live
  object, else 0; `+0x38c` (0x40c870) sets it. Counts by a team ask it
  only through `+0x104`, `+0x110` and `+0x114` (0x40dbd0, 0x40dca0,
  0x40dd00, whose flag makes 0x40d990 match +0x130 too, 0x40da31), not
  STL12's `+0x0f0` and `+0x108`.
- **Another team** (`+0x388`, 0x40c8a0): a live object's class's +0x98,
  Craft's 0x48d940: it leaves its team (+0x118, 0x4aabf0 through
  0x4a6280 and 0x48d370) and joins the new one (+0x114, 0x4866c0), last
  in its list; with the flag (1 here) a craft with no group (+0x38 under
  0) is given its new team's (0x4809a0), and it is given an order of
  type 4 (0x404710, 0x48d570). Here its team and list change and its
  order is dropped; the group and the order of type 4 are 6's. The
  second team is kept. What another class's +0x98 does isn't traced:
  nothing here.
- **The throttle** (`+0x3cc`, 0x40cd00): a live craft's engines take one
  (0x486900, 0x4847e0, `setThrottle`): above both 1 and the throttle
  (+0x2c), the throttle is set to warp's 10 and kept if the craft may
  warp then (0x4a7820), else put back; at warp (over 1), one less than
  it gives 1 and any other leaves it; otherwise one of 0 or less gives
  0, of 1 or more 1, any other itself. At warp the program keeps the
  throttle when the craft's owner's +0x1e0 or the craft's +0x43c is set,
  then setting +0x440 if its AI asks to warp (control +0xc); neither is
  set here. A craft with +0x434 set passes the throttle on to
  [0x787090]'s, while that one's differs: not made.
- **The flags** (`+0x658`, 0x40d320): a bit of a live object's +0x10,
  its number taken as the x86's shift takes it (the low 5 bits), set or
  cleared. What reads them isn't traced.

#### Destroyed and gone

The removal (`+0x370`, 0x4090e0, its class's +0x10: 0x486450, which
tells [0x791244]'s +0x1e0 of the id and sets +0x2b; Craft's 0x4a6420,
which also stops the craft through 0x42bd50 and sets it dead, +0x14f)
leaves the object in the object list, its id in the table and a craft
in its team's list, for the rest of the cycle. The world's part
(0x4749a0, through 0x474880 unless [0x7a3c00]+0xd4 is set, to 0x48d4b0
and 0x48c600) walks the object list and deletes each removed object
(its +0x54, then its deleting destructor, +0xc): it leaves the object
list and its team's list, and its id goes back to the table. So a
removed object that isn't a craft is counted (0x40d990), and found by
its label, through the cycle it is removed in; a removed craft is
neither, being dead; its team's list keeps its place (`+0x1d8` gives
0 there) until then, and the crafts after it move up the next cycle.
**Confirmed** by the hosted runs: `+0x0f0(0, 0)` gives 0x166 at pass 1,
0x163 in the pass of the removals at 1757 (only the crafts left out),
0x161 at 2467; `+0x1d8` of team 0 gives 0 at index 0 in pass 1757 and the
next craft there after; the five preloads removed in pass 1 are not in
the id table by pass 2. `World::sweep`, at the start of the world's
step, deletes them so (`gone`); the trace's object lines leave out the
gone, as the hosted program's id table no longer has them.

#### Objects' state

What the missions ask of an object is kept where the program keeps it
in the object (`GameObject`), each as the constructors leave it
(0x48617e, 0x48cc43, 0x4ae7c5):

| Field | In the program | What |
|---|---|---|
| `team` | +0x128 | set by 0x4866c0, which also puts a craft last in its team's list ([0x766ca4+team*4]+0x158, through 0x481030); nine teams. 1.1's and 1.2's leave out a craft whose class's +0x18 says so (0x48118d in 1.1): in STL12's hosted runs, the planets, which team 0's list has on 1.0 and not on 1.1 or 1.2 |
| (made) | +0x18 bit 4 | set by every object's start (0x48be3a, 0x48cdd7) and never cleared: always set here |
| `craft()` | +0x18 bit 8 | set by Craft's constructor (0x4ae6ee): ships, and starbases and planets, whose constructors call it (0x4baecd, 0x4be345); not scrap, nebulae or backgrounds |
| `removed` | +0x2b | set by the removal (vtable +0x10, 0x486450); the id table no longer finds it (0x485ee0) |
| `dead` | +0x14f | set by a craft's removal (0x4a6420, 0x4a642c) and its destruction; the counts skip it |
| `uncounted` | +0x340 | a craft's; the counts skip it (0x40dacb); what sets it isn't traced |
| `scripted` | +0x33c | a craft's, under the mission's orders (`+0x21c`) |
| `noShadow` | +0x2a | casts no shadow (read at 0x5801c5); `+0x0b8` |
| `shown` | +0x28 | 1 at the start (0x486187), read by the shadow test (0x5801f2); `+0x490` |
| `flag1b6` | +0x1b6 | a craft's; `+0x3f4`; what reads it isn't traced |
| `secondTeam` | +0x130 | the team it was made with (0x4c7e10); `+0x0cc`, `+0x38c` ([Teams](#teams)) |
| `flags` | +0x10 | `+0x658`'s bits; what reads them isn't traced |
| `gone` | | deleted by the world's part, out of the object list and the id table ([Destroyed and gone](#destroyed-and-gone)) |
| `position()` | +0xe8 | the model's centre in the world ([Where an object is](#where-an-object-is)) |
| `speed`, `maxSpeed`, `acceleration`, `order` | engine +0x30, +0x34; +0x2e4 | a craft's flight ([Orders](#orders)) |

Most queries take an object that is there, made and not dead (the
id table's lookup, then +0x18 bit 4 and +0x14f: "live" here); a craft's
also +0x18 bit 8 (0x4107a0). A count (0x40d990: team, a point and a
radius, a definition, a flag of +8, and a second team field +0x130)
walks the object list ([[0x787084]+4]: all 390 of STL12's), skips the
dead and the crafts left out of counts, matches the team, the
definition's name in lower case with ".odf" added when it has no '.'
(0x6286c0), and a distance squared, summed z, y, x at double precision,
against the radius squared as a float. A removed object that isn't a
craft stays in it, and is counted, until the world's part of the cycle
deletes it ([Destroyed and gone](#destroyed-and-gone)).

STL12 makes all 390 of its objects (from 41 definitions): 12
`background_obj`, 22 `craft`, 17 `nebula_obj`, 12 `planet`, 317 `scrap`
and 10 `starbase`. The camera's ship is the first `craft` of team 1, a
stand-in: how the program picks the player's isn't traced.

### The game cycle

The program's cycle (0x474a20, `GameLoop.cpp`) is given a cycle's
milliseconds and makes them game seconds: times the network manager's
game speed (its vtable +0x158, an integer) over 3 (0x6b54c4), times
0.001, unless [0x745fa4] is 8 or a flag is set (then ×1). The single
player's speed is `cfg_SP_GAME_SPEED`, 3.0 (0x74c60c, registered at
0x6a2bd0; the multiplayer's, `cfg_MP_GAME_SPEED`, 3.0, 0x74c608), stored
at [0x7a3c00]+4 and set into the network manager (0x5bb8d0, from
0x5f2769), so a game second is a real one. In order, a cycle runs
0x474ba0, 0x4a3330, 0x4581e0 on [0x764488], the program's 0x4076e0,
**the missions' pass** (0x419380, from 0x474af5, unless [0x765c9c],
[0x7a3c00]+0xd4 or [0x7cad5d] is set), then the world (0x4749a0, from
0x474b47: 0x5a4e00 on [0x7a3bec] scaled by [0x73698c], 0x62fc70,
0x462d80, 0x404de0, 0x474880, 0x4735f0 and more), 0x620720, and last
the game time, a float, [0x7629a8] (0x474b7f).

How long a cycle is depends on the transport. The single player's
(0x5be420) takes the real milliseconds since the last ([0x7a4184] from
the timer [0x7a417c], 0x5bb2e0), waiting until there is at least one
(0x5be5a1 to 0x5be5c2), at most 200 (0x5be5c4), and 100 for the first
(0x5be81d): one cycle a frame, as long as the frame. A network game's is
1000 over its rate (0x5c9660), unless its flag 3 is set.

The native game's cycle is **20 ms** (`Game::kCycleMs`), every cycle,
however long the frame: so that a run goes the same way each time, and
a test can say what it does. 20 ms is the menus' fixed step
(`cfg_MainMenuFakeDtPC`, 0.02, 0x74df6c, registered at 0x6a2d90,
`ShellLoopBase.cpp`; `cfg_MainMenuUseRealDt` 0). The window runs as many
cycles as the clock has gone 20 ms, ten at most between two frames.
The native cycle runs the interface's step first, then the missions'
pass: the program reads its input (the window's messages, the mouse's
state and buffer) at a frame's start, before the pass, and its
interface acts on it then (**traced**, [The player's
commands](#the-players-commands)). After the missions' pass the native
cycle deletes the objects removed
([Destroyed and gone](#destroyed-and-gone)), moves the crafts under
orders ([Movement](#movement)), then steps the cineractive director
and the fade ([The camera's shot](#the-cameras-shot)): the rest of the
world's part is the later slices'.

The crafts' part of the world's step goes in the program's order
(probed on 1.0 at STL12's passes 3,781, 3,782, 4,209 and 4,210, the
calls' return sites each pass):

1. Every AI process, in the order they were made (0x404de0, each
   0x441970 from 0x43b0b1): each gives its craft's control where to
   go, and an attack chooses its weapons (0x445b40 into 0x4a6c30 and
   0x4a6a40). No craft has flown yet, so an attack aims at its
   target's place as the pass began: traced, the flyby ambusher's aim
   (+0x208) at 3,782 is the Enterprise's place before its flight that
   pass, and the Enterprise's at 4,148 the ambusher's.
2. The objects' step, the newest first (0x48ba30, vfunc +0xcc), the
   ordnance's (0x636890) and the warps' (0x6347b0).
3. Each craft's own step, the newest first (0x48d4b0, each 0x4ac1e0):
   its control's flight (0x4b7bb0 into 0x4bfd80), its shields'
   recharge (0x48f980 from 0x48a670), its weapons' choice's time run
   down (0x4ac494) and its weapons system's step (0x4939a0 from
   0x48a680).
4. The sweep (0x48c600), then each craft's repair, the newest first
   (0x4aa5c0 from 0x4ac724), and each weapon's step (0x637b50 from
   0x636875); the player's fire key last (0x4a6c30 from 0x442edc).

`World::step` follows it: the AI's steering and choice for every craft
(`World::steer`, `World::choose`), then each craft's flight, warp and
weapons system the newest first, then the repairs and every craft's
weapons and shots (`World::fire`). A craft's engines' figures go by
their system's health (+0x10 over +8, 0x484710) as the hits have left
it: traced, the Enterprise's asked speed 105.6581 at 4,148 on 1.0,
where its full health gives 105.6824.

### Movement

#### Where an object is

An object's position (+0xe8), which the queries read, isn't its map
transform's last row but the place of its model's centre: the node's
position (the matrix at [+4]+0x54, the map's transform) plus the
node's axes times the centre (`GameObject::position`). The centre is
the middle of the model's box (0x57bb5e, over the points of every node
of the model, 0x57b8f0) times the model's scale; 0x4c83b0 copies it with
the sphere to the object and 0x5704c0 to the node. The scale (0x4c7b80)
is the definition's `realLength` when it is given (read at 0x4c8cbf
into +0x178; -1 when it isn't, [0x6aa8a0]): realLength × 112.3167
(0x6d79b8) over the box's depth (z) × 305 (0x6d79b4), through 0x56f5e0;
else its `scaleM3D` (+0x174, 1 when not given), through 0x56f550.

This is what had moved the program's objects by its first pass: with
it, 389 of STL12's 390 are within 0.5 of the program's place there, the
furthest 0.99 (f_ent_starbase). Of the 20 craft and starbase
definitions' models, 14 give the program's scale exactly; f_ent_starbase,
f_daedalus, f_civilian, f_yorktown, f_ent_shipyard_small and
f_minuteman differ a little, as if the program's box were of another
set of points *(inferred)*.

#### The AI's paths

The map's paths are read after the mission's records
([formats/sol.md](../formats/sol.md#paths)); a path is found by its
name, compared exactly (0x4060c0, `strcmp` down the list at
[0x762e28]). STL12 has 109, with 306 points.

#### Orders

A craft under the mission's orders (`+0x21c`, its +0x33c) can be sent
along a path or to an object:

| Slot | Method | What |
|---|---|---|
| `+0x2b8` | 0x408610 | (id, path, flag): a live craft, scripted, sent along the path found by name, from its first point: the order 0x4048b0, given by 0x48d570, of type 0x2d with the flag and 5 without. No answer (EAX is left as it was) |
| `+0x2b4` | 0x408670 | (id, target, flag): the same, to an object that is made (0x485eb0, +0x18 bit 4): the order 0x404730 |
| `+0x26c` | 0x40b630 | (id, target): to attack an object that is made and not dead: the order 0x404730 of type 0xa, which the AI flies ([ai.md](ai.md)). No answer |
| `+0x2bc` | 0x4086e0 | (id): to wait, the order 0x404710 of type 4: no order natively. No answer |
| `+0x3e0` | 0x409110 | (id, speed): through `+0x3d4` (0x409150), a live craft's top speed (its engine's +0x30) and its acceleration, twice it (+0x34); a craft that is dead, or has no engine (+0x1c8), is left |

A craft with a physics definition flies every cycle (`World::step`,
after the missions' pass), as [Flight](#flight) has it: its order, or
none.

#### Flight

A craft's flight is the AI's steering for its order (CraftProcess,
vtable 0x6aff4c: 0x441400) and the smooth control (SmoothControl, vtable
0x6c0b14, at craft+0x2e0: its update 0x4bfd80), with the figures of its
engines (EngineSystem, vtable 0x6b83f4, at +0x1c8). Read from 1.0
traced under the interpreter at STL12's shuttle pass by pass; flown
natively from the same start, it keeps within 0.111 units of the
program's node from pass 340 to 420, through the warp (0.065 at most
from 366 to 404, 0.008 at pass 400).

**The figures.** The craft's `PhysicsFile` definition, read as 0x4c4000
reads it (each key's first `=` wins, 0x62cc40): `maxShipSpeed`,
`minShipSpeed`, `maxForwardAccel` (else `forwardAccel`),
`minForwardAccel`, `max`/`minBackwardAccel`, `max`/`minTurnOmega` (else
`turnOmega`), the same for pitch and bank, each rate's
`...OmegaFractionAtRest` and its slope, (1 - at rest) over the root of
`...OmegaMaxSpeedFraction` + 1e-6 (0x4c414a), the three alphas,
`maxBankAngle` in degrees, the speed fractions for banking (read only
when it is over 0), and `forwardControlDistance`. Each figure is
between its lowest and highest by the craft's `enginesLevel` between the
engines' `enginesMinLevel` and `enginesMaxLevel` (0x484900: the lowest
under them, the highest over); its performance is its health times
`cfg_enginePerformanceSlope` plus `cfg_minEngineSystemPerformance`, at
most 1 (0x484710); its power factor, 1.25 times its share of the craft's
power (a third, as STL12's crafts start) times (1 - `cfg_minEnginePower`)
plus that (0x484760). The settings are config.cfg's (registered at
0x69b480 to 0x69b560), each number as LConfig makes it, its fraction
in 65536ths ([config-cfg.md](../formats/config-cfg.md)): the slope's
0.3333 is 0.333267, so STL12's Enterprise's top speed is 105.6824 and
its warp 2,113.648 (**traced**: the hosted run's 0x737440 holds
0x3eaaa200; with 0.3333 the native ship's warp was 0.083 a second
faster). Then:

- top speed (0x484950): the mission's (+0x30, 0 or more, set by
  `+0x3e0`) or the figure times power and performance and the throttle,
  times `cfg_WARP_SPEED_MODIFIER` at warp; at most the speed asked.
  140.54 for STL12's shuttle;
- acceleration and deceleration (0x484b10, 0x484bc0): the mission's
  (+0x34, over 0) or the figure times the power factor twice, the
  performance and `cfg_ACCEL_MULTIPLIER`: 17.34 and 34.68 for it;
- rates of turn (0x484d40; 0x484bd0 for the turn, times
  `cfg_directControlTurnModifier` for the player's): the figure times
  power and performance, times `cfg_angularAccelerationStopReduction`
  when still with no throttle; times the rate's share, at rest plus the
  slope times the root of the speed's fraction of the top (0x4bed90), 0
  to 1. The alphas are times the performance.

**The approach** (0x4be7f0) takes a value towards a goal with a rate held
under a top and changed by an acceleration or a deceleration: speeding
up, keeping the top, braking to stop there, piece by piece over the
step's time; stopped when the rate is under a slack and the value within
it. The control uses it for each turn (slack 1e-4, 0x38d1b717) and the
speed (0.001, 0x3a83126f).

**The AI's steering** (0x441400, each cycle): along a path, once the
craft is within its look ahead of a point but the last, it makes for the
next (0x4414af), the way there planned anew (0x420a90: in STL12 straight
from where it is). The look ahead is twice its speed or six times its
radius (0x4c15e0, the node's sphere, +4's +0x50); the point it steers for
is that far beyond its nearest point on the way (0x43f050, clamped at the
way's end); the goal it stops at is the path's last point, moved out of
any planet's sphere it is in (0x438130 with 0x438040: to the planet's
middle less the level way to it times (the two radii) × 1.1 plus a fifth
of the craft's own, the control's +8; tried again, up to 10000 times). A
planet's sphere is 1.5 times its definition's `radius` (all of STL12's:
1500 and 600) *(inferred)*. STL12's newpath1 ends inside newearth2's, so
its shuttle's goal is 1,700 to 2,470 units off and it never brakes for
the path's end. 0x43ff70 and 0x4bf210 give the control the point (from
the craft, +0xe0, also the way it wants to arrive, +0xec), the goal's
distance (+0x104), and mode 1.

**The control's step** (0x4bfd80), by the node's matrix (+4's +0x54;
the position is +0x78, not the centre's +0xe8):

1. The craft's axes facing the point (0x4bf710: up (0, 1, 0) unless
   within 0.99999 of straight up or down).
2. In mode 1, the curve (0x4bf920): the Hermite curve from the craft
   along its forward, or bent to the point's side when the point is
   behind, to the point arriving its way times 1.3; its bend where the
   craft is, 2 (t0 × b) / |t0|³; the turns asked about right and up,
   the bend on each times the way's length times 0.275 (0x6c0bc8); each
   rate held under the bend times the more of its speed and half the way
   times 1.1 (0x6c0bc0). The program makes the curve in the world's
   floats (0x4beef0 from 0x4bfbd5): its coefficient b is three times
   the point (the node's place and the way, summed as a float) less
   three times the place, less twice t0 and t1, each rounded; the bend
   and the turns are rounded too (0x4bee30). Reluva works b from the
   way in doubles: a goal tens of thousands out makes the two differ in
   the fifth figure, which decides the sign of a bend near nothing and
   so whether a turn's rate over it stops the craft (traced: on 1.0 the
   Enterprise's at 4,151 and, with the rounding followed, the flyby
   ambusher's at 3,820; at the Enterprise's first move, 1,755 to 1,756,
   the program's rounding gives its turning to the bit where Reluva's
   is off in the fourth figure). Followed alone, without the rest of
   the step's floats, it leaves the crafts further from the program's,
   so it isn't yet ([Not as the game does it](#not-as-the-game-does-it)).
   Else each turn is the angle to the point about
   the axis (0x4bf570), less as the point leans out of its plane, and no
   pitch when the turn is over a quarter turn.
3. Within an eighth of a turn of the point, it rolls upright about the
   way to it; when the definition banks, moving forward in mode 1 and
   not steep, it banks into the turn up to `maxBankAngle` (0x4c0275).
   The speed's fraction it banks by is over the control's +0x14 (0x490e40
   gives 0), so always 1.
4. Each axis approached from its rate, at its alpha, under its rate.
5. The speed (0x4c0635): its top for the speed asked (+0x18, the
   engines' top, 0x448940), braking at once (1e6) when over the most
   its engines give and not at warp (0x4c08e6); a top under 0.01 (the
   double at 0x6aef20) leaves mode 1 (0x4c08f6). In mode 1 the goal's
   distance, brought nearer within `forwardControlDistance` (d × (0.9 d /
   it + 0.1)), the top no more than each turn's rate over its bend (a
   rate and a bend of other signs stopping it), approached. Following no
   point (mode 0) it goes to the speed it is set to keep (+0xfc, 0 but
   when flown by keys or dropping out of warp) by 0x4bea00: for the time
   the gap takes at the acceleration, at the acceleration up or the
   deceleration down, piece by piece; within 0.001 it keeps it. At warp,
   with a cruise speed, the approach is 0x4bead0's, which keeps that
   speed until it has to brake for the goal.
6. Moved along its forward by the distance, its velocity its forward
   times the speed; its axes turned by the three angles (0x59e130) and
   made square again (0x59eae0: up kept, right from it, forward last,
   each product stored as a float; 0x4083c0's unit adds y's and z's
   squares before x's, a double over a float).

At warp (the throttle over 1) it neither turns nor steers (0x4a5500).

**The radius.** A craft's sphere (its node's +0x50, the control's +8)
is made with its model (0x4c83b0 and 0x4c7ee0): the half-axes of the
smallest ellipsoid of the box's shape about the box's middle (each half
the box's side times √3, 0x6c2780) are scaled to hold every point of the
model, Σ((p - c) / a)² at most 1 over the axes of any length (0x4c84c2);
the sphere is the biggest scaled half-axis, at the model's scale, plus
the definition's `shieldPad` (0.5 unless given, 0x4c943c; read into
+0x168). STL12's shuttle's is 37.175133 and the civilian ship's 54.90023,
both the program's to the float. A planet's is 1.5 times its `radius`
*(inferred)*. The look ahead and the warp's stop distance use it.

**The warp** (from 1.0 traced at STL12's shuttle, passes 340 to 460):

1. *Asking.* An order along a path of type 0x2d asks for warp each pass
   (0x448940 → 0x4a3930, the control's +0xc) while the path's end is
   further than the craft's warp limit, or while it is at warp. The
   limit (0x4a4770) is `cfgTOO_CLOSE_TO_WARP` (1500, 0x7395ec) times its
   warp speed over `cfg_minWarpSpeed` (2000, 0x7395f0), or 1500 when that
   is 0. The warp speed (0x4850a0) is the mission's top speed when over
   0, else the engines' figure by their level times power, performance,
   10 and `cfg_WARP_SPEED_MODIFIER`: 2,810.85 for the shuttle. The
   asking is let go each pass by the warp system's step (0x634210) unless
   its drive is engaged. The goal's distance squared is kept (+0x30,
   0x4b7900), 0 once it is passed at warp.
2. *Kept from it* (0x4ac4b7, each craft with engines): its timer
   (+0x284) less the pass's time; once at or under 0, set to
   `cfg_WARP_SUPRESSION_TIMER` (1 s, 0x739634) and the check made
   (0x4abfb0): inhibited (+0x280) within its sphere and a planet's times
   `cfg_PLANET_WARP_SUPPRESSION_RADIUS_MULTIPLIER` (2 unless config.cfg
   says, as it does, 1.5; 0x73a968) of the planet's middle, or within its
   own and another craft's sphere times that craft's
   `warpSuppressionRadiusMultiplier` (+0x288, def+0x270, read at 0x4b17fe;
   0 unless given: STL12's starbases and planets give 1), the distances
   squared, from +0xe8 to +0xe8 in three dimensions. A craft with
   +0x349 set is always inhibited; a third list (0x7872ac) is looked
   through too, empty in STL12. The planets are the list at [0x789a90]
   (1.1 and 1.2: [0x787a90]; the check 0x4ac060 and 0x4ac630 there).
   The shuttle is inhibited by newearth2 until the check of pass 365.
   Near a planet the check is made every pass: the collision step after
   it (0x4a8560, each planet by 0x4a80c0) sets the timer to 0 while the
   craft's node is within the planet's sphere times the multiplier and
   its own (0x4b8c20, 0x4a84c5), node to node. 0x4a822b leaves the
   height out unless a mode, [[[0x7a413c]+0x50]+0x10]+0x110, is 2
   (0x4a811d); which mode STL12 has isn't read, but the program's
   checks fall where the distance with the height falls in and not where
   the level one would (**traced**: on 1.0 STL12's Enterprise is checked
   each pass from 3,440 to 3,652, where the level distance would go on
   to 3,653, then at 3,665, and starts its warp at 3,666, 0x4a7940; the
   native ship at the same passes; natively `World::nearPlanets`). Nearer still, within the planet's radius and
   its own, 0x4a8266 pushes the craft out, which isn't followed.
3. *Starting* (0x4b7810, from the steering 0x4bf323): let warp (0x4a7820:
   not inhibited, the engines' performance 0.6 or more, its warp system
   ready, taken as always), not yet at warp, and facing the point it
   steers for within 0.999 (0x4bfce0), it starts it (0x4a7940): with a
   system of class Warp among its `weaponN` (found by tag 'WARP',
   0x4a79ee) not yet engaged, the throttle goes to 10 and the drive
   engages at the warp system's step. Not let warp, a warp under way
   stops (0x4a7a40: the throttle back to 1, the drive off, the asking let
   go). At warp it goes on while its goal is further than the stop
   distance (0x4b76e0: from the speed it slows to, its engines' by level
   no more than asked, s, and its warp speed, W: k = 0.6 W / (s + 0.1)
   from 1.5 to 6, D = s / (W - s) × r × (k - 1) × 2 + (W + s) / 2, times
   `cfg_warpStopDistanceModifier`, 0.1; -1, so no warp, when W ≤ s), else
   stops.
4. *Its stages* (0x4b7c30, 0x4b7cc0, the control's +0x1c, timed by +0x24):
   used while asked, at warp, let warp and short of the stop distance.
   From none, used, it charges (1: the speed it starts at kept, +0x20) for
   over a second; aligns (2) for half a second; jumps (3) until 1.6 s from
   then, at the warp speed with an acceleration of 30,000 (0x46ea6000);
   is at warp (4). No longer used, it drops (5) for a pass: out at once
   (1e6, 0x4c078d) to the more of the speed it started at and its top,
   following no point, the warp stopped. Charging and aligning its top is
   the speed asked, so it brakes as it no longer steers. A player's craft
   whose +0x24c is 1 goes from charging to jumping at once (0x4b8230);
   which those are isn't traced.

In STL12 the shuttle is sent at pass 354, starts charging at 366, aligns
at 392, jumps at 403 (2,810.85 a second), is at warp from 436 and drops
out at 454, when the mission puts it at a path's point (`+0x3a4`); Reluva
has each stage at the same pass. When it stops, the program also gives
the craft its order again, or another (0x4a7d32 to 0x4a7f01: of types
0x2e and 6, by `cfg_warpStoppedSecondCommandDistance`, 1000), which
Reluva doesn't.

**The orbit** (the order of type 0x16, the AI's mode 0x34, 0x440e20;
**read**, and traced at STL12's planet on 1.0): about the planet's node,
at the two spheres and 700 apart (0x732c20; 2,264.8 for
`planet_nothing`). Further than that and 100 from it, the craft makes
for the point of the orbit towards it (0x43ff70, with no path, 0x440f69)
as for a path's end, short of the planet ([Orders](#orders)), the way
there planned once and followed by 0x441400 (from 0x442137). Nearer,
each pass (0x4431d0): the way from the craft's +0xe8 to the middle,
seen level, as an angle (`fpatan`), `ANCHOR_PURSUIT_POINT_ANGLE` on
(0x736c0c, a float) and a half turn (0x6b0830, a double), or a half
turn on less it for a planet turning backwards (its +0xf8 under 0,
0x44122b); the point that far round at the planet's height, kept
`MAP_EDGE_BUFFER` within the map's extent (0x482700, 0x736c30); the
way to it as a unit times `ANCHOR_PURSUIT_FORCE` (0x4083c0, 0x736c14), not climbing above the extent's top nor falling below its
bottom once past it (0x43c300). The control is given it (its +0x30,
0x4bf450: the speed it keeps, the way's length up to 1 times the
engines' top, +0x34, then the way, +0x2c), no faster than 50 (0x4411fb,
0x732d18); the control holds the speed it keeps to what the AI asks,
either way (0x4c0670). A planet gone ends the order (0x44126d). Natively
`orbitApproach`, `orbitHeading` and `World::steer`.

The three figures, and the chance a planet turns backwards (0x73a950,
below), are `RTS_CFG.h`'s, the rules' C header the program reads at
its start (0x47d930, 0x627c40; [c-headers.md](../formats/c-headers.md)):
the program's own data has an eighth of a turn, 10, 100 and 0.1, which
the file's `3.14159/6`, 10, 100 and 0.5 replace (**traced**: in the
hosted run on 1.0, 0x736c0c holds 0x3f060a8a, 0.5235983, and 0x73a950
0.5; the file is the same on every release; natively
`readRuleSettings`, the program's figures where the file has none).
That the eighth was the turn is what put the native ship wide of the
program's orbit before (slice 4d's 200 off): with the file's, it is
within 0.05 of it through the orbit.

When the craft has its order's way, as it does from its first pass: an
order along a path or to a point is done when the node is nearer the
goal (cleared of the planets) than the less of the control's +8 and a
fifth of its sphere, the squares compared (0x43f4e0, 0x6afcd4); the
order ends then (0x48d7d0 with 4), and the craft has none
(**read**). On a new order's first pass the AI still follows the
way it had (0x448d81 calls 0x441400 with the old +0x9c and +0x16c)
and plans the new one after (**traced**: the native ship turned a pass
early at 3,445 on 1.0 until it did the same; natively `GameObject::way`).

A craft following nothing, with no order or done with one, is still
stepped (0x4be720 resets its control each cycle, 0x4be700): steering
for nothing (0x4c0445), it stops turning at its turn's alpha as it
stands, and pitches and rolls back to level at its pitch's and bank's
alphas times its performance (0x4c05c2), the angles as its node's axes
give them (0x4b7430 to 0x59e5b0: the pitch the arcsine of −forward's y,
the roll from right's and up's y; straight up or down, within 0.9999 of
it, a quarter turn and no roll, 0x6da400); its speed goes to the one it
keeps, 0. The program's other way, for a craft flown by keys with its
control's +0x118 set (0x4c0494), isn't followed (**read**; the
program's ship levels out the same way after its orbit, **traced**;
natively `World::idle`).

A planet's turning (+0xf8) is drawn as it is made (0x4b8c90, from the
planet's start 0x4ba5b5): its definition's `rotationSpeed` (def+0x4f0,
read at 0x4c462b) times 1 + 0.3 × a draw from −1 to 1, made backwards
when a draw from 0 to 1 is under 0.1 (0x73a950) (**read**). The draws
are the program's own (0x62eaf0: each state the last times 0x8e1 and
0x1f, modulo 0x19981595; seeded from the clock), about 1,250 of them by
STL12's first pass, so the native game makes its own (`World`'s
generator) and a comparison takes the program's: the hosted trace has
each planet's at its first pass (`spin` lines), which `play -compare`
gives the native planets (`Game::setSpins`). `planet_nothing`'s is
−0.04925 on each release, backwards; the definition gives 0.015, and
0.04925 isn't within 0.3 of it, so a scale is missing (**unconfirmed**).

**What isn't made yet:**

- *The last of the ship's way.* With the program's rules, way and
  numbers the native ship keeps within 0.09 of the program's through
  STL12's orbit and the scan on each release, but not quite at warp:
  on 1.1 its heading is 6e-5 of a radian off the program's from the
  turn it makes at 2,790 to 2,820 (the program's slows to 50 there),
  which 2,113.65 a second at warp makes 0.5 off by pass 3,219 and 1.18
  by 3,278; on 1.2 0.5 by 3,445 and 0.69 by 3,482; on 1.0 0.25 at most.
  Where the heading comes apart isn't found: it is at the fifth figure,
  the rounding of the axes' squaring and the speed's hold. The
  program's speed at warp also falls, 2,113.6479 to 2,113.6472 on 1.0,
  where the native one keeps its; why isn't traced.
- *After the warp.* Put at a point and given an order at pass 454, the
  shuttle starts again at 51.7 a second, as the program's; from 456 the
  program's moves 0.2 to 0.3 a pass for four passes where Reluva's
  speeds up at once, and Reluva's is 3.6 to 3.7 units off from pass 460.
  Why isn't traced.
- *What the AI goes round besides planets*: craft and starbases by their
  meshes (0x48b5b0), moving planets (over 5 a second, 0x438296), and the
  search's radius (0x487ac0, three times the craft's). No craft of STL12
  meets one before pass 400.
- *Drift*: the asteroids' own motion, and the small moves (0.02 to 1.2
  units) the program gives craft with no order, aren't traced; Reluva
  keeps the asteroids still, and levels and stops craft with no order
  (above).

#### The player's keys

The program reads its key map (`user.map`, else `input.map`:
[formats/key-map.md](../formats/key-map.md)) into its channels; the
game window's widgets look up the flight's by name (0x544ba0, 0x548290)
and turn them into the interface's events: the pitch keys into
`PitchControlAlive` and `PitchControlDead` (0x544ef0), `throttle_warp`
into `WarpKey` (0x5453fb), the throttle's keys into events of the
throttle's widget (0x547d70); the camera's controller makes a way of
them, right less left and down less up (0x5419f0). What the interface's
events do to the craft, through its direct control (+0x43c: the smooth
control then takes the craft's own transform, +0x2a8, at 0x4bfdc2, and
[0x73af48], 1, keeps the bank), isn't traced.

So the player's keys are **Reluva's own**: `Game::setKey` takes Reluva's
keys; a flight channel is held while any of its blocks is; from the
first held, the player's ship (the first craft of team 1) is flown by
them (`flyDirect`): it steers for a point as far off its forward as
ahead, right less left and up less down, through the smooth control as
above in mode 0, keeping its throttle's share of its top speed; each
press of `throttle_up` (or `_pad`) adds a quarter, `throttle_down` takes
one, `throttle_toggle_fullstop` sets none. Its AI's orders are kept but
not flown. The game window passes the keys a flight channel takes to
the ship and the rest to the camera; with Control held, the game's
bindings aren't held, so W/A/S/D and +/- are the camera's.
`reluva-tool stlegacy play -keys <script>` presses and lets go keys by
a script's lines, `cycle key down|up`, each key by its input.map name;
tests/engines/stlegacy/data/runs/stl12-keys.txt is Reluva's, for STL12.

The way from the keys into the craft's control is traced as far as the
interface's commands: the pitch keys' `PitchControlAlive` makes the
`DirectControlMode` mode (a `MovementMode`, 0x542580, `mode="direct"`
in ui/controls.xml) active, which sends the command `setDirectControl`
(0x4ce1d0, with its flag), and its deactivation `directControlChase`
(0x4ce310); what the craft's control does with them (+0x43c) isn't, so
the keys' flight stays Reluva's.

#### The player's commands

The interface's modes, made by class name (the factory at 0x4d9000 to
0x4d99a0, from ui/controls.xml and the HUD's XML), send the game
commands by name (`AI_COMMAND`, dispatched at 0x4cf490 from 0x548a44,
an `object` the current target unless named, 0x4da250); each becomes a
network order (`NetOrder.cpp`), sent by 0x4cd9c0 and carried out the
same way in a single player's game. Traced in STL12's hosted run by
probes of the interpreter (the pass, the arguments and the caller) and
the program's draws (the screen's places); the native game's are in
`game/commands.h` and `Game::interfaceStep`:

- **The free camera** turns by the pointer's moves (the mouse's
  `HorizVel` and `VertVel`, input.map's `cursor_dx` and `cursor_dy`,
  channels at [0x78e87c] and [0x78e878] registered by 0x4cc1f1, read
  at 0x4de919 into the camera's +0x30): **0.2532° a pixel** of the
  1024×768 display, the same across and up (**measured** from the view
  matrix at 0x547070 on each pass: 339 pixels right turned it 85.8°,
  35 up 8.9°, 234 left 59.3°; within 0.05° each). The interface's
  1600×1200 points go to the display truncated (x·1024/1600). It turns
  within two passes of the move, as if at once. In STL12 it starts level
  along +z (yaw 0, pitch 0), whichever way the ship faces (**measured**);
  the program's scale ([0x742850], [0x742854], set at run time, times
  2^-16, 2 and 20) isn't worked out. The game camera turns by the same
  moves at 0.008 times the options' sensitivity (0.49) and 0.0005
  radians a pixel, 0.2532°, which is where that comes from
  ([camera.md](camera.md#the-chase-camera)). Natively: `turnCamera`,
  applied the cycle after the move, pitch kept within ±89° (Reluva's
  own); and `ChaseCamera::turn`, by the moves given since the last pass,
  as the next cycle begins. While the objectives' screen or the context
  menu is up the pointer is the cursor and doesn't turn it.
- **The crosshair** (`FreeTargeting`, a `TargetingMode`, 0x547310)
  highlights the object under the display's middle (0x547070 to
  0x547305, each frame, 0x545b90 when it changes): each object but the
  player's, made, live and passing the mode's filter (0x546240;
  `HighlightFilter`: seen, not a nebula, not scrap), projected by the
  camera's matrix ([0x790abc]+0x170, the view and a projection of
  **cfg_CameraFOV, 0.9 radians up and down**, config.cfg, measured from
  the matrix), and taken when its distance from the middle, squared, is
  within the mode's reticle radius (+0x2a0, ui/controls.xml's
  `reticuleRadius`, 16 pixels) and its own projected radius (0x555620)
  squared, added; the nearest, a later one on a tie. One behind the
  eye has a projected radius under 0, and is passed over. Natively:
  `pickUnderCrosshair`, from the game camera's eye along its forward
  (`ChaseCamera`; before it has one, an eye behind the ship by 1.3 of
  its sphere along the free camera's way), the background's objects
  left out too (**inferred**), the sensors' range
  (`checkInSensorRange`) not checked.
- **F** (`DoTarget`) with an object highlighted starts a timer
  (`CommandTimer`, its animation's end, 0.4 s in ui/controls.xml): let
  go before it ends, `freeTargetDefaultCommand`; held past it, the
  context menu (`ContextMode`, ui/hud/context_menu.xml), whose
  activation turns the camera onto the object (`SetupTargetCam`) and
  keeps it there, and which F's release closes without a command. With
  nothing highlighted, `moveInDirection` the camera's way (not made).
  Natively `TargetKey`, the timer counted in the cycles' seconds; what
  is highlighted is picked anew as the key goes down or up, the camera
  as the pass's pointer moves have turned it (**traced**: at 4,145 on
  1.0 a move and F in one pass, which ordered the attack of the
  ambusher the move brought under the crosshair).
- **`freeTargetDefaultCommand`** (0x4cf120) takes an object that is
  made and live (0x485eb0), turns direct control off (0x4ce1d0), and
  for one whose +0x18 has none of 0xf00 (STL12's planets), an enemy's
  (0x488970) or one with 0x200 and its +0x64's +0x4f6, orders the
  player's group ([0x799a20], vtable 0x6cc24c, its +0x1d8 at
  0x51bd00) to the object itself (0x4cf2b9), the order's type from
  0x4013d0, which looks at the player's selection: **0x16, to orbit
  it**, for STL12's planet (**traced**: the order pending at the
  craft's +0xa4 from pass 2,503 on 1.0, and 0x48d570's second argument
  from 0x5b7cd4), flown as [Flight](#flight)'s orbit; **0xa, to attack
  it**, for an enemy's craft (traced at 4,147 on 1.0), which the
  player's craft's AI flies by ([ai.md](ai.md)). Natively the default
  command orders the orbit of a planet and the attack of an enemy's
  craft; what it gives another
  object (the iceteroid's, at pass 3,432 on 1.0, isn't worked out) and
  its point beside a craft that isn't an enemy's (the object's place
  moved towards the player's craft by both spheres, 0x4083c0, 0x485d00,
  0x4055f0, given with type 5; `besideTarget`, **read**, not met in
  STL12) aren't given. Slice 4c's reading of type 0x1c for the planet
  was wrong: the order pending at the craft is 0x16.
- **The context menu**, once open, is at the screen's middle: its
  root's Region (160 square) as its `Opener` animation ends (0.6 s,
  340 square, sine-timed), (630, 430) to (970, 770) in the interface's
  points (**traced** from the draws). Its buttons are placed by their
  Regions over their template's (`ContextButton`, 80×60): Scan at
  (852, 478) to (932, 538), where the run's click at (892, 508) falls.
  How a Region places a box (**worked out from the draws**): `xDef`
  `min` from the parent's left by x, `center` from its middle, `max` in
  from its right; `uDef` `len` x's size, `max` in from the right; the
  same down. `StandardButton_` and `Region_` are switched off. The
  menu offers a button by its `ContextRules`: each `Include`
  matched, no `Exclude` (**inferred**: Scan's own rules, which offer it
  for an object that isn't a player's craft within 3,000). Natively
  `ContextMenu` reads the file at run time (nothing of it is in the
  repository); the conditions it knows are `Team`, `ClassType`,
  `ClassTypeNot Producer` (nothing is one), `IsStation` and `Range`
  (middle to middle, **inferred**); a rule with another doesn't match.
- The menu's **Scan** sends `doUse` with its type's name (0x4cee50),
  looked up in the table at 0x72fa84 (0x404da0): Hail 0, Scan 1, Board
  2 and three more. 0x4ce3f0 makes the order (`NETORDER_USETARGET`,
  0x5b5010: +8 the player's craft, +0xc the object, +0x10 the type)
  while the player's craft (0x4da200) is live and the object named;
  carried out (0x5b6e70), with the craft a live craft and the object
  live, the object records the use (0x48a270): once, its record's flag
  set, the craft (+0x1f0) and its team (+0x1f4) kept, and +0x1ec
  [0x737a64] (1.5) or 0 by +0x1f8. That record is what STL12 waits on
  (`+0x604(planet, 1)`); the mission's +0x610 and +0x614 (0x40d200,
  0x40d240) set +0x1f8 and make a use themselves, and 0x48a754 makes
  one of type 3. Natively `Game::use`; the menu's other commands aren't
  followed.
- **Q** (`throttle_warp`, `WarpKey`, sent at 0x545417; `MODE_WARP` of
  the free targeting mode, 0x6d03d0; handled from 0x540380 to 0x5404d0)
  orders the player's craft to warp to a point **80,000 ahead** of it
  as the key is taken: its node's forward (its matrix's third row)
  times 80,000 (0x479c4000, at 0x540469) and its place added (0x41cf90),
  a point order made at 0x540541 (0x404840), which the AI flies as the
  mission's 0x2d along a path of that one point, asking to warp
  (**traced**: 0x4a46d0 isn't called; the point on 1.0 is 53,514.7,
  174.7, 80,246.1; the native one isn't compared, as the trace doesn't
  have it). Whatever it was doing (STL12's ship is orbiting
  the planet) it then turns for the point, and warps once the planet no
  longer holds it ([Flight](#flight)): on 1.0 from pass 3,666, dropping
  out at 3,781 by the iceteroid. The point is ahead of the ship as it is
  when the order is given, at the AI's pass after the key's
  (**traced**: taken at the key, the native ship's way to it was
  turned from the program's); natively `warpKeyPoint`, at
  `Game::carryOut`.
- **The flight interface chooses the player's craft.** Until the
  opening's end no craft of the player's is chosen ([0x790f8c] 0, read
  by 0x4da200, live and made). Each frame the flight interface
  (0x53fb60, from the modes' loop 0x4f9320) runs uncovered (its +0x240
  set) with none chosen, it chooses the player's ship (0x53f980 →
  0x4da2b0(ship, 1)) and the selection (+0x1c0 of [0x791244], 0x4dc4e0,
  its fourth argument 1) orders it to stop: an order of type 2
  (0x404710(2), 0x48d870), which the AI takes the next pass (0x48d570)
  (**traced** on 1.0: in the frames of the objectives' screen, +0x240
  clear, then at the click that shuts it, after pass 2,465; [0x790f8c]
  the ship's from 2,466). The ship, put still by `+0x3a4` at 2,465,
  stays so until the F order (2,466 to 2,504). Natively the mission's
  `+0x52c` (0x40e8b0, which sends the interface's command
  `ToggleStratMapOff`, +0x600) gives the flight interface back, and the
  interface's step chooses the ship with nothing over it, clearing its
  order (**inferred**: which of the pass's calls starts the flight
  interface isn't traced, `+0x52c` being the one that goes to the
  interface; the type 2 order's own flying isn't followed, the craft
  being still).

**When**: the program takes its input at a frame's start, before the
missions' pass: the keys as window messages (`WM_KEYDOWN`, `WM_CHAR`,
`WM_KEYUP`, by its message loop), the mouse's motion by DirectInput's
`GetDeviceState` each frame and its buttons by `GetDeviceData`, with
the `WM_MOUSE` messages too (**traced**: an input given once the frame's
reads are done waits for the next). The interface acts on it then; a
command is sent on at the next frame (0x4cf490) and carried out at the
one after (0x5b6e70, 0x48d570), before that frame's pass; the warp
key's at the next. The hosted trace records each input where the
program first takes what it made (`Win32Process::inputTaken`: a message
removed from its queue, or a device's state or data read;
[windows.md](../../../common/x86/windows.md)), so its `input` line comes
after the pass before the frame that took it. On 1.0 F tapped is taken
at 2,501's frame and ordered at 2,503; the click let go is taken at
3,384's and its use seen by the mission's pass at 3,386; Q is taken at
3,443's (**traced**). The native game gives each input before the
cycle of the pass it was taken in, its interface's step before the
missions' pass, with the same delays: so on 1.1 and 1.2 too the scan is
seen at the program's pass (2,906 and 3,115).

#### Placing

| Slot | Method | What |
|---|---|---|
| `+0x3a4` | 0x409050 | (id, path): through its class's +0x3a0 (0x40c310), with 0 |
| `+0x3a0` | 0x40c310 | (id, path, n): an object that is made and not dead put at the path's nth point, still: its velocity zeroed (+0x118) and its node moved there through its class's +0x38 (0x487510, 0x487160, 0x485d60). A point the path hasn't is logged (0x40c3b3) and nothing moves |
| `+0x3bc` | 0x40c540 | (id, path): an object turned to face the path's first point, from its position (+0xe8), its node's place kept (0x40c580, 0x59ec10, then its class's +0x3c) |
| `+0x3b8` | 0x40c620 | (id, target): the same, to face an object's position |

A turn keeps up as (0, 1, 0) unless the way is straight up or down
(over 0.99999, 0x6c0bb8; 0x4bf710 for the flight's), when right is
(1, 0, 0) here. In STL12's hosted run the Enterprise put at its place
point at pass 354 is there exactly; whether the node or the centre is
put at the point isn't told by it, as that model's centre is 0: the
node, here *(guessed)*.

### The camera's shot

The missions' cinematics take the camera with `+0x4dc` and give it back
with `+0x52c`; in between, the cineractive director (0x620170) moves it
by the shots `+0x4f4` (along a path, looking at an object) and `+0x504`
(from one object at another) start, with `+0x4e4`'s offset and
`+0x524`'s pace, after the world's part of each pass (0x620720, from
0x474b69), holding the script that started the shot until the shot is
done, and `+0x484`, `+0x488` and `+0x48c` fade the screen. How it's done
is on its own page, [camera.md](camera.md): the director's tracks, the
Hermite curve along a path, `+0x524`'s one pace, which makes `yayapath`
done at 2.62 on 1.0 rather than 3, the frame the camera looks by, the
fade, the game camera between the cinematics, and why there's no
letterbox.

The director's camera is the program's as STL12 plays
([camera.md](camera.md#sources-and-checks)): each cinematic and shot
started and ended at the program's pass on each release (the last
only with the hits given, so that the ambusher dies when the program's
does), the eye within hundredths of the program's where what it follows
is where the program's is. STL12's ambush waits on it: its
cinematic's script turns damage back on (`+0x5fc`) and gives the flight
back (`+0x52c`) the pass after `iceteroid_shot1` is done.

### The missions

`MissionHost` is the missions' process, as the probe's is (a 512 MB
interpreter, the C runtime's clock by the instructions run, a fixed
date): the script (`<mission>S.dsl`) is loaded, its DllMain run, its
`ScriptExtendInterface` given the interface and the version, 0x54,
which it must answer (0x41b0cf); then the rules (`<mission>R.drl`),
whose DllMain registers them; then, the mission started, the script's
`ScriptInit` (0x41ae80). Each DLL is found by its bare name, as the
program's file system finds it (0x650d70).

The game's side of the interface's 420 slots is native. Its
variables, timers, rules and scripts are written here as the program
has them; every other slot goes to the game (`Game::answer`), and what
the game doesn't answer is given 0 (0.0 on the x87 stack; a zero vector
for `+0x34c`, `+0x350` and `+0x3b0`), counted by slot and logged.

#### Variables

Made by name through `+0x000` (hot_int), `+0x008` (dirty_int), `+0x010`
(timer_int) and `+0x018` (hot_float), deleted by the slot after each.
A variable's methods are its class's vtable (hot_int 0x6ad120):

| Slot | Address | What |
|---|---|---|
| +0x00 | 0x419c60 | the destructor |
| +0x04 | 0x419d50 | a rule subscribed: put first in its list (+0x08) |
| +0x08 | 0x419cc0 | a rule unsubscribed |
| +0x0c | 0x419d00 | its rules queued: each not queued yet (its +0x04), newest first, put in its character's queue |
| +0x10 | 0x419cd0 | whether it changed (+0x04) |
| +0x14 | 0x419ce0 | its change cleared |
| +0x18 | 0x419cf0 | marked changed |
| +0x1c | 0x419c80 | set: a new value is stored (+0x20) and, unless already marked, it is marked and put first in the changed list (0x763200) |
| +0x20 | 0x419c50 | its value |

A hot_int starts at -1 (0x419c10), a hot_float at -1.0 (0x419b4e). A
dirty_int (vtable 0x6ad0c0) is always changed (+0x10, 0x419a90), never
cleared (+0x14, 0x46d5a0), and is put in the changed list as it is made
(0x419afb, 0x419b01): `ALWAYS_EVALUATE` is one, so the rules subscribed
to it are evaluated every pass.

A timer_int (vtable 0x6ad304) starts at 0 with no time (0x41b2e0).
`+0x24` (0x41b460) starts it: under a thousandth (0x6ad2fc) it is stopped
and set to 1 at once; else, unless it is running, it is put in the timer
list (0x76325c), and its time is the one given, its value left. `+0x28`
(0x41b380) stops it: out of the list if it had time, the time 0. `+0x2c`
(0x41b3d0) ticks it: with a thousandth or more left, the time goes down
by the pass's seconds, and below a thousandth it is set to 1 and leaves
the list. `+0x30` (0x41b2d0) is the time left. Its `+0x14` (0x41b3b0)
doesn't clear it while its value isn't 0: 1 becomes 2, 2 becomes 0, and
only at 0 is the change cleared.

#### Rules

A character's inference engine (at +0x28 of it, vtable 0x6ad168) adds a
rule with `+0x04` (0x419df0): a condition, an action and a name, 0x80
bytes (0x41a190: the name at +0x1c, the condition at +0x10, the action
at +0x14, the character's index at +0). The rule is in no list until a
variable it is subscribed to changes. `+0x0c` (0x419f00) removes one,
`+0x08` (0x419f40) one by name; `+0x00` (0x41a050, a rule given a team)
no mission calls, and the native host refuses it.

#### Scripts

A character's `+0x04` (0x419820) makes a script (0x98 bytes, 0x41b1d0)
by name, put first in its list (+0x94); a character whose state is 0 or
2 drops its first script to make room. A script's `+0x00` (0x41aed0)
adds a step. The runner (0x41ae20) calls the next step, given the
script, its answer not looked at, and moves on; one with no step left
answers -1, and one suspended (+0x80) waits.

#### The pass

The missions' pass (0x419380) is given the cycle's game seconds:

1. The timers in the timer list are ticked (0x41b410, each one's +0x2c).
2. The changed list is walked (0x419340), newest first: each variable's
   rules are queued (+0x0c), its change cleared (+0x14), and it leaves
   the list unless it is still changed (+0x10).
3. Each character (0x762f60, as many as [0x7630f4]) evaluates its queued
   rules (0x419fd0), newest first: each is unqueued and its condition
   called; an answer other than the last one it gave is kept, and the
   rule joins the true rules (+0x1c) when it isn't 0 and leaves them
   when it is. Then by the character's state (+8): at 0, one true rule
   is drawn by the game's synchronised random numbers ([0x7d2704],
   0x62eaf0) and its action run (0x419e70, 0x419dc0); at 1, if any rule
   was queued or any is true, every true rule's action runs, newest
   first (0x419ea0). The queue is emptied (0x41a0e0).
4. Each character's scripts are run (0x419730), from its last to its
   first (the oldest first): one step each; a script done, and not
   suspended, is dropped.

The world is the one character the missions use: static at 0x763158
(made at 0x699d40 through 0x4198d0), named `WORLD` and put in state 1
by the world's start (0x419550 from 0x477970, through 0x419690), which
also puts `ALWAYS_EVALUATE` in the changed list if it isn't there. So
the native host has one character, in state 1, and draws no random
number.

A list here is the program's (0x40efb0 adds at the head, 0x418ce0 gets
by index from it): index 0 is the newest. The native host keeps the same
orders.

#### Answered so far

By the hosted program's trace ([below](#the-interfaces-trace)), each
of these gives in STL12 what the program gives, but for where the
program has moved an object. *Read* is from the method's code, *traced*
also seen to give the same as the program in the comparison.

| Slot | Method | What | How sure |
|---|---|---|---|
| `+0x094` | 0x408ae0 | the game's clock, a float: [0x7d2830] (0x62fcc0), moved on by the world's part of the cycle (0x62fc70) and reset by 0x62fc90; here the cycles' seconds since the start | read; what it starts at isn't traced, and STL12 doesn't call it in two minutes |
| `+0x0b8` | 0x40bdf0 | (id, flag): a live object's +0x2a | traced (no answer) |
| `+0x0c8` | 0x40c810 | an object's team: +0x128 through 0x487740, which gives the owner's (+0x134) when there is one; 0 for none | read; no object has an owner yet |
| `+0x0f0` | 0x40d960 | (team, definition): how many of the team, through 0x40d990 | traced, but for team 8's, which differs once the native mission has taken another way (below) |
| `+0x108` | 0x40dc00 | (id, radius, team, definition): how many of the team are within the radius of the object; 0 when it isn't live | traced: 3,042 of 3,042 |
| `+0x138` | 0x40b860 | (&id, &id): the distance between the objects whose ids the mission's two variables hold, at double precision; 1e30 (0x6ab0dc) when either isn't live | read; differs by how far the program has moved them |
| `+0x144` | 0x40bbc0 | whether an object is live (AL) | traced |
| `+0x14c` | 0x408a70 | whether a craft is left out of counts (+0x340); 1 when it isn't a live craft | read |
| `+0x150` | 0x408a90 | (id, team): 0 for a live, counted craft of the team, else 1 (through `+0x144`, `+0x14c` and `+0x0c8`) | read |
| `+0x1d8` | 0x40ccb0 | (team, n): the team's nth craft in its list, if it is still found and a craft; else 0 | traced: 358 of 358 (team 0's 12 planets, and the rest, in the map's order) |
| `+0x21c` | 0x407bf0 | (id, flag): a live craft's +0x33c; its id, or 0 | traced |
| `+0x350` | 0x40b790 | a live object's position (a pointer to three floats), or zeros (0x7629b4) | read |
| `+0x370` | 0x4090e0 | an object removed, through its class's +0x10; deleted by the cycle's world's part ([Destroyed and gone](#destroyed-and-gone)) | traced: every removal of STL12's opening, each gone from the objects at the program's pass |
| `+0x3f4` | 0x409c80 | (id, flag): a live craft's +0x1b6 | read |
| `+0x490` | 0x409d70 | (id, flag): an object's +0x28, dead or not | traced |
| `+0x604`, `+0x608`, `+0x60c` | 0x40d130, 0x40d170, 0x40d1b0 | (id, type): whether a live object has had a use of that type made of it by the player's craft (the flag of its 20-byte record at +0x1e8+20×type), who made it (+0x1f0), or the record cleared (its flag, +0x1ec and +0x1f4 to 0, +0x1f0 to [0x6b8500], 0); 0 for an object not there or dead. The types are the interface's table at 0x72fa84: Hail, Scan, Board and three more. A use is recorded by 0x48a270 ([The player's commands](#the-players-commands)); the type isn't checked, so one past the six would read the next field, and isn't answered | traced: STL12's scan of the planet seen by `+0x604` at the program's pass on each release, the pass after it was made, and cleared by `+0x60c`; the native game's by hand (unit test) |
| `+0x2b4`, `+0x2b8` | 0x408670, 0x408610 | a craft's order to an object or along a path ([Orders](#orders)) | traced: no answer; the shuttle's flight within 0.5 of the program's distance through pass 354 on 1.0 |
| `+0x3a0`, `+0x3a4` | 0x40c310, 0x409050 | an object put at a path's point ([Placing](#placing)) | traced (no answer); the place seen in the hosted run |
| `+0x3b8`, `+0x3bc` | 0x40c620, 0x40c540 | an object turned to face an object or a path's first point | traced (no answer) |
| `+0x3d4`, `+0x3e0` | 0x409150, 0x409110 | a craft's top speed and acceleration | traced (no answer); the shuttle's speed as the program's |
| `+0x44c` | 0x4099c0 | (team, n, value): the team's nth value ([0x766ca4+team*4]+0x3c+4n, 0x4802f0), given back; a team past nine isn't answered | traced: 7 of 7; what reads the values isn't |
| `+0x4ac` | 0x409e60 | music by its file (0x458400 on [0x764488]): 1, as the hosted run gives; there's no sound | traced |
| `+0x4d4` | 0x409f20 | whether a speech isn't playing (!0x45a2e0): 1, as none is | traced through STL12's opening, until the program plays one |
| `+0x4dc`, `+0x4f4`, `+0x504`, `+0x4e4`, `+0x524` | 0x40e820, 0x40a1c0, 0x40a0f0, 0x409f70, 0x40a270 | a cinematic started, its shots and their offset and pace ([camera.md](camera.md)); not answered before `+0x4dc` has made the director | traced: every shot's start and end at the program's pass on each release, `compare camera` |
| `+0x0cc`, `+0x38c` | 0x40c840, 0x40c870 | a live object's second team (+0x130), given and set ([Teams](#teams)) | read: STL12's opening calls neither |
| `+0x358` | 0x40c020 | an object spawned at a path's point ([Spawning](#spawning)): its id, or 0 | read; STL12's opening spawns none (below) |
| `+0x388` | 0x40c8a0 | a live craft moved to another team ([Teams](#teams)) | read |
| `+0x3cc` | 0x40cd00 | a live craft's throttle (0x4847e0) | read |
| `+0x658` | 0x40d320 | a bit of a live object's +0x10 set or cleared | read |
| `+0x218` | 0x407bc0 | the interface's markers' flags cleared (0x402800 on [0x762510], its entries' +9); no answer, EAX left with the table's count | read: none are kept natively |
| `+0x328` | 0x408c30 | a title shown (0x50cab0): the count of those shown before it, [0x7988f8], from 0, which only that function reads and sets | traced: STL12's two titles 0 and 1 |
| `+0x52c` | 0x40e8b0 | the cinematic's end ([camera.md](camera.md#a-cinematic)): the director deleted, and the flight interface given back: the interface's command `ToggleStratMapOff` (+0x600), the teams' +0x12a set and the sound's (0x44fd20's +0x30 and +0x20); no answer. Natively the director deleted and the interface given back, which then chooses the player's ship ([The player's commands](#the-players-commands)) | traced (no answer); what it starts inferred |
| `+0x458` | 0x40a290 | the objectives' screen up, `ObjectivesMode` (0x525450), with 1; no answer | traced (no answer); natively it holds the pointer until a click let go on its Close (ui/objectives.xml's `ExitButton`, read at run time: (1050, 1060) to (1400, 1130)) |
| `+0x464` | 0x40a2c0 | the objectives' file read for the screen (0x527a70); no answer | traced (no answer); its text isn't shown natively |
| `+0x484`, `+0x488`, `+0x48c` | 0x409ce0, 0x409d20, 0x409d60 | the screen darkened, cleared from dark, the fade taken off ([camera.md](camera.md#the-fade)); no answer for the first two, EAX left with the fader; 0 | traced (no answer); the fade isn't drawn natively, and moves on by the cycles, not the frames |
| `+0x5f4`, `+0x5f8` | 0x40aea0, 0x40aec0 | (tracker, id): an objective's tracker put on an object, or taken off (0x4ed7c0, 0x4ed060): AL 1 when `ScriptInterfaceMode` (0x6abab8, found by 0x4db3f0) has an element of the name (+0x78) that is an `ObjectTracker` (0x67e636), else 0 | traced: ui/scriptinterface.xml's, read at run time; the tracker isn't drawn |
| `+0x174`, `+0x178`, `+0x180`, `+0x1b0`, `+0x5e4`, `+0x5e8`, `+0x5fc`, `+0x618` | 0x4092e0 and others | the crafts' shields and hulls, their target and radius, whether a team takes damage ([combat.md](combat.md#the-slots)) | traced: `+0x180` and `+0x5fc` through STL12's ambush; the rest read |
| `+0x3dc` | 0x409ab0 | (flag): [0x72fea8] set, its last value given; 1 as the program starts (its data's); the crafts' code reads it (0x4a3930, 0x4a7820), for what isn't traced | traced: 1 at STL12's ambush |
| `+0x660` | 0x40b440 | the options' Tutorial: [0x7a3c00]+0x4c, on in a fresh copy (0x5a4ea7, the options' defaults at 0x5a4e30), set by the game settings' Tutorial row (`SYSTEM_MESSAGE_BUTTON` "Tutorial", 0x60aa8d to 0x60aac2); there are no options yet: `Game::tutorial`, on unless `stlegacy play -tutorial off` | traced: 1 in a hosted run as installed, 0 once the row is turned off |

As well:

- `+0x344`, an object by its label: its id, from the world (above).
- `+0x4bc` (0x409ea0) ends the mission's start: it clears [0x7644d0]'s
  byte, [0x7644c8] and [0x7644cc] and answers 0. Nothing of that is made
  yet, so it only answers 0.
- `+0x530` and `+0x538` take the save and load callbacks; `+0x540` to
  `+0x56c`, which they read and write, answer 1: saves aren't made yet.
- The getters, `+0x020` to `+0x090`, give the game's own objects: the
  world and its variables. The teams' moons and strengths are set to 0
  by 0x4031c0 (0x40349d to 0x403576) before the first pass, the
  strengths then counted every 200th pass ([combat.md](combat.md#the-teams-strengths)); the tried
  warps and the band selected are 0 by then in the hosted trace. The
  native game sets all 25 to 0 as the mission starts.
- `isCineractiveDone` and `isCineractiveCancel` are 0 until the
  cineractive director first sets them after a pass (0x620720, from
  0x474b69): done when its tracks are (their +0x59), cancelled when a
  skip was asked and its clock has run (+0x80). The native director's
  are done as the program's are, never cancelled
  ([camera.md](camera.md#each-pass)).

### STL12

The campaign's list, `campaign/Legacy/Legacy.xml`, names STL12 first
(its first element's `file`). Started natively, its DLLs make what the
probe made of them: 711 calls before the first cycle (175 in
`ScriptExtendInterface`, 447 in the rules' start-up, 89 in
`ScriptInit`), 144 variables (42 hot_int, 102 timer_int), 134 rules and
179 subscriptions. `ScriptInit` looks up 46 labels (`+0x344`; all found,
each the map's EntityID), sets 42 variables and ends with `+0x4bc`.

In a minute of the game (3,000 cycles) it makes 191,580 calls, 40,830
of them to 64 of the interface's slots, and 38 to the 7 not answered
yet, 25 of them speech (`+0x4a8`): its opening plays through its
shuttle's flight and its shots, and goes on to the mission's first
speeches, which aren't answered yet. Each release gives the same
counts; 1.0's calls differ from 1.1's and 1.2's in `+0x1d8`, its teams'
lists taking in the planets.

#### What it calls

The probe's trial of STL12 (every condition, action and step once,
[running.md](running.md#the-missions-interface)) reaches 80 slots beyond the
variables, getters and save stream. The table is by the arguments seen
there and, for slice 2's, by the methods' code; a slot *answered* is
in the table above. The last column is the slice of the plan
([PLAN.md](../PLAN.md#phase-8-in-slices)) it is planned for.

| Slot | Method | Calls in the trial | Reached natively in a minute | What | Slice |
|---|---|---|---|---|---|
| `+0x094` | 0x408ae0 | 3 | yes | the game's clock: answered | 2 |
| `+0x0b8` | 0x40bdf0 | 15 | yes | an object's shadow off: answered | 2 |
| `+0x0f0` | 0x40d960 | 3 | yes | how many of a team: answered | 2 |
| `+0x108` | 0x40dc00 | 3 | yes | how many of a team near an object: answered | 2 |
| `+0x138` | 0x40b860 | 1 | yes | the distance between two objects: answered | 2 |
| `+0x144` | 0x40bbc0 | 39 | yes | whether an object is live: answered | 2 |
| `+0x150` | 0x408a90 | 3 |  | whether a craft is not a counted one of a team: answered | 2 |
| `+0x174` | 0x4092e0 | 3 |  | a craft's shields' system's share: answered ([combat.md](combat.md#the-slots)) | 5 |
| `+0x178` | 0x4093e0 | 4 |  | a craft's hull's share: answered | 5 |
| `+0x1a0` | 0x40ca40 |  |  | a craft's engines set to a share: answered | 6 |
| `+0x1b0` | 0x40cb80 | 3 |  | a craft's hull set to a share: answered | 5 |
| `+0x1bc` | 0x4095a0 | 6 |  | a craft's flag | 6 |
| `+0x1d8` | 0x40ccb0 | 6 | yes | a team's nth craft: answered | 2 |
| `+0x218` | 0x407bc0 | 1 | yes | the interface's, through 0x402800 | 9 |
| `+0x21c` | 0x407bf0 | 27 | yes | a craft under the mission's orders: answered | 2 |
| `+0x26c` | 0x40b630 | 3 |  | a scripted craft sent to attack an object (0x404730, of type 0xa): answered ([ai.md](ai.md#the-order-to-attack)) | 6 |
| `+0x288` | 0x408180 | 7 |  | a craft's AI given a flag (+0x28), and given back: answered, a room standing for it | 6 |
| `+0x2a4` | 0x408560 | 3 |  | a scripted craft's cloaking device engaged: answered, its effects not followed | 6 |
| `+0x2a8` | 0x408590 | 4 |  | a scripted craft's cloaking device (0x4864c0 into 0x631990) | 6 |
| `+0x2ac` | 0x4085c0 | 4 |  | a scripted craft's cloaking device let go (0x487710): answered | 6 |
| `+0x2b4` | 0x408670 | 2 |  | a craft sent to an object: answered | 3 |
| `+0x2b8` | 0x408610 | 4 | yes | a craft sent along a path: answered | 3 |
| `+0x2bc` | 0x4086e0 | 4 |  | a scripted craft told to wait (0x404710, of type 4): answered | 6 |
| `+0x304` | 0x408fd0 | 1 |  | a craft's flag | 6 |
| `+0x328` | 0x408c30 | 2 |  | a title on the screen | 9 |
| `+0x330` | 0x408e90 | 4 | yes | an object's flag | 9 |
| `+0x334` | 0x408c90 | 1 |  | text, formatted | 9 |
| `+0x338` | 0x408d50 | 6 | yes | a message, coloured | 9 |
| `+0x344` | 0x409030 | 70 | yes | an object by its label (0x48bb10): answered | 1 |
| `+0x350` | 0x40b790 | 4 |  | an object's position: answered | 2 |
| `+0x358` | 0x40c020 | 9 |  | an object spawned at a point: answered | 4 |
| `+0x388` | 0x40c8a0 | 1 |  | an object's team, its class's +0x98: answered | 4 |
| `+0x38c` | 0x40c870 | 1 |  | an object's second team (+0x130): answered | 4 |
| `+0x3a4` | 0x409050 | 11 | yes | an object placed at a path's first point: answered | 3 |
| `+0x3b8` | 0x40c620 | 12 |  | an object turned to face another: answered | 3 |
| `+0x3bc` | 0x40c540 | 2 |  | an object turned to face a path's first point: answered | 3 |
| `+0x3c0` | 0x408b00 | 2 | yes | a flag | 9 |
| `+0x3c4` | 0x408af0 | 2 | yes | a flag | 9 |
| `+0x3cc` | 0x40cd00 | 1 |  | a craft's throttle: answered | 4 |
| `+0x3d4` | 0x409150 | 2 |  | a craft's top speed: answered | 3 |
| `+0x3dc` | 0x409ab0 | 5 |  | [0x72fea8] swapped, the old one given: answered | 9 |
| `+0x3e0` | 0x409110 | 17 | yes | a craft's top speed, through `+0x3d4`: answered | 3 |
| `+0x3f4` | 0x409c80 | 6 |  | a craft's +0x1b6: answered | 2 |
| `+0x43c` | 0x40a3c0 | 1 | yes | a time | 9 |
| `+0x440` | 0x40a3e0 | 2 |  | a time | 9 |
| `+0x44c` | 0x4099c0 | 8 | yes | a team's value set: answered; what reads it is 4's | 3 |
| `+0x458` | 0x40a290 | 1 | yes | a flag | 9 |
| `+0x464` | 0x40a2c0 | 1 | yes | the objectives' file | 9 |
| `+0x46c` | 0x40a2e0 | 3 |  | an objective's state | 9 |
| `+0x470` | 0x40a300 | 3 |  | an objective's state | 9 |
| `+0x488` | 0x409d20 | 7 | yes | the screen cleared from dark: answered | 7 |
| `+0x48c` | 0x409d60 | 1 | yes | the fade taken off: answered | 7 |
| `+0x490` | 0x409d70 | 2 | yes | an object's +0x28: answered | 2 |
| `+0x4a8` | 0x409dd0 | 18 |  | a voice played by a script | 8 |
| `+0x4ac` | 0x409e60 | 6 | yes | music: answered 1, none played | 3, 8 |
| `+0x4bc` | 0x409ea0 | 1 | yes | the start's end (0x409ea0): answered | 1 |
| `+0x4c4` | 0x409ee0 | 1 |  | music | 8 |
| `+0x4d4` | 0x409f20 | 1 |  | whether a speech isn't playing: answered 1 | 3, 8 |
| `+0x4d8` | 0x409f40 | 6 | yes | an audio overlay stopped (the sound's, not the camera's) | 8 |
| `+0x4dc` | 0x40e820 | 5 | yes | a cinematic started: answered | 7 |
| `+0x4e4` | 0x409f70 | 5 |  | the eye's offset: answered | 7 |
| `+0x4f4` | 0x40a1c0 | 3 | yes | the camera's shot along a path: answered | 3 |
| `+0x504` | 0x40a0f0 | 5 |  | a shot from one object at another: answered | 7 |
| `+0x524` | 0x40a270 | 2 | yes | the eye's path at one pace: answered | 3, 7 |
| `+0x52c` | 0x40e8b0 | 6 | yes | the cinematic's end: answered | 7, 10 |
| `+0x5b0` | 0x40a960 | 1 |  | an object's shown name | 9 |
| `+0x5e8` | 0x40d0f0 | 2 |  | an object's sphere's radius: answered | 5 |
| `+0x5f4` | 0x40aea0 | 4 | yes | a tracker | 9 |
| `+0x5f8` | 0x40aec0 | 3 |  | a tracker | 9 |
| `+0x5fc` | 0x40aee0 | 11 | yes | whether a team takes damage: answered | 5 |
| `+0x600` | 0x40af20 | 94 |  | an interface element by name | 9 |
| `+0x604` | 0x40d130 | 1 | yes | an object's record's flag: answered | 2 |
| `+0x60c` | 0x40d1b0 | 2 |  | the interface | 9 |
| `+0x620` | 0x40b0e0 | 6 | yes | a flag | 10 |
| `+0x644` | 0x40b1f0 | 1 |  | an achievement | 10 |
| `+0x658` | 0x40d320 | 3 |  | an object's +0x10 bits: answered | 4 |
| `+0x660` | 0x40b440 | 1 | yes | the options' Tutorial: answered | 2 |
| `+0x670` | 0x40e930 | 1 |  | no arguments | 10 |
| `+0x674` | 0x40e960 | 11 |  | no arguments | 10 |
| `+0x678` | 0x40d370 | 3 |  | a path by name; not reached in STL12's opening | 6 |
| `+0x680` | 0x40eee0 | 4 |  | a path's; not reached in STL12's opening | 6 |

### The interface's trace

The hosted program and the native game each write what the missions
ask of the interface in one format, a line each, so that the two can be
compared call by call (`missions/interface_trace.h`):

- `object 0x80018038 team 1 craft 1 dead 0 removed 0 at x y z`: each
  object, by id, its position as the queries read it (+0xe8), before
  the first pass and every 50th (`traceObjectsAt`): the hosted
  program's from its id table, which has an object until it is deleted,
  so a removed one is told through the cycle it is removed in;
- `spawned 0x80008013 team 2 craft 1 dead 0 removed 0 at x y z`: the
  object a spawn (`+0x358`) made, after its call's line, by the id it
  answered;
- `variable +0x028 0x0`: each of the game's variables by its getter's
  slot, all before the first pass, then each that has changed since,
  before each pass;
- `input key f down`, `input move 892,508`, `input button up`: an input
  the hosted run's script gave (`InputScript::onInput`), in its words
  and its 1600×1200 points, after the pass it came after (the native
  game gives it before the next cycle; [The player's
  commands](#the-players-commands));
- `hull 0x80010279 880.000061 shields 660`: each craft's hull's health
  and its shields' hit points when it has them, with the objects
  ([combat.md](combat.md));
- `hit 0x80010279 1.94600046 system 0 kind 0 by 0x80018038 weapon 1
  state 0x22c676c`: a hit a craft is given (Craft's +0xd4: 0x4aaf40 in
  1.0, 0x4aaff0 in 1.1, 0x4ab5c0 in 1.2), its words and the random
  numbers' state then; `died 0x80010279` after it, when the hit killed
  it;
- `flight 0x80018038 at x y z forward x y z up x y z velocity x y z`:
  each craft's flight from a pass on (`-flight pass` to `stlegacy run`
  and `stlegacy play`; the game-files test's from 3,000), with the
  objects: the hosted program's for every craft with a smooth control
  (+0x2e0), its node's place, forward and up ([+4]+0x78, +0x6c, +0x60)
  and its velocity (+0x118); the native game's its transform's and
  flight's;
- `draw side 0x4ac5f65`: one of the AI's draws (`manoeuvre`, `side` or
  `height`) or its weapons' (`weapons`, the time to the next choice of
  them; `choice`, its torpedoes' draw; `shot`, a pulse cannon's wait:
  1.0's 0x4a6aa6, 0x4a6c0e and 0x63a661, 1.1's 0x4a6b16, 0x4a6c7e and
  0x6386e1, 1.2's 0x4a7126, 0x4a728e and 0x638861), as the generator or
  its share (0x62eaf0, 0x62ec20) is entered from their sites
  ([ai.md](ai.md#the-draws), [combat.md](combat.md#firing)) on the
  synchronised generator, with the numbers' state before it;
- `camera director 1 progress 0.5 done 0 at x y z forward x y z up x y
  z fov 0.9`: the camera as each pass begins, with the objects: the
  hosted program's render camera ([0x745fac] in 1.0, [0x743fac] in 1.1
  and 1.2, its matrix at +0x28 and field of view at +0x238) and its
  cineractive director when there is one ([0x7cf754], [0x7ccac0],
  [0x7ccac8]: its eye's progress, and whether all its tracks are done);
  the native game's `Game::camera` and `Cineractive`
  ([camera.md](camera.md));
- `pass 12 0.0299999993`: a pass of the missions' inference engine
  (0x419380), with its game seconds;
- `+0x144(0x80018038) = 0x1`: a call into the interface by its slot,
  with its arguments and the answer. A string is quoted; an address in
  a mission's DLL is given by its module and offset
  (`STL12S.dsl+0x21d48`), as the DLLs are loaded at other places in the
  two processes; a heap pointer (0x10000 to 0x30000000) is `pointer`.
  The answer is read as the slot gives it: EAX, AL for the slots that
  return a byte (`+0x144`, `+0x14c`, `+0x660` and others), the x87
  stack's top as a float, `-` for none.

The hosted side (`stlegacy run -interface`, `host/interface_trace.h`)
watches the interpreter with the JIT off, block by block. It knows each
release's interface table (1.0 0x6ab314, 1.1 0x6a9304, 1.2 0x6a930c),
the missions' pass (0x419380, 0x4194c0, 0x419780, found in the patches
by its code) and the id table (0x76705c in 1.0, 0x76505c in 1.1 and
1.2, by the lookup at 0x485f50 and 0x486620). A call is one that goes
from a mission's DLL to a method of the table, by `call` or, as
`ScriptInit` ends with `+0x4bc`, `jmp`; its slot is read from the
instruction (`call [reg+disp]`), and its answer when it returns to
where it was called from with the stack as it was. The program's own
calls of the same methods aren't the missions' and are left out. The
native side writes the same lines from `MissionHost`.

`stlegacy play -compare` runs the native game a cycle for each of the
trace's passes, each as long as the hosted one was, and compares them
pass by pass and, within a pass, call by call by place: how many calls
are the same, of another slot, of other arguments or of another answer,
and the first that differs; the objects at each pass both have, by state
and by place; the objects spawned, in turn: at the same pass with the
same id, of the same definition (by the spawn's first argument, in any
case) and state, and within the tolerance of the same place, with a
hash of each side's definitions; and the variables' values at the same
pass; and the fight: the hits in turn, at the same pass on the same craft
by the same attacker, the deaths at the same pass, and the crafts'
hulls and shields within the tolerance; and for each craft the program
moved (its `flight` place not the same at every pass), at how many
passes it is within the tolerance of the program's, from which it is
first not, and the furthest apart (`compare flight`); and the camera
(`compare camera`): the cinematics' starts and ends and the shots' (a
shot starts as the director's made or its eye's progress goes back, and
ends as its tracks are all done) in each and at the same pass in both,
the first pass one has that the other doesn't, and over the passes the
director holds the camera in both, and those it doesn't, how many are
within the tolerance of the same place and 0.001 of the same forward
(`kAimTolerance`), and the furthest apart. `-hosted-speech` gives the speech's slots, `+0x4a8` (a speech's
handle) and `+0x4d4` (whether it has ended), the answers the hosted
trace has for them, by the pass and the call's place among that slot's
calls in it, before the native game's own: a trace option, so that the
comparison sees past the first speech while there's no sound (slice 8),
never the game's answer.

A float answer within **0.5 game units** of the program's
(`kTraceTolerance`) is counted apart, as within it, and isn't a
divergence; so is an object's place within it. The native flight is
the program's worked out again, in floats and doubles where the
program's x87 keeps more, so a distance can't be the program's to the
bit; 0.5 is under a hundredth of the smallest distance STL12's
opening waits on (its shuttle within 50 of its marker), so no rule's
condition about a distance turns on it there, and it is under half of
how far the shuttle goes in a cycle (46 a second, 1.4 to 2.5 a pass). An
integer answer, an id and a flag must be the same.

**The two clocks differ**: the hosted program's cycle is the frame's
time by the instruction clock (one frame a cycle, 100 ms for the first,
at most 200: [The game cycle](#the-game-cycle)), 30 to 200 ms in STL12,
and each release's frames take another number of instructions, so the
passes are as many as the run reaches: the game-files test's run
(`data/runs/stl12-trace.txt`) goes through STL12's opening, its
objectives' screen, the scan and the flight to the ambush
([below](#stl12-in-the-trace)): 9,726 passes on 1.0, 9,317 on 1.1 and
9,189 on 1.2. The native game takes each pass's seconds from the
trace, so timers run out at the same pass; with no trace, its cycle is
the fixed 20 ms.

**What it finds in STL12**: at the first pass 389 of the 390 objects
are within 0.5 of the program's place (f_ent_starbase 0.99 off); later
the shuttle is up to 3.4 off by its climb and swing, and team 0's
asteroids drift in the program (slice 6's). The game's variables are
the same at each pass but for the strength of team 8 (set by the
program at the second pass and pass 202) and the speech's.

#### STL12 in the trace

The trace's run (`data/runs/stl12-trace.txt`) turns the options'
tutorial off and plays STL12 from the main menu through its ambush's
fight ([combat.md](combat.md#stl12s-ambush)): 9,726 passes on **1.0**,
9,317 on **1.1** and 9,189 on **1.2**. As the
opening's last cinematic ends, the mission shows its objectives
(`+0x464` and `+0x458(1)`, at pass 2,465, 2,073 and 2,263), and the
passes stop until the screen's Close is clicked (below). Then the
player scans `planet_nothing` (`+0x604` true at pass 3,386, 2,906 and
3,115), the mission names the second objective and waits on a craft of
team 1 within 6,500 of the iceteroid (`+0x108`, from 3,415, 2,935 and
3,143), and the ship's warp there brings the ambush: three `R_tutSwarm`
crafts of team 2 spawned at `AsteroidAmbushSpawnPoint1` to 3 (the rule
at `STL12R.drl+0x10e0`, the action at `STL12S.dsl+0x88e0`) at pass
3,781, 3,279 and 3,483, the same ids, definitions and places on each
release.

The native game is given the tutorial off too (`-tutorial off`), the
hosted run's input, each before the cycle of the pass the program took
it in (`stlegacy play -compare` replays the trace's `input` lines;
those before the first pass are the shell's menus, slice 10's, and
aren't played), and the planets' turning the program drew (`spin`
lines). This replays the run's own mapping of steps to passes rather
than timing the script natively, because the hosted clock is the
instruction count and each release's frames take another: the same
script lands on other passes on each (F tapped after pass 2,500, 2,116
and 2,307).
Without the speech it still first diverges at the first speech,
`+0x4a8` (slice 8's): pass 495 on 1.0, 451 on 1.1 and 474 on 1.2. With
`-hosted-speech` it follows the program past the HUD's calls
([above](#answered-so-far)), through its objectives' screen, the F
order to orbit the planet, the scan, and Q's warp to the iceteroid,
where the three ambushers are spawned natively too at the program's
passes, with its ids, definitions and states, in its places within
0.021, and on to the ambush's cinematic: the comparison first differs
past it, the scripted orders answered and the ambushers attacking
natively ([ai.md](ai.md)), at the cinematic's end (4,124 on 1.0), a
HUD call (`+0x620`, slice 9's). Given the program's hits too
(`-hosted-hits`), it takes the fight's damage and the ambusher's death
at the program's passes ([combat.md](combat.md#stl12s-ambush)); fought
by the native AI and weapons, [ai.md](ai.md#stl12s-ambush).

**The screens that hold the passes.** The cycle skips the missions'
pass and the world's while [0x765c9c] is set (0x474af5, to 0x474b6e),
and a paused game runs no cycle at all. Two screens over the game set
[0x765c9c] from whether they are shown (their +0xac), in a single
player's game only ([0x7a413c]'s +0x1c): the objectives' display (the
static at 0x79aed8, class `ObjectivesDisplay`, 0x5271a0, its +0x10c
0x5253b0) and a message display (0x79ac30, 0x524bc0, its +0x10c
0x524ac0, its OK button's callback 0x524af0). The mission's `+0x458`
(0x40a290 to 0x525450) opens the objectives' mode (`ObjectivesMode`,
ui/controls.xml), which pauses the game (`MODE_PAUSE`, 0x5490b0:
through [0x7a40d4], 0x5ba760) and shows the objectives
(`SYSTEM_SHOW_OBJECTIVES`, 0x4dc0a0); its Close button (or the pad's
B) leaves it, hiding them (0x4dc0e0), and the passes go on (**traced**:
which of the two holds stopped them isn't told apart). With the
tutorial on, the mission's dialogs (`+0x600` of a tutorial event, then
`+0x674`) pause the game too, from pass 2,617 on 1.0 (the cycle not
entered after 2,618, **traced**), and no key or click tried answers
them ([UNCONFIRMED.md](../UNCONFIRMED.md)); with it off the mission
shows none (its rules check `+0x660` and `HIDE_TUTORIAL`). The native
game runs a cycle for each of the program's passes; its objectives'
screen (`+0x458`) holds the pointer until its Close is clicked, but
not the cycles, and neither hold is made: in a comparison there's
nothing to hold, the trace having no passes while the program's are
stopped.

## In Reluva

### The scene

`GameView` draws the world's map as the Maps page does
([scene.md](scene.md)): each object's model in its place, lit by the
map's lights and shadowed, through the effects at the lowest Graphics
Detail (`render/map_gpu.h`, `render/model_gpu.h`, moved there from the
viewer's pages for the engine to draw with). The camera is the Maps
page's, turned about the player's ship and as near as it is big (at
least 50 units), and sees 60,000 units about it; while a shot runs, it
is the shot's eye looking at its object. Each object is drawn where the
world has it, at its model's scale. `stlegacy play -png`
draws one frame on SDL's offscreen driver.

### Not as the game does it

- **The cycle is fixed**, 20 ms, where the single player's is the frame's
  own time (above). A slow frame slows the game rather than lengthening
  a cycle.
- **Only the crafts under orders, or the player's keys, move**, by the
  program's flight and warp ([Flight](#flight)) less the avoidance of
  anything but still planets, a path's end, and the orders a stopped
  warp gives. Asteroids (team 0's `scrap`) drift in the program by up to
  9 units over STL12's first 350 passes, and some craft with no orders
  by up to 1.2, and stay here; the rest of the world's part (0x4749a0,
  0x5a4e00) is the later slices'.
- **The control's curve is worked in doubles**, where the program's is
  made in the world's floats ([Flight](#flight)), so a bend near nothing
  can have the other sign and a craft's speed fall, or not, where the
  program's doesn't: the Enterprise's, in STL12 on 1.0, apart from
  4,151.
- **The torpedoes fire by Reluva's own rules**: the beams and pulses
  fire as the program's, the AI's as it chooses and the player's once a
  press of the left button, the cycle after the interface takes it, and
  a hit is taken as the program takes it
  ([combat.md](combat.md#in-reluva)).
- **The player's keys are Reluva's own**: the program's go through its
  interface's events, which Reluva doesn't have
  ([The player's keys](#the-players-keys)). The pointer, F and Q are
  the program's only as far as [The player's
  commands](#the-players-commands) has them, given by a hosted run's
  trace (`stlegacy play -compare`); the game window gives the game
  neither its pointer nor a menu to see.
- **What isn't answered is 0**: a mission waiting on an answer waits.
- **The planets turn by the native game's own draws**, not the
  program's, which aren't reproduced; a comparison gives them the
  program's ([Flight](#flight)). Which way one turns decides which way
  a craft orbits it.
- **The cineractive director** makes the program's camera
  ([camera.md](camera.md)), but not what a cinematic does to the teams,
  the crafts, the interface and the sound, nor a skip; the fade moves on
  by the cycles and isn't drawn.
- **Six models' centres** differ from the program's by up to a unit
  ([Where an object is](#where-an-object-is)).
- **The camera** between the cinematics is the viewer's Maps camera
  about the first craft of team 1, not the game's chase camera, and the editor's markers
  (lights, spawn points, paths' points) are drawn as the Maps page
  draws them, which the game doesn't.
- **No shell, HUD, sound or saves**: the mission starts as the map is
  read. The HUD's calls STL12 makes are answered as state, its titles
  counted, its objectives' screen up and closed, its trackers found by
  name, and nothing of them drawn.
- **Spawning makes what the map loader makes** and no more: not the
  group a craft's class picks, nor what [0x762e10] and the object's
  +0xe0 do with it ([Spawning](#spawning)); a spawned object isn't
  drawn, as the scene is made of the map's objects as the game starts,
  and a removed one is drawn until the scene's next start.
- **Another team** (`+0x388`) drops a craft's order rather than giving
  it the program's of type 4, and no group.

### Tests

- `stlegacy.unit.game`: a map and a mission made up (machine code
  assembled by hand, `tests/engines/stlegacy/mission_dlls.h`): the
  world's classes, ids, labels and what's skipped; the campaign's first
  mission; the mission played a cycle at a time, its rule true from the
  start, its action run every pass while it stays true, its scripts
  run a step a pass and dropped, a variable set making its rules be
  evaluated again; the same run twice giving the same hash; a timer
  started, ticked, run out and cleared through 2 to 0, stopped, and run
  out at once; what isn't answered counted and given 0 or a zero vector;
  slice 2's slots against a made-up world of two ships, a starbase and
  a rock (each slot's answer, the flags set, a craft dead and removed);
  the id table worked by hand, its lists taken, claimed out of and
  given back to, a count past 0x7fff, and the low list ending; objects
  spawned at a path's point and offset, their ids, labels, team lists
  and trace lines, and none for a path, point or definition not found;
  the second team, another team (`+0x388`), `+0x658`'s bits and the
  throttle (`+0x3cc`, and 0x4847e0's every branch by hand); a removed
  object counted and found by label through its cycle and gone after,
  its id's slot counted once more and given back the newest first;
  and the trace, the native game's read back and compared with itself
  and with a copy changed in an answer, a place and a team; a float
  answer and a place within `kTraceTolerance` counted the same and one
  further not, and a craft the program moved counted with how near ours
  is. Slice 3's: the map's paths of both layouts, and a map's
  cut short read without them; a ship's facing and its position by its
  centre; a point along a path by its length; slice 3b's: the approach
  speeding up, keeping its top, slowing to it and braking to stop, both
  ways; the engines' top speed by level, power, health, warp and the
  mission's; the look ahead and the point ahead; a turn, a climb and a
  curve flown a step at a time, the rate's share growing with speed, and
  braking within `forwardControlDistance`, all against values worked by
  hand from made-up figures; a path flown to its end, its first point
  within the look ahead passed at once; and against a made-up world with a
  model 50 long by its definition, its scale and centre, the planets
  in their team's list by release, its physics definition by the
  loader's other spellings, config.cfg's settings under myconfig.cfg's,
  a planet's sphere and a goal moved out of it, and the slots `+0x2b8`, `+0x2b4`,
  `+0x3e0`, `+0x3a4`, `+0x3a0`, `+0x3bc`, `+0x3b8`, `+0x44c`, `+0x4ac`,
  `+0x4d4`, `+0x4dc`, `+0x4f4`, `+0x524` and `+0x52c`, the shot done
  the cycle its seconds reach its leg, half way along at the leg's
  middle looking back at its object ([camera.md](camera.md) has the
  director's own tests). Slice 3c's: following no point,
  the speed reached by 0x4bea00's pieces; the warp's speed, limit and
  stop distance, being let warp, starting and stopping it, facing the
  point within 0.999, and its stages flown from charging to dropping
  out, against values worked by hand; and in the made-up world the
  model's sphere by its ellipsoid and `shieldPad`, a warp drive among its
  systems, a starbase's `warpSuppressionRadiusMultiplier`, the check
  near a planet and a starbase on its timer (a dead one, and one that
  keeps none from warping, passed over); flown by keys, a point a
  quarter turn off and the throttle's share kept; and the player's keys
  by a made-up `input.map`, a key of no flight channel not taken, the
  throttle's press counted once, a turn held, and Control letting go
  of it. Slice 4d's: the orbit's point while far off and its way round,
  forwards and backwards, kept within the map and from climbing over
  it, and the control holding the speed it keeps to what is asked,
  against values worked by hand; in the made-up world the map's extent
  by axis, the check made again near a planet whatever the height, the
  orbit order flown round a planet the way the trace's turning says and
  ended when the planet is gone, a planet's turning drawn within 0.3 of
  its definition's, and `+0x52c` choosing the player's ship once,
  ordering it to stop. Slice 4e's: the orbit's way by rules made up,
  and `RTS_CFG.h`'s figures read through a header it includes; a path's
  order done near its goal and the craft then levelling and stopping;
  a craft with no order pitched and rolled back to level at its alphas,
  its turn stopped; the check near a planet in three dimensions.
- `stlegacy.unit.commands`: slice 4c's commands against values worked
  by hand: Regions placed and laid out through their elements and a
  template; the camera's turn and direction; the crosshair's pick; the
  target key's timer; the warp key's point and the point beside a craft;
  a made-up context menu's boxes and rules; and a made-up game, a ship
  and a planet, given a trace's inputs: F's tap ordering the planet's
  orbit, Q's warp to the point ahead,
  the camera turned by the pointer and held by the open menu, and
  Scan's use, each at its cycle; a trace's `input` and `spin` lines read.
- `stlegacy.unit.data`'s key map: a file made up, as
  [formats/key-map.md](../formats/key-map.md) says; and config.cfg's
  numbers as LConfig makes them, worked by hand.
- `stlegacy.engine`: the engine started with **Developer: Native Game**
  on the made-up install.
- The game-files test's `native` step: STL12 for 3,000 cycles, its
  summary (objects made, calls by kind, what's left) in the record;
  and 300 cycles with every call logged, and with the trace written,
  only their checksums kept; and 800 cycles with the player's ship
  flown by tests/engines/stlegacy/data/runs/stl12-keys.txt, where it ends
  and the world's hash.
- Its `trace` step: the hosted program's trace of STL12 to its ambush
  (counts and a hash), and the native game given its input and
  compared with it: how many calls compared and matched, the first divergence's pass
  and slot, the objects at the passes traced (each 50th) and how many
  of the craft the program moved are within `kTraceTolerance`, the
  objects spawned (count, pass and id, definitions' hash, places), the
  inputs given and the player's craft's order; and the calls, objects
  and spawns again with `-hosted-speech`. Each `input` line is where the
  program took the input, and the trace has the planets' turning.

## Sources and checks

- `Legacy.exe` 1.0, read with `reluva-tool pe-disasm`: the addresses
  above.
- STL12's DLLs run in the probe (`stlegacy mission STL12 -calls all`,
  `-trial`): the start-up's calls and the slots of the table, compared
  with the native host's counts.
- The hosted program's trace of STL12 on 1.0, 1.1 and 1.2, compared
  with the native game's: the answers marked *traced* above.

## Open questions

- What starts the flight interface at the opening's end (`+0x52c` is
  taken for it), and how the type 2 order flies; the type the default
  command gives an object that isn't a planet.
- Where the native ship's heading comes 6e-5 of a radian apart from
  the program's in STL12 on 1.1 and 1.2, and why the program's speed
  at warp falls; what scale makes `planet_nothing`'s turning 0.04925
  of its definition's 0.015; which collision mode (0x4a811d) STL12
  has.
- How the program picks the player's ship, and its camera's; what the
  interface's events for the flight's keys do to the craft, and its
  direct control.
- What it goes round besides
  planets; where a planet's 1.5 comes from; why the shuttle starts
  slower than Reluva's after its warp; the orders a stopped warp gives;
  which players' craft jump at once (+0x24c).
- Which points the program's box of a model is of, for the six models
  whose centres differ.
- How the director moves the eye along a shot's path, and turns it.
- Whether `+0x344` finds the newer of two objects with a label, as the
  object list's order says (no map has a label twice); what a spawned
  object's label is made of when its definition has none (the name and
  [0x78e6cc]'s count as a map leaves it).
- What the slots STL12 reaches and the native game doesn't answer yet
  do: the plan's slices 5 to 10.
- What sets a craft's +0x340, and what reads +0x1b6 and +0x10's bits;
  what another class's +0x98 does with `+0x388`; where the teams'
  values start and what the AI makes of them.
- Which screen stops the hosted program's passes as STL12's mission
  starts ([0x765c9c]), and what takes it away.
- What the game's clock (`+0x094`) starts at in a mission.
- What makes the asteroids drift, and the craft with no orders.
