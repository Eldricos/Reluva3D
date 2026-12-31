# Parker Brothers Classic Card Games: running the game's own program

> **Status:** partial · **Code:** `src/engines/hasbroclassic/host/`, `src/engines/hasbroclassic/hasbroclassic.cpp`, `src/engines/hasbroclassic/tools/play.cpp` · **Checked against:** runs of the English CD's `ClassicCard.exe` in the x86 emulator, and its code; not the original on Windows · **Confidence:** confirmed by those runs unless marked

## Overview

`ClassicCard.exe` runs unchanged, but for one slip put right as it
[quits](#quitting), in Reluva's
[x86 emulator](../../../../../common/x86/README.md), with Windows stood in
for. This page says what the program does as it runs, and what Reluva
gives it. There's no network play yet.

## How it works

### The main loop and its clock

The program never waits. Each turn of its loop looks for a message
(`PeekMessageA`), looks at the clock (`timeGetTime`), draws, and puts the
whole screen on the primary surface with one `Blt`. In the emulator, let
run, that's over 800 turns a second.

Its animations go by the clock, not by the turn. A counter moves on once
**more than 25 ms** have passed since it last did, and starts again from
that moment (0x56170d for the menus, 0x4d7c0f for the pictures that move)
*(from the code)*. So how fast they go depends a little on the turns: they
can only move on at the end of one.

| Turns take | The counter moves on every |
|---|---|
| 1 or 2 ms | 26 ms |
| 16.7 ms, a turn a display's frame | 33 ms: a fifth slower |
| 40 ms | 40 ms |

A run at 1 ms a turn and one at 2 ms deal the cards at the same moment. A
PC of 1999 took longer over a turn than that, by how much isn't known, so
the original may well have played a little slower than Reluva does
([UNCONFIRMED.md](../UNCONFIRMED.md)).

### The movies

`SMACKW32.DLL` plays them, 15 frames a second, by the clock: the two at
the start take the 23 and 22 seconds their files say. Escape skips the one
playing. Ace's, before the choice of game, takes the whole program until
it ends or is skipped.

### Without the CD's files

The program plays on:

- **A movie that isn't there** is looked for on every drive from A: to
  Z:, and passed over.
- **A tune that isn't there** isn't heard. The sound effects and voices
  are.

It does ask for the CD itself, by its `Classic.pal`
([game-files.md](game-files.md#finding-the-cd)). It tries the place it
found it last first, `PALFILE` in its settings, and if a file is there
only opens it (0x403339 to 0x4033d1).

### What it writes

All in its own folder:

- `Player_Card9.dat`: the players, written as each is added.
- `saved games\<player>.<game>`: one saved game for each player and game.
  Tom's of Gin Rummy is `Tom.rmy`, 255 bytes.

A saved game is loaded from within the game it's of: the **?** menu's disk
can't be chosen before one is started.

### Quitting

As it leaves, the program goes once more through what's on the screen
(0x4a59a3), and is to pass over what has no picture any more. It checks
for the picture (0x4a5a18) before it has read which picture it is
(0x4a5a28), so the first check goes by whatever was left on the stack.
That is what Windows' own code left there, from the call just before, so
on Windows it probably passed *(inferred)*. In the emulator it doesn't, and
the program reads address 0 and stops.

### What's never used

Nothing in the program calls its functions for Windows' Open and Save As
dialogs (0x49b820, 0x49b8c3) *(from the code)*.

## In Reluva

- **`GameProcess`** sets the program up: the game's folder as drive C:,
  with the program at its root; `cd/` as drive D:, a CD drive labelled
  `PBCLASSIC`; and its settings, full screen at 800 by 600 in 256 colours.
- **`PALFILE`** says `D:\Classic.pal`, so it doesn't search the drives and
  find `cd/` inside drive C:. With no CD's files it names
  `C:\ClassicCard.exe`, and the program plays without them.
- **What it writes** goes to the game's save folder, and is read back from
  there first. The game's own folder isn't written to.
- **`Player`** runs it on a thread of its own. A turn of its loop takes at
  least 2 ms, about 450 a second, so that the animations move on every
  26 ms. The newest picture is kept for the window every 5 ms at most.
- **Leaving the window** pauses the game: the program is held where it is,
  its clock with it.
- **`mendLeaving`** puts the check and the reading at 0x4a5a18 in their
  right order, if the program's code there is as expected. Quitting from
  the **?** menu then ends the program, and goes back to the launcher.
- **`DirectPlayCreate`** fails, so only Hot Seat can be chosen under
  *Multiplayer*.
- **`reluva-tool hasbroclassic play`** plays it with no window, with
  clicks and keys at the times given. On a fixed clock
  (`-fixed-clock <instructions a millisecond>`) a run repeats exactly.

### Opening movies

With *Play Opening Movies* off, `skipOpeningMovies` has the two functions
that play them return at once: the two at the start (0x5625ee) and Ace's
for a new player (0x5625bf). The program does the same itself where it
finds its developers' `nomovies.txt`. The tutorials play either way.

## Sources and checks

- **Where the facts come from:** `ClassicCard.exe`'s code at the addresses
  given, and runs of it with `reluva-tool hasbroclassic play`.
- **How it was checked:** `hasbroclassic.unit.leaving` and
  `.opening_movies`, and with the
  game's own files `hasbroclassic.gamedata.games` and `.saving`
  ([TESTING.md](../TESTING.md)).

## Open questions

- How long a turn took on the PCs of the time, and so how fast the
  original's animations went: to be measured from a recording.
