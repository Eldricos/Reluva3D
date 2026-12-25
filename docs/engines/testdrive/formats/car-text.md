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
(`0x0f68`), and once they've all been, the car's next place every 6
(`0x0f38`). How it moves is in
[screens.md](../systems/screens.md#a-car-driving-off). A wheel's picture is
the remainder, by how many it has, of a number that the distance gives.

## In Reluva

`readCarList` reads `CARS.TXT`, and Verify Game Files looks for each car's
files by it. A line that couldn't start a DOS file's name is passed over,
which the original doesn't check. `readPageAnimation` reads an `.SS`, and
refuses one with fewer pictures than it says, or than three for a wheel.
`CarPages` (`src/engines/testdrive/game/car_pages.cpp`) shows the page and
has the car drive off. The data viewer's page for cars shows it too, its
window and wheels moving (P), but not driving off.

## Sources and checks

- **Where the facts come from:** the files, and the program where it reads
  them.
- **How it was checked:** every name in the `.SS` files is a shape in the
  car's `SB.PES`. How it moves was compared with the original's
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-screens-compared))
  *(confirmed)*.
