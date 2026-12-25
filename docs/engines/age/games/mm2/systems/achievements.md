# Midtown Madness 2: achievements

> **Status:** partial · **Code:** `src/engines/age/game/progress.*`, `src/engines/age/game/play_files.*`, `src/engines/age/game/race_screen.cpp`, `src/engines/age/achievements/mm2.ini` · **Checked against:** the game's own files · **Confidence:** Reluva's own unless marked

## Overview

What Reluva reads of a driver's progress for
[its own achievements](../../../../../common/achievements.md), and what
fair play refuses. The game has none itself. Its program is encrypted
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-program)), so the
rules a race is judged by are Reluva's reading of the game's files
([races.md](races.md), [crash-course.md](crash-course.md)).

## How it works

### The driver's record

From the current driver's [record](record-and-unlocking.md). They always
have a value. `<city>` is `sf` or `london`.

| Fact | What it is |
|---|---|
| `<city>.blitz`, `<city>.circuit`, `<city>.checkpoint` | How many of the city's 10, 10 and 12 races were won, at either level. A Blitz finished in time is won |
| `<city>.professional` | How many of its 32 were won at Professional |
| `<city>.lessons`, `<city>.final` | How many of its 13 Crash Course lessons were passed, and 1 once the last was |
| `lessons` | Both cities' lessons |
| `garage.cars` | How many of the eight locked cars are open |
| `garage.paint-jobs` | How many of the twelve locked paint jobs are |

The garage's are counted by an Amateur's rules, which a Professional's
results meet too.

### The race being driven

From the first step of a race, a lesson or a cruise until the next one.

| Fact | What it is |
|---|---|
| `race.kind` | 0 Blitz, 1 Circuit, 2 Checkpoint, 3 a lesson, 4 a cruise, 5 San Francisco's [stunt](cruise-and-stunt.md) |
| `race.london`, `race.professional` | 1 in London; 1 at Professional |
| `race.weather` | As the race files have it: 3 is rain |
| `race.traffic` | The traffic's density, in hundredths |
| `race.opponents` | How many started |
| `race.car` | The player's car, by the numbers [below](#the-cars) |
| `race.finished` | 1 once the race is finished, the lesson passed or the stunt done, if it counts: a race in changed conditions doesn't, as for the record |
| `race.place` | The player's place once finished, 1 first; 0 before |
| `race.time-left` | A Blitz's whole seconds left; no value once they're gone, or in another race |
| `race.touches` | Times the car ran into traffic or the police, or they into it |
| `race.damage` | The car's damage in hundredths of what wrecks it, rounded up, so 0 is none at all |
| `race.put-back` | Times the car was put back on the road after falling out of the city |
| `race.top-speed` | The highest so far, in mph |
| `race.longest-jump` | The longest so far, in thousandths of a second: upright, moving at 5 m/s or more, with no wheel on the ground, and landed on one |
| `race.short-of` | The stunt's: metres to the end of the pier |
| `chase.state` | 0 no chase, 1 the police are after the player, 2 the last chase was lost, 3 they won: a bust, a wreck, or the car put back while they chased |
| `chase.cars` | The most cars after the player at once in that chase |

### The cars

| Number | Car | Number | Car |
|---|---|---|---|
| 1 | VW New Beetle | 11 | Double-Decker Bus |
| 2 | Ford Mustang GT | 12 | Freightliner Century |
| 3 | Ford F-350 | 13 | Audi TT |
| 4 | Cadillac Eldorado | 14 | New Mini Cooper |
| 5 | Ford Mustang Fastback | 15 | Light Tactical Vehicle |
| 6 | London Cab | 16 | Aston Martin DB7 Vantage |
| 7 | Mini Cooper Classic | 17 | VW New Beetle Dune |
| 8 | Ford Mustang Cruiser | 18 | Panoz GTR-1 |
| 9 | Panoz Roadster | 19 | American LaFrance Fire Truck |
| 10 | City Bus | 20 | VW New Beetle RSi |

### When they're read

After each step of a race, once its result is in the record. Not while it
is paused, in a replay, or in a multiplayer game. Choosing another driver
earns nothing they had already done.

### Cheats

- **The original's:** none is in its help, its readme, its texts
  (`mmlang.dll`) or the shortcuts its setup makes, whose options are for
  the movie, the sound and the video card. The program can't be read, so
  one typed into it could be missed; Reluva wouldn't have it. *(inferred)*
- **Reluva's:** **U** in the menus opens every race, car and paint job.

## In Reluva

In a fair session:

- **U** does nothing, and the menus don't offer it;
- a race stopped to watch its instant replay has to be taken up where it
  was left. If the replay ended up anywhere else, as it can when an option
  that changes the driving was changed on the way, the race isn't recorded
  and earns nothing, and its results say so;
- changed files, below, are refused at the start.

The options stay the player's: automatic reverse, steering, pedestrians
and the full-screen map, which stops a race alone, are the game's own. A
cruise's conditions can always be changed, as in the game, and its chases
count in any.

The set is `mm2.ini`: 32 achievements. One is for the stunt, which is
[Reluva's addition](cruise-and-stunt.md) from the game's unused files.

### The files that decide how the game plays

| Kind | Files |
|---|---|
| Archives | Every `.ar` in the game's folder: the release has four. The game's files are read from all of them, by name |
| Folders beside the archives | None. Files there are read before the archives', so any in a folder the archives have too (`tune`, `race`, `city`...), or over a file of theirs, is refused, even a picture or a sound |

Others beside them, such as the original's saved drivers, don't matter.
One release is known, the English one; its CD's `GAME` folder and an
install have the same archives. `reluva-tool age play-files <game folder>`
prints a copy's digests.

## Sources and checks

- **Where the facts come from:** Reluva's own race and record; the lists
  of races, cars and unlocking are the game's
  ([record-and-unlocking.md](record-and-unlocking.md)).
- **How it was checked:** the `age.unit.achievements` tests, whose made-up
  races earn the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `play-files`,
  `progress` and `fair`, where a car that drives itself wins a London
  Checkpoint race and does the stunt.
  `reluva-tool age race` runs any race that way. In December 2026, in the
  program itself, **U** opened everything in an ordinary session and did
  nothing in a fair one, and a copy with a car's file added to `tune` was
  refused. No achievement was earned there.
- **Confidence:** the files are the game's own; the judging is Reluva's.

## Open questions

- No person has earned the set by playing yet, and its points are a guess
  at how hard each is. The car that drives itself is too careful for a
  Blitz or most races, so whether each can be won at Professional is only
  for a player to say.
