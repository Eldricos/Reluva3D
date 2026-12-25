# Dark Forces: a level's machinery (`.inf`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/objects.cpp` · **Checked on:** all 14 in the copy at hand (1,459 items) · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

What a level does, as text: its lifts, doors, moving floors and lights
(*elevators*), what sets them off (*triggers*), and chutes. How they behave
is in [machinery.md](../systems/machinery.md); this page is about the file.

## Layout

In `DARK.EXE`: `0x163a8`. Lines are read as an `.o`'s are
([o.md](o.md#layout)), all in capitals. A line has at most seven words;
more are never looked at.

### Head

`INF 1.0`, then lines passed over until `ITEMS` n. The count, at most 512,
is only the most there may be: four files say more than they have, such as
`SECBASE.INF`, 60 for 58.

### Items

`ITEM:` kind `NAME:` name `NUM:` n, then its sequence between `SEQ` and
`SEQEND`:

| Kind | How many | What it's about |
|---|---|---|
| `SECTOR` | 1,167 | The sector of that name |
| `LINE` | 291 | A wall, `NUM`, of the sector of that name |
| `LEVEL` | 1 | The whole level, for sounds; it has neither name nor number |

In a sequence, `CLASS:` and one or two words start an elevator, a trigger or
a chute, and the settings after it are that one's, up to the next `CLASS:`.

### Settings

Those the files have, with what their words are *(published)*:

| Setting | Of | Words |
|---|---|---|
| `STOP:` | Elevator | Where it stops: a number, one from where it is (`@8`), or a sector whose height to take; then for how many seconds, or `HOLD`, `TERMINATE` or `COMPLETE`, which ends the level |
| `MESSAGE:` | Elevator | At which stop, to whom (a sector, or a wall of it, `NAME(3)`), what, and up to two numbers |
| `MESSAGE:` | Trigger | What, and up to two numbers |
| `CLIENT:` | Trigger | To whom |
| `SLAVE:` | Elevator | A sector that moves with it |
| `ADJOIN:` | Elevator | At which stop, and two sectors with a wall of each, which then open on one another |
| `PAGE:` | Elevator | At which stop, and a sound to play |
| `SPEED:`, `ANGLE:`, `CENTER:`, `START:` | Elevator | How fast, which way, about which place, and the stop it starts at |
| `KEY:` | Elevator | `RED`, `YELLOW` or `BLUE` |
| `FLAGS:` | Elevator | Whether it carries the player along |
| `ADDON:` | Elevator | Which half of a door in two the next settings are for |
| `SOUND:` | Either | An elevator's: when, 1 to 3, and which, or 0 for none. A trigger's: which |
| `EVENT_MASK:`, `ENTITY_MASK:`, `EVENT:` | Either | Which events set it off, whose, and the event it sends |
| `MASTER:` | Either | `OFF` for one that waits to be turned on |
| `TEXT:` | Trigger | The message to show, in `TEXT.MSG` ([msg.md](msg.md)) |
| `TARGET:` | Chute | The sector it leads to |
| `AMB_SOUND:` | Level | A sound, after how many seconds it's heard again, and a number that isn't used *(from the code)* |

Settings the program doesn't know are passed over, and the files have some:
`SEED:` in `EXECUTOR.INF`,
`SOUDN:` in `GROMAS.INF`, `EVENT_MASK` without its colon in `JABSHIP.INF`,
and a `SPEED:` and a `MESSAGE:` at the end of a `STOP:` line in
`SECBASE.INF`.

## In Reluva

- `parseScript` (`src/engines/jedi/formats/objects.h`) reads one into items,
  each with its elevators, triggers and chutes, keeping every setting as
  it's written, the unknown ones too.
- `Machinery` (`src/engines/jedi/world/machinery.h`) makes the machines of them.
- The data viewer's *Texts* page shows the file.
- `reluva-tool jedi formats <install> inf` reads them all.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs), for
  what the settings mean.
- **How it was checked:** all 14 read to their ends, and every setting in
  them counted by its number of words; and `jedi.unit.texts`, on one made in
  the test, whole, wrong in several ways, and damaged. The levels are ones
  a fan has changed.
