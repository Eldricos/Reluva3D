# Streets of SimCity: network play

> **Status:** partial · **Code:** `src/engines/sparkal/host/`, `src/emulation/x86/dplay.cpp`, `src/emulation/x86/win32_threads.cpp` · **Checked against:** the English CD's `Streets.exe`, two copies run in Reluva's x86 emulator on one machine, and its code where marked · **Confidence:** seen, not traced unless marked

## Overview

The plan's phase 8 ([PLAN.md](../PLAN.md#phases)): a network game
between copies of Reluva. The game plays over DirectPlay 2, through
Windows' TCP/IP provider; Reluva's DirectPlay stand-in
([common/x86/dplay.md](../../../../../common/x86/dplay.md)) carries it
between copies, on one machine or on a local network. One copy hosts
a game in a city it chooses; the others join, get the city from the
host if they haven't it, and all drive in it.

## How it works

### The menus

The main menu's Network gives Join Game and New Game *(seen, not traced)*.

- **New Game** opens Windows' Open dialog on `cities\*.sc2` for the
  city, then the provider list (one entry: TCP/IP), then the "New
  Network Game" box: City, Your (the host's name, "Host" at first),
  #Players (2), Starting money ($10000), Bounty ($100) and Package (5).
  Its OK hosts the game, named from the host's name ("Streets - Hosts'
  Game"), and opens the garage; the garage's Exit starts the drive.
  Cancelling the city's dialog gives "Network Intitialization Failed"
  (string 50387, the game's spelling, shown at `0x42b4c2` when
  `0x4a8d70` fails) *(from the code)*.
- **Join Game** asks "What is your name?", then the provider, then lists
  the games found. Choosing one shows "Connecting To Server" until the
  host starts its drive, and the joiner drives in the same city.

### DirectPlay's calls

As made, in order, by both copies *(seen, not traced)*:

1. `DirectPlayEnumerateA` (`DPLAYX.dll` ordinal 2), to list the
   providers in the menu. The game keeps the GUID's pointer it's given
   and hands it to `DirectPlayCreate` (ordinal 1) later
   (`0x5a9ca1`) *(from the code)*.
2. `DirectPlayCreate`, which gives an `IDirectPlay` (version 1); the
   game asks it for `IDirectPlay2A` and lets the first go.
3. The host: `Open` to create the session, `CreatePlayer`, `GetCaps`.
   The joiner: `GetCaps`, `EnumSessions` (2,000 ms, available sessions
   only), `EnumPlayers`, `Open` to join, `CreatePlayer`.
4. `Send` and `Receive`, with flags 8, so not guaranteed: the game
   numbers and answers its own messages. Players are made without an
   event to set, so the game polls (below).

`GetCaps`'s largest message becomes the size of the game's buffer for
`Receive` (`0x5a9ec3`; 0x7fff when it says 1 or less) *(from the code)*.
The game packs its messages' numbers in network byte order, with
WSOCK32's `htonl` and `ntohl` (ordinals 8 and 14), which the shared
emulator stands in for; it opens no socket of its own for DirectPlay.

### The network thread

Once `GetCaps` has answered, the game starts a thread (`0x492ff0`, at
priority −1, below normal) that loops until the game ends: it takes a
critical section, asks the network driver to poll (its method at
`+0x2c`, which reads with `Receive` until there's nothing), does the
game's network work (`0x48d450`) and lets the critical section go
(`0x492f30`) *(from the code)*. It never waits. Neither does the main
thread, which draws as fast as it can; on Windows the scheduler gives
a thread kept from running a turn now and then, so the network thread
gets on. Reluva's scheduler does the same once the engine sets
`starvedAfter`, here 20 ms
([common/x86/windows.md](../../../../../common/x86/windows.md#host-threads-usehostthreads));
without it the host never read the joiner's messages and the joiner
waited at "Connecting To Server" for good. How often Windows 95 let
such a thread run isn't known: 20 ms is a guess that keeps play going.

The game's other network driver, its own sockets (`WSAStartup` at
`0x5a3d5f` and `0x5ab184`; `WSAAsyncSelect` with message 0x501 at
`0x5a3e9a`, `0x5a44b3` and `0x5ab364`), is polled from its window
procedure instead: message 0x501 goes to the driver's handler
(`0x4a6927`, `0x490c80`) *(from the code)*. Nothing in a DirectPlay
game sends 0x501.

### The city

The host sends the city by its file's name and a checksum. The name is
the Open dialog's title (`lpstrFileTitle`), whose buffer's size the
game gives as 0 (`0x5137f2`) and which it hands to the network code
(`0x4a8e46`) *(from the code)*; Windows 95's dialog must have written
the title all the same, or no joiner could find a city *(inferred)*.
The checksum is six 32-bit sums over the file's 32-bit words: each
word, multiplied by its place (from 1), is added to the six in turn,
and the first is then replaced by the number of words (`0x484d20`)
*(from the code)*.

A joiner lists its `cities\*.sc2` and looks for a file of that name
and checksum (`0x484e10`). Without one it asks "Cannot find the city
file, would you like to download it from the server?" (string 0xc4b5).
Yes has the host send the file in pieces of up to about 4.5 KB, each
answered by the joiner (38 bytes), while "Connecting To Server" counts
up (00..10..20..30); the joiner writes it to `cities\` under the name
the host sent, byte for byte the host's file *(seen, not traced)*;
that run was before Reluva's dialog wrote the title, so the name was
`*.sc2`.

### A send that fails

The host sends each player's messages in a loop over its map of
players; a `Send` that fails drops that player (`0x48c010`, calling
`0x4909a0`, which calls `DestroyPlayer`) and the loop goes on over the
map it has just changed, which ends the game with a fault on the
network thread (at `0x48c0ef`) *(from the code)*, seen once. That
happened while Reluva's stand-in refused messages over 1,300 bytes,
which the city's pieces are; it takes up to 65,000 now.

## In Reluva

- **`sparkal::GameProcess`** (`host/game_process.h`, `.cpp`): makes the
  shared `x86::DirectPlay` (`directPlay()`), which offers TCP/IP only
  once its `network` is set; updates it between the program's own calls
  too, at most every 20 ms, so the host answers a joiner whatever its
  menus are doing; and sets the scheduler's `starvedAfter` to 20 ms for
  the network thread.
- **`sparkal::Player`** (`host/player.h`, `.cpp`): hands the engine's
  network to DirectPlay and updates it while the program waits. The
  launcher's pause isn't taken in a session (`DirectPlay::inSession`):
  the game has no pause of its own in network play *(seen, not
  traced)*, and the others would wait on this copy.
- **`SparkalEngine`** (`sparkal.cpp`): the network, UDP through the
  system: the games on the local networks and on this machine are
  found, and the *Join Address* setting (`joinaddress`: `host` or
  `host:port`) adds a
  host further away, as Jedi Knight's.
- **`reluva-tool sparkal host -net`**, and **`-join host[:port]`** for a
  host elsewhere: the run on the machine's network. Two runs on one
  machine, one hosting and one joining, are how it was tried.

## Sources and checks

- **Where the facts come from:** two copies run by `reluva-tool sparkal
  host -net -calls`, one choosing New Game with `Arena.sc2`, the other
  Join Game, their DirectPlay calls and network logs read and their
  frames looked at; the disassembly of `Streets.exe` where marked;
  Microsoft's DirectPlay documentation for the calls, and its "Priority
  Boosts" and "Priority Inversion" pages for the scheduler's boost.
- **How it was checked:** the host's city found by the joiner, and
  downloaded from the host when the joiner's search didn't find it; both
  copies driving in Arena, the other's car on the road ahead, with
  about 2,000 messages sent by the host and 1,000 by the joiner in a
  drive of a minute and a half.
  `sparkal.unit.host` checks that TCP/IP is offered only with a network
  and that `starvedAfter` is set; `common.unit.windows` checks
  `DirectPlayEnumerate` and `DirectPlayCreate` (`directplay 2`) and the
  boost (`starved thread`); `common.unit.drives` the dialog's title.

## Open questions

- How often Windows 95 let the network thread run, and so how far 20 ms
  is from the game's own pace.
- Play over a real network, with loss and delay; only one machine was
  tried. The game's messages aren't guaranteed, so it must resend its
  own.
- More than two players; the session's other settings (Bounty,
  Package) in play.
- The game's own socket driver (WSOCK32's other functions, which the
  shared emulator doesn't stand in for), and what chooses it.
- Why the players are named as they are: the host's player was
  "McGill" and the joiner's "Client", not the names typed.
