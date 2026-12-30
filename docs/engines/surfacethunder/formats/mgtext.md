# Battleship: Surface Thunder: the text files (`.mgText`)

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/text.cpp` · **Checked on:** the English 1.0 release's `English.mgf`: all 32 files read to their ends · **Confidence:** confirmed unless marked

## Overview

Everything the game writes on screen in words is in `English.mgf`
([mgf.md](mgf.md)), as 32 `.mgText` files: `BS_Text.mgText` for the
menus and the battles (377 lines), `FE_CreditsText.mgText` for the
credits (162) and `msn00` to `msn29.mgText` for the missions' briefings
and messages. Each line has a number, and the game asks for a line by
its file and number: a menu screen's `.fem` names them as `text_name`
and `text_id` (`FE_Main.fem`'s first item: `bs_text.mgText`, line 2),
and the program asks for `msn%02d.mgText` (0x47b7d4) by the mission's
number. Releases in other languages would carry their own
`English.mgf` in its place *(inferred)*.

## Layout

All numbers little-endian.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | How many bytes follow: the file's size less 4 |
| 0x04 | 4 | The number of lines |
| 0x08 | 4 | Where the table is, from 0x04: 8 in every file |
| 0x0c | 8 × lines | The table |
| | | The lines' text |

Each of the table's records is 8 bytes:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | The line's number |
| 0x04 | 4 | Where its text is, from 0x04 |

The text is Windows-1252 and ends with a zero byte; a line break in it
is 0x0a, with 0x0d before it in some lines of six files (`BS_Text`,
`FE_CreditsText`, `msn08`, `msn10` to `msn12`), and an empty line is a
lone zero byte. The numbers
run up from 1 in every file seen, each one more than the last, with the
text in the same order as the table.

## Behaviour

The program reads the size, then that many bytes into memory, and turns
the table's offsets into addresses (0x441830, 0x441900). A line is
found by going through the table for its number (0x441930); a number
not there gives nothing.

## In Reluva

`parseText` (`src/engines/surfacethunder/formats/text.h`) reads a file
into its lines and their numbers. The data viewer's *Text* page shows
each file's lines by number, and the other files kept as text: the
`.fem` menu screens, the `.ini` settings, the `.txt` sound lists and
the archives' `.mak` build scripts.

```bash
reluva-tool surfacethunder page <install> text <out.png>
```

## Sources and checks

- **Where the facts come from:** the 32 files compared, and the
  program's loader at 0x441830, its fix-up at 0x441900 and its lookup
  at 0x441930.
- **How it was checked:** every file read with the table and text as
  above, each line's zero byte inside the file; the unit test
  `surfacethunder.unit.text`.
