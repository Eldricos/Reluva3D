# Platformer: best times (`times.txt`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/times.cpp`, `src/engines/platformer/frontend/game.cpp` · **Checked on:** the unit tests' and the engine test's files · **Confidence:** Reluva's own

## Overview

The best time each level has been finished in, at each difficulty, for a
game: shown on the Level Done window, the status window and the world
map's entrances ([front-end.md](../systems/front-end.md#level-times)).
It's in the game's save folder, with its saved games and high scores
([sav.md](sav.md#overview)), never in the game's own folder. A game of
episodes keeps one to each episode, `times-<id>.txt`, laid out the
same, its levels' files those of the episode's folder; the first reads
`times.txt` till it has its own ([sav.md](sav.md#episodes)).

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)): a comment line, then
a section for each difficulty with a time kept, `[easy]`, `[normal]` and
`[hard]`, each with a line for each level, `<level file>=<ticks>`: the
level's file in `levels/` and its best time in the game's ticks, 60 a
second.

```ini
# The best times of a Reluva platformer game's levels: <level file>=<ticks, 60 a second>.
[normal]
caves.lvl=5321
meadow.lvl=2874
[hard]
meadow.lvl=3410
```

The sections are written in that order, the levels in each by their
files' names, a section with no time left out.

## Behaviour

A file that can't be read as sections (or of over a megabyte) is taken
as no times at all; so is a missing one. A line that isn't `<file>=<ticks>`,
a file that isn't a plain file name (one with a folder in it), a time of
0 or of more than a hundred hours (21600000 ticks), and a section that
isn't one of the three, are passed over. A level twice in a section
keeps the better time.

A level finished is written into the file only when its time beats the
one kept, or there's none; a game helped by Lives Never Run Out writes
none. The file is written whole, to a new file and then put in place.

## In Reluva

`parseBestTimes`, `writeBestTimes`, `BestTimes::record` and `timeText`
(`src/engines/platformer/formats/times.cpp`); `Game` reads the file as a
game opens, and again as an episode is begun, and writes it when a time is kept
(`src/engines/platformer/frontend/game.cpp`).

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` (best times) shows
  times as the game does, keeps a time only where it's better, refuses
  levels, times and difficulties there aren't, writes times and reads
  them back the same, writes the text above exactly; the engine test's
  `episodes` case keeps the first episode's time in its own file, and
  finds none in the second's, reads a file with
  lines it can't read among those it can, and takes damaged files as
  none; the engine test (`best times`, `level done`, `endless lives`)
  finishes levels and sees the file written, a time replaced only when
  beaten, and none kept with Lives Never Run Out.
