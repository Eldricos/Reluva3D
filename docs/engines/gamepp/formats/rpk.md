# Game++: archives (`.rpk`)

> **Status:** decoded · **Code:** `src/engines/gamepp/formats/rpk.cpp` · **Checked on:** US retail 1.0, both of its archives, and the 1.1 update's · **Confidence:** confirmed unless marked

## Overview

The game's data is in two archives in `Resource/forcecommand/`:
`forcecommand.rpk` (9,554 files in 2,025 folders) and `Voice Lines.rpk`
(3,421 sounds in one). The 1.1 update adds `fcv1p1.rpk` (633 files). Their
files aren't compressed.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | The mark: `Ronin PakFile`, CR, LF, 0 |
| 16 | 4 | S, how far on the directory is, counted from the next byte: the files' total size |
| 20 | S | The files, one after another, with nothing between |
| 20 + S | | The directory |
| | 4 | The place of S, as a negative number counted from the next byte |
| | 4 | The directory's start, in the same way |
| | 16 | The mark again |

The program looks for the mark at the start, and finds the directory from
S. Without it there, it looks at the end, and goes by the two values
before the mark (0x543d74), so an archive could follow other data in a
file. Neither of the game's does.

### The directory

| Size | Field |
|---|---|
| 4 | 0, the layout's version, which the program doesn't look at |
| 4 | Number of names |
| | Each name: its id (4), its length (4), its characters |
| 24 | The top folder: two versions, 0 (8); no name and no parent, 0 (8); its date (8) |
| 4 | Number of folders |
| 28 each | A folder: its number, from 2 (4); two versions, 0 (8); its name's id (4); its parent folder's number, the top being 1 (4); its date (8) |
| 4 | Number of files |
| 32 each | A file: two versions, 0 (8); its name's id (4); its folder's number (4); its date (8); its offset from the archive's start (4); its size (4) |

### Dates

| Size | Field |
|---|---|
| 2 | Year |
| 1 each | Month, day, hour, minute, second, hundredth of a second, by their values *(inferred)* |

## Behaviour

- **Several archives are one set of files.** The program opens every
  `.rpk` in its folders and joins their directories. A file whose folder
  and name are there already is passed over (0x544867), so the first one
  read is the one used. `Focom.ini`'s lines are done in turn: `RPKFile`
  (0x5007f7) opens one archive, `RPKDir` (0x500872) a folder's. The 1.1
  update puts its `RPKFile` first, so its files are used.

## In Reluva

- **`RpkArchive`** reads the directory, and a file when it's asked for.
  Names are found in any case.
- **An archive is refused** unless it has the mark at both ends and its
  directory is whole: every file inside it, every folder leading to the
  top. The program needs less, but a copy cut short is told by it. That's
  what Verify Game Files goes by.
- **`putOver`** lays the update's archive over the main one.
- `reluva-tool gamepp rpk` lists an archive, `-check` reads all of it, and
  `extract` takes files out.

## Sources and checks

- **Where the facts come from:** the two archives, and `focom.exe`: what
  opens one (0x543d50), adds its files (0x544791) and writes a new one
  (0x543280, 0x543470).
- **How it was checked:** both were read with these tables to the last
  byte. The files' sizes add up to S, each folder's and file's name and
  parent are there, and the files follow one another with no gap. The
  pictures, sounds and text among them open as what they are. The two
  values at the end lead to byte 16 and to the directory in both, as the
  program writes them. All 12,975 files read the same in Reluva as in a
  separate reader; `gamepp.gamedata.archives` keeps their checksums, and
  `gamepp.unit.rpk` tries made-up archives, whole and damaged.
- **Confidence:** confirmed for the layout; the rest from the code, or
  marked.

## Open questions

- Which of a folder's archives the program reads first, and whether files loose in its
  folders come before both.
