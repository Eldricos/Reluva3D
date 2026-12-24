# Star Trek: New Worlds: the tables in the executable (`STNW.exe`)

> **Status:** partial · **Code:** `src/engines/newworlds/formats/exe_tables.cpp`, `src/engines/newworlds/formats/x86_calls.cpp`, `src/engines/newworlds/formats/exe_image.cpp` · **Checked on:** the release `STNW.exe` (7,143,424 bytes, built 17 Aug 2000) · **Confidence:** from the code unless marked

## Overview

The release executable (STNW.exe, built 17 Aug 2000, PE32, image base
0x400000) keeps the game's mission data and most of its lookup tables in
itself: each mission's sides, starting objects, script nodes, briefings
and officers, the build lists, costs, planets and the tile, sky and decor
sets. This page says where they are and how Reluva reads them; the
addresses on every page of this folder are for that build only. What the
game does with each table is on its system's page.

## Layout

### How the tables are built

Most records are C++ objects with static storage. The compiler builds each
one in an initializer at start-up: it pushes the arguments as constants,
loads `this` into ecx, and calls the constructor. When an argument is itself
an object passed by value (a map position, say), the compiler first builds
it in place on the stack:

```
sub esp, 0xc
mov ecx, esp
push 0x40
push 0x24
push 0x26
call 0x4f3030        ; builds the position in the argument space
push 0x17
mov ecx, 0x6a9350
call 0x58229a        ; the starting object: type 0x17 at that position
```

`x86ScanCalls` follows the code straight through with a small model of the
registers and the stack, and records every direct call. For each one it
records `this`, the arguments (each a constant, a local object built in
place, a pointer to a local, or a copy of a field of one) and which call
built each of those objects. These rules make that work:

- **Argument count:** a callee's argument count comes from its `ret n`.
  Constructors return `this` in eax.
- **State resets:** the model is dropped at every `ret`, `jmp` and
  instruction it can't follow.
- **Copied records:** some records are built in a local first and then
  copied field by field into their array (research topics), or through a
  copy constructor. The copy is linked back to the call that built the
  original.
- **Frame-based functions:** a function with a large frame calls the stack
  probe (0x606380, which starts `push ecx; cmp eax, 0x1000`) to move esp
  down by eax bytes. After that its locals are reached through ebp.
- **Constants stored at fixed addresses:** a `mov [address], constant` sets a
  global that has no initial value in the file. The planets' colours are
  set this way.

The instruction length decoder agrees with capstone on a straight walk over
the whole release .text.

### Levels

`0x4bda50` builds a level record, with 16 arguments:

| Arg | Meaning |
|---|---|
| 0 | name, UTF-16 ("Federation Level 01") |
| 1 | the map's resource id (0x5000001 = icewrld.cat's f1.gmf) |
| 2 | planet number |
| 3 | level data |
| 4–9 | each alignment's string table resource id (0 for none) |
| 10, 11 | not yet known |
| 12 | table of each alignment's briefing (6 pointers) |
| 13–15 | not yet known |

The level data is built by `0x582c77` with arguments (0, 0, the address of a
table of 7 side setups). Side slots run 0 Federation, 1 Klingon, 2 Romulan,
then 3–6.

A side setup is built by `0x582acc` with 21 arguments. Where a table is
given as a pointer and a count, the record size is in brackets:

| Args | Table |
|---|---|
| 0, 1 | the AI unit orders (0xe4 each) |
| 2, 3 | script nodes (0x170 each) |
| 4, 5 | starting objects (0x30 each, built by `0x58229a`) |
| 6, 7 | selection sets: pointers to UTF-16 names |
| 8, 9 | the engineering and construction build lists (`0x500af0` lists) |
| 10 | the race's start unlocks table |
| 12, 13 | research topics (0x48 each, built by `0x5821c4` or `0x5820eb`, then copied in) |
| 14 | stances (`0x582912`) |
| 15, 16 | starting stock (`0x57ccff`) and its count |
| 17, 18 | officers (0x20 each, built by `0x57cbe6`) |
| 19, 20 | pass and fail lists (`0x500af0` lists of 0x0c records, built by `0x5b93f0` and `0x5b93d0`) |

**Stances:** 7 pairs of (stance, attack tolerance), one pair per slot.

- Stance: 1 friendly, 2 neutral, 3 hostile.
- Tolerance is the number of hits a neutral side takes from an attacker
  before it turns hostile toward that attacker. Release values are 0, 1, 3
  and 5. See the setter at `0x5cde40`, and the counter at `0x5cdec0`,
  which is called from weapon fire.

**Stock and costs:** a chain of units built by `0x5babf0`, each holding
(material, amount in kg). Materials are 1 dilithium, 2 polycomp,
3 thermoconc, 4 transalumin, 5 nitrium and 6 duranium. The final
constructor receives copies of every unit in the chain.

**Briefing:** each alignment's entry is a `0x4bda20` object holding (first
scene, count). Scenes are 0x3c bytes each, built by `0x4de050` with 15
arguments:

| Arg | Meaning |
|---|---|
| 0 | minimum time, in script seconds (16 ticks) |
| 1 | voice clip ("nospeech.mp3" for none) |
| 2 | string id |
| 3 | text dialog slot |
| 4 | scene dialog slot |
| 5 | view: 0 scanner, 1 playfield, 2–4 object views, 5 logo, 6 background |
| 6 | selection set |
| 7 | second selection set |
| 8 | camera mode (record +0x20): 1 the orbit, 13 over a unit's shoulder towards the second set, 2 ... |
| 9 | the camera's lag flag (+0x34, copied to camera +0x178): 1 the eye eases to its place, 2 it's set outright |
| 10 | distance code (+0x38, 0x5d2230): 1 the camera's distance 2000, 2 800, 3 unchanged |
| 11 | the Tricorder's zoom (+0x24) |
| 12 | the Tricorder's scheme (+0x28) |
| 13 | the Tricorder's view (+0x2c) |
| 14 | hold: when the scene ends, wait for the level script's "show" (+0x30, a byte) |

A step that names an object already under a non-play camera reuses that camera, its angle and distance carried on (0x5d01e0), its mode and second object changed; view 1 sets the distance code 1 after it (2000).

The default debrief has two scenes, at 0x827c08 and 0x827c44: 5 s of logo,
then 30 s of background.

### Missions

The executable registers each mission with its map, by resource id (the
level record's argument 1): the training missions on `coverd3`, C9 on
`demo1`, C10 on `coverd1`, C11 on `f1`; mission 14 of each campaign on its
mission 12's map.

### Object types

Each actor type registers its creation function through 0x5ae4ab
(function, class mask, type, race, …). The type's model is the table of
model descriptions by type (0x65b51c): types 55 and 56, for one, are
`fedapc.mdl` (the unarmed transport, `fctp.geo`) and `fedapcwt.mdl` (the
armed APC, `fapc2.geo`, with turret and gun). A vehicle's pace is in the
game's path steps a tick: scouts and bees 0.125, most vehicles 0.0833.
Each object is drawn at its type's scale, the float each type's
constructor hands its model component (0x5d62a0).

### Global tables

| Address | Contents |
|---|---|
| 0x659f60 | level flow: 49 records of prev[6] and next[6] level numbers by alignment |
| 0x651264, 0x65175c | small and large portrait resource ids, per actor type (318) |
| 0x65c054 | tile sets: pointers indexed by terrain 1–6 (entry 0 unused) to 60 model description ids by tile slot |
| 0x65c0d0 | sky sets: pointers indexed 1–12 to (main model, band model) |
| 0x65c404, 0x65c6a0, 0x65c9bc | decor sets: models, shadows and low-detail texture sets, indexed 1–6, 32 slots each |
| 0x6580a0 | dialog slots: 8 records of (id, x, y, w, h) on a 640 × 480 screen; slot 0 is unused |

These are built by constructor calls rather than stored in a table:

- **Build-menu entries:** `0x5b9140`, with arguments (name, locks to open
  before the entry shows, actor type, up to four required actor types, where
  1 means none).
- **Costs:** `0x5ae5fa`, with arguments (actor type, build value, a unit
  chain), called from the setup function at 0x57018f.
- **Planets:** `0x4ddfc0`, with 14 arguments:

  | Arg | Meaning |
  |---|---|
  | 0 | terrain |
  | 1 | sky |
  | 2–4 | the three decor sets |
  | 5 | star system actor type |
  | 6 | star system model description id |
  | 7–10 | ambient sounds |
  | 11 | fog colour |
  | 12 | ambient light colour |
  | 13 | diffuse light colour |

  The colours are three floats stored by start-up code. `exe-dump` reads
  them in memory order, which is taken to be red, green, blue.

## In Reluva

`src/engines/newworlds/formats/exe_image.cpp` maps the file,
`src/engines/newworlds/formats/x86_calls.cpp` reads the code
(`x86ScanCalls`), and `src/engines/newworlds/formats/exe_tables.cpp` turns
the calls into the tables. Most of the tables Reluva plays from are
generated from them once, as facts only (type ids, figures, positions),
into `src/engines/newworlds/game/start_data.cpp`,
`src/engines/newworlds/game/ai_data.cpp` and
`src/engines/newworlds/game/briefing_data.cpp`; the front end reads the
exe's dialogs and bitmaps at run time ([front-end.md](../systems/front-end.md)).
Commands:

- `reluva-tool newworlds exe-dump <STNW.exe> [level filter]` writes the
  tables as JSON;
- `reluva-tool newworlds exe-check <STNW.exe>` compares Reluva's own tables
  with the executable: stances, starting stock, briefing steps, the level
  flow and more;
- `reluva-tool newworlds exe-calls <STNW.exe> [from] [to]` lists the raw
  constructor calls, for working out a new record;
- `reluva-tool newworlds exe-lengths <STNW.exe> <from> <to>` lists the
  address of each instruction on a straight walk.

## Sources and checks

- **Where the facts come from:** the release `STNW.exe`, read by Reluva's
  own decoder; the names of records and fields are Reluva's own.
- **How it was checked:** the instruction length decoder agrees with
  capstone on a straight walk over the whole release `.text`; `exe-check`
  passes against Reluva's generated tables.

## Open questions

- The level record's arguments 10, 11 and 13–15.
