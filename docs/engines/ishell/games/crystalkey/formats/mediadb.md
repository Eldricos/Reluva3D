# The Crystal Key: the archive of documents (`MEDIADB`)

> **Status:** decoded · **Code:** `src/engines/ishell/formats/media_db.cpp` · **Checked on:** version 1.1, its 68 documents · **Confidence:** confirmed unless marked

## Overview

Every document of the game is in one archive in `Content/`:
`MEDIADB.IN1` is its index and `MEDIADB.DBB` the documents, one after
another. A copy of a file outside the archive isn't looked for first
*(inferred)*. `MEDIADB.IN2` is a second index, which isn't needed.

## Layout

All numbers are big-endian.

### The index

| Offset | Size | Field |
|---|---|---|
| 0x00 | 10 | seen: 01 01 00 05 00 02 00 00 00 00 |
| 0x0a | 2 | how many tables |
| 0x0c | 18 each | the tables |

A table:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | its number: 10, 6, 7, 8, 9 |
| 2 | 4 | its place in the file |
| 6 | 4 | its size |
| 10 | 4 | how many records, or 0 |
| 14 | 4 | a record's size, without the numbers that follow a name, or 0 |

### The names (table 7)

| Offset | Size | Field |
|---|---|---|
| 0 | 21 | the document's path in capitals, without its first letter (`ONTENT/001_MAIN.K`), filled with zeros |
| 21 | 2 | its first record in table 9, counted from 1 |
| 23 | 2 | how many records it has there |

A few documents have two records there. Both copies are the same.

### The places (table 9)

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | a record of another table |
| 2 | 4 | the document's place in `MEDIADB.DBB` |
| 6 | 4 | its size |
| 10 | 1 | 0 |

### The other tables

Table 10 has the first 50 names again, whole, 22 bytes each. Table 6 is
256 numbers, all 1. Table 8 is the word `TEXT`, the documents' type on a
Macintosh *(inferred)*.

## In Reluva

`MediaDb` (`src/engines/ishell/formats/media_db.h`) finds a document by
its file name, in any case. `reluva-tool ishell documents` lists the
archive and extracts it.

## Sources and checks

- **Where the facts come from:** the three files compared.
- **How it was checked:** all 68 documents extracted and parsed;
  `ishell.unit.documents` reads an archive made in code.

## Open questions

- What the first ten bytes, and table 6, are for.
