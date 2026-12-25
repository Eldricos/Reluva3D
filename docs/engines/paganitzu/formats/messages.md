# Paganitzu: messages (`.005`)

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/messages.cpp` · **Checked on:** all four releases · **Confidence:** confirmed unless marked

## Overview

Every line of text a part shows, with its place on the screen and its
colours: 422 lines in Part 1, 634 in Part 2 and 952 in Part 3. The program
asks for a message by the number of its first line, from 1.

## Layout

Records of 56 bytes from the file's start, a line each; the last one ends
with its text.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How long the text is, with the four bytes before it |
| 2 | 1 | How far right it starts, in pixels |
| 3 | 1 | How far down its letters stand |
| 4 | 1 | Its colour for EGA, a character: `2` for black, `3` for blue, and on to `A` for white |
| 5 | 1 | Its colour for CGA, a character: `d` for black, then `e`, `f` and `g` |
| 6 | | The text |

A message goes on with the next line when the character for CGA is `n` or
above, ten more than the colour's own: `o`, `p` and `q`. What's in the
record after the text isn't used, and is mostly left over from other texts.

## Behaviour

The text has capitals, digits and a few signs, drawn with the
[font](font.md). A quotation mark is written as `'`, an apostrophe as a
backquote, and in Part 3 a trade mark's "TM" as `t`.

The routine that shows a message is at `0986:1c7b` in `paga1.002`.

## In Reluva

`Messages` reads the file, and gives a message's lines by its number.
`reluva-tool paganitzu text` prints them all, or draws one; the data
viewer's third page shows each where the game does.

## Sources and checks

- **Where the facts come from:** the routine above; the files.
- **How it was checked:** every line reads. Messages 62 to 64 of Part 1,
  drawn by `reluva-tool`, are the original's to the pixel, and so are 251
  to 253 of Part 3.
