# Knights of the Old Republic: tables (`.2da`)

> **Status:** decoded · **Code:** `src/engines/odyssey/formats/two_da.cpp` · **Checked on:** US 1.0, all 515 tables (209 names) · **Confidence:** confirmed unless marked

## Overview

The rules' tables: classes, feats, skills, Force powers, items,
appearances, animations, sounds, the key bindings and the rest, each a
grid of text cells with named columns and labelled rows. 515 tables of 209
names, all in a binary form whose version is `V2.b`, resource type 2017.
Every name is in `data/2da.bif`; 153 are also in both `rims/global.rim`
and `rims/miniglobal.rim` ([where they are](#where-they-are)).

BioWare's 2DA document describes only the text form, `2DA V2.0`, with
cells parted by spaces and `****` for an empty one *(published)*. None is
in the install, and the binary layout here was worked out from the files.
The program's check of a table's first 8 bytes takes `2DA V2.b` and
`2DA V2.0` both, and sets a flag for the first (0x41d410), and its loader
reads either form (0x4140a0) *(from the code)*.
[The text form](#the-text-form) says how.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 9 | `2DA V2.b` and a line feed |
| 9 | | The column labels, each followed by a tab; a NUL after the last one's tab ends the list |
| | 4 | Rows, u32 |
| | | The row labels, each followed by a tab |
| | 2 × rows × columns | Each cell's offset into the strings, u16, row by row |
| | 2 | Size of the strings in bytes, u16 |
| | | The strings |

Nothing follows the strings in any table.

### The column labels

- 4,268 in the 515 copies, all in lower case; none is empty, holds a
  space or starts with a quote, and no table's first is `default`. The
  rows come to 19,838.
- The program reads a binary table's first lines as it reads a text
  one's (0x4140a0). It passes over line ends and lines of blanks alone,
  so blanks before the first label would stay in it (0x4137a0). It looks
  for the text form's default line: a first label `DEFAULT:`, in any
  case, would be taken for one. A first label `DEFAULT` would give the
  next for the table's default, and leave only the bytes after the first
  line end to count the labels in ([the text form](#the-text-form))
  *(from the code)*.
- It counts the columns as the words on the labels' line, which runs to
  the first line end anywhere after them. A word ends at a tab, a space,
  a line end or a NUL; one NUL before a word is passed over, so two end
  the list; a word that starts with a double quote runs on to the next
  quote (0x413640, 0x414291) *(from the code)*.
- Then it takes that many labels, each to its tab or NUL, passes over the
  byte after them, whatever it is, and reads the rest with no check of
  the table's size (0x4142e2 to 0x41438d) *(from the code)*. In every
  table that byte is the list's NUL. A line end there, which ends the
  labels' line, would be passed over as the NUL is. Of a CR LF only the
  CR would be, and the LF read as the row count's first byte
  *(from the code)*.
- A label with a space or a quote first, or an empty one between two
  tabs, would make the count and the labels disagree *(from the code)*.
- It keeps where each column label and each row label starts in 16
  bits, counted from the first column label (0x4142e6, 0x414303,
  0x414353) *(from the code)*. The labels run furthest in globalcat,
  whose last starts 4,825 bytes after the first.

### The strings

- Each string ends in a NUL. A text is there once however many cells hold
  it, in the order the cells first use it, and every string is used.
- An empty cell is the empty string. No cell is `****`, the text form's
  blank; 113,546 of the 313,749 cells in the 515 copies are empty.
- With offsets and size in 16 bits, a table's strings can't pass 65,535
  bytes *(inferred)*. The most, globalcat's, are 17,629.
- The size is that of the bytes after it in every table. The program
  doesn't read it: it takes the strings to start after it, and each
  cell's text to its NUL (0x414383) *(from the code)*.

### The row labels

In 189 tables the rows are labelled 0 to one less than their count. In
20 they aren't:

- **From 1:** categories, iprp_spellcost, stringtokens, visemes.
- **Numbers with gaps or repeats:** ambientsound, combatanimations,
  effecticon, environment, iprp_resistcost, visualeffects.
- **Words:** bindablekeys (`key0`...), dialogtokens, droiddischarge,
  keymap (`action200`...), loadscreens, modulesave (the modules' names),
  movies, plot, swingsounds.
- **Numbers with prefixes:** weapondischarge (`217`, `3_217`,
  `40_288`...).

### The tables parted by NULs

In both `rims/global.rim` and `rims/miniglobal.rim`, 13 tables have a NUL
wherever the others have a tab, after each column label and each row
label: appearance, appearancesndset, baseitems, bodybag, doortypes,
genericdoors, heads, inventorysnds, placeableobjsnds, placeables,
portraits, soundset and traps. The column list still ends with its own
NUL, so it ends with two. With the tabs put back, each is byte for byte
its copy in `2da.bif`. The program ends a label at either byte
(0x41430a, 0x41435a), and counts the columns alike (0x413640)
*(from the code)*.

### Where they are

| Where | Tables |
|---|---|
| `data/2da.bif` | 209: every name |
| `rims/global.rim` | 153 |
| `rims/miniglobal.rim` | The same 153 |

56 names are only in `2da.bif`. Apart from the 13 parted by NULs, a
name's three copies are byte for byte the same. The program asks
`rims/global.rim` before the key, so a table in both is read from
`global.rim` ([the order of search](resources.md#the-order-of-search))
*(from the code)*.

### The largest

| Table | Rows | Columns | Bytes | Strings' bytes |
|---|---|---|---|---|
| appearance | 509 | 80 | 98,610 | 14,429 |
| globalcat | 1,185 | 2 | 27,210 | 17,629 |
| feat | 125 | 60 | 24,280 | 8,265 |
| spells | 132 | 53 | 21,091 | 6,069 |
| aliensound | 299 | 2 | 17,268 | 14,953 |
| baseitems | 92 | 61 | 16,076 | 3,894 |
| placeables | 232 | 17 | 15,912 | 7,007 |
| animations | 394 | 15 | 15,742 | 2,309 |

The sizes are of `2da.bif`'s copies; its 209 tables come to 428,476
bytes. After appearance and
baseitems, the most columns are feat's 60, spells' 53 and classes' 49.

### The text form

BioWare's document describes it *(published)*. What the program's loader
does besides (0x4140a0) was read in its code. No table of the game's is in
this form, so none of it has been checked on the files.

| Line | What |
|---|---|
| 1 | `2DA V2.0` |
| 2 | Empty, or `DEFAULT:` and a value |
| 3 | The column labels; the row labels' column has none |
| 4 on | A row each: its label, its number in BioWare's example, then a cell for each column |

- Words are parted by spaces *(published)*. The program parts them by
  tabs too, ends one at a line end or a NUL, and passes over a NUL before
  one (0x413640) *(from the code)*.
- A word in double quotes may hold spaces, but no quote *(published)*. In
  the program it runs on to the next quote, past its line's end, and the
  next row still starts on the next line (0x413640, 0x4146a6)
  *(from the code)*.
- `****` is an empty cell *(published)*.
- The default is what a row or column the table doesn't have gives
  *(published)*. The program gives it too for the cells a row leaves out,
  and leaves out the words past a row's last column (0x41468a)
  *(from the code)*.
- Between lines the program passes over line ends, and lines of blanks
  alone (0x4137a0). So blank lines are left out, line 2 may be missing,
  and a line may end in CR LF, LF or CR *(from the code)*.
- It takes `DEFAULT:` in any case, and the word after it for the value;
  what else that line holds is read as the column labels' start
  (0x41416c) *(from the code)*.
- `DEFAULT` with the colon apart gives the word after it, less a colon it
  starts with, or the word after a lone colon; then the line is read
  again as the column labels (0x4141b5) *(from the code)*.
- Either way the count of the bytes left to read is cut by the whole
  line, though the place moves on by less. What follows the value on its
  line, or the whole line for `DEFAULT`, comes off the table's end
  (0x414236) *(from the code)*.
- The count isn't charged for a word's opening quote, so a quote left
  open on the default's line takes that line's end into the value
  (0x413699) *(from the code)*.
- It counts the columns on the labels' line, but reads the labels on to
  the first place with no word (0x4143f9). A quoted label left open there
  would give more labels than it counted, and overrun them
  *(from the code)*.
- It makes the column labels and the row labels lower case (0x414409,
  0x41460b) *(from the code)*.
- It reads each word, and each of a binary table's column labels as it
  counts them, into 256 bytes on the stack, unchecked (0x4140b5), so a
  longer one would overrun them *(from the code)*.

## Behaviour

- A column is found by its label, case ignored (0x412f60)
  *(from the code)*.
- A row can be found by its label too, case ignored, the first of a label
  repeated (0x413710). The table's own getters (0x413c4a and on) and two
  functions elsewhere (0x673420, 0x6735c0) do so *(from the code)*.
- A cell of a row or column the table doesn't have reads as the table's
  default, "" when it has none, and the read is reported failed; so is an
  empty cell's (0x412ff0, 0x4130d0) *(from the code)*.
- In a binary table the lookups by label read each label at its 16-bit
  place ([the column labels](#the-column-labels)), adding it to the first
  column label's address (0x412f8e, 0x41373e). So for a label that
  starts 65,536 bytes or more after the first they would read the wrong
  bytes: they would miss it, and could find it when asked for another
  *(from the code)*.

## In Reluva

- `TwoDA` (`src/engines/odyssey/formats/two_da.h`) reads a table of
  either form from its bytes or a file: the column labels, the row
  labels, and each cell as text, "" for an empty one. `cell()` gives a
  cell by its row and its column's index or label; `columnIndex()` and
  `rowIndex()` find a label, case ignored, the first of one repeated.
  They find it wherever it lies, where in a binary table the program
  would miss one 65,536 bytes or more after the first column label; no
  table of the game's comes near. A row or column the table doesn't
  have gives its default, as [Behaviour](#behaviour) says.
- The first lines of both forms are read as the program reads them: line
  ends and blank lines passed over, the default line looked for, and the
  columns counted as its words.
- A binary table's labels end at a tab or a NUL, so the 13 tables parted
  by NULs read as their copies in `2da.bif`, and `partedByNuls()` says
  which they are. A line end after the last label counted ends the list
  as its NUL does, as in the program. Each cell is read to its NUL. The
  strings' size is kept (`stringsField()`) but not used.
- The text form is read as [the text form](#the-text-form) says, its
  words split, its quotes and the default's line taken as the program
  takes them. Where the program would overrun its stack, with a word
  longer than 255 bytes, Reluva reads the word whole; where it would read
  past the table's end, with a quote left open, Reluva stops at the end.
  It's been tried only on tables made in the unit tests, and on the
  game's turned into text by a throwaway writer, as the game has none.
- A cell is held as where its text lies, not as a copy. A binary table's
  strings are held once, however many cells read them or their tails,
  and the NUL that ends each place an offset can name is found in one
  pass over them, so such cells don't each scan their string. A
  text table's bytes are held once, and its default: a row cut short
  holds nothing for the cells it leaves out. So what a table holds for
  its cells, which `cellBytes()` gives, is a few times its size. A text
  table whose quotes are left open can hold more, as each row they run on
  holds a place for every word it reads, up to the 16,777,216 cells the
  reader takes.
- It rejects, saying why: a file with neither signature; a binary table
  whose labels the program would count otherwise than they're laid out,
  or whose first label is `DEFAULT:`; no column labels as the program
  counts them; column labels, a row count, row labels, cells' offsets or
  a cell's text that run past the end, which the program doesn't check; a
  text table whose quoted label runs past its line into more labels than
  were counted; a text table of more than 16,777,216 cells, which a few
  bytes can ask for, and fill when quotes left open run its rows on.
- `reluva-tool odyssey 2da <file>` prints a table as text, tab-separated:
  the column labels, then each row's label and cells, with a cell's
  tabs, line ends and backslashes escaped.
- `reluva-tool odyssey tables-check <folder or file>...` reads every
  `.2da` in the folders and each given, and prints the counts: tables
  and names, those in each form and those parted by NULs; rows, columns,
  cells and empty cells; the tables whose rows are labelled 0 on, those
  whose strings' size isn't their bytes', those with a default, and the
  largest. Over the 515 copies it gives this page's: 515 tables of 209
  names, 26 parted by NULs, 19,838 rows, 4,268 columns, 313,749 cells,
  113,546 of them empty, 471 copies (189 names) labelled 0 on, no size
  that differs, none with a default, and globalcat's 1,185 rows and 17,629
  bytes of strings, appearance's 80 columns.
- `reluva-tool odyssey formats <game folder> [-hash]` reads every table
  of an install where it lies, in the archives and `Override/`, and
  gives the same: 515 tables of 209 names, 19,838 rows, 4,268 columns,
  313,749 cells. `-hash` adds an MD5 of every table as `2da` prints it,
  which the game-files test records.
- `odyssey.unit.tables` (`tests/engines/odyssey/unit/tables.cpp`) builds
  tables of both forms, those parted by NULs and with words for row
  labels among them, and reads them. It checks that a text table asking
  for many defaults, and a binary one whose cells read tails of one
  string, hold a few times their size; that a cell's text runs to its
  NUL past the 65,536 bytes an offset can name; and each reject and each
  of [the text form](#the-text-form)'s turns.

## Sources and checks

- **Where the facts come from:** the files. BioWare's *2DA File Format*
  (`2DA_Format.pdf`) for the text form and what `****` means
  *(published)*. The program's check of the version, its loader, its
  lookups and its getters were read in `swkotor.exe` at the addresses
  given.
- **How it was checked:** a throwaway reader over every copy, 515 tables:
  each label's end, every cell's offset (each at a string's start), the
  size of the strings against the file's end, the strings' order and
  uniqueness. The copies were compared byte for byte, and those parted by
  NULs again with their tabs put back. The counts are its own. How far
  the labels run was measured over `2da.bif`'s 209 tables by another
  throwaway script.
- **Reluva's reader** was run over the 515 copies, taken from the
  archives by the survey's list: each prints, by `reluva-tool odyssey
  2da`, as two more throwaway readers read it, and `tables-check` gives
  this page's counts. 512 of them, written as text tables by a throwaway
  writer (the three with a quote or a backslash in a cell left out), read
  back the same.

## Open questions

- Which table the two functions that look rows up by label (0x673420,
  0x6735c0) read.
