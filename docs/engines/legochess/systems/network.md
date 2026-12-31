# LEGO Chess: network games

> **Status:** done · **Code:** `src/engines/legochess/legochess.cpp`, `src/engines/legochess/host/player.cpp`, `src/emulation/x86/dplay.cpp` · **Checked against:** two copies of the program running in Reluva, and its code · **Confidence:** confirmed unless marked

## Overview

Two people play a game of chess from two PCs. The program does it by
DirectPlay, which Reluva stands in for
([dplay.md](../../../common/x86/dplay.md)), so two copies of Reluva play
each other; one of them and the original on Windows can't, as the
messages on the wire are Reluva's own.

## How it works

### Starting a game

The window in the throne room, *Network game*, has one button for the
kind of connection and three lines:

1. **New game for someone else to join** asks for the game's name, then
   waits for the other player.
2. **Join a game started by someone else** lists the games found on the
   local network, and joins the one clicked.
3. **Enter name or IP address of other computer** takes up to 16
   characters, looks for games there, and lists them.

Then both see the choice of board, pieces and sides, and the game starts
when each has pressed OK.

### In a game

- **Chat:** a click on the other player's portrait opens a line to type.
- **Options** has two buttons: resign, and swap sides, which the other
  player is asked about.
- **A player who is gone,** the program stopped or the network lost, has
  resigned after 15 seconds, by Reluva's DirectPlay giving the link up.

### What the program asks of DirectPlay

- **Interfaces:** `IDirectPlay3A` (0x4665c1), and `IDirectPlayLobby2A`
  (0x465ddf) for the addresses.
- **The kind of connection** is told by `EnumAddressTypes` (0x465c50): an
  Internet address is TCP/IP, a telephone number a modem, none IPX.
- **A session** is for two players, with the flags to keep alive and to
  pass the host's part on (0x44); the game's own number is at 0x474e50.
- **Messages** are guaranteed (0x465c20), read at 0x4233e0, and told
  apart by their first byte: 0, a square pointed at or chosen (0x423290);
  1, a line of chat, up to 128 bytes (0x423210); 2, a command of one byte
  (0x4232e0).

## In Reluva

- **TCP/IP** is the one kind offered, over UDP port 47624 at the host.
  Its firewall has to let that in; over the Internet, its router too.
- **Games are looked for** on the local networks, on this machine, and at
  the name or address typed in the game, once a second while the list is
  open.
- **No pausing:** while a network game is open, from its hosting or
  joining on, Pause/Break and losing focus don't hold the game, which
  would leave the other player waiting and then be taken for gone.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  above, and the program running.
- **How it was checked:** two copies on one machine, with
  `reluva-tool legochess run -network` and with `reluva` itself, by
  script: a game hosted, found in the list and joined; found by the name
  `localhost`; played to checkmate, which both ends showed; a line of
  chat each way; resigning, seen at both ends; swapping sides asked for,
  and asked of the other; one copy stopped, and the other the winner.
- `common.unit.windows`, its `directplay` cases.

## Open questions

- Two machines, and any network but one machine's own, haven't been
  tried ([UNCONFIRMED.md](../UNCONFIRMED.md)).
- What follows once swapping sides is agreed to or refused.
