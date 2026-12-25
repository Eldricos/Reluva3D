# Dark Forces: messages (`.msg`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/lists.cpp` · **Checked on:** `TEXT.MSG`, `HOTKEYS.MSG` and `LOCAL.MSG` · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

Texts by number: what's shown over the game (`TEXT.MSG`, 122 of them) and
the menus' keys (`HOTKEYS.MSG`, 33), both in `DARK.GOB`; and the program's
own errors and questions, in `LOCAL.MSG` beside it.

## Layout

In `DARK.EXE`: `0x21cf4`. Lines are read as a level's are
([lev.md](lev.md#layout)).

| Line | What |
|---|---|
| `MSG 1.0` | The version |
| `MSGS` n | How many follow, exactly |
| n p`:` "text" | A message's number, how much it matters, and the text |
| `END` | |

`\n` in a text is a new line; the program puts a blank and a line break for
it (`0x21f27`), so that it stays as long.

## Behaviour

A message on the screen gives way at once to one with as low a number for
how much it matters, or lower: 0 matters most. With none there, one of up to 9
is shown. Those of 0 and 1 stay for 8 seconds, and the others for 3 (`0x1b874`).

## In Reluva

- `parseMessages` (`src/engines/jedi/formats/lists.h`) reads one, and refuses
  a count that isn't what follows.
- `MissionWords` (`src/engines/jedi/game/mission_play.h`) shows those of a mission
  ([moving.md](../systems/moving.md#words)).
- Verify Game Files reads `LOCAL.MSG` so in a release it doesn't know.
- The data viewer's *Texts* page shows the files in the archives, and
  `reluva-tool jedi formats <install> msg` reads them.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** the three read to their ends; and
  `jedi.unit.texts`, on one made in the test, whole, without each of its
  lines, and damaged.
