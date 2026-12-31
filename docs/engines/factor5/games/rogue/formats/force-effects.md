# Rogue Squadron 3D: the force feedback effects (`BUNDLE.003`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/force_effects.cpp` · **Checked on:** English 1.3, the one file · **Confidence:** confirmed unless marked

## Overview

26 effects in 6,149 bytes, made with Immersion's tools and loaded by
their library, `IFORCE2.DLL`, which makes DirectInput effects of them. The
name is a bundle's, but [it isn't one](bundle.md). When the game plays
each is on [force-feedback.md](../systems/force-feedback.md).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `ifpr` |
| 4 | 4 | How many effects: 26 |
| 8 | | The effects, one after another |

An effect, its texts each ending in a zero:

| Size | Field |
|---|---|
| 4 | The effect's size, this field included |
| | Its name, by which the game asks for it |
| | Its type |
| | Empty in all of them: perhaps what it's part of *(guessed)* |
| 4 | The size of the next field, with this one |
| | Settings that link effects: `ID`, a GUID; and for a compound `ContainedObjects` |
| | The rest of its settings, to the effect's end |

A setting is two texts: its name, and its value. Numbers are written out
in decimal.

### The types

| Type | How many | Made as |
|---|---|---|
| `Periodic` | 13 | A vibration, by `Waveform`: 0 a sine, 1 square, 2 a triangle, 3 and 4 a sawtooth up and down |
| `Vector Force` | 7 | A constant push |
| `Compound` | 4 | The effects whose `ID`s `ContainedObjects` lists, with `;` between them |
| `Ramp` | 1 | A push that changes evenly |
| `Spring` | 1 | A pull to the middle |

### The settings

Levels go to 10,000; times are microseconds; directions are hundredths of
a degree clockwise from the top. What's made of each, and the value for one that's
left out, is by `IFORCE2.DLL`'s code *(from the code)*:

| Setting | What it says | Left out |
|---|---|---|
| `Magnitude` | The strength | 5000 |
| `Direction` | Where it comes from | 0 |
| `Duration` | How long | For ever |
| `InfiniteDuration` | Not 0: for ever | 0 |
| `Period`, `Phase`, `ValueOffset` | A vibration's | 1,000,000; 0; 0 |
| `AttackLevel`, `AttackDuration` | The strength it starts at, and the time to its own | 0; 100,000 |
| `FadeLevel`, `FadeDuration` | The same at its end; none for one that lasts for ever | 0; 100,000 |
| `MagnitudeChange` | A ramp's: from half of it below `Magnitude` to half above, 10,000 at most | 0 |
| `Gain` | The strength of the whole | 10,000 |
| `TriggerButton`, `RepeatInterval` | The button that plays it, -1 for none | -1; 0 |
| `Axes` | A spring's: 0 is X, 1 is Y, 2 is both | 0 |
| `Offset`, `DeadBand` | A spring's middle, and how far around it nothing pulls | 0 |
| `PosCoefficient`, `NegCoefficient`, `PosSaturation`, `NegSaturation` | How hard it pulls on each side, and at most | 10,000 |

A spring's second axis has the same settings with a 2 after them. A ramp
also has `StartLevel` and `EndLevel`, which the library doesn't read; they
agree with the other two.

## In Reluva

`factor5::parseForceProject` reads the file, refusing one whose sizes
don't add up, and `host/force_library.cpp` makes the effects, by the
table above. A compound in a compound, a spring with an `Axes` of 3 and
the library's other types (`IFORCE2.DLL` has walls and textures too)
aren't made: the file has none.

## Sources and checks

- **Where the facts come from:** the file's bytes, and the code of the
  `IFORCE2.DLL` the game comes with.
- **How it was checked:** the 26 effects end where the file does, and
  every compound's parts are in it. `factor5.unit.forces` reads a file
  built in the test, whole, cut short at every byte and damaged.

## Open questions

- What the third text is for.
