# Star Trek: Legacy: the object definitions' pack (`db.pak`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/pak.cpp` · **Checked on:** 1.0, 1.1 and 1.2, its 1,683 entries · **Confidence:** layout confirmed; how the program uses it from the code unless marked

## Overview

`db.pak`, in the install's top folder, holds every [object
definition](odf.md) already read: for each file, its text as the
program's reader leaves it, the records it found, and the entries it
includes. The program loads it once at start-up, and from then on takes
an object definition from it, not from the loose `.odf` file, unless told
not to ([Behaviour](#behaviour)). It is the same file, 2,586,851 bytes, in
1.0, 1.1 and 1.2.

## Layout

Little-endian. Offsets in the entries count from the **base**, the byte
after the last entry: 8 + 120 × count.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MDPK` |
| 4 | 4 | count of entries (1,683) |
| 8 | 120 × count | the entries |
| base | to the end | the texts, back to back; then each entry's records and includes, in the entries' order |

### An entry

| Offset | Size | Field |
|---|---|---|
| 0 | 100 | the file's bare name, NUL-padded, its case kept |
| 100 | 4 | its text's offset |
| 104 | 4 | its text's size: the file's length + 1, for the NUL added |
| 108 | 4 | its records' offset |
| 112 | 4 | its records' count |
| 116 | 4 | its includes' count; the includes follow its records |

### A record

12 bytes: the entry whose text it is in (always the entry's own index in
the game's), then the key's and the value's offsets in that text. An
include is a 4-byte entry index.

### A text

The loose file's bytes as the [ODF reader](odf.md#layout) leaves them,
with a NUL added: keys lowercased, a NUL after each key's last character
(on its `=` when nothing comes between) and at each line's end, and a
line end before a continuation made a space. So each key and value is a
C string in place. Every one of the 1,670 entries whose loose file is
there is that file, rebuilt byte for byte, record offsets and includes
too.

## Behaviour

- **Loading** (0x62d540, then 0x62dd40) opens `db.pak` by bare name
  through the file system's index of the install
  ([where files are found](../systems/game-files.md#where-the-program-finds-a-file)),
  after `config.cfg` and `myconfig.cfg` are read (0x4679c0 to 0x4679d8).
  It reads the magic without checking it, the count, the entries, and
  the rest; nothing is checked against the file's size. Each record's
  owner is made a pointer to its owner's text (0x62ded0). With no
  `db.pak`, `g_bUsePackFile` (0x751bb0) is set to 0 (0x62df3d).
- **Lookup** (0x62c2c0): only while `g_bUsePackFile` is 1 (its default)
  and only for a name ending in `odf`, in any case (0x62c240). The entries
  are searched in order by `_stricmp`, and the first match is taken.
  Found, the object's records are the entry's, then each include's,
  depth first (0x62d240); else the loose file is read. **The pak wins**:
  an edited loose ODF is read only with `g_bUsePackFile = 0` in
  `config.cfg` or `myconfig.cfg`, or without `db.pak`. A loose file's
  includes are always loose files, never the pak's.
- **Writing:** with `g_bGeneratePackFile` (0x7d26b8) set, 0x62d540
  writes the pak instead, and a byte-swapped `dbx.pak`, for the Xbox 360
  *(inferred)*.
- **In the game's pak:** `psbeamsparks.odf` and `tractorableturret.odf`
  are packed twice; the lookup takes the first, which for the second is
  the loose `odf/stations/` file's, and the other entry differs from it.
  12 weapons' entries have no loose file, and nothing names them: they
  are stale *(inferred)*. 5 includes in the loose files name no file;
  the pak leaves them out.

## In Reluva

- `stlegacy::Pak` (`src/engines/stlegacy/formats/pak.h`) reads it whole,
  and refuses what the program would read past the file's end on: the
  magic, entries, texts, records or includes past the end, a text not
  ending in a NUL, an include or owner that isn't an entry, an offset
  past its owner's text. `find()` is the program's lookup.
- `stlegacy::GameFiles` (`src/engines/stlegacy/game_files.h`) finds and
  loads it, and decides between it and the loose files as the program
  does ([game-files.md](../systems/game-files.md#reading-the-games-data)).
- `reluva-tool stlegacy pak <game folder>` lists the entries, each with
  its counts and whether the loose file the program would find rebuilds
  it byte for byte.
- A pak with another magic is refused, where the program would go on
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).

## Sources and checks

- **Where the facts come from:** the file itself, every entry compared
  with the loose file it was made from; `Legacy.exe` 1.0's loader and
  lookup, by a linear disassembly, at the addresses above.
- **How it was checked:** `reluva-tool stlegacy pak` on 1.0, 1.1 and 1.2,
  in the game-files test's `data` step: 1,683 entries, 27,988 records,
  1,150 includes; 1,670 rebuilt from their loose files, 1 differing (the
  second `tractorableturret.odf`), 12 with none. `stlegacy.unit.data`
  reads paks made in the test, and each kind of damage the reader
  refuses.
