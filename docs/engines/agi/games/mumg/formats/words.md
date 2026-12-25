# Mixed-Up Mother Goose: words (`words.tok`)

> **Status:** decoded · **Code:** `src/engines/agi/formats/words.cpp` · **Checked on:** the English DOS release, its one file · **Confidence:** confirmed unless marked

## Overview

`words.tok` has the words the interpreter knows when the player types them.
Words that mean the same share a group, a number, and scripts ask only for
groups. This game's 28 words are nearly all its makers' own, for trying
things out *(inferred)*: its scripts ask for one group, 23, which is `yes`.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 26 × 2 | Where the words of each letter start, from `a`, from the file's start and big-endian; 0 when there are none |
| 52 | | The words, in alphabetical order |

### A word

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | How many letters it shares with the start of the word before it |
| 1 | *n* | The rest of its letters, each XORed with `7F`; the last has bit 7 set too |
| 1 + *n* | 2 | Its group, big-endian |

The words of one letter all share at least that letter, so a word that
shares none is the next letter's. A 0 byte ends the file, as if another
letter's word came next.

## Behaviour

To look up what was typed, the interpreter goes through the words of its
first letter (`0x1ac0`). It stops at a word that shares fewer letters with
the one before it than have been matched so far, and takes the longest that
matched *(from the code)*.

## In Reluva

`parseWords` reads the words with their groups, and `reluva-tool agi words`
lists them. How what the player types is looked up in them is in
[input.md](../systems/input.md#understanding-it).

## Sources and checks

- **Where the facts come from:** `agi`: loading the file (`0xf71`), and
  looking up a word (`0x1ac0` to `0x1be2`); the file.
- **How it was checked:** the file was read to its last byte, and its 28
  words are in alphabetical order; `agi.unit.words_objects`, on made-up
  words.
