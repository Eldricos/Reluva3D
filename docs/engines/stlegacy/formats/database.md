# Star Trek: Legacy: the sound database (`DbHdrs/*.h`, `Db/*.csv`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/database.cpp` · **Checked on:** 1.0, 1.1 and 1.2, its 3 headers and 3 tables · **Confidence:** the files' syntax confirmed; which class each table's rows are inferred unless marked

## Overview

The game's sounds, sound groups and music are tables of rows, each row an
object of a class the headers declare. The headers are read by
LHandParserChdr (`DbDefHeaders::ReadAllHeaders`), the tables by
LHandParserCsv into `LDatabase` objects (0x474f60, through 0x663350),
three of them: `LDatabaseTyped<DbSoundInfo>`, `<DbMusicInfo>` and
`<DbSoundGroupInfo>`, as their run-time type names say. The files are
the same in 1.0, 1.1 and 1.2:

| Table | Class (header) | Rows | Columns |
|---|---|---|---|
| `Db/dbsound.csv` | `DbSoundInfo` (`DbSoundDefs.h`), 13 members, 2 `USER` | 8,266 | 12 |
| `Db/dbmusic.csv` | `DbMusicInfo` (`DbMusicDefs.h`), 6 members, 3 of them enumerations | 53 | 7 |
| `Db/dbsoundgroups.csv` | `DbSoundGroupInfo` (`DbSoundGroupDefs.h`), 1 member | 2,955 | 2 |

The program reads the three tables in that order, by bare name
(0x474f60). Which header is which table's class comes from their names
and from the columns, a row's name and then each member that isn't
`USER` *(inferred)*.

## Layout

### A header

C-like, with the database's own macros:

- `#ifndef`, `#define`, `#endif` and `#pragma` guarding it, and
  `#include "hdrmacros.h"` (and `"AudioDefines.h"` in `DbMusicDefs.h`):
  neither file is shipped, and the program has no need of them.
- `ENUM Name { value, value, };` an enumeration's values.
- `DATACLASS(Name)` to `ENDCLASS`: the members, each `type name;`. Types
  seen: `char *`, `float`, `bool`, `int`, `enum Name`, and a template of
  strings; `USER` before a member marks one the table doesn't give.
- The program's messages name more: `DATACLASS_INHERIT`, `CONST`,
  `LStr`, `LDynArray`. No game file uses them.

### A table

- Lines end CR LF; one line is one row. A line starting `//` is a
  comment (the header row is one); blank lines are passed over.
- A row is fields between commas, with no quotes; white space around a
  field is dropped. The first is the row's name; the rest are the class's
  members but `USER`, in order.
- An enumeration's field gives a value's name without its prefix: a
  value `kKind_Value` is written `Value`. The comments' column
  names don't match the members' *(confirmed)*.

## In Reluva

- `stlegacy::parseDbHeader` and `stlegacy::parseDbTable`
  (`src/engines/stlegacy/formats/database.h`) read the headers and the
  tables; `dbFieldFits` checks a field against its member's type: a
  number for `float` and `int`, `true`, `false`, `0` or `1` for `bool`,
  a value of the enumeration, anything else for the rest.
- `reluva-tool stlegacy tables <game folder>` reads the three tables,
  each against its class: every row's width, every field's type, every
  name once. `reluva-tool stlegacy headers` lists the classes.
- What a sound's fields mean, and the members' use, wait for the sound
  system.

## Sources and checks

- **Where the facts come from:** the files themselves, every one read;
  `Legacy.exe` 1.0's loader at 0x474f60, its run-time type names, and
  the readers' messages ("Expected comma after name in .csv row" and the
  macros' names).
- **How it was checked:** `reluva-tool stlegacy tables` and `headers` on
  1.0, 1.1 and 1.2, in the game-files test's `data` step: 3 headers, 3
  classes; 11,274 rows, each of its class's width, every field of its
  member's type, no name twice. `stlegacy.unit.data` reads a header and a
  table made for it, and the cases refused.

## Open questions

- How the program reads a field that isn't of its member's type: none of
  the game's are.
