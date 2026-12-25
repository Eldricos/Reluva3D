# Test Drive: the score table (`SCORES`)

> **Status:** partial · **Code:** none yet · **Checked on:** 1.1's EGA disk, a played copy · **Confidence:** confirmed unless marked

## Overview

The eight best scores, as text the program reads and writes (`0x1370`,
`0x1630`). It's played without if it isn't there *(from the code)*.

## Layout

Two lines to a score, ended by CR LF:

| Line | What |
|---|---|
| 1 | The player's name, padded to 20; the car's, the same; the score as a number |
| 2 | A checksum of the first line, in hexadecimal |

The checksum (`0x8d8c`) is 8 bits, starting from the score's place in the
table, 0 to 7. For each byte of the line, a line feed at its end included,
it's XORed with the byte, then shifted right 8 times, XORed with `0xb8`
each time a 1 comes off. A score whose checksum is wrong is passed over
*(from the code)*.

## In Reluva

Nothing reads it yet.

## Sources and checks

- **Where the facts come from:** the program, and the file.
- **How it was checked:** the checksum is right for all eight scores.
