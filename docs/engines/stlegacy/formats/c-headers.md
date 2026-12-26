# Star Trek: Legacy: settings as C declarations (`.h`, `.aip`, `.frm`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/c_header.cpp` · **Checked on:** 1.0, 1.1 and 1.2, all 16 files · **Confidence:** the syntax the files use confirmed; how the program reads it from the code unless marked

## Overview

Settings written as C: variables declared with their values, `#define`s
and `struct`s. The program's IParser (0x625bc0, 0x627c40, from a source
file `IParser.cpp`) reads each into a table of names, which the game asks
for a value by name (0x624ad0 a real, 0x624a20 an integer, 0x624c30 a
string). The files, the same in 1.0, 1.1 and 1.2:

| File | What | Read at |
|---|---|---|
| `RTS_CFG.h`, with `ART_CFG.h` and `ADLOG_CFG.h` | the game's rules and tuning: 340 variables, 2 arrays of structs, 7 `#define`s | 0x47d930 |
| `game_cfg.h` | two folders' names (strings) | 0x469cb0 |
| `AI/AIPs/*.aip` (6), with `Aipdef.h` | the AI's plans, as numbers | 0x4294a0, every `*.aip` |
| `AI/formations/*.frm` (2), with `formdef.h` | a formation: a struct and an array of it | 0x44d0c0 |
| `AI/strategic_AI_config.txt` | 6 `#define`s, 2 variables | 0x42c6c0 |

`misc/aipdef.h` is another file of the kind, which nothing reads
*(inferred)*. The database's class headers in `DbHdrs/` are another
syntax and another reader: [database.md](database.md).

## Layout

- **Comments:** `//` to the line's end, `/* */`.
- **Directives,** a line starting `#`: `#include "file"`, read where it
  stands, from the including file's folder (the program opens `%s%s`, a
  folder and the name: 0x627d68) *(inferred)*; `#define NAME value`, a
  number, an expression or a string; `#ifndef`, `#ifdef`, `#else`,
  `#endif` around a header's contents; `#pragma`.
- **Declarations:** `type name = value;`, the types `int`, `long`,
  `char`, `float` and `double`; `char name[N] = "text";`; `struct Name {
  fields };`, a field `type name;` or `char name[N];`; and an array of
  structs, `Name name[N] = { values };`, its values given flat, field
  after field and row after row, with a comma after the last allowed.
- **Values** are expressions: numbers (with a `.`, a real; else an
  integer; an `f` after is passed over), names declared or defined
  before, `+ - * /`, unary `-`, parentheses and casts (`(int)`). A
  string is the characters up to the next `"`, with no escapes: two of
  `game_cfg.h`'s folders end in a backslash, which a C compiler would
  read as an escaped quote. A character is `'c'`, its code.
- **A name not declared** is an error IParser logs ("Variable not
  declared", 0x625908), and reads as −1 (0x6aebe8) *(from the code)*.
  `RTS_CFG.h` has two such uses of one name, which no file declares.

## Behaviour

- How IParser does its arithmetic, integers with integers or each as a
  real, isn't traced: Reluva takes C's rules, an integer divided by an
  integer an integer *(guessed)*. No file's values depend on it but
  for `RTS_CFG.h`'s, not yet compared with the program's.
- A value out of a type's range: an integer from a real too large is
  0x80000000, as the x87's conversion gives *(inferred)*.

## In Reluva

- `stlegacy::parseCDeclarations` (`src/engines/stlegacy/formats/c_header.h`)
  reads a file into its structs, variables (each value typed integer,
  real or string), `#define`s and includes; a caller's function reads
  each include, and one not found is listed. A name not declared is
  −1, with a warning. Refused, with the line: what isn't this syntax, a
  directive other than those above, an `#if` without its `#endif`,
  includes nested more than 16 deep, arrays of numbers, more values than
  a struct's fields, an integer divided by 0, and a string in
  arithmetic.
- `reluva-tool stlegacy headers <game folder>` reads every file above,
  with each include from the file's folder in any case, and the
  database's class headers.

## Sources and checks

- **Where the facts come from:** the files themselves, every one read;
  `Legacy.exe` 1.0's IParser, by a linear disassembly, at the addresses
  above, and its messages ("Bad char declaration syntax", "Unmatched
  parenthesis in type-casting", "Expression parsing syntax error",
  "Expected a string in struct array", "Bad struct field fill").
- **How it was checked:** `reluva-tool stlegacy headers` on 1.0, 1.1 and
  1.2, in the game-files test's `data` step: 16 files, 830 variables, no
  include missing, 2 names not declared. `stlegacy.unit.data` reads files
  made for it: each directive, expressions, casts, a struct array,
  includes found and missing, a name not declared, and the cases refused.

## Open questions

- IParser's arithmetic, and the values it gives `RTS_CFG.h`'s
  expressions: to compare with the program's table.
