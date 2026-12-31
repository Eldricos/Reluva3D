# Parker Brothers Classic Card Games: fonts (`.fnt`)

> **Status:** decoded · **Code:** `src/engines/hasbroclassic/formats/fonts.cpp` · **Checked on:** the English CD's nine files, in `Fonts/` (December 2026) · **Confidence:** from the code unless marked

## Overview

Which picture is each character's, in plain text. The letters themselves
are in the `.spr` file of the same name, laid out as every
[picture file](obj.md) is.

The [menus' script](mnu.md) names seven, in the order their numbers count:
1 `Comic08`, 2 `Comic10`, 3 `Comic12`, 4 `Comic14`, 5 `Shadow08`,
6 `Shadow10`, 7 `Comic06`. It doesn't name `Sfont08` and `Sfont10`.

## Layout

The program reads up to 4,096 bytes of text (`0x4c99e6`, `0x40ae03`). The
first line is the picture file's name. Each line after it starts with a
letter that says what it is; blank lines are skipped:

| Line | What |
|---|---|
| `r <first> <last> <picture> <last picture> <remark>` | The characters from the first to the last have the pictures that count up from `<picture>`. The fourth number isn't used |
| `v <character> <picture>` | One character's picture; no file has one |
| `done` | The end |

Any other letter is an error.

Every file has the one range `r 32 168 0 135 A-Z`: 137 characters, whose
pictures are 0 to 136. The fourth number, one short, does no harm.

## Behaviour

Each `.spr` file has 144 pictures. Seen drawn *(confirmed)*:

| Pictures | Characters | What |
|---|---|---|
| 0–94 | 32–126 | ASCII |
| 95 | 127 | An empty box |
| 96–131 | 128–163 | Accented letters and signs, about in the order of DOS's code page 437 |
| 132–143 | 164 and on | A dash each, for none |

A picture's width is how far on the next letter goes *(confirmed)*.
`Comic14` has no apostrophe: its picture is blank.

## In Reluva

`readFontMap` reads the text, and `Font` measures and draws with the
letters, in their own colours or in one. The data viewer's Fonts page
shows every character of each font the menus name, and its Menus page
writes with them.

## Sources and checks

- **Where the facts come from:** the program's reader, at the addresses
  given, and the files.
- **How it was checked:** the sign-in screen's texts, drawn with these
  fonts, beside the running program's. `hasbroclassic.unit.pictures` reads
  a made-up font.

## Open questions

- What uses `Sfont08` and `Sfont10`: perhaps the board games.
