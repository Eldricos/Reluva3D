# Game++: saved games

> **Status:** done · **Code:** `src/engines/gamepp/snapshot.h`, `src/engines/gamepp/commands/saved_games.cpp`, `src/engines/gamepp/native_game.cpp` · **Checked against:** the game's scripts and its program's code; its own saved games haven't been compared · **Confidence:** from the code

A saved game is everything there is at one moment: each object with its
data and where each of its threads is, what's on the stages, what each side
has seen, and what's being spoken. The mission isn't started again when one
is loaded; it goes on.

## Overview

The scripts ask for everything through Save Game (`0x382`):

| Command | What it does |
| --- | --- |
| `0xa` | Looks for the saved games there are (0x689860) |
| `0x14` | How many slots there are |
| `0x1e` | The name of the one in a slot, empty for none (0x689c90) |
| `0x28` | Loads one (0x689db0) |
| `0x32` | Saves to a slot by a name; two more values are always 0 (0x689f50) |
| `0x3c` | Deletes one (0x68a100) |

The player's are in slots 1 to 9. Slot 29 is for the game the scripts save
by themselves.

## How it works

An object can ask to be left out (`0x230/43`, 0x644410): the pause menu and
the list of saved games do. A game that's loaded is therefore never paused,
though it was saved from a pause.

Once a game is loaded, each object is sent the event of it (26). In the
program the stages aren't saved, and it's then that the scripts make their
models, lights and text again.

## In Reluva

**When.** A script only asks. The saving or loading is done at the end of
the step, when no script is in the middle of a line.

**Which game it's from.** A saved game starts with a number made from the
names and sizes of the game's files, and isn't loaded with others: one
from 1.0 doesn't load in 1.1, as in the original.

**What's kept.** Each class says what it has in one function, `keep`, which
both writes and reads it, so that the two can't differ. Files aren't kept
but named: the objects' templates, models, animations and fonts are read
again in the same order, as the scripts hold the numbers that the order
gave them.

**The stages.** They are kept too, as they are. At the event of a load the
scripts put their things there again, and the old ones, which no script
holds then, are cleared as any others are. The operators that would rebuild an emitter (`0x1ca/110`) or a sky
(`0x1bc/10e`) do nothing.

**What isn't kept.** The player's options: a loaded game takes those of
now. A sound effect that was playing is not heard again; the music starts
the piece it was in.

**Continue Game.** The launcher lists the saved games by name and time. One
that's chosen there is loaded once the first screen's scripts have read the
player's options, 39 steps after the start; until then nothing is shown.

**If it can't be loaded.** The game being played goes on, and the log says
why. The saved game is read into a new game beside the one being played,
which takes its place only once all of it is right.

**The files.** `save01.reluva` and so on, in `Saved Games` in the game's
save folder. They are Reluva's own: the program's `.sav` files hold its
memory as it was, with the addresses in it, and can't be used.

| Field | Type | What it is |
| --- | --- | --- |
| Magic | u32 | `0x47534647` |
| Version | u32 | 1; one of another version isn't listed |
| Name | u32 length, text | What the player called it |
| Check | u32 | The CRC-32 of the rest |
| The game | | What `keep` writes, 1.5 to 3 MB |

## Sources and checks

- The program's own code, at the addresses above, and the scripts of the
  pause menu, the list of saved games and the objects that answer a load.
- Each of the 23 missions after the first was played for 2,600 frames and
  saved. The saved game was loaded in a second game and both were played
  on for 240 steps. What each would have saved then was the same, byte for
  byte.
- The file of a player who has finished both campaigns
  ([sfe.md](../formats/sfe.md)) was made in Reluva and read by the hosted
  game, which then lists every mission.
- In the first mission of the Empire a game was saved by the pause menu,
  and loaded by the same menu from within another mission.
- Missions 7 and 21 were each loaded five times running, and played on for
  16 frames after each. They then showed no more things than the same
  missions played on without a load.
- Unit tests: `gamepp.unit.saved_games`, and *kept* in
  `gamepp.unit.machine`.

## Open questions

- What the program does with a saved game while a line is spoken or a sound
  plays.
