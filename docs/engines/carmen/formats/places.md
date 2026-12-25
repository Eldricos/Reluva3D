# Carmen Sandiego: the places (`COUNTRY.DAT`)

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.1, all 48 places · **Confidence:** confirmed unless marked

## Overview

A place is a country in one of four eras. There are 48, each of 12
countries in every era: China, England, France, Holland, India, Italy,
Japan, Mexico, Peru, Russia, Spain and the USA.

| Era | Years |
|---|---|
| 0 | 400 to 1299 |
| 1 | 1300 to 1699 |
| 2 | 1700 to 1899 |
| 3 | from 1900 |

The years are the marks on the game's travel chart; the years in every
place's treasures fall within them.

## Layout

`COUNTRY.DAT` is a [resource file](dat.md). Place p, from 0 to 47, has the
nine resources from 1000 + 100 p:

| Id | What |
|---|---|
| + 0 | the place: `u8` era, `u8` a number from 0 to 4, then the country's name, ending in 0 |
| + 1 | its [palette](pictures.md#a-palette) |
| + 2 | its [picture](pictures.md#a-picture), 136 x 151, for the Chronoskimmer's window |
| + 3 | a small picture, of the object in + 8 *(inferred)* |
| + 4 | [text](text.md): three descriptions of the place |
| + 5 | text: three treasures that can be stolen there |
| + 6 | text: nine clues |
| + 7 | text: nine more clues |
| + 8 | text: the objects that point to the place |

A treasure and a clue start with four digits, a year in the place's era,
and then the words, with nothing between.

The last text's strings: the year of the object in the small picture;
eight objects, each after its year; then the first object's name and two
hints, of where and of when it's from.

## Behaviour

- As it starts, the program loads every place's + 0 into a ring of records
  of 36 bytes, in the order of their ids (031b:0004) *(from the code)*.
- For each case it joins the places up at random, each to four others at
  most, passing over pairs already a few joins apart (031b:0096) *(from the
  code)*. Travel follows the joins *(inferred)*, and a saved case keeps them
  ([saves.md](saves.md#a-saved-case)).

## In Reluva

Not read yet: phase 3 of the [plan](../PLAN.md).

## Sources and checks

- **Where the facts come from:** the files, `CARMEN.EXE` at the addresses
  above, and the original running, for the travel chart.
- **How it was checked:** a prototype read all 48 places: every one has
  the nine resources, with the counts above. The pictures of all 48 were
  looked at.

## Open questions

- The number from 0 to 4 beside the era.
- When the first set of clues is used and when the second, and who gives
  each.
