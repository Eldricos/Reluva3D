# Star Trek: Legacy: the AI's attacks

> **Status:** partial · **Code:** `src/engines/stlegacy/game/ai.h`, `src/engines/stlegacy/game/world.h` (`World::stepCraft`, `World::attack`, `World::fire`), `src/engines/stlegacy/game/game.cpp` (the slots) · **Checked against:** `Legacy.exe` 1.0's code, its AI's fields probed in the hosted program through STL12's ambush, and the hosted trace's draws on 1.0, 1.1 and 1.2 · **Confidence:** from the code unless marked

## Overview

Phase 8's sixth slice ([PLAN.md](../PLAN.md#phase-8-in-slices)): the
order to attack a craft, as the mission's `+0x26c` and the player's
default command on an enemy give it; the manoeuvre the attack draws; the
flyby's and the cloverleaf's geometry; and the AI's craft firing at what
it attacks. The program's AI is its `CraftProcess` (RTTI `AiProcess`,
`CraftProcess`; vtable 0x6aff4c), the craft's +0x68. How it chooses
weapons and fires them (0x445240), the circle and the chase, the AI's
other modes (the guard and the hunt for targets, 0x447a60, 0x444bd0;
the retreat) and the commands' other orders aren't followed yet
([UNCONFIRMED.md](../UNCONFIRMED.md)).

## How it works

### The AI's process

The process's fields this slice reads (1.0; the code is the same in
1.1 and 1.2, 0x190 and 0x420 on in this part of the program):

| Field | What |
|---|---|
| +0x28 | a flag the mission's `+0x288` sets (0x4a6150); at 2, 0x444290 ends by giving way to the order to wait (0x4443ed, 0x48d7d0's 4) |
| +0x38 | its mode's table: the target at +0xc |
| +0x44, +0x48 | its craft, and the craft's smooth control |
| +0x4c | its mode: the order's type (0x441abf, the table at 0x441c20) |
| +0x17c, +0x220 | the attack's manoeuvre, and the one it flies (+0x17c, or 6) |
| +0x180 to +0x210 | the flyby's: where it was chosen, whether it is (+0x18c) and its side (+0x18d), the point beside the target (+0x1f0), the goal (+0x1fc) and the target's point (+0x208) |

The AI's step (0x441970) switches on its mode: 0 gives way to the order
to wait (4); 4 waits, and may look for targets (vtable +0x50, 0x447a60);
0xa to 0xd attack (vtable +0x48, 0x445b40); 0x16 and 0x33 go along a
path (0x440b80); 0x34 orbits (0x440e20,
[native-game.md](native-game.md#flight)); the others aren't read.

### The order to attack

An order of type 0xa (0x404730 makes it, 0x48d570 gives it) has the AI
attack its object. The mission gives it with `+0x26c` (id, target:
0x40b630) to a live craft under its orders (+0x33c), the target made
and not dead; the player's default command (0x4cf120) on an enemy's
craft gives it to the player's craft (0x5b7cd4, traced at 4,147 on 1.0).
Its step (0x445b40), as far as it's followed:

1. As it begins, its manoeuvre (0x4429c0, below).
2. Each pass, the manoeuvre's flight (0x445890, through 0x445aa0): the
   control's speed no more than the engines' top (0x445a1f, 0x43aef0),
   then the manoeuvre's steering. Without a target the order gives way
   to the order to wait (0x445aa0, 0x48d7d0's 4).

Its other steps aren't followed: the weapons' choice and firing
(0x445240), the leash (0x43bb40 and 0x43f750, which end it), the
decloak (0x487710) and the call telling the target it is attacked
(0x443850, vfunc +0x13c).

### The manoeuvre

Chosen as the attack begins (0x442d24 to 0x442e53):

- the player's craft's (+0x1e0) flies by;
- so does every craft while `cfg_AICONTROLLED_DEFAULT_MANEUVER`
  ([0x732e40], 1 unless set; 0 in each release's config.cfg) is 1;
- else one draw of 0 to 1 (0x62ec20 from 0x442d87) against the craft's
  class's chances, each 0.25 unless given (0x4b1839 to 0x4b1894):
  under `chanceCloverleaf` (+0x288) a cloverleaf (0xb); under that and
  `chanceCircle` (+0x284) a circle; under those and `chanceChase`
  (+0x28c) a chase (8) if 0x4423b0 allows it, else a flyby (1); else a
  flyby (`chanceFlyBy`, +0x280, isn't looked at).

Traced on 1.0: the ambushers' draws 0.40233, 0.41583 and 0.63356 against
`R_tutSwarm`'s 0.45, 0.05, 0.45 and 0.05 give two cloverleaves and a
flyby, as the probed +0x17c has them. The circle's number comes by a
path through 0x4429c0 not followed; what 0x4423b0 asks isn't read.

0x445890 flies them by +0x220: 6 by 0x443020, 8 a chase (0x4428a0,
0x448330), 0xa by 0x444520, 0xb a cloverleaf (0x445150), and 1 and the
rest a flyby (0x4445e0).

### Reaches

The AI reckons its weapons' reach as each is added to the weapons system
(0x492380): the most (+0x60) and least (+0x5c) of the phasers' and
torpedoes', the torpedoes' most (+0x6c, weaponType 1), the beams' (+0x70,
type 0) and every one's (+0x68, the special ones too: type 2). A weapon's
(vfunc +0x34, 0x6311f0 into 0x6350a0) is its range times
`cfg_weaponRange` (2.5 unless set; 5 in config.cfg), by the weapons
system's level (its +4, `weaponsLevel`) over 2000 as
`cfg_weaponRangeWeight` (0.5) weighs it, times the system's performance.
Probed: `R_tutSwarm`'s 1,100 (+0x60, its pulses' 400) and 412.5 (+0x6c,
its torpedoes' 150), the level 200; the Enterprise's 1,656.25, of 650.
The sensors' reach (vfunc +4, 0x48f400) is `cfg_baseSensorRange` (10,000)
by their level, as its weight (1) weighs it; nothing while disabled;
times the class's `longRangeSensorRangeMultiplier` (+0x274) with a flag
(+0x33d) not followed.

### The flyby

How far beside the target it passes (0x4445e0): half as far again as
the two spheres (their nodes' +0x44's +0xc), but no further than the
target's sphere and the flyby reach (+0x6c, or +0x60 without torpedoes)
for a craft's target; for another, the reach times
`cfgFLYBY_FOCUS_RADIUS_MODIFIER` for the player's craft and
`cfgFLYBY_RADIUS_MODIFIER` for others. Its point is the target's +0xe8,
its height 200 nearer 0 when above 150 or below -150 (0x444716).

Its goal (0x4433c0), each pass:

1. Without one chosen (+0x18c), it is chosen from the craft's node
   position (0x485cf0): a side drawn (one draw of 2, 0x443410), then
   the point beside the target, square to the way there seen level,
   (dz, dy, -dx) or (-dz, dy, dx) times the radius over the way's length;
   then the goal beyond that from where it was chosen, by the target's
   sphere for a craft with torpedoes (0x4435de), or by
   `cfgFLYBY_LENGTH_MODIFIER` (0.75) of the reach for one without; at
   the target's point's height.
2. It is let go, to be chosen anew the next pass from the other side,
   once the node is within 20 of the goal (400 squared, 0x736c40), or the
   goal is further from the target's node than
   `cfgFLYBY_RECALC_DISTANCE_COEFF` (2 unless set; 6 in config.cfg)
   times the flyby length times the reach.
3. The goal is kept `MAP_EDGE_BUFFER` within the map's extent (0x482700),
   and flown to as a point is, arriving (0x43ff70 with its flag 1).

Probed on 1.0 at 3,782: the third ambusher's +0x180, +0x1f0, +0x1fc and
+0x208 as these rules give them from its draw of 0.

### The cloverleaf

Its loops (0x445150): the target's sphere times 1.42 (0x6b08d0), times
`cfgCLOVERLEAF_RADIUS_MODIFIER` (1.1 unless set; 3 in config.cfg), no more
than the weapons' most; less, if two of them and the sphere are beyond
the sensors' reach, to fit; at least 50 (0x6b08c8). Their middles are
that and the sphere over 1.42 (0x6b08c0) out from the target in x and z.
Probed: 276.03 and 259.18 about the Enterprise, of sphere 64.795.

Its steering (0x444790), about the target's +0xe8:

- when the corner beyond the loops (two loops and an offset out) on the
  craft's side, in x or in z, is outside the map's extent (0x4430b0,
  0x482380), it goes round the target itself at the loops' offset, as an
  orbit goes;
- else backwards round one loop's middle, which the craft's place and
  its velocity (+0x118) choose (0x44488a to 0x444a7a): west of the
  target and north, the north-west loop unless it is already north of
  the loops, east of them or going more north than east; and so on round
  the four. Its height is the craft's own, or, more than
  `cfg_cloverleafYThreshold` (500) from the target's, 100 above it less
  one draw of 200 (0x444861).

Both steer as an orbit does (0x4431d0: [native-game.md](native-game.md#flight)),
at the engines' top speed.

### The draws

The AI's draws are the program's one generator's (0x62eaf0 on
[0x7d2704]), which the hits draw from too. In a pass the program draws
for other things as well (24 times before the ambushers' manoeuvres at
3,781 on 1.0; a timer of the craft's, 0x4a6aa6, between each attack's
manoeuvre and its flight), which Reluva doesn't, so its own numbers
drift from the program's at once.

## In Reluva

- `ai.h` has the settings (`AttackSettings`, `readAttackSettings`), a
  class's chances and levels (`AttackDefinition`), the reaches
  (`weaponReach`, `weaponReaches`, `sensorReach`), the manoeuvre's draw
  (`chooseManoeuvre`), the flyby (`flyByRadius`, `flyByAim`,
  `flyByGoal`) and the cloverleaf (`cloverleafSize`, `cloverleafOrbit`).
- `World::attack` flies an attack (`CraftOrder::kAttackOrder`): the
  manoeuvre at its first pass, then the cloverleaf as an orbit, or the
  flyby's goal as a point, its way planned anew whenever the goal moves.
  The circle and the chase fly by instead.
- **The firing is Reluva's**: a craft of the AI's that attacks fires
  every weapon it can at its target (`World::fire`: in its arc and its
  definition's range, by its hit chance, Reluva's numbers); the
  player's fires by its keys. No more beams are held at once than its
  `numberOfPhaserBeams` (1 unless given, 0x494871), and its special
  weapons (a tractor beam's) aren't fired.
- The AI's draws come from the world's `ProgramRandom`, which the hits
  share. `reluva-tool stlegacy play -hosted-draws` gives each the state
  the hosted program's had for its own draw of that kind in that pass:
  the hosted trace has them (`draw manoeuvre`, `draw side`,
  `draw height`, the state before each:
  [native-game.md](native-game.md#the-interfaces-trace)).

### STL12's ambush

Fought by the native AI and weapons against the scripted player (the
hosted run's input), the program's AI's draws given (`-hosted-speech
-hosted-draws`, the game-files test's `ai-damage`) and not
(`own-damage`), against the hosted run:

| | 1.0 | 1.1 | 1.2 |
|---|---|---|---|
| Hits hosted | 1,704 | 1,984 | 2,395 |
| of them the Enterprise's, and the flyby ambusher's | 704, 311 | 777, 494 | 886, 461 |
| Hits native, the draws given | 500 | 407 | 420 |
| of them the Enterprise's, and the flyby ambusher's | 408, 92 | 337, 65 | 343, 77 |
| The ambusher's death, hosted | 7,253 | 7,233 | 8,132 |
| natively, the draws given | 7,113 | 5,721 | 6,196 |
| Hits native, its own draws | 0 | 0 | 0 |

With the draws given the ambushers' manoeuvres are the program's: the
two cloverleaves keep their loops level beside the Enterprise as the
program's do, to within a few units until the cinematic ends; the
flyby's dives at it. The F key's pick then finds the ambusher, the
player's craft attacks it and its held beam lands. The cloverleaves
hardly hit (5 times, on 1.1 only): Reluva's pulses reach 400, the weapons' range, where the
program's loops keep them 260 to 540 out, and how the program's AI fires
(0x445240) isn't read. With Reluva's own draws the third ambusher draws
a cloverleaf too, the F key finds no ambusher and nothing is hit.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0, by a linear
  disassembly, at the addresses above; 1.1's and 1.2's draws' sites
  found by their code (0x442f1c, 0x4435a5, 0x4449f6; 0x4431ac, 0x443835,
  0x444c86), their generator at 0x62cc30 and 0x62cd80. The hosted
  program run in the interpreter with its blocks probed on 1.0 through
  the ambush: the orders given (0x48d570), the process's fields each
  pass, the generator's state at each draw and the arguments of
  0x4433c0, 0x444790 and 0x445150.
- **How it was checked:** the comparisons above, on 1.0, 1.1 and 1.2;
  `stlegacy.unit.ai` works each part by hand from made-up figures: the
  reaches, the manoeuvre's draw, the flyby's goal and its letting go,
  the cloverleaf's loops and steering, the settings and the trace's
  draws, an attack in the world with a draw given, and the beams'
  limit and the level's weighing of the hits.

## Open questions

- How the AI chooses and fires its weapons (0x445240, 0x444290), and
  so how often a beam hits and how far the program's pulses reach.
- The circle's and the chase's flight (0x443020, 0x4428a0, 0x448330),
  and what 0x4423b0 asks.
- The AI's other modes: waiting and finding targets (0x447a60,
  0x444bd0), the retreat, and the commands' other orders.
- What `+0x288`'s flag (+0x28) does beyond 0x4443ed.
