# SimCoaster: the particle library (`.plb`)

> **Status:** partial · **Code:** `src/engines/tpw/formats/plb.cpp` · **Checked on:** the US release's one library, `Data/Particle/Tp2.plb` · **Confidence:** inferred unless marked

## Overview

The game's particle effects (sparkles, smoke, fireworks, music notes,
fumes) are described in one file, `Particle/Tp2.plb`, 35,704 bytes: 105
effects, each a record of parameters with its name. Scripts and settings
start them by their number: a speaker's script plays 36, "Notes"
(`EVENT 2 1 36`); a cleared obstacle's 92, "BigSmokePuff"; the swamp's
settings name 81, "Create3", and 77, "Destroy3"
(`Info.CreateParticleEffect`, `Info.DestroyParticleEffect`).

## Layout

All numbers little-endian.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | How many effects: 105 |
| 0x04 | 4 | A record's size: 320 |
| 0x08 | 320 each | The effects, by number from 0 |

Then 2,096 bytes not worked out, with names in them (`Coll`, `Coll2`,
`UIAttr`, `UIRepel`, `KeyAttr`, `UiBigRepel`, `Tornado`): colliders and
attractors, it seems *(guessed)*.

### An effect

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 × 54 | Its parameters, by word: not all worked out; those that are below |
| 0x20 | 4 | Word 8: a particle's size *(guessed)*: FW1explosion's small sparkles 6, Upgrade's large stars 30, BigSmokePuff 10 |
| 0x44 | 4 × 3 | Words 17 to 19: how far apart its particles are born, across x, y and z *(guessed)*: FW1explosion 3 each way, Upgrade 873, LaserRing and GoldSparkles 312 and 310 across but little or none up |
| 0x5C | 4 | Word 23: how fast they fly off *(guessed)*: FW1explosion 125, which bursts outwards in the recording; Upgrade 0, a cloud that stays |
| 0x74 | 4 | Word 29: how long a particle lasts, in milliseconds *(inferred)*: the front end's sparkles, 3,000, last about 3 seconds in the recording |
| 0x78 | 4 | Word 30: how many particles a burst *(guessed)*: never 0; FW1explosion 90, Upgrade 40, Notes 100 |
| 0x94 | 4 | Word 37: the particles' animation in the particle sprite, low half, and its number of frames, high half *(confirmed)* |
| 0x98 | 4 | Word 38: another effect's number, or -1 *(guessed)*: Twinkle's is 84, Twinkle2; Firework2's 7, Explode3; Volcano's 29, CoasterSparks |
| 0xB4 | 4 | Word 45: with word 46 at 1, a follow-on effect set off with this one *(guessed)*: FW1explosion's and LaserFWexplode's 63, LaserRing; Destroy1 to 3's 83, Twinkle; Destroy4's 85, TwinkleSm; ExplodeFirey's 5, Explode2 |
| 0xB8 | 4 | Word 46: 1 where word 45 is a follow-on (8 effects); 0x10000 on 7 others, where word 45 is a small number (MessageTag1's 3, KeyPuff's 5), not worked out |
| 0xD8 | 4 × 16 | A particle's colours over its life, first to last: A, R, G, B from the top byte down |
| 0x118 | 40 | Its name, as "FW1explosion" |

### Their pictures

The particles are drawn from the sprite
`esprites/Generic/Particles/Spr_pa` ([sprites.md](sprites.md)): word
37 names its animation and how many frames it has, and every effect's
frame count, in all 105, is that animation's own *(confirmed)*. Animation
12, frames 70 to 85, is the four-pointed stars of the sparkles, Upgrade
and the twinkles; 13 a blue icy splash; 14 a white flare; 11 smoke; 9
and 5 fire.

Effect 0 is "NULL"; 101 to 104 have no name. Among them: 1 "Sparks",
19 "BeamUp", 36 "Notes", 60 "FW1explosion", 67 "GoldSparkles", 83
"Twinkle", 89 "Upgrade", 92 "BigSmokePuff".

## In Reluva

`ParticleLibrary` (`src/engines/tpw/formats/plb.cpp`) reads the effects'
names, colours, the particles' lifetimes, sprites, numbers, sizes,
speeds, spreads and follow-on effects and their other words, for the front end's effects
([front-end.md](../systems/front-end.md#the-effects)).
The unit tests (`tpw.unit.formats`) read a library built in the test.

## Sources and checks

- **Where the facts come from:** the file; the effects' numbers set
  beside the scripts' `EVENT 2` instructions and the settings that name
  them (the speakers' 36 "Notes", the obstacles' 92 "BigSmokePuff").
- **How it was checked:** the front end's sparkles drawn from it, set
  beside the recording; word 37's frame counts against `Spr_pa`'s
  animations; the guessed words by which effects have large, small,
  still or flying particles, and by Reluva's drawing set beside the
  recording.

## Open questions

- The other parameters, and the units of size, speed and spread:
  Reluva's are set so the front end's particles look the recording's
  size.
- What word 38's effect is for (a trail its particles leave, perhaps),
  and when a follow-on goes off: with the effect, as Reluva has it, or
  as its particles die. The front end's bursts come every 200 ms, so
  the recording can't tell.
- What the bytes after the records are.
