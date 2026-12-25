# Carmen Sandiego: the places (`COUNTRY.DAT`)

> **Status:** decoded · **Code:** `src/engines/carmen/formats/place.cpp` · **Checked on:** version 1.1, all 48 places · **Confidence:** confirmed unless marked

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

The years are the marks on the game's travel chart. The years in every
place's texts fall within them, but for three in era 0 that are 1300.

## Layout

`COUNTRY.DAT` is a [resource file](dat.md). Place p, from 0 to 47, has the
nine resources from 1000 + 100 p:

| Id | What |
|---|---|
| + 0 | the place: `u8` era, `u8` which of the five [palettes](pictures.md#which-palette-a-picture-is-in) + 3 is in, from 0, then the country's name, ending in 0 |
| + 1 | its [palette](pictures.md#a-palette) |
| + 2 | its [picture](pictures.md#a-picture), 136 x 151, for the Chronoskimmer's window |
| + 3 | a small picture, of the object + 8 names last |
| + 4 | [text](text.md): three descriptions of the place |
| + 5 | text: three treasures that can be stolen there |
| + 6 | text: nine clues, a witness's |
| + 7 | text: nine more, an informant's |
| + 8 | text: the nine objects that point to the place |

A treasure and a clue start with four digits, a year in the place's era,
and then the words, with nothing between.

The last text counts nine strings but has 12:

| Strings | What |
|---|---|
| 1 | the year of the object in the small picture, and no more |
| 2 to 9 | eight other objects, each after its year. These have no picture |
| 10 | the name of the object in the picture |
| 11, 12 | two hints, of where and of when it's from |

## Behaviour

- As it starts, the program loads every place's + 0 into a ring of records
  of 36 bytes, in the order of their ids (031b:0004) *(from the code)*.
- It then [joins the places up](../systems/case.md#which-places-are-joined)
  at random. Travel follows the joins, and a saved case keeps them
  ([saves.md](saves.md#a-saved-case)).
- Which clues, objects and treasure a case has is
  [drawn as it goes](../systems/case.md#what-there-is-to-find-out). The two
  hints come with the object in the picture.

## In Reluva

`readPlace` reads a place's nine resources together, and refuses one with a
part missing or a year that isn't four digits. The data viewer's *Places*
page shows each whole.

## Sources and checks

- **Where the facts come from:** the files, `CARMEN.EXE` at the addresses
  above, and the original running, for the travel chart.
- **How it was checked:** `reluva-tool carmen check` reads all 48 places:
  every one has the nine resources, with the counts above. The pictures of
  all 48 were looked at, the small ones beside the names of their objects.
