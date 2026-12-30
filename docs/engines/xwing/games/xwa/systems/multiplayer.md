# X-Wing Alliance: multiplayer

> **Status:** partial · **Code:** `src/emulation/x86/dplay.cpp`, `src/engines/xwing/host/game_process.cpp` · **Checked against:** the retail `XWINGALLIANCE.EXE`'s code, and up to four copies of it played against each other in Reluva · **Confidence:** from the code unless marked

## Overview

The game plays by DirectPlay 4, of up to 32 players, over IPX, TCP/IP, a
modem or a serial cable. In Reluva it plays over TCP/IP, between copies
of Reluva: the emulator's DirectPlay has a protocol of its own
([dplay.md](../../../../../common/x86/dplay.md)).

## How it works

### Connecting

- **The providers** (`0x52d780`), by the number `networktype` in
  `config.cfg` keeps: 0 IPX, 1 TCP/IP, 2 a modem, 3 a serial cable. Each
  is tried with `DirectPlayCreate` (`0x52cd06`), and the object's
  `IDirectPlay4A` used.
- **The address** (`0x531e10`) is made by the lobby's
  `CreateCompoundAddress`: TCP/IP, the host's address or name as typed
  (`ipaddress`), and a port if `port_number` is over 5000. The code
  makes an address without the host's too, but its screens don't join
  without one *(confirmed)*.
- **Hosting** (`0x532490`): `Open` to create, with keep-alives and room
  for 32 players (`0x532630`). It asks DirectPlay for keep-alives and not
  for another to take over as host, so a session ends with its host.
- **Joining:** the session looked for by `EnumSessions` (`0x5329d0`),
  again and again for up to a minute while none answers, then `Open` to
  join, which may answer that it's still connecting.

### Playing

Each copy makes one player and the host one group. All messages are sent
unguaranteed, under 1,100 bytes: the game numbers and resends its own.
A message's first two bytes are its type (bits 0 to 6), a number of its
own (bits 8 to 14) and flags. Each message to everyone carries the one
before it again at its end, or `0x39` for none (`0x52e6a0`), which makes
good a single loss; type `0x38` asks for one that's still missing
(`0x52dcd2`, `0x4995d6`).
The front end reads them at `0x52d8ec`, flight at `0x49939a`, through the
same object. DirectPlay's own messages tell it who came and went.

### Getting ready

- **A setting the host changes** clears everyone's *Ready* *(from what the
  copies sent)*. On a slow connection the change may come after a player
  has clicked, who then has to click again.
- **The races,** *Racing Missions* in the host's lobby, are for up to
  eight: the missions of `MELEE/MISSION.LST`.

### Leaving

- **A player who goes** is taken out, and the others fly on *(confirmed)*.
- **When the host goes,** the others are left at an empty cockpit for
  about 35 seconds, and then told in the game's screens that they've been
  disconnected *(confirmed)*. What it waits for wasn't read.
- **On a slow connection** the game says *High Latency* in flight
  *(confirmed)*.

## In Reluva

- **To host:** in the combat simulator, *Multiplayer*, *Host Game*,
  *TCP/IP*. The host's UDP port 47624 has to be open to the others.
- **To join:** *Join Game*, *TCP/IP*, and the host's address or name. The
  game doesn't show the host its address: its system's network settings
  do.
- **It never pauses** while in a session, by Pause/Break or by leaving the
  window: the others go on.
- **IPX, modems and serial cables** are answered as not there.
- **Stopped or closed in a session,** a copy tells the others, who needn't
  wait to find that it's gone.
- `reluva-tool xwing play -net` gives a scripted copy the machine's
  network. `-poor 10 150 100` makes it a poor one: 10 in 100 of the
  datagrams it's sent are lost, and the others come 150 ms late and up to
  100 more, so not all in order.

## Sources and checks

- **Where the facts come from:** `XWINGALLIANCE.EXE` at the addresses
  given.
- **How it was checked:** copies on one Linux machine, each by a script of
  clicks in the game's own screens: one hosted, the others joined at
  127.0.0.1.
  - **Two and four players** flew an eight-team skirmish with a limit of a
    minute, each shot down and flying again, to its debriefing, where all
    showed the same scores. The four scored alike too with every copy's
    connection made poor: `-poor 3 60 40`, and `-poor 10 150 100`.
  - **Leaving:** one of four stopped in flight, and then the host.
  - **A race:** three at the start of *Ringer 1* saw the same countdown
    and places. It wasn't flown.
  - **The messages:** the copies' datagrams were written down and read.

  The tests for DirectPlay itself:
  [dplay.md](../../../../../common/x86/dplay.md#sources-and-checks).

## Open questions

- How it plays between two machines: only one was tried.
- More than four players, and a race flown to its end.
- In a race the host's display names the first ring's side, *Salvage
  Yard*, where the others' say *Unknown*: whether the original's do.
- Voice chat, which the game's texts name: not looked at.
