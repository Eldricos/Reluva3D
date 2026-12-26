# Dark Forces: the cheats

> **Status:** done · **Code:** `src/engines/jedi/game/cheat_codes.cpp`, `src/engines/jedi/world/cheats.cpp`, `mission.cpp` · **Checked against:** the original's own code, frame by frame, and the map pixel by pixel · **Confidence:** confirmed unless marked

## Overview

Words typed in a mission that give the player things, take the rules away or go to
another mission. Addresses are `DARK.EXE`'s.

## How it works

### Typing one

At `0x120b2` and `0x132ca`. `L`, then `A`, then the word, a letter after another at any pace.
From the `A` on, each key pressed is for the cheat alone, till a word is whole or no word begins
like that any more.

### What each does

The words are at `0xe4d11`, and where each goes at `0x12138`:

| Word | What it does | Message |
|---|---|---|
| `LACDS` | The map shows all of the level's walls and what stands there (`0x1cb79`); again, also the openings without a step; again, what's been seen | |
| `LANTFH` | Puts the player on the floor in the middle of the map, on the layer it shows, or says *Sector Not Found* (`0x1c6c2`) | |
| `LAPOGO` | Any step can be climbed, however high, or no longer | 700 |
| `LARANDY` | A super charge ([fighting.md](fighting.md#the-weapons)) | 701 |
| `LAIMLAME` | Nothing does harm any more, or it does again | 702 |
| `LAPOSTAL` | Every weapon and all supplies, with goggles, cleats and mask (`0x29ff8`) | 703 |
| `LADATA` | Where the player is, over the picture, or no longer (`0x1bbc2`) | |
| `LABUG` | The player is thin, and gets much lower as they crouch, or no longer | 705 |
| `LAREDLITE` | The enemies stand still, and nobody is in anyone's way, or no longer (`0x338c8`) | 706 |
| `LASKIP` | The mission is done | |
| `LABRADY` | Whole health and shields, and full supplies for the weapons that are there (`0x29eb4`) | 708 |
| `LAUNLOCK` | Every key, code card and other thing to carry (`0x29f70`) | 709 |
| `LAMAXOUT` | Both `LAPOSTAL` and `LAUNLOCK` | 710 |

`LASECBASE`, `LATALAY`, `LASEWERS`, `LATESTBASE`, `LAGROMAS`, `LADTENTION`, `LARAMSHED`,
`LAROBOTICS`, `LANARSHADA`, `LAJABSHIP`, `LAIMPCITY`, `LAFUELSTAT`, `LAEXECUTOR` and `LAARC` go to
the mission of that level, from its briefing.

- **Those that give health** bring a dead player back too.
- **They last** from one mission to the next, till the game is left: the map, any step, the thin player,
  the still enemies and the place shown. `LAIMLAME` is for the mission.
- **The enemies stand still** each at its next turn, and then look every 2 seconds whether that's over. What
  flies already goes on.

## In Reluva

- `CheatCodes` hears the words, and `MissionPlay::cheat` does what's of the map and the mission;
  the rest is `Mission::cheat`. What lasts is in `Cheats`, which the `FrontEnd` keeps.
- `reluva-tool jedi play` takes `+` and a word, without its `la`, as one of its parts.
- Going to another mission differs in what comes after
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given.
- **How it was checked:** as the weapons were
  ([fighting.md](fighting.md#sources-and-checks)), by fights and walks with each of them on; and
  the map drawn by the original's routine (`0x1bfbf`) in 8 levels, with each of what `LACDS` shows, against
  Reluva's. `jedi.unit.cheats` types and tries them, and `jedi.unit.missions` does so with the
  mission's keys.
- **Not compared:** what's typed, and what follows a mission gone to, in the running original: both are
  from the code.
