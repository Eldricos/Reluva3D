# Game++: properties (`info.pro`, `enumset.pro`, `dataset.pro`)

> **Status:** partial · **Code:** `src/engines/gamepp/formats/text.cpp` · **Checked on:** US retail 1.0, all 2,040 files · **Confidence:** confirmed unless marked

## Overview

Text files beside the project's other ones. A folder's `info.pro` says
what it is; an enumeration's `enumset.pro` lists its options; three
folders of files have a `dataset.pro`.

## Layout

Lines end in CR, LF.

### `info.pro`

One property after another, each a line with its name, a number for the
kind of its values *(inferred)* and how many lines they take, then those
lines.

| Property | |
|---|---|
| `id` | The object's: three numbers `a b c`, together a × 2²⁰ + b × 2¹⁰ + c |
| `inheritID` | Its parent's. The first numbers can be 0, for the object's own *(inferred)* |
| `bootThread` | The thread it starts with, or the state, by the number of its name in the script |
| `eventListID` | The events it answers |
| `enumID` | An enumeration's number, which the scripts' lines give |
| `flags`, `buildGroup`, `common`, `classID`, `depend`, `dataID`, `resourceID`, `leaveAsFiles` | Not worked out |

### `enumset.pro`

A line with an option's name, then one with its number, for each.

### `dataset.pro`

The names of the folder's files, a line each. Not needed: the archive has
the files themselves, but for four sounds the list names and it lacks.

## In Reluva

`readProperties` and `readEnumeration` read the first two. The scripts'
listing takes its enumerations' names from them
([code-bin.md](code-bin.md)). Nothing reads `dataset.pro`.

## Sources and checks

- **Where the facts come from:** the files, and the scripts, whose lines
  have the same ids.
- **How it was checked:** all 2,019 `info.pro` and all 18 `enumset.pro`,
  with 603 options, are read to their last line.
  `gamepp.gamedata.contents` keeps the counts, and `gamepp.unit.text`
  tries made-up ones, whole and damaged.
- **Confidence:** confirmed unless marked.

## Open questions

- The properties not worked out.
