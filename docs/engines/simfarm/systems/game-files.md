# SimFarm: its files and settings

> **Status:** partial · **Code:** `src/engines/simfarm/detection.cpp` · **Checked against:** the files, the code, and the program running in Reluva · **Confidence:** from the code unless marked

## Overview

What an install of 1.0c for Windows holds, what's on its CD, and what the
program reads and writes as it runs.

## How it works

### The install

Setup copies the CD's `SIMFARM` folder as it is: nothing on the CD is
packed, and an install's files match it byte for byte (confirmed).

| Files | What |
|---|---|
| `WSIMFARM.EXE` | The program: 2,039,872 bytes, SHA-256 `b42c359974112152a6a6bc1b287fb34ce0183d613df2688c78b75fc82cf5648a` |
| `MEGADATA.EEA`, `MEGADATA.IDX` | [The archive](../formats/megadata.md) |
| `CROPS\*.CRP` | 24 [crops](../formats/crp.md) |
| `SOUND\*.WAV`, `SOUND\*.MID` | 25 sound effects (8-bit mono PCM) and 8 songs |
| `SCEN0.SSM` to `SCEN7.SSM` | The scenarios, 139,072 bytes each |
| `SCHEDUAL.HIS` | The history the schedule is made from, 47,040 bytes, which is twice 240 by 98 (33:0094) |
| `WSIMFARM.HLP` | The help, for Windows 3.1's viewer |
| `README.WRI` | The readme, a Windows Write document |
| `SIMFARM.VTI` | A ZIP of pictures for the CD's manual, behind a password; the program doesn't name it |
| `INFO.EXE`, `UNIVBE.EXE` | DOS tools, which the program doesn't name |

An install may also have `DeIsL1.isu`, its uninstaller's log.

Six of the sound effects (`BULLDOZE`, `CLICK`, `COMPBEEP`, `PLOPTOOL`,
`SMACK` and `UHOH`) go on past the length given in their first bytes, by
5,511 to 22,049 bytes, which aren't part of the sound (confirmed).

### The CD

One data track and no audio, ISO 9660 without long names, its volume
`SIMFARM` (confirmed). Beside the game's folder it has the User's Manual,
`SIMFARM.MVB` ([help.md](help.md#the-users-manual)), with the viewer it
needs, and an electronic registration.

No check for the CD was found: the program imports nothing that tells a
drive's kind.

### Finding its files

The program puts its own folder (2:13c0) before the names of most of its
files, and opens nearly all of them for reading and writing, even the
archive (35:000b, 35:008b). So the folder has to look writable.

It does write:

- **Saved games,** `*.SFM`, where the player says, in Windows' own file
  windows.
- **`SCHEDUAL.HIS`,** and `SCHEDUAL.TMP` beside it, as the years go by
  (segment 33).

Setup ties `.SFM` and `.SSM` to the program in `WIN.INI`, with the file's
name after the program's; it does take a farm's
([running.md](running.md#starting)).

### Settings

They're in `WSIMFARM.INI`, in the Windows folder, so a copy of the game's
folder doesn't have them. In the section `[SimFarm for Windows]`:

| Key | Without it | As setup writes it |
|---|---|---|
| `User Name` | `Maxine` | The name typed |
| `Music` | `Off` | `On` |
| `Sound Effects` | `Off` | `On` |
| `Sound Playback` | `SYNC` | `ASYNC` |

With `SYNC`, the program waits for each effect to end before going on.

### System resources

The program asks Windows for its free system resources again and again
(1:0962, 1:09b6, 1:0a0a). When fewer than 50 per cent of a kind are free it
plays `SystemHand` and warns the player, so it has to be told of more.

### Three sounds it can't find

It asks for `explode.wav` (in 11 places, 29:1b82 among them), `flood.wav`
(29:0b29) and `tornado.wav` (29:073a). The files are `EXPLODE2.WAV`,
`FLOOD2.WAV` and `TORNADO2.WAV`, names the program doesn't have. It plays
effects by `sndPlaySound` without the flag that stops Windows' default
sound (2:49f5, 2:4a07), so Windows plays that sound in their place, by
Microsoft's documentation *(published)*.

## In Reluva

Its files are found, imported and checked as below, and the settings made
as setup writes them; how it's run, and where it writes, is in
[running.md](running.md).

- **Detection:** 1.0c by the size of `WSIMFARM.EXE`, `MEGADATA.EEA` and
  `MEGADATA.IDX` and a hash of their start; otherwise the three by their
  names, as an unknown release.
- **Import:** from the folder with the game's files, from its `SIMFARM`
  folder, or from the same folder in a CD's image. Copied are the program,
  the archive, the help, the readme and the history, and every `.CRP`,
  `.SSM`, `.SFM`, `.WAV` and `.MID`, so a player's own crops and saved games
  too; and `SIMFARM.MVB`, from the CD. Left out are its viewer and
  `SIMFARM.VTI`,
  the registration, `INFO.EXE`, `UNIVBE.EXE` and the uninstaller's log.
- **Verify Game Files:** the program, the archive with its index, the
  history, the help, and each scenario, crop, effect and song by name. A
  crop is checked by its size, and in 1.0c a scenario too; an index by where
  it says the archive ends; effects and songs by being read whole. In an
  unknown release the program is checked by its code and data being there,
  so one that lost only some of its resources passes. The readme and
  the manual aren't needed.

## Sources and checks

- **Where the facts come from:** `WSIMFARM.EXE` at the addresses given, the
  CD's setup script (`SIMFARM.MST`), and the files of an install and a CD.
- **How it was checked:** the install's files compared with the CD's, byte
  for byte; and an import from the install, a copy of the CD and its image,
  each compared with the install.

## Open questions

- What the original plays for the three sounds it can't find.
- Whether anything reads `simfarm.cfg`, which the program names (33:18bc)
  and no install has: perhaps left from the DOS version *(guessed)*.
- How a scenario and a saved game are laid out, and whether they're the
  same: they're of one size, 139,072 bytes.
