# Carmen Sandiego: texts

> **Status:** decoded · **Code:** `src/engines/carmen/formats/text.cpp` · **Checked on:** version 1.1, every text of `CAR4.DAT` and `COUNTRY.DAT` · **Confidence:** confirmed unless marked

## Overview

The clues, descriptions and suspects are lists of strings in the
[`.DAT` files](dat.md), shortened with a dictionary of pieces of words. The
rest of the game's words are in its program
([program.md](program.md#the-texts)), written out in full.

## Layout

### A list of strings

A byte, the count, then the strings, each ending in 0. Some lists have
more strings than their count says: 8036 and 8037 have four and count two,
8038 has six and counts three, and each place's objects are 12 and count
nine. The program takes the count as how many there are to choose from, and
finds the others by their place *(inferred)*. The dictionary has fewer than
its count.

### In a string

| Byte | What it stands for |
|---|---|
| 1 to 127 | itself, in ASCII; 31 is ø |
| 128 to 254 | string 256 - byte of the dictionary, counting from 1 |
| 255, then n | string n of a table in the program's memory (DS:59ec), which it fills in as it goes, and which is itself read this way |

The strings of that table; the files' texts use 2, 3, 4 and
11, and the program's 1 to 10:

| n | What | Filled in at |
|---|---|---|
| 1 to 5 | the thief's "he" at a sentence's start, "he", "his", "him" and "man", or the same for a woman: texts 8040 and 8041 | 02fb:0088 |
| 6 | the agent's name | 07cf:0120, 0444:0ef6 |
| 7 | the agent's rank | 0444:0f0b |
| 8 | the thief's name | 02fb:005a |
| 9 | where the theft was: the country, but the USA with its article | 0560:13a8 |
| 10 | what was stolen. Its first letter becomes a capital once the case is won | 0560:1373 |
| 11 | a country's name | 0560:16c8 |

The first five have their spaces with them, so a text has none beside the
two bytes.

### The dictionary

Text 7001 of `CAR4.DAT`. Its count is 100; the first three strings are
empty, the next 84 hold pieces of words, and no others are filled in. The
clues use no higher than string 86.

### Where the texts are

In `CAR4.DAT`:

| Ids | Strings | What |
|---|---|---|
| 7050 to 7053 | 3 each | What is said in the Lab, and in the Lounge for each thing its machine does |
| 8003 | 7 | The ranks, from the lowest |
| 8010 to 8045 | 2 to 22 each | Phrases the [clues](../systems/case.md#what-there-is-to-find-out) are made with, and the scanner's; the thief's pronouns (8040, 8041) |
| 9000 to 9004 | 2, then 4 each | The suspects' traits: sex, hair, eyes, favourite artist, favourite author |
| 9005 | 6 | What the evidence computer calls the traits, from the second on |
| 9010 | 3 | The good wishes for an agent who [goes on with a saved case](../systems/chronoskimmer.md#going-on-with-a-saved-case) |
| 9015 | 16 | The suspects' dossiers |
| 9020 | 24 | The answers to the [encyclopedia question](../systems/career.md#the-test), in the order of [its pages](program.md#the-encyclopedias-pages) |

In `COUNTRY.DAT`, each place has five ([places.md](places.md)).

## Behaviour

- **Choosing:** 0857:0480 finds string n of a list, or, for n of 0, one at
  random *(from the code)*.
- **Writing out:** 0822:000c puts the dictionary's pieces and the table's
  strings in *(from the code)*. It leaves out a piece whose number is
  higher than the dictionary's count.

## In Reluva

`readTexts` reads a list, and `writeOut` puts in the dictionary's pieces and
the names its caller gives. The data viewer and `reluva-tool` have no case
to take the names from, and show `{he}`, `{his}`, `{him}` and `{country}`.

## Sources and checks

- **Where the facts come from:** the files, and `CARMEN.EXE` at the
  addresses above.
- **How it was checked:** `reluva-tool carmen extract` writes out every text
  of both files, the same as a prototype in Python written apart from it.
  They read as clean English, with no byte left unexplained.
