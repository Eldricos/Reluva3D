# X-Wing Alliance: multiplayer

> **Status:** partial · **Code:** `src/emulation/x86/dplay.cpp`, `src/engines/xwing/host/game_process.cpp` · **Checked against:** the retail `XWINGALLIANCE.EXE`'s code, and two copies of it played against each other in Reluva · **Confidence:** from the code unless marked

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
  for 32 players.
- **Joining:** the session looked for by `EnumSessions` (`0x5329d0`),
  again and again for up to a minute while none answers, then `Open` to
  join, which may answer that it's still connecting.

### Playing

Each copy makes one player and the host one group. All messages are sent
unguaranteed, under 1,100 bytes: the game numbers and resends its own.
The front end reads them at `0x52d8ec`, flight at `0x49939a`, through the
same object. DirectPlay's own messages tell it who came and went.

## In Reluva

- **To host:** in the combat simulator, *Multiplayer*, *Host Game*,
  *TCP/IP*. The host's UDP port 47624 has to be open to the others.
- **To join:** *Join Game*, *TCP/IP*, and the host's address or name. The
  game doesn't show the host its address: its system's network settings
  do.
- **It never pauses** while in a session, by Pause/Break or by leaving the
  window: the others go on.
- **IPX, modems and serial cables** are answered as not there.
- `reluva-tool xwing play -net` gives a scripted copy the machine's
  network.

## Sources and checks

- **Where the facts come from:** `XWINGALLIANCE.EXE` at the addresses
  given.
- **How it was checked:** two copies on one Linux machine, each by a
  script of clicks in the game's own screens: one hosted, the other
  joined at 127.0.0.1; the host's settings showed at the other; both
  flew an eight-team skirmish with a limit of a minute, each shot down
  and flying again, to its debriefing, where both showed the same
  scores. The tests for DirectPlay itself:
  [dplay.md](../../../../../common/x86/dplay.md#sources-and-checks).

## Open questions

- How it plays between two machines, over a network that loses or delays
  messages: only one machine was tried.
- More than two players, and the missions for several.
- Voice chat, which the game's texts name: not looked at.
