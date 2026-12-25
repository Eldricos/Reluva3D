# Test Drive: the list of cars and their pages (`CARS.TXT`, `<car>.SS`)

> **Status:** partial · **Code:** `src/engines/testdrive/game_files.cpp` (`CARS.TXT`) · **Checked on:** 1.1's EGA disk · **Confidence:** from the code unless marked

## Overview

Two kinds of text file, their lines ended by CR LF and the text by `0x1a`:
which cars there are, and how the picture on each one's page moves.

## Layout

### `CARS.TXT`

A name a line, up to ten (`0x0243`): what the car's files' names start
with. The five are `counta`, `lotus`, `p911t`, `rossa` and `vette`. Each
has `<car>.PES`, `<car>SB.PES`, `<car>.BIN` and `<car>.SS`.

### `<car>.SS`

Read at `0x0d75`:

| Line | What |
|---|---|
| 1 | Two numbers, 15 and 5 in all five: the first is how many pictures of the window follow *(inferred)* |
| 2 | The front wheel's pictures, by their names in `<car>SB.PES`, four letters each with nothing between |
| 3 | The rear wheel's |
| 4 | The window's, as it comes down and shows the driver |

## In Reluva

`readCarList` reads `CARS.TXT`, and Verify Game Files looks for each car's
files by it. A line that couldn't start a DOS file's name is passed over,
which the original doesn't check. Nothing reads the `.SS` files yet.

## Sources and checks

- **Where the facts come from:** the files, and the program where it reads
  them.
- **How it was checked:** every name in the `.SS` files is a shape in the
  car's `SB.PES`.

## Open questions

- What the second number in an `.SS` file is.
