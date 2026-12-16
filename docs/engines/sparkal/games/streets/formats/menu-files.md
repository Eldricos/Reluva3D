# Streets of SimCity: the CD menus' pictures and sounds (`.DAP`, `.DAW`)

> **Status:** decoded · **Code:** none (they aren't the game's, and the shared bitmap and WAV readers read them) · **Checked on:** the English 1.0 CD's 33 · **Confidence:** confirmed unless marked

## Overview

The CD has 4 `.DAP` and 29 `.DAW` files, in `ardata\`, `dxdt\`,
`ereg\data\`, `gateway\data\` and `gateway\data3\`. They aren't the
game's: `Streets.exe`, `WINSCURK.EXE`, `RaceEdit.exe` and `SETUP.EXE`
never name them. They belong to the CD's menus, five copies of one
program (`automenu.exe`, the autorun menu; `dxkita.exe`;
`gateway\install.exe` and `gateway\online.exe`; `ereg\eareg.exe`, all
with the same bytes). Each copy has an `.ini` beside it of the same
name, which gives its folder (`DataDir=ardata`), its background
(`Image=MENU1.DAP`), the sound it starts with (`Sound=MENU1.DAW`), and
its buttons, each with its text, place, colours and what it runs.

Importing the game leaves these folders out
([systems/game-files.md](../systems/game-files.md#the-install-and-the-cd)),
so Reluva has nothing to do with them to run the game.

## Layout

They're ordinary files under other names:

- **A `.DAP`** is a Windows bitmap (`BM`): all four are 8 bits a pixel,
  uncompressed, each with its own palette, 389 by 300 to 630 by 451.
- **A `.DAW`** is a RIFF WAVE file: all 29 are 8-bit PCM, mono or stereo,
  at 11,025 or 22,050 Hz, from a fifth of a second to almost six
  minutes (`ardata\MENU1.DAW` and `gateway\data3\MENU4.DAW`, long
  enough to be music *(guessed)*).

Two sounds are on the CD twice under other numbers: `ardata\MENU5.DAW`
is `gateway\data3\MENU1.DAW`, and `dxdt\MENU2.DAW` is
`gateway\data3\MENU6.DAW`. In those four the RIFF header's length is a
byte short of the file: their sound data is an odd number of bytes, and
the byte that pads it to an even length isn't counted. `ardata\` and
`gateway\data3\` have backgrounds of the same size, but they differ.

## In Reluva

Nothing reads them as the game's. `image::decodeBmp` and
`audio::decodeSound`, the repository's own bitmap and WAV readers, read
every one, should a viewer or a menu ever want them.

## Sources and checks

- **Where the facts come from:** the files themselves; the menus' `.ini`
  files; the programs' strings for which of them name the files.
- **How it was checked:** all 33 read by `image::decodeBmp` and
  `audio::decodeSound`, and their headers' lengths compared with the
  files'; the five menu programs and the files' copies compared byte
  for byte. Not listened to, nor shown in the menus.

## Open questions

- Why the menus' files were renamed, if not just to keep them from
  being opened as pictures and sounds.
