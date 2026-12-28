# Knights of the Old Republic: name letters (`.ltr`)

> **Status:** decoded · **Code:** `src/engines/odyssey/formats/ltr.h` · **Checked on:** US 1.0, the 3 LTR files (204,876 probabilities) · **Confidence:** confirmed unless marked

## Overview

An LTR file holds the odds of each letter in a name, by what comes
before it, for making up random names a letter at a time. Resource type
2036. The install has three, in `data/templates.bif`:

| File | For |
|---|---|
| `humanf` | Women's first names *(inferred)* |
| `humanm` | Men's first names *(inferred)* |
| `humanl` | Last names *(inferred)* |

The program checks a file's `LTR ` and `V1.0`, reads its letter count
and copies its tables (0x70ad10, 0x70b01d) *(from the code)*. It has no
`humanf`, `humanm` or `humanl` as text. `human` lies with `dwarf`,
`elf`, `gnome`, `halfling` and `halforc` (0x74a428 to 0x74a450), and the
code at 0x70a218 takes one of them, or `animal`, then `m`, `f` or `l`
(0x756a08, 0x756a04, 0x74cd70) *(from the code)*. Joined, they would
make the three files' names *(inferred)*. No BioWare document describes
the format.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `LTR V1.0` |
| 8 | 1 | Letters, n: 28 in all three |
| 9 | 4 × 3n | The single table: three rows of n |
| | 4 × 3n² | The double table: for each letter, three rows of n |
| | 4 × 3n³ | The triple table: for each pair of letters, three rows of n |

Every value is a 32-bit float. Each file is 9 + 4 × (3n + 3n² + 3n³) =
273,177 bytes, with nothing after the tables. The order of the tables
and of the rows in them is the order the program copies them in
(0x70b01d) *(from the code)*.

### A row

A row has a value for each letter. Leaving out its zeros, the values
never fall and the last is 1: a running total of the odds of each letter
coming next, 0 for one that can't *(inferred)*. A row of all zeros is a
letter or a pair that is never followed *(inferred)*. The three rows of
a set are for a letter at the start of a name, in the middle and at the
end: the program copies them in that order (0x70b01d) and uses them so
when it makes a name ([names.md](../systems/names.md)) *(from the
code)*.

| File | Double rows: rising to 1, all zero | Triple rows: rising to 1, all zero |
|---|---|---|
| `humanf` | 62, 22 | 152, 2,200 |
| `humanl` | 54, 30 | 135, 2,217 |
| `humanm` | 60, 24 | 162, 2,190 |

Every row of the double and triple tables is one or the other: 84 and
2,352 rows in each file.

- **The single table:** its first row rises to 1 in all three files. Its
  second and third don't: their values climb and fall back to 0 again
  and again, and never reach 1.
- **The letters** aren't named in the files. The program takes 0 to 25
  as a to z, 26 as `'` and 27 as `-` (0x709db9) *(from the code)*; the
  last two are 0 in the single table's first row, so never start a name.
- The single table's middle and end rows aren't used to make a name.

## In Reluva

`LetterTable` (`formats/ltr.h`) reads a file and gives each row; the
names made from it are in [names.md](../systems/names.md).

## Sources and checks

- **Where the facts come from:** the files, and `swkotor.exe` at the
  addresses given for the checks and the order of the tables.
- **How it was checked:** a throwaway reader split each file into its
  rows in the program's order, checked the size, and sorted each row as
  rising to 1, all zero, or neither. The counts are its own.

## Open questions

- What the single table's second and third rows hold: the program
  copies them in but its name maker doesn't use them.
