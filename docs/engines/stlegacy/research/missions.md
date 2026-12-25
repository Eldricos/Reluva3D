# Star Trek: Legacy: missions

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, from the code of `Legacy.exe` 1.0 and its 38 mission DLLs,
by their headers, imports, exports, RTTI and a linear disassembly that
starts again after any byte it can't decode (one that stops there counts
too few: `STL12S.dsl` has a switch table at 0x1000d83e, and its mission
code goes on to 0x10010339). Facts about files as files (sizes, dates,
exports, map records, XML) are from readers written for this look, run
over every file of the kind: confirmed in the sense of
[README.md](README.md), as each section says. The probes ran all 19 pairs
in Reluva's x86 interpreter since, against the game's side made up
([running.md](../systems/running.md#the-missions-interface)); where a
run and the code's counts differ, both are given.

## The mission DLLs

Each mission is two Win32 DLLs in `missions/`: `<name>S.dsl`, the script,
and `<name>R.drl`, its rules. Both hold code, with no resources or RTTI;
all 38 are Visual C++ 7.1 (linker 7.10, Rich build 3077), C runtime
static, image base 0x10000000. An S DLL imports only KERNEL32 (57 or 61
functions); an R DLL imports 57 from KERNEL32 and 17 to 290 names from its
S DLL, and exports nothing. File facts are confirmed; counts of calls are
from the code.

| Pair | Bytes, S + R | Linked (UTC) | S exports | Code, S + R | Rules | Scripts | Steps | Actions | Calls, S + R | Entry points | New |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `STL12` | 155,648 + 90,112 | 2006-11-28 20:59 | 413 | 62,240 + 23,018 | 134 | 135 | 159 | 136 | 1,835 + 53 | 155 | 155 |
| `STL13` | 98,304 + 65,536 | 2006-11-02 20:01 | 206 | 28,640 + 9,677 | 44 | 62 | 83 | 56 | 780 + 19 | 138 | 18 |
| `STL14` | 94,208 + 61,440 | 2006-11-06 19:39 | 153 | 28,144 + 6,263 | 26 | 28 | 47 | 29 | 920 + 23 | 132 | 11 |
| `STL15` | 110,592 + 65,536 | 2006-11-07 15:03 | 221 | 35,440 + 10,550 | 48 | 59 | 89 | 51 | 1,154 + 28 | 141 | 5 |
| `STL16` | 114,688 + 65,536 | 2006-11-06 21:09 | 229 | 35,744 + 9,155 | 45 | 51 | 101 | 49 | 1,126 + 40 | 147 | 8 |
| `STL21TheSqueeze` | 102,400 + 65,536 | 2006-11-06 19:46 | 198 | 28,224 + 7,206 | 34 | 42 | 65 | 40 | 930 + 23 | 138 | 3 |
| `STL22` | 102,400 + 69,632 | 2006-11-08 21:50 | 220 | 29,280 + 11,055 | 49 | 57 | 75 | 53 | 949 + 37 | 146 | 4 |
| `STL23` | 102,400 + 61,440 | 2006-11-02 20:25 | 220 | 33,200 + 6,205 | 27 | 32 | 45 | 32 | 1,148 + 14 | 148 | 3 |
| `STL24` | 106,496 + 65,536 | 2006-11-13 22:26 | 199 | 33,536 + 10,116 | 38 | 38 | 38 | 38 | 1,007 + 17 | 149 | 6 |
| `STL25Fulg` | 114,688 + 65,536 | 2006-11-08 16:53 | 222 | 41,360 + 9,739 | 45 | 47 | 89 | 47 | 1,345 + 20 | 149 | 4 |
| `STL31` | 106,496 + 69,632 | 2006-11-06 21:56 | 216 | 37,520 + 9,977 | 59 | 53 | 89 | 64 | 1,079 + 18 | 146 | 3 |
| `STL32` | 106,496 + 65,536 | 2006-11-13 22:26 | 194 | 31,360 + 8,804 | 47 | 45 | 50 | 45 | 916 + 10 | 146 | 1 |
| `STL33` | 102,400 + 65,536 | 2006-11-13 21:33 | 209 | 27,616 + 9,605 | 49 | 54 | 91 | 52 | 807 + 20 | 129 | 4 |
| `STL34` | 122,880 + 65,536 | 2006-11-06 21:30 | 249 | 44,400 + 8,932 | 42 | 54 | 104 | 47 | 1,529 + 35 | 134 | 1 |
| `STL35` | 143,360 + 69,632 | 2006-11-04 21:29 | 285 | 56,352 + 11,540 | 49 | 45 | 51 | 46 | 1,440 + 18 | 177 | 4 |
| `CoopWave` | 86,016 + 53,248 | 2006-11-06 22:31 | 124 | 20,592 + 2,947 | 16 | 24 | 25 | 16 | 545 + 1 | 91 | 7 |
| `escort` | 69,632 + 49,152 | 2006-09-20 21:35 | 61 | 6,208 + 1,314 | 7 | 8 | 8 | 8 | 200 + 0 | 85 | 5 |
| `Raider`, `Vanguard` (each) | 69,632 + 49,152 | 2006-08-29 17:36, 17:37 | 61 | 6,176 + 1,314 | 7 | 8 | 8 | 8 | 199 + 0 | 84 | 0 |
| **All** | | | | **592,208 + 158,731** | **773** | **850** | **1,225** | **825** | **18,108 + 376** | **242** | |

- Linked is the S DLL's link time; its R DLL's is the same minute. Code
  runs to the last instruction naming the DLL's variables or its imports
  from S; after it is only the C runtime (25,987 to 31,987 bytes). All of
  it is about 751 KB of 1,822,258 in `.text`; the campaign's 553,056 +
  151,842.
- Rules are `IIIE` +0x04 calls in R; scripts and steps `character` +0x04
  and `script` +0x00 calls in S; actions the S exports `void f(void)`; calls
  those through `g_pSI`. Run, with each condition, action and step called
  once (`reluva-tool stlegacy mission all -trial`), the rules (773) and
  the actions (825) agree with the table, and the variables made (503
  `hot_int`, 480 `timer_int`) with the sites that save them
  ([Inside the DLLs](#inside-the-dlls)) *(confirmed)*; scripts and
  steps were made from 857 and 1,223 places (858 and 1,235 calls), against
  the 850 and 1,225 counted: a run follows one branch of each `if`, and
  reaches code the count missed *(inferred)*. By mission, run against counted:
  `CoopWave` 21 and 22 (24, 25), `STL12` 136 and 160 (135, 159), `STL13` 60
  and 81 (62, 83), `STL14` 29 and 48 (28, 47), `STL16` 52 and 102 (51,
  101), `STL25Fulg` 47 and 89 (47, 89; it makes `WORLD_BringDownShield`, a
  script of 12 steps, twice: by an action and by a step), `STL31` 64
  and 100 (53, 89), `STL34` 51 and 92 (54, 104), `STL35` 46 and 52 (45, 51);
  the others the same. Entry points are (class, slot) pairs; new ones,
  those no row above calls. `STL12`, the gate's mission, needs 155 of the
  242, the campaign 230.
- S exports over all 19: 1,252 `int`, 864 `hot_int*`, 825 actions, 480
  `timer_int*`, 152 `hot_float*`, 30 `Vector3`, 29 `float`, 9 `int*`, 5
  `bool`, and in each `g_pSI` (`ScriptInterface*`), `p_WORLD`
  (`character*`), `p_ALWAYS_EVALUATE`, `ScriptInit` and
  `ScriptExtendInterface`. `Raider`, `Vanguard` and `escort` are one
  template: `RaiderS.dsl` differs from `VanguardS.dsl` in 1,906 bytes, from
  `escortS.dsl` in 41,472.

## How Legacy.exe loads them

In the inference engine's `scripts.cpp` and `rules.cpp`, by the source
paths the program names. `[0x762998]` holds the game's `ScriptInterfaceImp`.

| Step | Legacy.exe | What |
|---|---|---|
| Unload | 0x4102c5 → 0x41af00, 0x4102d9 → 0x41ab50 | `FreeLibrary` of the last script (0x41af39) and rules (0x41ab89) |
| Script | 0x410312 → 0x41af70 | name at mission +8, found through the game's file system (0x650d70); `LoadLibraryA` 0x41b023, a failure logged (0x6ad28c); `GetProcAddress(h, "ScriptExtendInterface")` 0x41b0b0, called with (`[0x762998]`, 0x54); handle in a map at 0x763250, id at mission +0xe0 |
| Version | 0x41b0cf | a result other than 0x54 (84): a message box (0x6ad210) asks for the script and rules to be rebuilt; the DLL is neither registered nor freed. A DLL without the export is taken as it is |
| Rules | 0x41032f → 0x41ac80 | name at mission +0x48, found the same way; only `LoadLibraryA` (0x41ad24), as the rules register in `DllMain`; a failure logged (0x6ad18c); map 0x763240, id at mission +0xe4 |
| Start | 0x40fa8f → 0x41ae80 | `GetProcAddress(h, "ScriptInit")` 0x41aeb7, called with no arguments |
| Path | 0x479720 to 0x479764 | `_putenv` of `PATH=<PATH>;<cwd>\AI;<cwd>\Missions;` (0x6b5c14) |

The S DLL loads first, so the R DLL's imports bind to it; the `PATH` entry
would find it otherwise *(inferred)*. `game_cfg.h` sets `MISSIONS_DIRECTORY`
to `.\missions` and `AI_DIRECTORY` to `.\AI`.

The patched programs offer the missions the same: in 1.1's and 1.2's
`Legacy.exe`, `ScriptInterfaceImp`'s vtable (0x6a9304, 0x6a930c) has 420
slots, and the loader passes and checks 0x54 (0x41b27c, 0x41b48c). Whether
each slot does the same in all three isn't traced.

## Inside the DLLs

In `STL13S.dsl` and `STL13R.drl`; the other 18 pairs make the same calls,
19 of each *(inferred)*.

- `ScriptExtendInterface(ScriptInterface *, int version)` (0x10003da0)
  stores `g_pSI` and, if the version is 0x54, calls 0x10002df0: it
  registers a save callback (0x10001000) with slot +0x530 and a load
  callback (0x10001dd0) with +0x538, makes each variable by name (`hot_int`
  +0x000, `timer_int` +0x010), and takes 29 game-owned pointers from the
  getters +0x020 to +0x090 (`p_WORLD`, `p_ALWAYS_EVALUATE`, cinematic flags,
  `p_band_selected`, and 8 each of `p_moons_team_N`, `p_strength_team_N`,
  `p_tried_warp_team_N`).
- Saving writes each variable, with no name: `hot_int` +0x564 (503 sites),
  `timer_int` +0x560 (480), `int` +0x56c (1,358, 4 bytes each), `float`
  +0x558 (29), `Vector3` +0x55c (30), `bool` +0x568 (5). Loading reads them
  by name (+0x54c, +0x548, +0x554, +0x540, +0x544, +0x550). A mission's
  state goes into the game's saved games *(inferred)*.
- Shutdown (0x100038a0) removes the callbacks (+0x534, +0x53c) and the
  variables (+0x004, +0x014). `ScriptInit` (0x10003dc0) jumps to the start.
- An action sets variables, starts timers and calls the interface, or
  builds a named script: `p_WORLD->vt[1]("<name>")` returns a `script`, and
  `script->vt[0](step)` appends steps `int step(script *)`. Calls that wait
  (voice, camera paths) take the script as an argument.
- The R DLL's `DllMain` (0x100035f0) registers each rule on attach
  (0x10001ca0) as `p_WORLD->vt[0]()->vt[1](condition, action, "<name>Rule")`
  and subscribes it to each variable it reads, `var->vt[1](rule)`;
  detach (0x10002a50) undoes both. A condition returns 0 or 1 from `get`
  (+0x20) and interface queries; an action is a thunk `jmp [IAT]` to an S
  action (754 of the 825 have one). 1,422 subscriptions in all.

## The game's classes

The DLLs reach the game only through virtual calls on objects it owns;
`Legacy.exe` exports nothing. Vtables are found from RTTI.

| Class | Type descriptor | Vtable | Slots | Called: offset (sites) | Role *(inferred)* |
|---|---|---|---|---|---|
| `ScriptInterfaceImp` | 0x72fff4 | 0x6ab314 | 420 | 224 slots (18,484; 18,482 by a second count), and +0x240 seen running | the scripting interface |
| `hot_int` | 0x7310e0 | 0x6ad120 | 9 | +0x04 (683), +0x08 (683), +0x1c (1,374), +0x20 (1,087) | subscribe, unsubscribe, set (0x419c80), get (0x419c50) |
| `dirty_int` | 0x7310f8 | 0x6ad0c0 | 9 | +0x04 (312), +0x08 (312), +0x20 (310) | `ALWAYS_EVALUATE`: its rules run every pass |
| `hot_float` | 0x731110 | 0x6ad0f8 | 9 | none | 152 pointers kept, never called |
| `timer_int` | 0x731358 | 0x6ad304 | 13 | +0x04 (427), +0x08 (427), +0x20 (150), +0x24 (746), +0x28 (112), +0x30 (2) | subscribe, unsubscribe, expired, start (float seconds; 0x41b460), stop, a float of its own (+0x24) left on the x87 stack (0x41b2d0, from the code) |
| `character` (`p_WORLD`) | 0x7310b0 | 0x6ad0b4 | 2 | +0x00 (1,546, R), +0x04 (850, S) | the rule engine; a new named script (0x419820) |
| `IIIE` | 0x731128 | 0x6ad168 | 4 | +0x04 (773), +0x0c (773) | add a rule, remove it |
| `script` | 0x731340 | 0x6ad2f8 | 1 | +0x00 (1,225) | append a step |

- 18 entry points on the small classes; sites include tail jumps. `IIIE`
  and `script` come from returned pointers; no DLL names `hot_type` (the
  base, 0x6ad148) or `ScriptInputCallbacks`.
- `hot_int::set` stores a changed value and, unless flagged already, joins
  a list at 0x763200, so its rules run later *(inferred)*. `character` +4
  drops its first script (list +0x94) when the world's state (+8) is 0 or
  2, then makes a 0x98-byte `script` (0x41b1d0); which scripts may run at
  once is open. The runner (0x41ae20) runs the next step unless done (-1)
  or suspended (0, count at +0x80): a call that waits suspends its script
  until the game resumes it *(inferred)*.
- The interface: 411 distinct targets; slot 0 (0x4077a0) makes a 0x24-byte
  `hot_int`, 4 (0x407860) a `timer_int`, 2 (0x407800) a `dirty_int`
  (vtable 0x6ad0c0, by 0x419ac0) and 6 (0x4078c0) a `hot_float` (0x6ad0f8,
  by 0x419b40); 1, 3, 5 and 7 are one method (0x407920), which deletes the
  object through its own vtable's slot 0 *(from the code)*. 2, 3, 6 and 7
  are never called; 8 to 36 are each `mov eax, imm32; ret`. 224 slots are
  called, 4 only by R (72, 74, 160, 409), the highest 419; 49 by all 19 S
  DLLs, 29 by one. A 225th, +0x240, is called by `STL16S.dsl` (0x10007dac,
  `call [edx+0x240]`), seen running; the count missed it. 214 of
  the 224 methods are 6 to 230 bytes. Calls are thiscall, but the variadic
  +0x334 and +0x338 take `this` on the stack.
- The DLLs read back three pointers: +0x350 (0x40b790, an object's +0xe8
  or a zero vector; 50 sites), +0x34c (a 12-byte path point) and +0x3b0 (a
  `Vector3` by hidden buffer). 25 of the 420 methods leave an x87 float;
  the missions call 11 of them: +0x094, +0x134, +0x138, +0x168, +0x16c,
  +0x170, +0x174, +0x178, +0x180, +0x3c8 and +0x5e8 (+0x17c, between them,
  has no call). 10 were reached running; +0x3c8 wasn't.

### The most used slots

Arguments are the bytes the method pops, over 4. Roles come from the
literals pushed before each call, still to be checked in the methods
*(inferred)*.

| Offset | Args | Sites | S DLLs | Literals | Likely role |
|---|---|---|---|---|---|
| +0x000, +0x010 | 1 | 503, 480 | 19 | variable names (`MISSION_SUCCESS`) | make a `hot_int`, a `timer_int` (from the code) |
| +0x0f0, +0x144 | 2, 1 | 257, 254 | 19, 13 | a few ODF names (`f_daedalus`) | find objects of a class or team; whether one is alive |
| +0x1d8, +0x21c, +0x44c | 2, 2, 3 | 542, 876, 560 | 19 | start locations, paths; none; none | an object by team and index, or a place; an object's state; not known |
| +0x2b8, +0x3a4 | 3, 2 | 342, 248 | 19, 18 | path and point names | order an object along a path; place it at a point |
| +0x338, +0x334 | variadic | 226, 65 | 15, 8 | `STLnn_TEXT_MESSAGE_nn`; English text | a text message (`_vsnprintf`); a debug print |
| +0x344, +0x358 | 1, 7 | 584, 234 | 19, 16 | object labels (`planet1`); spawn points, ODF names | an object by its label; spawn objects |
| +0x464, +0x204 | 1, 2 | 16, 6 | 16, 3 | `STLnn_Objectives.xml`; `.aip` names | load the objectives; a team's AI plan |
| +0x4a8, +0x4ac | 3, 1 | 565, 68 | 15 | `.wav`, `.ogg` names | a voice line (its handle in `VO_PLAYING`), music |
| +0x4f4, +0x4f0 | 4, 5 | 226, 28 | 15, 12 | camera and focus paths | the camera along a path |
| +0x5f4, +0x5f8, +0x600 | 2, 2, 1 | 127, 89, 109 | 16, 15, 7 | `ObjectiveTrackerN`; interface element names | objective markers; hide or show part of the interface |
| +0x61c, +0x644, +0x678 | 5, 2, 1 | 35, 22, 14 | 7, 14, 7 | `ps*.odf`; `AchievementN`; path names | an effect; an achievement; make a path |

## What Reluva's emulator has for them

- KERNEL32: all 61 names imported are stand-ins in `src/emulation/x86/`,
  by a search for each quoted name (a made-up one isn't found). Run, the C
  runtime's start-up in all 38 DLLs goes through, given host threads for its
  TLS calls and Windows XP's calls for `GetSystemTimeAsFileTime`
  *(confirmed)*. `GetProcAddress` gives 0 for names it lacks, such as the
  `FlsAlloc` the runtime may ask for.
- `Crt7::thiscall` (`src/emulation/x86/crt7.h`) takes `this` from ECX. The
  mission probe's `FakeGame` builds the game's tables of thiscall natives,
  467 of them, popping what each of `Legacy.exe`'s methods pops.
  `Win32Process::bind` (`src/emulation/x86/win32.cpp`) binds imports to
  modules already loaded, so an R DLL binds once its S DLL is in
  *(confirmed)*: the R DLL is moved, to 0x420000, as its S DLL holds
  0x10000000.
- `LoadLibraryA` looks in the program's folder or where the name says,
  never on `PATH`.
  `FreeLibrary` returns 1 and unloads nothing, so a mission loaded again is
  the old module, its `.data` as the last run left it, `DllMain` not run.
  The game frees the old pair first, so a mission played twice needs both
  done properly *(inferred)*.
- The game calls plain functions in the DLLs, as `Cpu::call` does; a
  condition is tens of instructions (`STL13R.drl` 0x10001080 to
  0x100010d4: 31). x87 only (15 to 208 FPU instructions a DLL), no SSE,
  CPUID or RDTSC: the odd decodes (`movups` at `STL12S.dsl` 0x1000d7eb,
  `STL32S.dsl` 0x1000781a, `STL35S.dsl` 0x1000defd; 3DNow! `pi2fw` at
  `STL24S.dsl` 0x1000847b) are switch tables.
- `reluva-tool x86-run <dll> -call Export table` calls one export for a
  first trial ([README.md](../../../common/x86/README.md)); Elite Force's
  game DLLs run hosted alike
  ([single-player.md](../../idtech3/games/stvef/systems/single-player.md)).
  `reluva-tool stlegacy mission` does it for a pair as the game loads it
  ([running.md](../systems/running.md#the-missions-interface)).

Writing the missions again instead needs the same 242 entry points (243
with +0x240), then 825 actions, 1,225 steps, 773 conditions and 18,484
calls from 751 KB of code by hand, saving designed again, and players'
missions left out; and it puts the game's logic in the repository,
against [CONTRIBUTING.md](../../../../CONTRIBUTING.md).

## Maps

Read by a reader run over all 66 `.sol` files in `sol/`: confirmed,
unless marked.

- Text lines ended by CR LF: `version [1] =`, the version,
  `BinaryMode [1] =`, `true` (all 66). Then records of `u32 type, u32 size,
  size bytes`, exactly to the end of each file.
- Record types (records over all maps): 0 raw (4,400); 1 a bool (26,731);
  2 bytes or a string (31,391); 3 2 bytes (7,171); 4 an int (51,714); 5 a
  float (647,261); 8 a saved pointer used as an identity (6,981)
  *(inferred)*; 9 floats, 12 bytes (161,499) or 24 to 204 (11); 11 a 4 x 3
  matrix (6,817).
- Strings: 3,817 follow an int record of their size, with no NUL. 27,574
  are buffers written whole with a NUL: 32 bytes (6,553, 21 without one),
  40 (6,619, object labels, 0xcc after the NUL), 64 (6,685, script and rule
  names, stale bytes after it), others (7,717). Writing a map back exactly
  needs the bytes after the NUL kept.
- `STL13.sol` holds game type `mp-regular` (0x69), its name, a world box,
  stardate 56123.1 (0x120), `STL13R.drl` (0x144), the teams, and near the
  end the mission class (0x54b7b, 40 bytes), `STL13S.dsl` (0x54bb7) and
  `STL13R.drl` (64 bytes each). Every map's mission class is `EmptyMission`
  (Legacy.exe 0x6ab0a8): the logic is all in the DLLs. Saved games are
  `*.sav` (`Autosave.sav`, 0x6e6b6c), probably by the same writer
  *(inferred)*.

| Maps | Count | Version | Script and rules |
|---|---|---|---|
| `STL12` to `STL35` | 15 | 3021 | their own pair |
| `mpbajor`, `mpcaleb`, `mpramatis`, `mpvorn`: plain, `_all`, `_ent`, `_tng`, `_tos` | 20 | 3021 | `CoopWave` |
| `mpcastor`, `mpkantare` | 2 | 3012 | `escort` |
| `dm*` (deathmatch), `pc*` (planet capture) | 8, 9 | 3021 (`dmterix` 3018) | none |
| `STL11`, `STL17`, `STL24Nowhere`, `STL27` | 4 | 2198 | their own, not shipped |
| `2_Player_Skirmish`, `Light`; `3togetready`, `8player_bloodbath`; `bart_test`, `khan2`; `PrettyMovementMap`, `wasteland` | 8 | 3005; 2200; 3001; 2198 | none |

- Each object has a 40-byte label and a matrix: in every map the labels
  less the mission's equal the matrices less 4 *(inferred)*. Campaign maps
  hold 37 (`STL35`) to 390 (`STL12`) objects.
- Scripts find objects by label (+0x344): in the campaign all are in their
  maps but `cin2_ship2` (`STL21TheSqueeze`) and `mnebula81699` (`STL32`).
  `CoopWave`'s `shipA` to `shipE` are missing from the four plain `mp` maps
  (`starbase` too from plain `mpramatis` and `mpvorn`), not the era maps.

## The campaign and objectives

`campaign/Legacy/Legacy.xml` (1,683 bytes) is a `ShellSettings` element,
`sequence="true"`, with 15 children in the order of play *(confirmed)*,
named by mission id, with `file` (the map), `date`, `image`, `numShips` (0,
then 4), `freeCPs` (2000, first only), `skipPoints` (700 to 7000) and, in
five, `hero` (the hero ship's ODF). Three eras of five: `STL12` to `STL16`
(2154 to 2158), `STL21TheSqueeze` to `STL25Fulg` (2270 to 2290), `STL31` to
`STL35` (2333 to 2380); titles are in
[public-sources.md](public-sources.md#the-campaign). The chain: `file`
names `STLnn.sol`, whose mission block names `STLnnS.dsl` and
`STLnnR.drl`; the script loads `STLnn_Objectives.xml` (+0x464).

`objectives/` holds 20 XML files *(confirmed)*: a template, 15 campaign
and 4 multiplayer (root still `STL32_Objectives`), each with
`Descriptions`, `Objectives` (`PrimaryN` with `visible` and `points`,
`SecondaryN`) and `Hints`, as keys into `Objectives_Localized_Strings_EN.xml`
(274 entries) or `Dynamic_Localized_Strings_EN.xml` (1,108). The campaign
has 57 primary and 9 secondary objectives and 31 hints, worth 600 to 15,000
points a mission. `Legacy.exe` names the multiplayer files (0x6cf790 to
0x6cf7ec) and only `CoopWave`'s DLL loads one, so the game loads the others
*(inferred)*. The 75 text keys the scripts name all resolve.

## events.dat and the AI's files

These were read whole *(confirmed)*.

- `events.dat` (26,174 bytes, named at Legacy.exe 0x6b4560): 143 blocks
  `Name{ ... }` of computer-voice events; no mission DLL names one, 78 are
  strings in `Legacy.exe`. Layout in [data-files.md](data-files.md).
- `AI/AIPs/`: 6 plans of 5,121 to 6,076 bytes, C with `#include
  "aipdef.h"` and typed assignments (55 in `legacy_default.aip`).
  `Legacy.exe` names five, lists `%s\*.aip` (0x6aee74) and warns of a
  parameter missing from the default (0x6ae740); scripts set a team's plan
  with +0x204. `AI/AIPs/Aipdef.h` and `misc/aipdef.h` differ.
- `AI/formations/`: `Column.frm` (16 slots) and `AssaultWall.frm`, with
  `formdef.h`: arrays of `FormationSpecElement` (leader rank, offset, seven
  priority characters), at most `MAX_FORMATION_SIZE` (200), loaded from
  `%s\%s\*.frm` (0x6b0f08).
- `RTS_CFG.h` defines `EASY_AI`, `MEDIUM_AI` and `HARD_AI` as
  `AI_Easy_Script.dsl` and the like, parsed into `.data` (0x736a30) at
  0x47e017. No such DLL is shipped; what reads the names isn't traced.

## Unsupported and odd cases

Each to be documented and tested.

- `Raider` and `Vanguard`: shipped, and no other file of the install
  names them.
- `STL11`, `STL17`, `STL24Nowhere` and `STL27` name DLLs that aren't
  shipped, as `RTS_CFG.h` does the three `AI_*_Script.dsl`.
- A `ScriptExtendInterface` returning other than 84 is refused with a
  message box; a DLL without one is taken, its variables never made.
- Labels missing from their maps (`cin2_ship2`, `mnebula81699`), and
  `CoopWave` on the plain `mp` maps without `shipA` to `shipE`.
- Objective keys with no string: `STL12_OBJECTIVES_DESCRIPTIONS_DESCRIPTION1`
  and `STL32`'s; `STL35`'s `DESCRIPTION1` to `4` and
  `STL35_OBJECTIVES_OBJECTIVES_SECONDARY_SECONDARY0`; planet capture's
  `GUI_MP_GAME_TYPE_P`.
- Maps of versions 2198 to 3018, test maps (`bart_test`, `Light`), and
  strings with bytes after their NUL or no NUL.
- A mission loaded twice: a fresh module, `DllMain` run again
  ([What Reluva's emulator has for them](#what-reluvas-emulator-has-for-them)).
- Every S DLL saves its variables, but a saved game starts its mission
  over ([public-sources.md](public-sources.md#the-campaign)); when the
  game calls the callbacks isn't traced. The in-mission options show their
  `SaveGame` and `FreeCam` buttons (`DeveloperSaveLoad` in
  `ui/ingameoptions.xml`, sent at 0x4dc0c6) only when the integer
  `cfg_FullSave` (0x7cf1e8, registered at 0x6a3680, default 0, not in
  `config.cfg`) is set; `cfg_DeveloperSaveLoad` (0x7cf1e4) is beside it,
  its use not traced.
