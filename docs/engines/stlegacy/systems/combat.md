# Star Trek: Legacy: weapons and damage

> **Status:** partial · **Code:** `src/engines/stlegacy/game/combat.h`, `src/engines/stlegacy/game/world.h` (`World::hit`, `World::step`, `World::fire`), `src/engines/stlegacy/game/game.cpp` (the slots, the strengths) · **Checked against:** `Legacy.exe` 1.0's code, and the hosted program's trace of STL12's ambush on 1.0, 1.1 and 1.2 · **Confidence:** from the code unless marked

## Overview

Phase 8's fifth slice ([PLAN.md](../PLAN.md#phase-8-in-slices)): a
craft's hull, shields and systems as its definition gives them, a hit
taken through them as the program takes one, the shields' recharge and
the systems' repair, death and the explosion's time before the craft
is removed, the teams' strengths, and the slots the missions ask them
by. The weapons' definitions are read and fired by Reluva's own rules,
at what the AI attacks ([ai.md](ai.md)); what the program's weapons do
in flight isn't read. The hits the program's own weapons deal can be
given the native crafts instead (`stlegacy play -hosted-hits`), which is
how the damage is compared ([below](#stl12s-ambush)).

## How it works

### A craft's systems

A craft has up to five systems, each a `ShipSystem` (its health at
+0x10, its most at +8, disabled at +0x20): the hull (+0x1c0), shields
(+0x1c4), engines (+0x1c8), sensors (+0x1cc) and weapons (+0x1d0); 0x487c00
gives them by number, 0 to 4. Which it has is its definition's
`hasHull`, `hasShields`, `hasEngines`, `hasSensors` and `hasWeapons`
(0x4c8f74 to 0x4c90ef), each false unless given ([odf.md](../formats/odf.md#weapons-and-damage)).

- **The hull's most** (0x4900e0) is `hullLevel` (0x490b03) over 2000
  times `cfg_baseHullHitPoints` and its weight, plus the base again times
  one less the weight. Traced: 880.00006 for STL12's ambushers, 2800.0002
  for its Enterprise.
- **The other systems' most** is the hull's times
  `cfg_percentOfHullHPs` (0x488b50).
- **The shields' hit points** (`ShieldClass`, 0x48f580: +0x40 its
  level, +0x44 `shieldRechargeRateModifier`, +0x50 `shieldDisableTime`,
  else `g_timeShieldsDown`) are `shieldsLevel` over 2000 times
  `cfg_baseShieldHitPoints` and its weight, the same way: 660 for the
  ambushers (traced). They are kept at the system's +0x40, their most at
  +0x44.
- **The craft's energy** ([+0x1bc]+0x14), what the shields' and plating's
  modifiers go by, is a third in each of STL12's crafts throughout the
  fight (traced): nothing there moves it.
- **Its definition's other keys** (the craft class's reader, 0x4b1500 on):
  `hasHullPlating` (+0x25c, 0x4b160b), `receivesRandomSystemDamage`
  (+0x250, true unless given), `photonHullDamageReduction` (+0x254, 1),
  `repairRate` (+0x320, 0x4b1dfa), `is_starbase` (+0x279, 0x4b1752).

A system's damage (0x490380) takes from its health, gives back what was
past it, and disables it (+0x20) when it falls to or under
`cfg_systemDisabledThreshold` of its most; at 0 it takes nothing more
and gives everything back. Its repair (0x490180) adds to its most and
enables it again at `cfg_systemEnableThreshold`. How well it works
(0x490140) is its health's share, at least `cfg_minSystemPerformance`,
or 0.01 while disabled. A system's health counted in segments (its
class's +8) is rounded to them; STL12's crafts have none, counted as one.

### A hit

A hit is seven words (Craft's +0xd4, 0x4aaf40, `ret 0xc`): the amount
(+0), a system aimed at (+4), its kind (+8: 2 for one aimed at a
system), the attacker's id (+0x10) and the weapon (+0x18: 1 a phaser's
or pulse's, 2 a photon's, 3 a collision's, seen once in STL12, on the
shuttle at pass 354). It is passed over:

- while `g_DontDealDamage` ([0x7889e8]) is set;
- when the craft's team doesn't take damage: [0x766b50 + team], each of
  the nine teams' on as they're made (0x48225a), which the missions set
  by `+0x5fc` (0x40aee0), for one team or, under 0, all nine. STL12 turns
  damage off as its cinematics start and on as they end: the ambushers'
  first 57 hits on 1.0 fall while it is off;
- for an amount not over 0, a craft that says so (vfunc +0x18), or a
  dead one.

In the single player's game ([0x7a413c] vfunc +0x1c), a hit on the
player's team (0x4804b0) is times `cfg_SPPlayerDamageModifier` and one
less the mission's retries times `cfg_retryMissionDifficultyIncrement`,
at most `cfg_retryMissionDifficultyCap` (0x41cff0), then times
`cfg_EASY_DAMAGE` or `cfg_HARD_DAMAGE` by the difficulty (0x5a5640: 1 or
2); one by the player's team on another is times `cfg_SPAIDamageModifier`
and one more than the same. The multiplayer game's team modifiers
(0x739604 to 0x739610) aren't followed. The attacker, as the shot's hit
comes (0x5d9537, the beam's), is told to the craft first (0x48a320,
0x488a30): an enemy's sets the time it was last attacked (+0x174), even
when the hit is then passed over.

Then the craft's own damage (0x4a4ee0):

1. **The shields** (0x48fa20), when it has them and they're up and
   working (not down, +0x3c, nor disabled): a photon's amount is times
   `cfg_photonShieldDamageModifier` first. For a hit not aimed at a
   system, the energy's modifier: under a third, times one more than
   0.1 over the energy times `cfg_shieldEnergyDamagePenaltyModifier`;
   else less the energy times 1.25 (0x6b0aa0) times
   `cfg_shieldEnergyDamageBonusModifier` of it. More than their most,
   they take their most; else a bleed may come: likelier the further
   down they are, its chance their share gone squared plus
   `cfg_shieldBleedBasePercent`, against **a random draw**; in a bleed
   they take `cfg_shieldBleedHullDamagePercent` less of it, else all of
   it, times how well they work. One aimed at a system's hull takes
   their working share of `cfg_subsystemTargetingHullBleedModifier`; one
   aimed at another system, nothing. Taking more than they have, they take
   half. Their hit points lose it times `cfg_shieldsAbsorb`, and what's
   left goes on.
2. **The plating**, for a hit not aimed at a system with the energy over
   a third: less (energy less a third) times 2.14286 (0x6bcaac) times
   `cfg_polarizedHullPlatingDamageReduction` of it.
3. Nothing left, the hit ends. A phaser's is times
   `cfg_phaserHullDamageModifier`; a photon's, its shields' modifier
   taken back off, times `cfg_photonHullDamageModifier` and the
   definition's `photonHullDamageReduction`.
4. **The hull** (0x4a5740, vfunc +0x138), when the craft has one and its
   +0x43c isn't set: a hit aimed at a system gives that system all of
   it, what's past its health going to the hull. Else, when the
   definition receives random damage, **a draw** against
   `cfg_RANDOM_SYSTEM_DAMAGE_FREQUENCY`; under it, **a draw** of up to
   `cfg_DAMAGE_APPLIED_TO_SYSTEM` of the amount goes to a system,
   **drawn** among shields, weapons, engines and sensors (0x4a56b0,
   `below(4)` until one it has), what's past its health going on. The
   hull takes `cfg_DAMAGE_APPLIED_TO_HULL` of the amount and that.
5. The hull at 0, the craft dies (vfunc +0x130).

### The random numbers

The hit's draws are the program's synchronised random numbers, its
generator at [0x7d2704] in 1.0 ([0x7cfa74] in 1.1, [0x7cfa7c] in 1.2),
its state at +4 (0x62eaf0): a draw in a range of n takes the state to
(state × 0x8e1 + 0x1f) mod 2^32 mod 0x19981595 and gives it mod n; a
range of 0 gives 0 and draws nothing. A draw of a real up to s
(0x62ec20) is a draw below 100,001 times s times 1e-5. The same
generator draws the rules' actions in a character's state 0
([native-game.md](native-game.md#the-pass)) and much else in the
program (its AI, its effects), so its state at a hit isn't the native
game's to make: the hosted trace gives each hit's state as the hit
begins, and the native game, given the hosted hits, draws from that
state. The native weapons' hits draw from Reluva's own generator of the
same kind, from 1.

### Recharge and repair

Each cycle, in the craft's update (0x4ac6e0), for a live craft:

- **The shields' rate** (0x48f860): their level over 2000 times
  `cfg_baseShieldRechargeRate` and its weight, the same way as the hit
  points; times how well they work, `cfg_shieldRechargeEnergyWeight`
  times the energy, one less their share up (0 while down; at least
  `cfg_minShieldFractionWeight`), the class's modifier, and
  `cfg_shieldUnderAttackRechargeModifier` while up and attacked within
  the last second (0x4867a0). Kept at +0x34.
- **Their recharge** (0x48f980): under 0 and up, they go down, to their
  disable time under 0; down, they gain the rate's and come up at
  `cfg_shieldsOnlineThreshold` of their most; up, they gain it, to their
  most.
- **The repair** (0x4aa5c0), while the craft's +0x275 is set (by its
  constructor, 0x4ae66d) and it isn't docked (0x4864d0): `repairRate` a
  second, at most what its systems lack, shared among them by what each
  lacks (0x4a6930: nothing for a system at 0). The Borg's hull's
  share is boosted by the energy (class +0x24c); STL12 has none. Checked
  by the hulls compared through the fight, the repair between hits in
  them.

### Death

A craft's death (0x4ae260) sets it dead (+0x14f) at once, counts it out
of its team, and stops its systems (vfunc +0x134, 0x4a5cb0: each but the
hull damaged by its most). The craft's update then begins its dying the
next cycle (vfunc +0x124, 0x4a9400: +0x39e, the explosion's time at
+0x334 from [0x739590], 3 seconds); each cycle after takes the cycle's
seconds from it while any is left (0x4a9480), and the cycle it has none
it is removed (0x4a97b0, through vfunc +0x10, 0x4a6420), gone from the
lists at the next cycle's sweep ([native-game.md](native-game.md#destroyed-and-gone)).
Traced on 1.0: an ambusher hit to its end at pass 7,253 (`+0x144` false
from 7,254), its three seconds run down by the cycles' from 7,255, and
gone by the next objects traced, at 7,300; the pass of its removal isn't
in the trace.

### The teams' strengths

Every 200th pass of the mission's update (0x403fb0, from 0x41059f, its
counter at +0xd0; the first at pass 1), before the missions' pass,
0x4036c0 sums each team's crafts' hulls' most (0x4a6790, 0 without a
hull), in the crafts' list's order ([0x7889e0]), the dead with them
until they're removed, leaving out those with +0x43c set, id 0 and
starbases; into `strength_team_1` to `strength_team_8` (the getters
`+0x050` to `+0x06c`), the total and each team's count, then the allies'
sums. The pass after, the moons'. Traced on 1.0: team 1's 2800.0002
from pass 1, team 8's 50,080 at 1, 28,600 at 201 and 0 at 1,801, team
2's 2640.0003 (the three ambushers) at 3,801.

### The weapons' definitions

A weapon of a craft's is its `weapon1` and on, read by `WeaponClass`
(0x63aadf to 0x63b1ef): `fireArc` (+0x338, 40 unless given), `range`
(+0x344), `shotDelay` (+0x3d4), `weaponDamage` (+0x340, 3),
`hitChance` (+0x348), `ordName` (+0x14, its shot's definition) and
`weaponType`; a `cannon` fires beams (`Phaser`) or, its shot's class
`pphaser`, pulses (`PulsePhaser`), a `launcher` torpedoes. A beam's
damage (0x5e0b50) is the weapon's times `cfg_phaserDamageMultiplier`
and one more than its seconds held times
`cfg_phaserIntensityDamageModifier`, then by how far its target is
over its range squared: under a quarter `cfg_damageDistanceFull`, a half
`cfg_damageDistance3quarter`, three quarters `cfg_damageDistanceHalf`,
else `cfg_damageDistanceQuarter`. A pulse's (0x5e2c70) is the weapon's
times one less its distance squared, less the target's radius, over its
range squared. Traced: the ambushers' pulses' 1.1 on the Enterprise,
0.13475 to its hull (1.1 × 0.35 × 0.35: it has no shields); the
Enterprise's beam's first 1.946, 1.462 to 15.6 as it is held.

Every hit, traced, is also weighed by the weapons system's level
(`weaponsLevel`) over 2000 as `cfg_weaponDamageWeight` (0.5 in
config.cfg) weighs it: the ambushers' (200) pulses of `weaponDamage`
2 hit for 1.1 and their torpedoes of 30 for 16.5, 0.55 of them,
wherever the Enterprise is (inferred from those two figures: where the
program weighs them isn't found). `weaponType` is `phaser` (0),
`photon` (1) or `special` (2, +0x31c, 0x63afdd), as a tractor beam's;
`numberOfPhaserBeams` (the weapons system's class's +0x4c, 1 unless
given, 0x494871) is how many beams it holds at once: the Enterprise's
held one at a time (traced), of its five banks.

How often a beam hits, how a torpedo flies and is aimed, and the hit
chances' rules (the program's accuracy settings) aren't traced: the
pulses' 1.1 traced at every distance doesn't fall off as 0x5e2c70's
rule would have it, which is kept.

### The slots

| Slot | Method | What | How sure |
|---|---|---|---|
| `+0x174` | 0x4092e0 | a craft's shields' system: -2 for no live craft or no shields, -1 with its health gone, 0 disabled, else its health's share (x87) | read |
| `+0x180` | 0x409350 | the same, but its hit points' share, 0 while down | traced: 9,434 calls on 1.0, within 0.5 |
| `+0x178` | 0x4093e0 | a craft's hull's share: 0 for no live craft, 1 for none | traced |
| `+0x1a0` | 0x40ca40 | (id, fraction): a live craft's engines set to the share of their most, as `+0x1b0` sets the hull; no answer | traced: three calls just after the ambusher dies (7,255 on 1.0) |
| `+0x1b0` | 0x40cb80 | (id, fraction): a live craft's hull set to the share of its most, by damage or repair (0x40ca70); its st(0) left, no answer | read: STL12's ambush doesn't call it |
| `+0x5e4` | 0x40d040 | a live craft's AI's target (its mode's table, +0x4c); 0 for none | traced: the player's target from F (3 calls) |
| `+0x5e8` | 0x40d0f0 | an object's sphere's radius (its node's +0x44 +0xc); 0 for one not there or dead | read |
| `+0x5fc` | 0x40aee0 | (team, flag): whether a team's crafts take damage, all nine under 0 | traced: the ambushers' hits passed over and taken at the program's passes |
| `+0x618` | 0x40b0f0 | (id, n): a live craft's byte +0x396 (AL) | traced: 0 throughout |

## In Reluva

- `combat.h` has the settings (`CombatSettings`, `readCombatSettings`:
  config.cfg's then myconfig.cfg's over the program's defaults), the
  generator (`ProgramRandom`), a system (`ShipSystem`), the shields,
  the definitions (`readCombatDefinition`, `WeaponDefinition`), a craft's
  state (`CraftCombat`, `makeCombat`), the hit (`takeHit`), the recharge
  and repair, and the weapons' damage (`beamDamage`, `pulseDamage`).
- `World::hit` takes a hit as Craft's +0xd4 does, keeping each in
  `hitsTaken()`; `World::kill` is the death; `World::step` runs each
  craft's part (dying, the shields and repair, its weapons) before its
  flight, then the hits its weapons dealt. `Game` counts the strengths
  and answers the slots above.
- **The weapons are Reluva's**: a craft fires at its target
  (`CraftCombat::target`: the player's from F on an enemy's craft, as
  `+0x5e4` gives it; an AI's craft's what it attacks, [ai.md](ai.md))
  while it holds them on (the left button in flight,
  `fire_primary_mouse`; an AI's attack holds every one on), each weapon
  in its arc and range when its delay is gone, no more beams than its
  `numberOfPhaserBeams`, its special ones not at all, hitting by its
  hit chance from Reluva's own random numbers; a beam hits every cycle
  it's held, a pulse or torpedo flies straight at its speed and hits on
  reaching the target's sphere; each hit weighed by the weapons' level.
- `reluva-tool stlegacy play -hosted-hits` gives the native crafts the
  hosted trace's hits instead, each at its pass after the world's step,
  drawing from the program's state as it was; the native weapons deal
  none then.
- `reluva-tool stlegacy duel <game folder> <craft> <craft>` sets two of
  the game's crafts 300 apart, facing each other, firing everything,
  until one is gone: how each is left, and a hash of the hits.
- The interface's trace has the hits (`hit`), the deaths (`died`) and
  the crafts' hulls and shields at the passes the objects are traced
  (`hull`), and the comparison counts them
  ([native-game.md](native-game.md#the-interfaces-trace)).
- A craft flown by the player's keys isn't spared, nor left out of the
  strengths, though the native game takes their flight to be the
  program's +0x43c: what the program's +0x43c is to the hull isn't
  traced ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

### STL12's ambush

The hosted run's script (`tests/engines/stlegacy/data/runs/stl12-trace.txt`)
goes on past the ambushers' spawn: the pointer on the nearest, F, and
the left button held for eight seconds at a time until it is dead and
the others have left. Compared pass for pass with the program's hits
given the native crafts (`-hosted-speech -hosted-hits`), the game-files
test's `trace` step records the hits, the deaths and the crafts' hulls
and shields at every 50th pass:

| | 1.0 | 1.1 | 1.2 |
|---|---|---|---|
| The ambushers spawned, damage off | pass 3,781 | 3,279 | 3,483 |
| Damage on again (`+0x5fc`) | 4,123 | 3,576 | 3,797 |
| Hits, all the program's, the same natively | 1,704 | 1,984 | 2,395 |
| of them the Enterprise's on its target | 704 | 777 | 886 |
| The target's death, the same pass natively | 7,253 | 7,233 | 8,132 |
| Hulls compared, all within 0.5 | 1,348 | 1,214 | 1,331 |
| The furthest apart | 0.001 | 0.001 | 0.001 |

The ambushers' hits on the Enterprise wear its hull to 2,632 of
2,800 on 1.0 (it has no shields); the mission then removes the other
two (`+0x370`, at 7,335 on 1.0) as they retreat.
Fought by the native AI and its own weapons instead, see
[ai.md](ai.md#stl12s-ambush): with the AI's draws given the program's
states, the ambusher dies at 7,113 on 1.0 of 500 native hits; with its
own, nothing is hit.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0, by a linear
  disassembly, at the addresses above; 1.1's and 1.2's hit (0x4aaff0,
  0x4ab5c0), hull damage (0x4a5800, 0x4a5e10) and generator found by
  their code, the fields the same. The hosted program run in the
  interpreter with its blocks probed, on 1.0: the hit's words and the
  generator's state at each hit, the systems' fields each pass, the
  death's and removal's calls.
- **How it was checked:** the hosted trace's hits given the native
  crafts on 1.0, 1.1 and 1.2 (above, and in TESTING.md);
  `stlegacy.unit.combat` works each part by hand from made-up inputs:
  the generator's steps, a system's damage and repair, hits with their
  draws, the recharge, the repair, the weapons' damage, a duel to its
  death and removal, and the trace's lines; `stlegacy.unit.game` the
  slots and strengths.

## Open questions

- What +0x43c is: it spares a hull its damage and leaves a craft out of
  the strengths, and the native game takes it for the keys' direct
  control.
- The weapons in flight: a beam's hits' rate, the torpedoes' flight and
  aim, the hit chances (the accuracy settings), the AI's choice of them
  (0x445240), and where the weapons' level weighs the hits.
- The multiplayer game's team modifiers, the Borg's boost, the systems'
  segments, a craft's energy other than a third, and docking's effect
  on repair: none is in STL12's fight.
