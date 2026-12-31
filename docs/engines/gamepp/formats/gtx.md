# Game++: texts (`.gtx`)

> **Status:** decoded · **Code:** `src/engines/gamepp/formats/text.cpp` · **Checked on:** US retail 1.0, all 191 files · **Confidence:** confirmed unless marked

## Overview

What the game shows in words: names of units and buildings, briefings,
subtitles, menus. A file is a list of texts, 5,584 in all, each with a
name and a number.

## Layout

All numbers are little-endian, 4 bytes each.

| Size | Field |
|---|---|
| 4 | N, how many texts |
| 4 | S, how many bytes they take |
| 28 × N | Their records |
| S | The texts, one after another, each ended by a NUL, in Windows-1252 *(inferred)* |

A record:

| Size | Field |
|---|---|
| 16 | Name, ended by a NUL; what's after that is left over |
| 4 | Where the text starts, from the first one |
| 4 | Its length with the NUL, and one more |
| 4 | Its number |

## In Reluva

`readText` reads a file, and the data viewer shows it.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** in all 191 the sizes add up to the file's, each
  text starts where the one before ends, and ends in a NUL.
  `gamepp.gamedata.contents` keeps the counts, and `gamepp.unit.text`
  tries made-up ones, whole and damaged.
- **Confidence:** confirmed.
