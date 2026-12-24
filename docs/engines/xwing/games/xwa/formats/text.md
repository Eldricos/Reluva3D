# X-Wing Alliance: text and lists (`.TXT`, `.LST`)

> **Status:** decoded · **Code:** `src/engines/xwing/formats/text.cpp` · **Checked on:** English 1.0, all 206 files · **Confidence:** confirmed unless marked

## Overview

Plain text in Windows' Western European letters: the program's words
(`STRINGS.TXT` and others beside it), the front end's lists of pictures and
sounds, and the tables of craft, movies, battles and missions.

## Layout

A line at a time. A line starting `//` is a comment, and it and an empty
one mean nothing. Any other is one of two kinds:

| Line | What it is |
|---|---|
| `!NAME!the text` | A string, by its name |
| Anything else | A list's own: a path, a path with a name and a number, a number, a `*` between records |

A list can hold both: a movie's record in `FRONTRES/CUTSCENE/CUTSCENE.TXT`
is its file, its picture, its description as a string, two numbers, and
`*`. What each list's lines mean is the list's own affair.

- **`SHIPLIST.TXT`** names the 231 craft, `SPECIES_1` on, in the order of
  the numbers the missions use ([missions.md](missions.md)); after
  the name come its class, whether it can be flown, whether it's known,
  whether a skirmish can have it, and eight numbers.
- **`$`** in a string is a new line, as in the missions' texts.

## In Reluva

`parseText` (`src/engines/xwing/formats/text.h`) reads a file's lines,
and `TextFile::find` a string by its name. The data viewer's Texts page
shows them. `reluva-tool xwing formats <install>` reads them all.

## Sources and checks

- **Where the facts come from:** the files compared.
- **How it was checked:** all 206 read; every line that starts with `!`
  has the second one. `xwing.unit.formats` reads one made in the test.

## Open questions

- The numbers after each craft in `SHIPLIST.TXT`.
