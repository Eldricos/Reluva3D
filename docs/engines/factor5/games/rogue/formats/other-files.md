# Rogue Squadron 3D: the files Reluva doesn't read

> **Status:** unknown · **Code:** none · **Checked on:** English 1.3, all 71 files · **Confidence:** inferred unless marked

## Overview

What's in the archives of kinds that have no reader, and why not. The
hosted game reads them all by its own code, so nothing in Reluva needs
them yet; `reluva-tool factor5 formats` counts them.

| Files | How many | Why not |
|---|---|---|
| Cut scenes, `cuts/id*` | 34 | Only the start is worked out |
| The front end's screens, `.SLB` | 23 | Plain text: there's nothing to decode |
| The front end's scripts, `.S` | 6 | Plain text |
| The sound library's `pool_SND`, `proj_SND` | 2 | [snd.md](snd.md#in-reluva) says |
| Settings, `medal_info` and four others | 5 | Small tables, below |
| `ZSCRNWIPEPAGEFLIP.TGA` | 1 | Not a picture: 11 MB that start as no file Reluva knows |

The [missions' scripts](gvm.md) are read, but not their instructions.

## Layout

### Cut scenes

The missions' opening and closing scenes. They start `F5KK`, then the path
of the file each was made from, a VRML scene (`.wrl`). At 68 is a 4-byte
number from 160 to 1510, perhaps the scene's length in frames
*(guessed)*. The rest isn't worked out.

### Screens and scripts

An `.SLB` lists a screen's objects, a field to a tab, with lines of a
C-like language among them; an `.S` is a file of that language. The
program's own interpreter runs them.

### `medal_info`

684 bytes: for each of 19 missions, what bronze, silver and gold ask for,
12 bytes each.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The time, in minutes: a float |
| 4 | 2 | Enemies destroyed |
| 6 | 2 | Shots that hit, in percent |
| 8 | 2 | Friends saved |
| 10 | 2 | 1 in some golds: the bonus found |

### The other settings

| File | Size | What it holds |
|---|---|---|
| `weapon_info` | 64 | 16 pairs of 2-byte numbers, not worked out |
| `start_CFG` | 3 | The text `0` |
| `gamesave`, `cuts/cutsave` | 32 each | `gamesave` starts `ESRN` and has `RS64` in it: left from the Nintendo 64 game |

## In Reluva

Not read. `reluva-tool factor5 extract` copies one out.

## Sources and checks

- **Where the facts come from:** the files' bytes; the medals' fields,
  from their values and what the game's medals ask for.
- **How it was checked:** `medal_info`'s size comes to 19 missions of
  three, and in all of them the time falls and the counts rise from
  bronze to gold, or stay.

## Open questions

- The cut scenes' layout.
- What the numbers in `weapon_info` are.
