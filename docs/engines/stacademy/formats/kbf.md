# Star Trek: Starfleet Academy: key files (`default.kbf`, `custom.kbf`)

> **Status:** decoded · **Code:** `src/engines/stacademy/game/controls.h` · **Checked on:** English 1.00: `default.kbf`, and one the game wrote · **Confidence:** confirmed unless marked

## Overview

Which key gives which command on the bridge. `default.kbf` is in `data.dat`.
`custom.kbf`, in the game's folder, is written as the Keyboard page is left
with a key changed, and is read in its place from then on.

## Layout

Text, with lines ended by CR and LF. The first is the heading
`# Starfleet Academy Key Bindings (do not modify)`. Each other line is three
numbers: a kind, a key's code, and the command it gives, -1 for none.

| Kind | Codes | Key |
|---|---|---|
| 1 | 0 to 532 | Typed: done once as it's pressed |
| 3 | 0 to 259 | Held without Shift |
| 2 | 0 to 259 | Held with Shift |

They're written in that order, every code there is, 1,053 lines.

- **A typed key's code** is its character for letters, digits and signs, so
  `w` and `W` are two keys. Others have codes above 255: Home is 327, F9 323,
  the keypad's `+` 334. The program makes the code from the key and whether
  Shift, Alt or Ctrl is down, by a table of 12 bytes a key (`0x5f2ba8`,
  *seen* in the running program's memory).
- **A held key's code** is its scan code, as DirectInput numbers it.
- The joystick's four buttons are the last four codes: 529 to 532, and 256
  to 259.

The commands are in [controls.md](../systems/controls.md).

## In Reluva

The launcher's bindings are read from and written to `custom.kbf` when the
two are kept in step
([controls.md](../systems/controls.md#keeping-the-two-in-step)).

## Sources and checks

- `sfa.exe`: the reader and its limits (`0x435ad0`).
- `reluva-tool stacademy keys <game folder>` reads `default.kbf`, lists it by
  command and writes it back: the same bytes, and every key of it as the
  launcher's defaults have it.
- Files changed by hand and by Reluva, then used in the game: a key moved
  this way worked, and the Keyboard page showed it.
