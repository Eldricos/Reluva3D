# Test Drive: the score table (`SCORES`)

> **Status:** decoded · **Code:** `src/engines/testdrive/formats/scores.cpp` · **Checked on:** 1.1's EGA disk, a played copy · **Confidence:** confirmed unless marked

## Overview

The eight best scores, as text the program reads and writes (`0x1369`,
`0x162e`). Without the file it says so, and stops at the score table
(`0x143d`) *(from the code)*.

## Layout

Two lines to a score, ended by CR LF:

| Line | What |
|---|---|
| 1 | The player's name, padded to 20; the car's, as `CARS.TXT` has it, the same; the score as a number |
| 2 | A checksum of the first line, in hexadecimal |

The checksum (`0x8d8c`) is 8 bits, starting from the score's place in the
table, 0 to 7, counting only the good ones before it (`0x1425`). For each byte of the line, a line feed at its end included,
it's XORed with the byte, then shifted right 8 times, XORed with `0xb8`
each time a 1 comes off. A score whose checksum is wrong is passed over
*(from the code)*.

All eight are written each time, best first. A place with no score has a
name and a car of spaces, and 0.

## In Reluva

`readScores` reads them, passing over those whose checksum is wrong, as the
original does, and `writeScores` writes them. The game's own file is only
read, for the first scores there are. They're then kept in a file of the
same name and form in Reluva's folder for the game, which is replaced whole,
so that Backup and Restore takes it. Without either, the table is empty. The
data viewer's last page shows the scores, and `reluva-tool testdrive export`
writes them as text.

## Sources and checks

- **Where the facts come from:** the program, and the file.
- **How it was checked:** the checksum is right for all eight scores. What
  Reluva writes was compared with what the original does, byte for byte
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-screens-compared)).
