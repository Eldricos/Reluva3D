# StarCraft: network games

> **Status:** partial · **Code:** `src/emulation/x86/winsock.cpp`, `src/engines/starcraft/host/game_process.cpp` · **Checked against:** two to four copies of the original 1.05, and two of 1.00, on Reluva · **Confidence:** from the code unless marked

## Overview

*Multiplayer* offers four connections: Battle.net (`battle.snp`), and a
local network over IPX, a modem and a serial cable (all `standard.snp`).
Reluva carries the local network's; how to use it is in the
[README](../README.md#network-games).

## How it works

Addresses are in `standard.snp` of 1.05, 98,794 bytes.

### Reaching the network

The provider imports no network library. Its IPX part loads `wsock32.dll`
itself (0x180015ac) and asks for nine functions by ordinal (0x180015f6).
Then it opens two IPX datagram sockets (0x18001755):

| Socket | Used for | Read by |
|---|---|---|
| 0x17df | Finding games | One thread (0x18001a10), which asks for games as it starts |
| 0x17e0 | The game's own messages, in and out | One thread, or two on Windows NT (0x18001e10) |

The reads block, and closing the sockets (0x18001100) ends them.

### Finding a game

Messages on 0x17df, little-endian; one of the wrong size or checksum is
dropped (0x18001a9c):

| Offset | Type | Meaning |
|---|---|---|
| 0x00 | u16 | Checksum of the rest (0x180020d0) |
| 0x02 | u16 | Size of the whole message, 0x14 or more |
| 0x04 | u16 | 0 a game, 1 a game withdrawn, 2 a question |
| 0x06 | u16 | 0 |
| 0x08 | u32 | The program: another program's games are left out |
| 0x0c | u32 | Its version |
| 0x10 | u32 | Given to Storm with the game; its meaning isn't traced |
| 0x14 | string | The game's name, and after it a second string and the game's own bytes |

- **A question** goes to every machine, at most once in 400 ms while the
  list of games is up (0x18002f84). A machine with a game open answers it
  alone (0x18001fb0).
- **A game** is told to every machine when it's made (0x18002e3b), and is
  known by the address its message came from, with 0x17e0 for the socket
  (0x18001bc1).

### Playing *(confirmed)*

- The copies go step by step together: at *Normal* 67 ms a step, never more
  than two steps apart whenever they were read, with two and with four
  players.
- With every tenth message of each copy lost, a game kept that speed.
- A copy no longer heard stops the others at *Waiting for players*. Heard
  again after 13 seconds, the game went on. After 45 the others can drop it
  (*Drop Players*), and the game goes on without it.
- A player who surrenders gets the scores; the last one left is told of
  their victory.

## In Reluva

- **IPX goes over UDP** ([winsock.md](../../../common/x86/winsock.md)):
  sockets 0x17df and 0x17e0 are UDP ports 6111 and 6112. The questions go to
  every network the machine is on, and to the computers named in *Other
  Players' Computers*.
- **Nothing but IPX is let through.** `battle.snp` holds Battle.net's
  addresses of 1998, whoever has them now. Choosing Battle.net brings the
  list of connections back, with no message.
- **Pausing** is refused while a socket is open, in a game or in the list
  of them, and leaving the window doesn't pause: the others would wait. The
  game's own menu has a pause for everyone.
- **A modem** gives the game's *Unable to initialize network provider*. The
  cable asks for a player's name; what comes after wasn't tried, and there's
  no serial port for it.
- `reluva-tool starcraft play` takes `-net <address>` for its own and
  `-peer <address>` for another copy's, for several on one machine.

## Sources and checks

- **Where the facts come from:** `standard.snp`'s code at the addresses
  given, and copies of the game playing each other.
- **How it was checked:** two copies of 1.05 on one machine for the steps, lost
  messages, a lost player and a surrender, and four copies for the steps;
  and two copies of the launcher's program, each in a network namespace of
  its own with a cable between, which found each other by broadcast.

## Open questions

- Two real computers, and Wi-Fi: not tried.
- More than four players: not tried.
- 1.00's steps: two copies of it played for 45 seconds with nothing waited
  for, but its steps weren't counted.
- Whether 1.05 and 1.00 see each other's games: not tried.
- A network game played to its end, or saved: not tried.
