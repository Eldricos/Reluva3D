# Windows Installer databases

## What it is

A Windows Installer setup's database (`.msi`): tables saying what the
setup installs, where, and from which cabinet, kept in a
[compound file](compound-file.md). `src/common/msi.cpp`
(`reluva::MsiDatabase`) reads its tables without Windows, and works out
the files it installs from them.

## What Reluva supports

- **Tables:** every table `_Tables` lists, its columns from `_Columns`,
  read whole on request (`table()`): text, whole numbers of 2 and 4 bytes,
  nulls, and a stream's column (`Binary`'s `Data`) as its marker. A
  listed table with no stream has no rows. A named stream beside the
  tables (`Binary.InstallScript`, an embedded cabinet) is read by its
  name (`stream()`), and a property by `property()`.
- **What it installs** (`msiInstalledFiles`): each file of the `File`
  table under a folder of the `Directory` table (`INSTALLDIR`, say), by
  its component's folder, with the folders' and the file's long names, in
  `Sequence` order: its place in the cabinets. Files outside that folder
  are counted, and left out. Components' conditions aren't weighed: every
  component's files are given, and the caller says which it wants.
- **Where they are:** the `Media` table (`msiMedia`), each disc's last
  file and its cabinet; and `MsiFileHash` (`msiFileHashes`), the MD5 of
  every file without a version.
- **Text** in code page 1252 or 0 (neutral) is read as Windows-1252;
  another code page only where the text is all ASCII.
- **Refused:** a database without its string pool, `_Tables` or
  `_Columns`; a string 64 KiB long or more, stored another way that wasn't
  seen; a table whose stream isn't a whole number of rows, a cell
  naming a string not in the pool, a column of a width not known; a
  folder or file name that would leave the folder (`..`, `/`, `\`, `:`),
  folders that are each other's parents, a file whose component or folder
  isn't there.
- **Not read:** transforms (`.mst`) and patches (`.msp`), the summary
  information, and anything a setup does but copy files (registry,
  shortcuts, custom actions). Nothing is written.

## The format

How a database is stored isn't in Microsoft's documentation; what follows
was worked out from Star Trek: Legacy's DVD's database and its patches',
each table read and checked against the install the DVD made. What the
tables mean is Microsoft's.

- **Stream names are packed:** a UTF-16 unit from `3800` to `47FF`
  holds two characters of `0-9 A-Z a-z . _` (in that order, codes 0 to
  63; the first in the low 6 bits, the second in the 6 above); `4800` to
  `483F` one, the name's last; `4840` marks a table's name. Other units
  are characters as they are (`\x05SummaryInformation`). How a
  character of the 64 not last and before one of the others is packed
  isn't known: Reluva writes it as it is *(guessed)*.
- **`_StringPool`:** a 16-bit code page and 16 bits of flags (bit 15:
  string indexes take 3 bytes, not 2), then a 16-bit length and a 16-bit
  count of uses for each string, from 1 (0 is null). **`_StringData`**:
  the strings end to end.
- **`_Tables`:** each table's name, a string index each. **`_Columns`:**
  four columns: the table, the column's number (from 1), its name, and
  its type.
- **A table** is stored a column at a time: every row's cell of the first
  column, then of the second; its rows are its stream's size over a row's.
  A text cell is a string index; a whole number of 2 bytes is stored plus
  `8000`, one of 4 plus `80000000`, so that 0 is null; a stream's cell
  takes 2 bytes.
- **A column's type:** the low byte its width (a number's bytes, the
  longest text); `0C00` both set, text; `0800` alone, a stream; neither, a
  number; `1000` nullable, `2000` part of the key, `0200` localizable.
- **Folders:** `Directory`'s `DefaultDir` is `target[:source]`, each
  `short|long` or a name alone; a target of `.` is its parent itself. A
  folder with no parent, or its own, is a root (`TARGETDIR`, named
  `SourceDir`). A file's name in `File` is `short|long` too.
- **`MsiFileHash`:** `HashPart1` to `4` are the MD5's four 32-bit parts,
  each little-endian, the first first.
- **`Media`:** a `Cabinet` starting `#` is a stream in the database; else
  a file beside it. Each cabinet's files are named by their `File` key.

## Sources and checks

- **Where the facts come from:** what the tables and columns mean,
  Microsoft's [Windows Installer database tables](https://learn.microsoft.com/en-us/windows/win32/msi/database-tables)
  (File, Component, Directory, Media, MsiFileHash, Property) and the
  `DefaultDir` and `Filename` column types; how they are stored, the
  files, as above
  ([disc-and-install.md](../engines/stlegacy/research/disc-and-install.md#the-windows-installer-database)).
  The code is Reluva's own.
- **How it was checked:** `common.unit.msi` reads databases built by the
  test (`tests/support/msi_writer.h`): strings indexed in 2 bytes and in
  3, numbers of both widths, negative and null, text in Windows-1252, an
  empty table, a stream column and streams by name, packed names both
  ways, folders named `.` and `short|long` and outside the one asked for,
  the media and the hashes; and refuses each case above, and survives
  damaged copies. Star Trek: Legacy's DVD's database reads whole: 87
  tables, 14,529 files at the install's paths exactly, 14,504 of whose
  MD5s, by `msiFileHashes`, are the installed files' (the one other, an
  empty file's, is all zeros).
- **Confidence:** the tables' meaning published; their storage confirmed
  on the files above, unless marked.

## Used by

- Star Trek: Legacy's import from its DVD
  ([game-files.md](../engines/stlegacy/systems/game-files.md#importing-it)).
