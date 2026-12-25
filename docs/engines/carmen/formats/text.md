# Carmen Sandiego: texts

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.1, every text of `CAR4.DAT` and `COUNTRY.DAT` · **Confidence:** confirmed unless marked

## Overview

The clues, descriptions and suspects are lists of strings in the
[`.DAT` files](dat.md), shortened with a dictionary of pieces of words. The
rest of the game's words are in its program
([program.md](program.md#the-texts)), written out in full.

## Layout

### A list of strings

A byte, the count, then the strings, each ending in 0. Some lists have
more strings than their count says: the program takes the count as how
many there are to choose from, and finds the others by their place
*(inferred)*.

### In a string

| Byte | What it stands for |
|---|---|
| 1 to 127 | itself, in ASCII |
| 128 to 254 | string 256 - byte of the dictionary, counting from 1 |
| 255, then n | string n of a table in the program's memory (DS:59ec), which it fills in as it goes, and which is itself read this way *(from the code)* |

Four values of n are used: 2, 3, 4 and 11. 11 is a country's name
*(inferred)*.

### The dictionary

Text 7001 of `CAR4.DAT`. Its count is 100; the first three strings are
empty, the next 84 hold pieces of words, and no others are filled in. The
clues use no higher than string 86.

### Where the texts are

In `CAR4.DAT`:

| Ids | Strings | What |
|---|---|---|
| 7050 to 7053 | 3 each | What is said in the Lounge |
| 8003 to 8045 | 2 to 22 each | Phrases the clues are made with, and the scanner's |
| 9000 to 9004 | 2, then 4 each | The suspects' traits: sex, hair, eyes, favourite artist, favourite author |
| 9005 | 6 | Labels |
| 9010 | 3 | Not known |
| 9015 | 16 | The suspects |
| 9020 | 24 | The answers to the encyclopedia question |

In `COUNTRY.DAT`, each place has five ([places.md](places.md)).

## Behaviour

- **Choosing:** 0857:0480 finds string n of a list, or, for n of 0, one at
  random *(from the code)*.
- **Writing out:** 0822:000c puts the dictionary's pieces and the table's
  strings in *(from the code)*. It leaves out a piece whose number is
  higher than the dictionary's count.

## In Reluva

Not read yet: phase 3 of the [plan](../PLAN.md).

## Sources and checks

- **Where the facts come from:** the files, and `CARMEN.EXE` at the
  addresses above.
- **How it was checked:** a prototype wrote out every text of both files.
  They read as clean English, with no byte left unexplained but the four
  that take a string from memory.

## Open questions

- What strings 2, 3 and 4 of the program's table are, and what text 9010
  is for.
