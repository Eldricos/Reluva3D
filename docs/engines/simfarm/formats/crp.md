# SimFarm: a crop (`.CRP`)

> **Status:** partial · **Code:** `src/engines/simfarm/formats/crop.cpp` · **Checked on:** 1.0c for Windows, English: all 24 crops · **Confidence:** confirmed unless marked

## Overview

Everything about one crop: its pictures, its numbers, and the Farm Expert's
text on it. There are 24 in the install's `CROPS` folder, each 5,890 bytes.
The program lists the folder (`crops\*.crp`, 50:0d33), so a crop added there
can be loaded too *(from the code)*.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 1,024 | Eight pictures, 16x16: the crop in the field, as it grows |
| 1,024 | 3,584 | A picture, 112x64: the crop close up |
| 4,608 | 512 | Four pictures, 16x16, that make one of 32x32: top left, top right, bottom left, bottom right |
| 5,120 | 256 | Two pictures, 16x16: the crop's button, in two colours of frame |
| 5,376 | 16 | The name, filled out with spaces to 15 characters, then a zero |
| 5,392 | 112 | Numbers, mostly 16-bit; see [the open questions](#open-questions) |
| 5,504 | 128 | Text: the crop, and advice on it |
| 5,632 | 258 | Text: its temperature, rain, resistances, storage and replanting |

### A picture

Four planes, one whole plane after another, the first the lowest bit of
each dot's colour. Each plane is a bit a dot, eight dots to a byte, the
highest bit on the left, rows from the top. The colours are Windows' 16, in
Windows' order.

### The text

The first text is 8 lines of 14 characters, the second 8 lines of 30 and an
empty one. Each ends with 13 and 10. `@` fills a line out, and `~` starts a
new line on the card *(inferred)*.

## In Reluva

The game's own program reads it as it runs. Reluva reads it only for its
[data viewer](../README.md#the-data-viewer).

## Sources and checks

- **Where the facts come from:** the 24 files, compared, and the program's
  strings.
- **How it was checked:** every picture of all 24 drawn, by a throwaway
  script, and seen to be the crop its name says; every text read.

## Open questions

- **The numbers.** The first is the crop's own for most of the 16 the
  program starts with, from 0 for corn to 14 for peanuts (rice and sorghum
  are both 5), and 15 for the other eight. Those at 5,416 and 5,418 are
  weeks to grow, at the least and at the most *(guessed: the number at
  5,440 is within 20 of 16 times their mean in every file)*. The rest
  aren't worked out.
