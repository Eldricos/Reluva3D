# Game++: what the first tutorial's scripts call

> **Status:** partial · **Code:** `src/engines/gamepp/tools/scripts.cpp` · **Checked on:** US retail 1.0, `T01M01` · **Confidence:** confirmed unless marked

## Overview

The commands and operators ([scripts.md](scripts.md#libraries)) that the
first tutorial mission needs and Reluva doesn't do yet, each with where
its function is in `focom.exe`: what the plan's
[seventh phase](../PLAN.md#phases) has to trace.

## How it works

The mission's objects are all those of its own folder, `T01M01`, and the
others that ran in the hosted game from its start to the tutorial's second
task: 138 with those they inherit from. Their scripts have:

| | In the scripts | Done | Not done | Of those, ran by the second task |
|---|---|---|---|---|
| Commands | 408 | 312 | 96 | 29 |
| Operators | 271 | 257 | 14 | 9 |

"Done" is that Reluva has something for it, for the front end's use of it:
some of what a mission asks of the same command may be missing
*(inferred)*.

### Commands not done

Each is its number and then its function's address; those that ran are in
bold. "None" is one the program has no function for, which does nothing.

| Library | How many | Commands |
|---|---|---|
| `0x1ca` Focom Emitter | 11 | **0xa** 0x582150, **0x14** 0x5822d0, **0x32** 0x582500, **0x3c** 0x582860, **0x46** 0x582bf0, **0x4b** 0x582e60, **0x50** 0x5830e0, **0x55** 0x583340, **0x5a** 0x5834c0, 0x64 0x583690, 0x69 0x583990 |
| `0x21f` RE3DObjectInstance | 3 | 0xa000f 0x637420, 0x140001 0x638460, 0x14002d 0x638d50 |
| `0x220` RE3DObject | 8 | **0x5000a** 0x62a950, **0xa0000** 0x62ae20, **0xc0000** 0x62bc90, **0xc000a** 0x62bd40, **0xd0000** 0x62cc90, **0xd000a** 0x62cd40, **0xe0000** 0x62de00, **0xe000a** 0x62deb0 |
| `0x221` RE3DObject2D | 1 | 0xf001e 0x622970 |
| `0x223` RE3DMaterial | 1 | 0xf0008 0x618ee0 |
| `0x225` RE3DLight | 2 | **0xa0005** 0x6132f0, **0xa000a** 0x6134f0 |
| `0x230` ObjectID | 2 | 0xc 0x643300, **0x43** 0x644410 |
| `0x307` Sound effect | 1 | 0x0 0x5e4910 |
| `0x348` Focom Landscape Resource | 8 | 0xf 0x588210, 0x10 0x588380, 0x19 0x588560, 0x1c 0x588650, 0x28 0x588890, 0x32 0x588980, 0x3c 0x589500, 0x46 0x589620 |
| `0x380` System | 4 | 0x5 0x5cd260, 0x6 0x5cd270, 0x7 0x5cd280, 0x3c 0x5cda30 |
| `0x382` Save Game | 3 | 0x28 0x5cc290, 0x32 0x5cc320, **0x3c** 0x5cc570 |
| `0x384` Screen | 2 | 0x0 none, 0xa 0x5c3e20 |
| `0x389` 3D Render | 3 | 0x11000a 0x5ba670, **0x1e0014** 0x5ba750, 0x1e001e 0x5ba7b0 |
| `0x38a` 2D Render | 2 | 0x0 0x5c0100, 0x1f 0x5c01a0 |
| `0x390` Music | 3 | **0xf** 0x5b75c0, **0x14** 0x5b7600, **0x19** 0x5b7650 |
| `0x3a8` Network | 30 | 0xa0006 0x452770, 0xa0008 0x451b40, 0xa0009 0x451f50, 0xa000b 0x4533a0, 0xa001e 0x4543f0, 0xa001f 0x454850, 0xa0020 0x455090, 0xa0021 0x4554f0, 0xa0022 0x455ce0, 0xa0023 0x456130, 0xa0024 0x4571d0, 0xa0025 0x4576a0, 0xa0029 0x457f40, 0xa0064 0x456560, 0xa0065 0x456970, 0x230019 0x458ea0, 0x280019 0x458ea0, 0x2800b0 0x45b140, 0x2800b2 0x45b8f0, 0x2800b3 0x459ca0, 0x2800ca 0x45be90, 0x460163 0x467550, 0x4601f4 0x46dea0, 0x460208 0x46e760, 0x460212 0x46ebd0, 0x460276 0x471740, 0x5a0005 0x4732a0, 0x5a0064 0x473c00, 0x5a0078 0x4747c0, 0x5a01ca 0x478000 |
| `0x3ac` RE3D | 4 | 0x50020 0x5af1b0, 0x50032 0x5af890, 0xf0032 0x5b0b70, 0xf0033 0x5b0c30 |
| `0x3b1` Spatial List | 8 | 0x41 0x5a2f70, 0x42 0x5a30a0, **0x55** 0x5a3880, **0x64** 0x5a3bb0, 0x6e 0x5a3d90, 0x87 0x5a4330, **0xa0** 0x5a4d20, **0xa5** 0x5a4dc0 |

### Operators not done

| Library | How many | Operators |
|---|---|---|
| `0x183` Transformation | 1 | **0x10d** 0x5fad50 |
| `0x186` Point | 1 | **0x65** 0x60c490 |
| `0x1ab` TemplateFlag | 1 | **0x115** 0x5e77d0 |
| `0x1bc` Sky | 7 | **0x10a** 0x5f1bf0, 0x10e 0x5f20e0, **0x10f** 0x5f2470, **0x114** 0x5f25a0, 0x119 0x5f2360, **0x11a** 0x5f23e0, 0x11b none |
| `0x1ca` Focom Emitter | 4 | **0x10a** 0x580cd0, 0x110 0x580e70, **0x114** 0x581450, 0x11e 0x5820b0 |

## In Reluva

`reluva-tool gamepp commands <game folder> <object>...` makes such a list,
with the commands' names, from the player's own scripts and `focom.exe`.
What the machine comes to and can't do is counted by
`reluva-tool gamepp run`, and passed over.

## Sources and checks

- **Where the facts come from:** the scripts; the addresses the program
  registers ([hosting.md](hosting.md#the-script-commands-told-of)); and
  the hosted game's log of 175 seconds, from its start to the tutorial's
  second task.
- **How it was checked:** every command and operator in the log is in the
  scripts of those objects, but for sending a message and the end of an
  assignment, which aren't counted here as they're the language's own.
- **Confidence:** confirmed.

## Open questions

- Which other objects the rest of the mission boots: its later units,
  buildings and effects may need commands not listed here.
