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
- **The id** is the map's EntityID: 0x4c7d00 is given it and 0x485e70
  registers it (0x4859c0) and keeps it at the object's +0x2c. Ids are
  negative; a lookup by id (0x485eb0) takes its low 15 bits as the slot
  of the id table (8-byte entries, the id at 0x76705c and the object at
  0x767060), refuses a positive one (0x485ec7), and an object whose
  +0x2b is set is gone. What the table does with an id given twice isn't
  traced: the second object is made without one (none of STL12's 390
  repeats).
- **The label**, team and transform are the map's, the transform as
  [scene.md](scene.md#placing-the-objects) has it. An object with no
  label and no definition label is given one, `%.8s%d` (0x6c2778) with
  a counter ([0x78e6cc], 0x4c7d5c to 0x4c7da9): not made yet, as none of
  STL12's objects that the mission looks for lacks one.
- **Found by label** (`+0x344`, 0x409030 calling 0x48bb10): the program
  walks its object list ([[0x787084]+4]) and gives the first whose label
  (+0x6c) is the one asked, compared exactly, or 0. Here it is the
  first in the map's order: which order that list keeps isn't traced,
  and STL12 has no label twice.

#### Objects' state

What the missions ask of an object is kept where the program keeps it
in the object (`GameObject`), each as the constructors leave it
(0x48617e, 0x48cc43, 0x4ae7c5):

| Field | In the program | What |
|---|---|---|
| `team` | +0x128 | set by 0x4866c0, which also puts a craft last in its team's list ([0x766ca4+team*4]+0x158, through 0x481030); nine teams |
| (made) | +0x18 bit 4 | set by every object's start (0x48be3a, 0x48cdd7) and never cleared: always set here |
| `craft()` | +0x18 bit 8 | set by Craft's constructor (0x4ae6ee): ships, and starbases and planets, whose constructors call it (0x4baecd, 0x4be345); not scrap, nebulae or backgrounds |
| `removed` | +0x2b | set by the removal (vtable +0x10, 0x486450); the id table no longer finds it (0x485ee0) |
| `dead` | +0x14f | set by a craft's removal (0x4a6420, 0x4a642c) and its destruction; the counts skip it |
| `uncounted` | +0x340 | a craft's; the counts skip it (0x40dacb); what sets it isn't traced |
| `scripted` | +0x33c | a craft's, under the mission's orders (`+0x21c`) |
| `noShadow` | +0x2a | casts no shadow (read at 0x5801c5); `+0x0b8` |
| `shown` | +0x28 | 1 at the start (0x486187), read by the shadow test (0x5801f2); `+0x490` |
| `flag1b6` | +0x1b6 | a craft's; `+0x3f4`; what reads it isn't traced |
| `position()` | +0xe8 | the transform's last row |

Most queries take an object that is there, made and not dead (the
id table's lookup, then +0x18 bit 4 and +0x14f: "live" here); a craft's
also +0x18 bit 8 (0x4107a0). A count (0x40d990: team, a point and a
radius, a definition, a flag of +8, and a second team field +0x130)
walks the object list ([[0x787084]+4]: all 390 of STL12's), skips the
dead and the crafts left out of counts, matches the team, the
definition's name in lower case with ".odf" added when it has no '.'
(0x6286c0), and a distance squared, summed z, y, x at double precision,
against the radius squared as a float. A removed object that isn't a
craft stays in it, and is counted: when it leaves the list isn't traced.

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
Only the missions' pass runs yet; the world's part is the next slices'.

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
| `+0x370` | 0x4090e0 | an object removed, through its class's +0x10 | traced: 5 of 5 |
| `+0x3f4` | 0x409c80 | (id, flag): a live craft's +0x1b6 | read |
| `+0x490` | 0x409d70 | (id, flag): an object's +0x28, dead or not | traced |
| `+0x604` | 0x40d130 | (id, n): the nth of a live object's 20-byte records at +0x1e8, its flag: each starts clear (0x48cca0), and 0x48a270 sets them, which nothing calls yet; so 0 | traced: 1,014 of 1,014 |
| `+0x660` | 0x40b440 | the options' Tutorial: [0x7a3c00]+0x4c, set at 0x60aac2; there are no options yet, and a fresh install's is on (`Game::tutorial`) | traced: 1 in the hosted run |

As well:

- `+0x344`, an object by its label: its id, from the world (above).
- `+0x4bc` (0x409ea0) ends the mission's start: it clears [0x7644d0]'s
  byte, [0x7644c8] and [0x7644cc] and answers 0. Nothing of that is made
  yet, so it only answers 0.
- `+0x530` and `+0x538` take the save and load callbacks; `+0x540` to
  `+0x56c`, which they read and write, answer 1: saves aren't made yet.
- The getters, `+0x020` to `+0x090`, give the game's own objects: the
  world and its variables. The teams' moons and strengths are set to 0
  by 0x4031c0 (0x40349d to 0x403576) before the first pass; the tried
  warps and the band selected are 0 by then in the hosted trace. The
  native game sets all 25 to 0 as the mission starts.
- `isCineractiveDone` and `isCineractiveCancel` are set after each pass
  by the cineractive director (0x620720, from 0x474b69): done when its
  tracks are (their +0x59), cancelled when a skip was asked and its
  clock has run (+0x80). There is no director yet, so both are 0 after
  each pass, as the hosted program's are from the second pass until its
  first shot ends.

### STL12

The campaign's list, `campaign/Legacy/Legacy.xml`, names STL12 first
(its first element's `file`). Started natively, its DLLs make what the
probe made of them: 711 calls before the first cycle (175 in
`ScriptExtendInterface`, 447 in the rules' start-up, 89 in
`ScriptInit`), 144 variables (42 hot_int, 102 timer_int), 134 rules and
179 subscriptions. `ScriptInit` looks up 46 labels (`+0x344`; all found,
each the map's EntityID), sets 42 variables and ends with `+0x4bc`.

In a minute of the game (3,000 cycles) it makes 201,852 calls, 45,098
of them to 63 of the interface's slots, and 2,112 to the 17 not
answered yet, 2,074 of them the camera's `+0x4d4`: with no cinematic
played, one rule stays true and runs its action every pass, which makes
a script (2,078 in all). Each release gives the same.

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
| `+0x174` | 0x4092e0 | 3 |  | a craft's ratio of its +0x1c4: hull or shields, from its definition | 5 |
| `+0x178` | 0x4093e0 | 4 |  | a craft's, through 0x487cf0 | 5 |
| `+0x1b0` | 0x40cb80 | 3 |  | a craft's, with a fraction | 5 |
| `+0x1bc` | 0x4095a0 | 6 |  | a craft's flag | 6 |
| `+0x1d8` | 0x40ccb0 | 6 | yes | a team's nth craft: answered | 2 |
| `+0x218` | 0x407bc0 | 1 | yes | the interface's, through 0x402800 | 9 |
| `+0x21c` | 0x407bf0 | 27 | yes | a craft under the mission's orders: answered | 2 |
| `+0x26c` | 0x40b630 | 3 |  | a scripted craft's order | 6 |
| `+0x288` | 0x408180 | 7 |  | a craft's order | 6 |
| `+0x2a4` | 0x408560 | 3 |  | a scripted craft's order | 6 |
| `+0x2a8` | 0x408590 | 4 |  | a scripted craft's order | 6 |
| `+0x2ac` | 0x4085c0 | 4 |  | a scripted craft's order | 6 |
| `+0x2b4` | 0x408670 | 2 |  | an object's | 3 |
| `+0x2b8` | 0x408610 | 4 | yes | an object ordered along a path | 3 |
| `+0x2bc` | 0x4086e0 | 4 |  | an object's order | 3 |
| `+0x304` | 0x408fd0 | 1 |  | a craft's flag | 6 |
| `+0x328` | 0x408c30 | 2 |  | a title on the screen | 9 |
| `+0x330` | 0x408e90 | 4 | yes | an object's flag | 9 |
| `+0x334` | 0x408c90 | 1 |  | text, formatted | 9 |
| `+0x338` | 0x408d50 | 6 | yes | a message, coloured | 9 |
| `+0x344` | 0x409030 | 70 | yes | an object by its label (0x48bb10): answered | 1 |
| `+0x350` | 0x40b790 | 4 |  | an object's position: answered | 2 |
| `+0x358` | 0x40c020 | 9 |  | an object spawned at a point | 4 |
| `+0x388` | 0x40c8a0 | 1 |  | an object's, its class's +0x98 | 4 |
| `+0x38c` | 0x40c870 | 1 |  | an object's second team (+0x130) | 4 |
| `+0x3a4` | 0x409050 | 11 | yes | an object placed | 3 |
| `+0x3b8` | 0x40c620 | 12 |  | a craft's | 5 |
| `+0x3bc` | 0x40c540 | 2 |  | an object placed at a point | 3 |
| `+0x3c0` | 0x408b00 | 2 | yes | a flag | 9 |
| `+0x3c4` | 0x408af0 | 2 | yes | a flag | 9 |
| `+0x3cc` | 0x40cd00 | 1 |  | a team's | 4 |
| `+0x3d4` | 0x409150 | 2 |  | an object's value | 5 |
| `+0x3dc` | 0x409ab0 | 5 |  | a global flag swapped, the old one given | 9 |
| `+0x3e0` | 0x409110 | 17 | yes | an object's value | 5 |
| `+0x3f4` | 0x409c80 | 6 |  | a craft's +0x1b6: answered | 2 |
| `+0x43c` | 0x40a3c0 | 1 | yes | a time | 9 |
| `+0x440` | 0x40a3e0 | 2 |  | a time | 9 |
| `+0x44c` | 0x4099c0 | 8 | yes | two teams' relation | 4 |
| `+0x458` | 0x40a290 | 1 | yes | a flag | 9 |
| `+0x464` | 0x40a2c0 | 1 | yes | the objectives' file | 9 |
| `+0x46c` | 0x40a2e0 | 3 |  | an objective's state | 9 |
| `+0x470` | 0x40a300 | 3 |  | an objective's state | 9 |
| `+0x488` | 0x409d20 | 7 | yes | a cinematic started by a script | 7 |
| `+0x48c` | 0x409d60 | 1 | yes | cinematic | 7 |
| `+0x490` | 0x409d70 | 2 | yes | an object's +0x28: answered | 2 |
| `+0x4a8` | 0x409dd0 | 18 |  | a voice played by a script | 8 |
| `+0x4ac` | 0x409e60 | 6 | yes | music | 8 |
| `+0x4bc` | 0x409ea0 | 1 | yes | the start's end (0x409ea0): answered | 1 |
| `+0x4c4` | 0x409ee0 | 1 |  | music | 8 |
| `+0x4d4` | 0x409f20 | 1 |  | camera | 7 |
| `+0x4d8` | 0x409f40 | 6 | yes | camera | 7 |
| `+0x4dc` | 0x40e820 | 5 | yes | a script's camera | 7 |
| `+0x4e4` | 0x409f70 | 5 |  | the camera placed | 7 |
| `+0x4f4` | 0x40a1c0 | 3 | yes | the camera along a path | 3 |
| `+0x504` | 0x40a0f0 | 5 |  | a script's camera | 7 |
| `+0x524` | 0x40a270 | 2 | yes | the camera's: a pointer in the hosted program | 3 |
| `+0x52c` | 0x40e8b0 | 6 | yes | no arguments | 10 |
| `+0x5b0` | 0x40a960 | 1 |  | an object's shown name | 9 |
| `+0x5e8` | 0x40d0f0 | 2 |  | a craft's | 5 |
| `+0x5f4` | 0x40aea0 | 4 | yes | a tracker | 9 |
| `+0x5f8` | 0x40aec0 | 3 |  | a tracker | 9 |
| `+0x5fc` | 0x40aee0 | 11 | yes | a tracker | 9 |
| `+0x600` | 0x40af20 | 94 |  | an interface element by name | 9 |
| `+0x604` | 0x40d130 | 1 | yes | an object's record's flag: answered | 2 |
| `+0x60c` | 0x40d1b0 | 2 |  | the interface | 9 |
| `+0x620` | 0x40b0e0 | 6 | yes | a flag | 10 |
| `+0x644` | 0x40b1f0 | 1 |  | an achievement | 10 |
| `+0x658` | 0x40d320 | 3 |  | an object's | 4 |
| `+0x660` | 0x40b440 | 1 | yes | the options' Tutorial: answered | 2 |
| `+0x670` | 0x40e930 | 1 |  | no arguments | 10 |
| `+0x674` | 0x40e960 | 11 |  | no arguments | 10 |
| `+0x678` | 0x40d370 | 3 |  | a path by name | 3 |
| `+0x680` | 0x40eee0 | 4 |  | a path's | 3 |

### The interface's trace

The hosted program and the native game each write what the missions
ask of the interface in one format, a line each, so that the two can be
compared call by call (`missions/interface_trace.h`):

- `object 0x80018038 team 1 craft 1 dead 0 removed 0 at x y z`: each
  object as the first pass finds it, by id;
- `variable +0x028 0x0`: each of the game's variables by its getter's
  slot, all before the first pass, then each that has changed since,
  before each pass;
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
and the first that differs; the objects at the first pass, by state and
by place; and the variables' values at the same pass.

**The two clocks differ**: the hosted program's cycle is the frame's
time by the instruction clock (one frame a cycle, 100 ms for the first,
at most 200: [The game cycle](#the-game-cycle)), 30 to 200 ms in STL12,
and each release's frames take another number of instructions, so the
passes are as many as the run reaches: 1,014 on 1.0 (70.1 game
seconds), 834 on 1.1 and 893 on 1.2 in the game-files test's run. The
native game takes each pass's seconds from the trace, so timers run
out at the same pass; with no trace, its cycle is the fixed 20 ms.

**What it finds in STL12** (1.0): the 390 objects are the same in all
but their place (29 at the same; the others have moved by up to a few
units by the first pass, by what isn't traced); the game's variables are the same
at each pass, but for the strength of team 8 (set by the program at
the second pass and pass 202) and what follows the cinematic. Through
pass 353 (15 game seconds) every call is of the same slot and the same
arguments; the answers differ only in `+0x138`, the distance from the
cinematic's shuttle (flown along its path by `+0x2b8`) to its marker,
which shrinks in the program and not natively, and in `+0x4ac`, music,
which the program answers 1. At pass 354 the shuttle is within 50 and
the mission goes on to its next shot; natively it waits. In all,
13,513 of the 14,625 calls compared match; 1.1 and 1.2 give 11,301 of
12,240 and 12,021 of 13,021. The first divergence on each release is
pass 1's third call, `+0x138`: movement, the next slice's.

## In Reluva

### The scene

`GameView` draws the world's map as the Maps page does
([scene.md](scene.md)): each object's model in its place, lit by the
map's lights and shadowed, through the effects at the lowest Graphics
Detail (`render/map_gpu.h`, `render/model_gpu.h`, moved there from the
viewer's pages for the engine to draw with). The camera is the Maps
page's, turned about the player's ship and as near as it is big (at
least 50 units), and sees 60,000 units about it. `stlegacy play -png`
draws one frame on SDL's offscreen driver.

### Not as the game does it

- **The cycle is fixed**, 20 ms, where the single player's is the frame's
  own time (above). A slow frame slows the game rather than lengthening
  a cycle.
- **Nothing moves**: only the missions' pass runs; the world's part of
  the cycle (0x4749a0) is the next slices'.
- **What isn't answered is 0**: a mission waiting on an answer waits.
- **The cineractive director** isn't made: its two variables are 0 after
  every pass, so a mission waiting for a shot to end waits.
- **The objects' places** are the map's; the program's have moved by
  its first pass ([the trace](#the-interfaces-trace)).
- **The camera** is the viewer's Maps camera about the first craft of
  team 1, not the game's chase camera, and the editor's markers
  (lights, spawn points, paths' points) are drawn as the Maps page
  draws them, which the game doesn't.
- **No shell, HUD, sound or saves**: the mission starts as the map is
  read.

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
  and the trace, the native game's read back and compared with itself
  and with a copy changed in an answer, a place and a team.
- `stlegacy.engine`: the engine started with **Developer: Native Game**
  on the made-up install.
- The game-files test's `native` step: STL12 for 3,000 cycles, its
  summary (objects made, calls by kind, what's left) in the record;
  and 300 cycles with every call logged, and with the trace written,
  only their checksums kept.
- Its `trace` step: the hosted program's trace of STL12 (counts and a
  hash), and the native game compared with it: how many calls compared
  and matched, and the first divergence's pass and slot.

## Sources and checks

- `Legacy.exe` 1.0, read with `reluva-tool pe-disasm`: the addresses
  above.
- STL12's DLLs run in the probe (`stlegacy mission STL12 -calls all`,
  `-trial`): the start-up's calls and the slots of the table, compared
  with the native host's counts.
- The hosted program's trace of STL12 on 1.0, 1.1 and 1.2, compared
  with the native game's: the answers marked *traced* above.

## Open questions

- How the program picks the player's ship, and its camera's.
- Which order the object list `+0x344` walks keeps (0x48bb10), for a
  label given twice; and what the id table does with an id given twice.
- What the slots STL12 reaches and the native game doesn't answer yet
  do: the plan's slices 3 to 10.
- When a removed object that isn't a craft leaves the object list the
  counts walk; what sets a craft's +0x340, and what reads +0x1b6.
- What the game's clock (`+0x094`) starts at in a mission.
- What moved the program's objects before its first pass.
