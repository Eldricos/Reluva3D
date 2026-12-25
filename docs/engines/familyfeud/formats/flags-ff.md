# Family Feud: the questions asked (`flags.ff`)

> **Status:** decoded · **Code:** `src/engines/familyfeud/formats/player_files.h` · **Checked on:** the one file at hand, and one made up for the game to read · **Confidence:** from the code unless marked

## Overview

Which sets of questions ([ff.md](ff.md)) have been asked, so that none
comes twice until all have. Despite its extension it isn't a question file.

## Layout

Text: 184 numbers, 0 or 1, each followed by a space, 368 bytes in all.
They're 46 groups of four. Group *n* is for:

| Number | Set |
|---|---|
| 1 | The first of `qs<n>.ff` |
| 2 | The second of `qs<n>.ff` |
| 3 | The first of `fq<n>.ff` |
| 4 | The second of `fq<n>.ff` |

1 is asked. There are only 30 Fast Money files, so the last 16 groups' third
and fourth numbers mean nothing.

## Behaviour

All of it at `0x2dae`, as a set is chosen:

- **A file that's missing** counts as all 0. One that ends early is deleted,
  and counts as all 0 too.
- **The file is chosen** by a random number. The search begins at the one
  after it, and goes round until one has a set that isn't asked.
- **When every set has been asked,** all of that kind are set to 0 again.

The whole of how a set is drawn will be written up with the rules
([PLAN.md](../PLAN.md#phases)).

## In Reluva

- **Read and written** by `readQuestionFlags` and `writeQuestionFlags`
  (`src/engines/familyfeud/formats/player_files.cpp`).
- **`reluva-tool familyfeud record <flags.ff>`** prints how many are asked.
- The game doesn't use them yet.

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the address given.
  ModdingWiki's page ([listed](../REVERSE_ENGINEERING.md#sources)) agrees
  on the layout.
- **How it was checked:** a file with one of the rounds' sets left made the
  game ask it, in DOSBox. Fast Money hasn't been seen running.
  `familyfeud.unit.player_files` writes one and reads it back, whole and
  damaged.
