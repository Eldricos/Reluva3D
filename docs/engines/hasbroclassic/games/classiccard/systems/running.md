# Parker Brothers Classic Card Games: running the game's own program

> **Status:** partial · **Code:** `src/engines/hasbroclassic/host/`, `src/engines/hasbroclassic/hasbroclassic.cpp`, `src/engines/hasbroclassic/tools/play.cpp` · **Checked against:** runs of the English CD's `ClassicCard.exe` in the x86 emulator, and its code; [recordings](../research/recordings.md) of the original · **Confidence:** confirmed by those runs unless marked

## Overview

`ClassicCard.exe` runs unchanged, but for two slips put right, as it
[quits](#quitting) and in [Mille Bornes](#carrying-a-card-in-mille-bornes), in Reluva's
[x86 emulator](../../../../../common/x86/README.md), with Windows stood in
for. This page says what the program does as it runs, and what Reluva
gives it. Play over a network is in [network.md](network.md).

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

A run at 1 ms a turn and one at 2 ms deal the cards at the same moment. In
recordings of the original the counter moves on every 26 to 27 ms, and
the cards are dealt as fast as in Reluva *(confirmed)*
([recordings.md](../research/recordings.md#speed)).

### Its window

The program makes an 800 by 600 window with a thin frame, maximizes it
(0x418f72), and takes the size of its inside (0x418f8f) for its screen's
*(from the code)*. Windows puts a maximized window's frame outside the
screen, so that's 800 by 600. If it were any less, the edges would stay
black, and Ace's movie, which is 800 by 600 itself, would lose its first
picture, the only whole one.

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
  Tom's of Gin Rummy is `Tom.rmy`.

Their layouts are in [dat.md](../formats/dat.md) and
[sav.md](../formats/sav.md).

### When a game may be saved and loaded

A saved game is loaded from within a game of the same kind: the **?**
menu's disk can't be chosen before one is started. Each game answers for
itself whether it may be saved, and whether one may be loaded over it, by
two functions of its screen (at 0x40 and 0x44 of the screen's table)
*(from the code)*:

| Game | May be saved |
|---|---|
| Gin Rummy, Free Parking, Mille Bornes | On the player's turn (0x507448, 0x4e4020, 0x4e30d6) |
| Spades | On the player's turn (0x516909); while it asks for their bid, the **?** doesn't answer |
| Rook | On the player's turn (0x4f9507), and as Spades |
| Hearts | On the player's turn, once the cards are passed (0x515985) |
| Cribbage | On the player's turn, once the crib has its cards (0x5313f4) |
| Rack-O, Solitaire | Always (0x50a3e9, 0x4fd93e) |

Loading goes by the same, but in Rook always. A load while cards are
still being dealt puts the saved cards down and goes on dealing over them.

There's no other way to a saved game: the numbers the program takes on
its command line are for a game across the network
([program.md](../research/program.md#its-developers-ways-in)).

### Quitting

As it leaves, the program goes once more through what's on the screen
(0x4a59a3), and is to pass over what has no picture any more. It checks
for the picture (0x4a5a18) before it has read which picture it is
(0x4a5a28), so the first check goes by whatever was left on the stack.
That is what Windows' own code left there, from the call just before, so
on Windows it probably passed *(inferred)*. In the emulator it doesn't, and
the program reads address 0 and stops.

### Carrying a card in Mille Bornes

While a card is carried, the program looks for the board under the pointer
(0x4e2344 to 0x4e23a8), and then for what of that board is under it. Over
none, the variable that says which (`[ebp-0x30]`) was never set, and holds
what was left on the stack. In the emulator that was often the number of a
board that isn't there, and the program stopped, in three of four games
within two minutes. On Windows its own calls probably leave something
harmless there *(inferred)*: in a recording it's played for over 15
minutes and doesn't stop.

### What's never used

Nothing in the program calls its functions for Windows' Open and Save As
dialogs (0x49b820, 0x49b8c3) *(from the code)*.

## In Reluva

- **`GameProcess`** sets the program up: the game's folder as drive C:,
  with the program at its root; `cd/` as drive D:, a CD drive labelled
  `PBCLASSIC`; and its settings, full screen at 800 by 600 in 256 colours.
- **Its window** is sized as it's maximized (`maximizeWindows`).
- **`PALFILE`** says `D:\Classic.pal`, so it doesn't search the drives and
  find `cd/` inside drive C:. With no CD's files it names
  `C:\ClassicCard.exe`, and the program plays without them.
- **What it writes** goes to the game's save folder, and is read back from
  there first. The game's own folder isn't written to.
- **`Player`** runs it on a thread of its own. A turn of its loop takes at
  least 2 ms, about 450 a second, so that the animations move on every
  26 ms. The newest picture is kept for the window every 5 ms at most.
- **Leaving the window** pauses the game: the program is held where it is,
  its clock with it. A game over a network goes on.
- **Pause/Break** holds it in the same way, where *Manual Pause* is on.
- **`mendLeaving`** puts the check and the reading at 0x4a5a18 in their
  right order, if the program's code there is as expected. Quitting from
  the **?** menu then ends the program, and goes back to the launcher.
- **`mendCarrying`** has the loop at 0x4e2344 begin by saying that no board
  is under the pointer, if the program's code there is as expected.
- **`DirectPlayCreate`** answers that there's no such connection: it's only
  asked for the modems ([network.md](network.md#choosing-a-connection)).
- **The pointer's moves** that are waiting become one, as on Windows: the
  program takes one message a turn, and would trail behind a fast mouse.
- **`reluva-tool hasbroclassic play`** plays it with no window, with
  clicks and keys at the times given. On a fixed clock
  (`-fixed-clock <instructions a millisecond>`) a run repeats exactly. With
  `-hurry` each turn takes a step of the animations and none is waited
  for, and `-sweep` clicks a list of places over and over: a whole game
  takes from ten seconds to three minutes so. `-wav` keeps what it
  played, off a fixed clock.

### Opening movies

With *Play Opening Movies* off, `skipOpeningMovies` has the two functions
that play them return at once: the two at the start (0x5625ee) and Ace's
for a new player (0x5625bf). The program does the same itself where it
finds its developers' `nomovies.txt`. The tutorials play either way.

### Continue Game

`Resuming` takes the program to the saved game by what its own buttons
call, a step at a time, when its main loop looks for a message:

1. The save's player is signed in, and the opening movies left out.
2. The save's game is chosen, with its variation, level and number of
   players, and started for one person.
3. It waits until the cards are dealt and it's the player's turn. Where
   the game asks for a decision before it may be loaded over, that's
   made: Bid Is Nil in Spades, Pass in Rook, the first two cards for the
   crib in Cribbage. Hearts is loaded over as it asks for the three cards
   to pass, as its load replaces everything on the table.
4. The **?** menu is opened, left until it's drawn, and closed, and the
   program's own Load called. Without the menu Solitaire's table keeps
   showing the cards just dealt.

Until then the window is black and silent, and no input is taken. The
program's clock is moved on 26 ms each turn with no waiting: a save of
Spades was up in about half a second. If a step can't be taken, or the
game never comes to the player in a minute and a half of its own time, the
game stops and says why.

The hand dealt on the way is never seen or finished. The save isn't
written to.

## Sources and checks

- **Where the facts come from:** `ClassicCard.exe`'s code at the addresses
  given, runs of it with `reluva-tool hasbroclassic play`, and
  [recordings](../research/recordings.md) of the original.
- **How it was checked:** `hasbroclassic.unit.leaving`, `.carrying`,
  `.opening_movies` and `.resuming`, and with the game's own files
  `hasbroclassic.gamedata.games`, `.saving`, `.resume`,
  `.resume_decided` and `.whole_mille_bornes`
  ([TESTING.md](../TESTING.md)).

## Open questions

None known.
