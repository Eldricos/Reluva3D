# Knights of the Old Republic: an area's sounds

> **Status:** partial · **Code:** `src/engines/odyssey/game/area_sounds.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `ambientmusic.2da`, `ambientsound.2da`, and `end_m01aa`'s `m01aa.git` with its 15 sound templates · **Confidence:** the fields confirmed in the files and read as the code reads them (from the code); how they're played guessed

## Overview

An area plays music, an ambient loop, and the sounds its GIT places:
some loop where they are, the hum of a console; others play now and
then, sparks or a ship's hull straining, each from a list.

## How it works

### The area's own

The GIT's `AreaProperties` struct names rows of two tables, as the
program reads them (0x5c6276 to 0x5c63c7) *(from the code)*:

| Field | In `end_m01aa` | What |
|---|---|---|
| `MusicDay`, `MusicNight` | 2, 2 | Rows of `ambientmusic.2da`: 2's `resource` is `mus_theme_sith` |
| `MusicBattle` | 32 | `mus_bat_sithbs`, with the stinger `mus_sbat_sithbs` |
| `MusicDelay` | 5000 | Milliseconds |
| `AmbientSndDay`, `AmbientSndNight` | 32, 32 | Rows of `ambientsound.2da`: 32's `resource` is `al_en_starforge` |
| `AmbientSndDayVol`, `AmbientSndNitVol` | 86, 86 | Their volume |
| `EnvAudio` | 12 | The surroundings' echo, by its name *(inferred)* |

The music and the ambient loop are in `streammusic/`.

### Placed sounds

The GIT's `SoundList` gives each sound's place (`XPosition`,
`YPosition`, `ZPosition`) and template, a UTS, whose fields the program
reads at 0x5c5396 to 0x5c5f91 *(from the code)*:

| Field | What |
|---|---|
| `Active` | Played at all: `end_m01aa`'s three rumbles have 0 |
| `Looping` | One sound played over and over, as `computerloop` (`al_el_consolebed`) and `steamloop` (`pl_steamloop`) |
| `Continuous` | Played again after each interval: all the others but the rumbles |
| `Positional` | Heard from where it is; `alert`, `shipattacksingle` and `shipstrain` have 0 |
| `Random`, `Sounds` | The list of WAV files, taken at random or in turn |
| `RandomPosition`, `RandomRangeX`, `RandomRangeY` | Played anywhere within the range each way: `shipattacksin001`'s 10 by 20 |
| `Elevation` | Metres above the place: 1 or 1.5 |
| `MinDistance`, `MaxDistance` | 1 or 2, and 10, 20 or 30 |
| `Interval`, `IntervalVrtn` | Milliseconds: a broken door's 500 and 250, a ship's attack's 15,000 and 5,000 |
| `Volume`, `VolumeVrtn` | 72 to 127, out of 127, the most there *(inferred)*; 0 or 20 |
| `PitchVariation`, `Priority`, `Hours`, `Times` | 0.3 for the ship's attacks; 5 to 22; 0; 3 in all |

The loops are in `streamsounds/`, which the program opens by path, not
through the containers (0x5d95e0, [search-order.md](../research/search-order.md));
the others are in `sounds.bif`.

## In Reluva

- `AreaSounds` (`game/area_sounds.h`), started as the area is played
  and kept up as the camera moves: the day's music, looped at once
  without `MusicDelay`, and the day's ambient loop at its volume, the
  program's hour not being kept yet *(guessed)*.
- Each active placed sound that loops plays from the start; the others
  play after their interval, one of their sounds at a time, then, if
  continuous, again after the interval, counted from the end of the one
  before. The interval and volume vary at random by up to their
  variations, and a random place is anywhere in its range *(guessed)*.
- A positional sound is full to its `MinDistance` from the camera and
  silent from its `MaxDistance`, falling evenly between, and panned by
  how far it lies across the view; its volume out of 127 is the mixer's
  out of its most *(guessed)*.
- Not yet: night, battle music, `EnvAudio`'s echo, pitch variation,
  priorities, `Hours` and `Times`, and scripts that start or stop sounds.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x5c5396, 0x5c6276,
  0x5d95e0); the game's files above.
- **How it was checked:** `odyssey.unit.sounds` reads a GIT's
  properties and a sound with its UTS, and checks the loudness by
  distance; the game-files test's `enter` step records what the mixer
  plays; `reluva-tool odyssey mainmenu ... key ms:30000` counts the
  Endar Spire's sounds: 8 at once, the music, the ambient loop and the
  six loops, and 264 in 30 seconds. Not listened to beside the game.

## Open questions

- How the program's loudness falls with distance, and what a volume of
  127 is.
- Whether an interval is counted from a sound's start or its end.
- What `MusicDelay`, `Times` and `Hours` do.
