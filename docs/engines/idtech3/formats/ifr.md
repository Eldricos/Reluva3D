# id Tech 3: Immersion Studio force feedback projects (`.ifr`)

> **Status:** decoded · **Code:** `src/engines/idtech3/formats/ifr.cpp` · **Checked on:** Jedi Outcast 1.03's 79 files in `assets2.pk3` (December 2026) · **Confidence:** the layout confirmed; the values' defaults and meanings from the code (`IFC22.dll`, which 1.03 ships) unless marked

## Overview

Immersion Studio 4.1 saved force feedback effects in projects of this
kind, and Immersion's library (`IFC22.dll`, "Immersion Foundation
Classes" 2.2) plays them. Jedi Outcast's single player uses them from
patch 1.03: `fffx/joystick/`, `fffx/ifeel/` and `fffx/zmouse/`, one set
for each kind of device, with the same files in each.

A project holds named effects. Each of Jedi Outcast's is a compound of
one to a few periodic forces started together, named after the sound it
goes with (`saberon`), and its parts are named after it (`saberon #1`).

## Layout

Little-endian.

| Offset | Size | |
|---|---|---|
| 0 | 4 | `ifpr` |
| 4 | 4 | u32 how many records |
| 8 | | the records |

A record is:

| Size | |
|---|---|
| 4 | u32 its size, counting these 4 bytes |
| | its name, ending in 0 |
| | its type, ending in 0 |
| 1 | 0 |
| 4 | u32 the size of the first value pairs, counting these 4 bytes (`ID`, and a compound's `ContainedObjects` before it) |
| | pairs of strings, each ending in 0, to the record's end: a value's name, then the value |

Values are written as text, numbers in decimal. Every record has an `ID`,
a GUID in braces (`{879FE952-F03B-4409-A84B-8ACEB1773C6C}`), and a
compound lists its parts' IDs in `ContainedObjects`, separated by `;`.

The types in Jedi Outcast's files: `Info` (the first record, `File
Info`: Immersion Studio's version, who made the file and when), 1,280
`Periodic`, 703 `Compound` and 730 `Sound`.

## Behaviour

- **Sounds** name a `.wav` (`SoundFileRelative`, `SoundFile`) for
  Immersion Studio to play with the effect while it's made. Every
  compound in Jedi Outcast's files has one. `IFC22.dll` knows no such
  type (its list of effect types, 0x1000edc0), so a compound plays only
  its periodic parts.
- **A periodic force** is DirectInput's: a wave, pushing along a
  direction, for a while. Levels run 0 to 10000 and times are in
  microseconds. Its values, with what `IFC22.dll` takes when one is left
  out:

  | Value | Default | Meaning |
  |---|---|---|
  | `Waveform` | 0 | 0 sine, 1 square, 2 triangle, 3 sawtooth up, 4 sawtooth down (0x1001123b, the GUIDs at 0x10021678 on) |
  | `Magnitude` | 5000 | the wave's height (0x10012201) |
  | `ValueOffset` | 0 | added to the wave, −10000 to 10000 |
  | `Phase` | 0 | where in the wave it starts, in hundredths of a degree |
  | `Period` | 1000000 | one wave's time |
  | `InfiniteDuration`, `Duration` | 0, −1 | until stopped if the first is 1, else for `Duration` (0x10011990) |
  | `StartDelay` | 0 | the wait before it starts |
  | `Direction` | 0 | the side the force comes from, in hundredths of a degree clockwise from north: 9000 is east, along +X (two axes, polar, 0x10011b20) |
  | `Gain` | 10000 | its own scale (0x10011303) |
  | `Iterations` | 1 | times it plays through |
  | `AttackLevel`, `AttackDuration` | 0, 0 | it starts at the level and reaches the magnitude after the time |
  | `FadeLevel`, `FadeDuration` | 0, 0 | it ends at the level, over that last time; not for an endless one (0x10011c20) |
  | `RepeatInterval`, `TriggerButton` | −1, −1 | none (0x10011950) |

  The library gives a force an envelope only when its attack or fade
  differs from the magnitude, so one with neither stays at its magnitude
  (0x10011c9e).
- `PosCoefficient`, `NegCoefficient` and their `2` versions (all 5000
  here) are written for every record, but no periodic force reads them:
  they belong to conditions, which these files don't have *(inferred)*.
- Jedi Outcast's values: periods of 1 ms to 1.95 s, two thirds under
  20 ms (a vibration, not a push); durations of 50 ms to 7.7 s, two
  thirds of them 500 ms or less; 120 forces give a direction, the rest
  come from north. 15 forces play through
  `Iterations` −1 times and 3 9999 times, which the game stops itself.
- A force can be played on its own by its name, as `shake` is (outside
  any compound in the joystick's and iFeel's `player.ifr`); 12 other
  parts are outside any compound, left over in the files.

## In Reluva

`parseIfr()` reads a project into its effects in the file's order, each a
list of periodic forces with the library's defaults filled in; a lone
periodic force is an effect with one part. A compound's sounds are left
out, as are effect types Jedi Outcast doesn't use. A file is refused if
it doesn't start with `ifpr` or a record runs past its end. How the
engine finds and plays them is in
[jk2's force feedback page](../games/jk2/systems/force-feedback.md).

## Sources and checks

- The layout from the files themselves: all 79 read, 1,983 effects and
  2,546 periodic parts, one compound with no parts (a test program over
  the files, December 2026); the unit test `idtech3.unit.formats`
  (`ifr`) builds one.
- The defaults and meanings from `IFC22.dll` 2.2 (1.03's, MD5
  `aa57c6dd0bf8ceb8b71c873b6b7cea3f`), the functions that read each
  value from a project, at the addresses above. The waveforms' GUIDs are
  the FEELit API's (Jedi Outcast's GPL release has its header,
  `code/win32/feelit/feelitapi.h`).
