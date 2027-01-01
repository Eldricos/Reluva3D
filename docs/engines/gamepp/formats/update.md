# Game++: the 1.1 update (`FocomUpdate1_1.exe`)

> **Status:** decoded · **Code:** `src/engines/gamepp/patch.cpp` · **Checked on:** the update itself, 4,500,983 bytes · **Confidence:** confirmed unless marked

## Overview

LucasArts' update of March 2000 is a Windows program that holds the files
it installs: a [cabinet](../../../common/ms-cabinet.md), scrambled, after
its own sections. What the update changes in the game is in
[game-files.md](../systems/game-files.md#the-11-update).

## Layout

From where the program's last section ends, 0x1c000 in this one. Numbers
are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `1CNT` |
| 4 | 4 | The key |
| 8 | | The cabinet, scrambled |

The key makes 256 numbers, each from the one before: times 0x343fd, plus
0x269ec3, of which bits 16 to 30 are kept (0x401255). Each byte of the
cabinet in turn takes the next of them, going round: it's XORed with the
number's low byte, and the high byte is then taken away (0x40119a).

The cabinet's folders are `Common`, for every language, and `Deu`, `Eng`,
`Esp`, `Fra` and `Ita`, each with an `Update1_1.txt` and setup's texts.

## Behaviour

The program finds the game by its key in the registry, and copies
`Common`'s files and one language's into its folder. It then writes a line
at the top of `Resource/Focom.ini`, `RPKFile` and its archive's path
(0x404f73).

## In Reluva

`readUpdate` gives the files of `Common` and of the game's language,
English if it's another. *Import Game...* and *Apply Patch...* put them in
the game's folder ([game-files.md](../systems/game-files.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the update's own program, by the
  addresses above.
- **How it was checked:** unpacked, the cabinet's checksums are all right.
  `gamepp.unit.import` tries a made-up update, and ones damaged.
- **Confidence:** confirmed.
