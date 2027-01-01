# Star Trek: Legacy: the AI's attacks

> **Status:** partial · **Code:** `src/engines/stlegacy/game/ai.h`, `src/engines/stlegacy/game/world.h` (`World::step`, `World::steer`, `World::attack`, `World::choose`, `World::fire`), `src/engines/stlegacy/game/game.cpp` (the slots) · **Checked against:** `Legacy.exe` 1.0's code, its AI's fields probed in the hosted program through STL12's ambush, and the hosted trace's draws on 1.0, 1.1 and 1.2 · **Confidence:** from the code unless marked

## Overview

Phase 8's sixth slice ([PLAN.md](../PLAN.md#phase-8-in-slices)): the
order to attack a craft, as the mission's `+0x26c` and the player's
default command on an enemy give it; the manoeuvre the attack draws; the
flyby's and the cloverleaf's geometry; and the AI's craft choosing its
weapons and firing at what it attacks. The program's AI is its
`CraftProcess` (RTTI `AiProcess`, `CraftProcess`; vtable 0x6aff4c), the
craft's +0x68. When it may fire (0x445240), its torpedoes' choice, the
circle and the chase, the AI's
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

Then, if 0x445240's result lets it, it fires (0x443850, for the AI's
crafts only): its fire mode (+0x30, 2 as it is made) asks the craft's
vfunc +0x13c (0x4a6c30) for every weapon, with its flag, or mode 1 for
its phasers only; the craft chooses its weapons and fires them
([combat.md](combat.md#firing)). 0x444290 fires a weapon the AI has
chosen itself (+0xa8), for its mode 0xb, not an attack's (-1). Its other
steps aren't followed: what 0x445240 asks before it lets the AI fire,
the leash (0x43bb40 and 0x43f750, which end it) and the decloak
(0x487710).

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
   and flown to as a point is, arriving (0x43ff70 with its flag 1):
   with the pathfinder's flag [0x763aa0] clear, straight for it
   (0x4401be), the control's way (+0xe0) the goal less the node and its
   distance (+0x104) that way's length, not a point a look ahead along
   it (traced on 1.0 from 3,782: 2,178.8 to the goal, where a point
   ahead is 185 off).

The AI steps before any craft flies ([native-game.md](native-game.md#the-game-cycle)),
so the target's point is its place as the pass began: probed on 1.0,
the flyby ambusher's +0x208 at 3,782 is the Enterprise's node then, its
velocity's pass short of where the Enterprise flies to in it.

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
[0x7d2704]), which the hits and the weapons draw from too: the time to
the next choice of weapons (0x4a6aa6, just after each attack's
manoeuvre at 3,781 on 1.0), that choice's own and a pulse cannon's wait
([combat.md](combat.md#firing)). In a pass the program draws for other
things as well (24 times before the ambushers' manoeuvres at 3,781 on
1.0), which Reluva doesn't, so its own numbers drift from the
program's at once. The hosted run on 1.0 draws 860 times for the
choices' times, 1,042 for the pulses' waits and 5 for the torpedoes'
choice (1.1: 1,079, 1,258, 22; 1.2: 1,299, 1,573, 23).

## In Reluva

- `ai.h` has the settings (`AttackSettings`, `readAttackSettings`), a
  class's chances and levels (`AttackDefinition`), the reaches
  (`weaponReach`, `weaponReaches`, `sensorReach`), the manoeuvre's draw
  (`chooseManoeuvre`), the flyby (`flyByRadius`, `flyByAim`,
  `flyByGoal`) and the cloverleaf (`cloverleafSize`, `cloverleafOrbit`).
- `World::attack` flies an attack (`CraftOrder::kAttackOrder`): the
  manoeuvre at its first pass, then the cloverleaf as an orbit, or the
  flyby's goal as a point, steered straight for. The circle and the
  chase fly by instead. As the program's, every craft's AI steers and
  chooses its weapons before any flies (`World::step`, `World::steer`,
  `World::choose`).
- A craft of the AI's that attacks fires at its target every pass it
  may (`CraftCombat::attacking`), choosing its weapons as the program
  does when its time is out (`nextWeaponTimer`, the time drawn, and
  `World::choose`, the time run down in its craft's step after): its beams then if the weapons system's energy is over
  `g_AiEnergyThreshold`, and its pulses while it is over a pulse's, its
  pulses on while any reaches its target from one of its hardpoints;
  the torpedoes, whose choice isn't followed, whenever they can
  ([combat.md](combat.md#in-reluva)). The player's phasers fire at each
  press of its key. No more beams are held at once than its
  `numberOfPhaserBeams` (1 unless given, 0x494871), and its special
  weapons (a tractor beam's) aren't fired.
- The AI's draws come from the world's `ProgramRandom`, which the hits
  share. `reluva-tool stlegacy play -hosted-draws` gives each the state
  the hosted program's had for its own draw of that kind in that pass:
  the hosted trace has them (`draw manoeuvre`, `draw side`,
  `draw height`, and the weapons' `draw weapons`, `draw choice` and
  `draw shot`, the state before each:
  [native-game.md](native-game.md#the-interfaces-trace)).

### STL12's ambush

Fought by the native AI and weapons against the scripted player (the
hosted run's input), the program's AI's and weapons' draws given
(`-hosted-speech -hosted-draws`, the game-files test's `ai-damage` and
`ai-flight`) and not (`own-damage`), against the hosted run:

| | 1.0 | 1.1 | 1.2 |
|---|---|---|---|
| Hits hosted | 1,704 | 1,984 | 2,395 |
| of them the Enterprise's, the flyby ambusher's, the cloverleaves' | 704, 311, 688 | 777, 494, 712 | 886, 461, 1,047 |
| Hits native, the draws given | 1,594 | 1,545 | 1,862 |
| of them the Enterprise's, the flyby ambusher's, the cloverleaves' | 628, 343, 623 | 651, 321, 573 | 712, 406, 744 |
| at the program's pass, on its craft, by its attacker | 38 | 16 | 29 |
| The ambusher's death, hosted | 7,253 | 7,233 | 8,132 |
| natively, the draws given | 6,431 | 5,964 | 6,606 |
| Hulls' furthest apart, the draws given | 312 (pass 5,650) | 363 (5,950) | 419 (6,600) |
| Hits native, its own draws | 709 | 402 | 534 |
| Hulls' furthest apart, its own draws | 874 (7,250) | 880 (7,250) | 880 (8,150) |

Slice 6c's, for the same: 1,324, 1,343 and 1,576 hits, 6, 8 and 1 at
the program's pass, the death at 6,315, 5,460 and 6,277, the hulls'
furthest 310, 515 and 510; 600, 340 and 497 on its own draws.

How long each craft flies within 0.5 of the program's (`compare
flight`, the draws given), from the ambush's start (the Enterprise from
3,000), the pass each is first further; slice 6c's in brackets:

| | 1.0 | 1.1 | 1.2 |
|---|---|---|---|
| The Enterprise, apart from | 4,152 (4,152) | 3,223 (3,223) | 3,457 (3,457) |
| The flyby ambusher | 4,152 (3,807) | 3,673 (3,301) | 3,897 (3,507) |
| The cloverleaves | 4,161, 4,164 (4,163, 4,164) | 3,724, 3,736 (3,616, 3,618) | 3,963, 3,969 (3,838, 3,836) |

On 1.0 every craft is within 0.5 of the program's, place and heading,
from the ambush's start (3,781) to the Enterprise's attack (its F at
4,147): the flyby ambusher within 0.27, where it was 0.5 apart by 3,807.
The Enterprise then turns for its flyby as the program's does to the
fifth figure for three passes, and at 4,151 its speed falls where the
program's doesn't: its turn's rate over its curve's pitch bend, a bend
near nothing whose sign the program's floats give otherwise
([native-game.md](native-game.md#flight)); the ambushers follow it
apart. On 1.1 and 1.2 the Enterprise is already apart at warp, before
the ambush (its velocity 5e-5 of a radian off its heading), so the
ambushers follow it apart the sooner.

With the draws given the ambushers' manoeuvres are the program's, each
attack's weapons chosen before its manoeuvre's flight draws as the
program's (0x443850 before 0x445890: at 3,781 on 1.0 the flyby
ambusher's weapons draw comes before its side's), and their pulses are
shot at the program's passes until the flight parts
(on 1.0 every shot from 4,024 to 4,103), by the weapon's seconds the
craft's power quickens ([combat.md](combat.md#firing)); their hits land
at its pass or one later, as the pulses' meeting their target isn't
the program's. The Enterprise's beams are the program's where the
flight is. With Reluva's own draws the third ambusher draws a
cloverleaf too, so the F key finds no ambusher and the Enterprise fires
nothing: the script's pointer is where the program's flyby ambusher is,
and natively, a cloverleaf, it is 276 from there by 4,150 on 1.0 (the
two cloverleaves within 0.02 of the program's). The ambushers' pulses
still hit it.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0, by a linear
  disassembly, at the addresses above; 1.1's and 1.2's draws' sites
  found by their code (0x442f1c, 0x4435a5, 0x4449f6; 0x4431ac, 0x443835,
  0x444c86), their generator at 0x62cc30 and 0x62cd80. The hosted
  program run in the interpreter with its blocks probed on 1.0 through
  the ambush: the orders given (0x48d570), the process's fields each
  pass, the generator's state at each draw and the arguments of
  0x4433c0, 0x444790 and 0x445150; and through passes 4,300 to 4,800
  the weapons' choice (0x4a6a40), the phasers' and pulses' firing
  (0x493e60, 0x4937a0), each weapon's step, shots and wait (0x637b50,
  0x631450, 0x634990) and the hits. 1.1's and 1.2's weapons' draws'
  sites found by their code (0x4a6b16, 0x4a6c7e, 0x6386e1; 0x4a7126,
  0x4a728e, 0x638861). Through passes 4,140 to 4,420 on 1.0, 0x445240's
  answer (at 0x445ba1) and 0x443850's calls each pass for the three
  ambushers and the Enterprise; the weapons system's energy from the
  ambushers' spawn ([combat.md](combat.md#firing)).
  Through passes 3,781 to 4,300 on 1.0, each craft's object, smooth
  control (+0x2e0), AI process (+0x68) and node (+4) each pass, and the
  blocks of the world's step at 3,781, 3,782, 4,209 and 4,210
  ([native-game.md](native-game.md#the-game-cycle)); to 4,152 the
  Enterprise's engines system (+0x1c8) and power (+0x1bc); through 3,781
  to 3,830 the weapons' choice (0x4a6a96) and its time (0x4ac494).
- **How it was checked:** the comparisons above, on 1.0, 1.1 and 1.2;
  `stlegacy.unit.ai` works each part by hand from made-up figures: the
  reaches, the manoeuvre's draw, the flyby's goal and its letting go,
  the cloverleaf's loops and steering, the settings and the trace's
  draws, an attack in the world with a draw given, the beams' limit
  and the level's weighing of the hits, the choice's time, a beam's
  first hit and its energy's threshold, a pulse cannon fired, shooting,
  spending its energy, waiting and stopped out of its reach or energy,
  the hardpoints' places and arcs, and the world's order: an attack's
  flyby aimed at its target's place as the pass began, steered straight
  for its goal, and the engines' figures by their health.

## Open questions

- When 0x445240 lets the attack fire, past the target's +0x13c mask
  (1 every pass of 4,140 to 4,420 on 1.0), and the AI's choice of its
  torpedoes (0x492a10, 0x48f940).
- The flyby's pause from 4,600 to 5,400 on 1.0, where the program's
  hardly fires: not probed in 6d.
- Whether the weapons' choices come at the program's passes once the
  flight parts: their time is drawn and run down as the program's.
- The circle's and the chase's flight (0x443020, 0x4428a0, 0x448330),
  and what 0x4423b0 asks.
- The AI's other modes: waiting and finding targets (0x447a60,
  0x444bd0), the retreat, and the commands' other orders.
- What `+0x288`'s flag (+0x28) does beyond 0x4443ed.
