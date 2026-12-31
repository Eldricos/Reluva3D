# Rogue Squadron 3D: the game's text (`_TXT`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/text.cpp` · **Checked on:** English 1.3, all 3 files · **Confidence:** confirmed unless marked

## Overview

`front_TXT` (the menus, 225 strings), `game_TXT` (the missions, 117) and
`voice_TXT` (what's said), in `data`. Each has every string in five
languages, in this order: English, German, French, Italian, Spanish.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Languages: 5 |
| 2 | 2 | Strings in each |
| 4 | 4 each | Where each language's block starts, and after the last the file's end |

A language's block starts with a 2-byte place for each string, counted
from the block's start; then the strings, each ending in a zero. Some have
a byte more after the zero.

### A string

- **Hidden:** each byte is XORed with the byte before it as stored; the
  first with `0xF5`. In `front_TXT` and `game_TXT` the chain runs on from
  string to string through a language; in `voice_TXT` each string starts
  its own.
- **Text:** `\TAG\text`: a name for the string, then what's shown, in
  Windows' Western code page (1252).

## In Reluva

`factor5::parseText`. The data viewer's *Text* page lists the strings of a
language. Which way a file's chains run isn't in the file: Reluva looks
whether English's second string, taken as the start of a chain, begins
with the backslash of a tag.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** every string of every language decodes to words
  of that language with a tag the five share; `factor5.unit.formats`
  reads files of both kinds built in the test.

## Open questions

- How the program knows which way a file's chains run.
