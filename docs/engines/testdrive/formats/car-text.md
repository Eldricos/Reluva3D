# Test Drive: the list of cars and their pages (`CARS.TXT`, `<car>.SS`)

> **Status:** decoded · **Code:** `src/engines/testdrive/formats/car.cpp` · **Checked on:** 1.1's EGA disk · **Confidence:** from the code unless marked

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
| 1 | Two numbers, 15 and 5 in all five: how many of the window's pictures are shown, and how many have been when the car drives off if it's chosen |
| 2 | The front wheel's pictures, by their names in `<car>SB.PES`, four letters each with nothing between |
| 3 | The rear wheel's |
| 4 | The window's, as it comes down and shows the driver |

A tick is a hundredth of a second. The window's next picture comes every 30
(`0x0f68`). Once the car drives off, every 6 ticks (`0x0f38`):

- it moves by a sixteenth of its speed, in pixels, till it has gone 320;
- its speed goes up by 10;
- its rear wheel shows the picture of its distance's remainder by 3, and
  its front wheel that of a fifth of the distance, rounded up (`0x0eca`).

## In Reluva

`readCarList` reads `CARS.TXT`, and Verify Game Files looks for each car's
files by it. A line that couldn't start a DOS file's name is passed over,
which the original doesn't check. `readPageAnimation` reads an `.SS`, and
refuses one with fewer pictures than it says, or than three for a wheel.
The data viewer's page for cars shows a car's page with its window and
wheels moving (P), though not the car driving off.

## Sources and checks

- **Where the facts come from:** the files, and the program where it reads
  them.
- **How it was checked:** every name in the `.SS` files is a shape in the
  car's `SB.PES`. How it moves hasn't been timed against the running
  original.
