# Commander Keen: the games' files (`.ck1` to `.ck5`)

> **Status:** partial · **Code:** `src/engines/keen/releases.cpp`, `src/engines/keen/detection.cpp` · **Checked on:** a later CD of the five games, all 87 of their files · **Confidence:** confirmed unless marked

## Overview

Each game is a program and data files that end in its episode's number:
`EGAHEAD.CK1` is episode 1's. The CD holds them loose, ready to run, in two
folders: `k1inst` (episodes 1 to 3, with 31, 24 and 24 files) and `k4inst`
(episodes 4 and 5, with 4 each).

## Layout

### Episodes 1 to 3

| File | Episodes | What |
|---|---|---|
| `KEEN1.EXE`, `KEEN2.EXE`, `KEEN3.EXE` | one each | the program |
| `EGAHEAD` | all | where each tile, picture and sprite is in the next two ([graphics](vorticons-graphics.md)) |
| `EGALATCH` | all | the tiles and pictures |
| `EGASPRIT` | all | the sprites |
| `LEVEL01` to `LEVEL16` | all | the [levels](vorticons-levels.md) |
| `LEVEL80` | all | the map the levels are entered from |
| `LEVEL81`, `LEVEL90` | all | scenery for the ending, and for the title's pages ([levels](vorticons-levels.md)) |
| `FINALE` | all | the ending's [picture](vorticons-pictures.md) |
| `SOUNDS` | 1 | the [sounds](vorticons-sounds.md); inside the program in 2 and 3 |
| `HELPTEXT`, `STORYTXT`, `ENDTEXT`, `PREVIEWS` | 1 | the [texts](vorticons-texts.md): the help, the story, the ending's text and the text about the other episodes; inside the program in 2 and 3 |
| `PREVIEW2`, `PREVIEW3` | 1 | pictures of episodes 2 and 3 |

### Episodes 4 and 5

| File | What |
|---|---|
| `KEEN4E.EXE`, `KEEN5E.EXE` | the program, for EGA |
| `EGAGRAPH` | the [pictures, sprites, tiles, fonts and recorded demos](galaxy-graphics.md), and the [texts](galaxy-texts.md) |
| `GAMEMAPS` | the [levels](galaxy-levels.md) |
| `AUDIO` | the [music, and each sound](galaxy-audio.md) for the PC speaker and for AdLib |

### In the programs

All five programs are packed by [LZEXE 0.91](../../../common/lzexe.md).
Unpacked, they hold what their data files can't be read without, or lack
([1 to 3](vorticons-program.md), [4 and 5](galaxy-program.md)):

| Episodes | What |
|---|---|
| all | how each tile behaves, and a [text screen](text-screens.md) |
| 2, 3 | the sounds and texts that episode 1 has in files |
| 4, 5 | where each part of `EGAGRAPH`, `GAMEMAPS` and `AUDIO` is, and the dictionaries that `EGAGRAPH` and `AUDIO` are unpacked with |

### What the games write

Beside their own files, in the folder they run from. The names are in the
programs. Episodes 1 to 3's were seen written, and have
[a page](vorticons-saves.md); of 4's and 5's, only `CONFIG`.

| File | Episodes | What |
|---|---|---|
| `SAVED?.CK1` | 1 to 3 | saved games |
| `SCORES.CK1` | 1 to 3 | the high scores |
| `CTLPANEL.CK1` | 1 to 3 | the keys and other settings |
| `SAVEGAM?.CK4` | 4, 5 | saved games |
| `CONFIG.CK4` | 4, 5 | the settings *(inferred)* |

### Telling the releases apart

- **Episodes 1 to 3** say which they are as they start: "version 1.31". The
  day they give, 1/23/90, is before the first of them came out in December
  1990 ([published](https://keenwiki.shikadi.net/wiki/Keen_1_Versions): the
  year is a mistake for 1991).
- **Episodes 4 and 5** say so too, on the text screen they start with: "v1.4"
  and "Version 1.4". Their programs unpack to 263,488 and 266,096 bytes as MZ
  files, which is what is
  [published](https://moddingwiki.shikadi.net/wiki/Commander_Keen_4-6) for
  1.4. FormGen's 1.4 of episode 4 has the same size, but names its program
  `KEEN4.EXE` and only FormGen on its ordering pages
  ([published](https://keenwiki.shikadi.net/wiki/Keen_4_Versions)); this
  copy's name Apogee.

### Files that aren't the games'

`ckhint.exe` and `gghint.exe` show the publisher's hints, in a shareware
text reader. `orderfrm.txt` is an order form of March 2001.

## In Reluva

- **Recognising** (`detection.cpp`): a game's program, by its size and the
  MD5 of its start, tells the release. With another program of that name,
  the folder is taken for an unknown release if it has the game's three
  main data files too. Each game in a folder is found.
- **Importing:** the program and every file with the game's ending, so its
  saved games come along. The CD's folders are looked in one level down. If
  a file of the known release is missing, the import says which and waits.
- **Verify Game Files:** every file of the known release, by its size and
  the MD5 of the whole of it (`releases.cpp`). The release is told by the
  program's size here, so that a program damaged inside is found too. In an
  unknown release only the main files' being there is checked, and that the
  program is a whole one.
- `reluva-tool keen files <folder>` compares the files with the release,
  one by one.

## Sources and checks

- **Where the facts come from:** the CD's files, listed and read; the
  programs unpacked, and the text in them; the published pages named above,
  and those on
  [episodes 1 to 3](https://moddingwiki.shikadi.net/wiki/Commander_Keen_1-3)
  and [4 to 6](https://moddingwiki.shikadi.net/wiki/Commander_Keen_4-6).
- **How it was checked:** every file is read to its end, by
  `reluva-tool keen check`. The five originals were seen running from these
  files in DOSBox. The `keen.keen1.gamedata` to `keen.keen5.gamedata` tests recognise, import,
  verify and read each game, and spoil a copy to see each fault named.

## Open questions

- What `CONFIG` holds.
