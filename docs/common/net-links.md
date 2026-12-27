# Network links

## What it is

The links that carry a game's network play over the player's network:
in `src/common/net_link.cpp` (`net::StreamLink` and the IPX
addressing). They have one owner, shared by the
[Need for Speed](../engines/nfs/games/nfs2se/systems/network.md)
engines' Windows stand-ins and [the DOS machine](dos/machine.md#network):

- **A null-modem cable over TCP** (`net::StreamLink`): a serial port's
  bytes, each way, on one TCP connection. NFS's COM ports and modem
  (`src/engines/nfs/host/serial.cpp`) and the DOS machine's
  [UARTs](pc/uart.md) are on it.
- **IPX over UDP** (`net::ipxToUdp`, `net::ipxNode`,
  `net::datagramTargets`): an IPX packet whole in a UDP datagram. NFS's
  Winsock (`src/engines/nfs/host/winsock.cpp`) and the DOS machine's
  [IPX driver](dos/ipx.md) use it.

It's item D20 of the [expansion plan](../expansion-plan.md#d-dos-games).

## What Reluva supports

- **A link's two ends**: `listen:<port>` (or `:<port>`) on one copy,
  `<host>:<port>` or `<host>` on the other, port 2300 if none is given
  (`net::parseLink`). The listener takes one connection at a time; when
  its far end goes, it takes the next. The connecting end tries again
  every half second until the listener is there.
- **The cable's state**: connected or not (`connected()`), which a
  serial port shows as its modem lines: all on while connected, all off
  otherwise.
- **Bytes**: sent as they come, received as they're there, with
  `waiting()` and `purge()` for a port's buffers. TCP keeps them in
  order and loses none.
- **IPX's addresses**: a node is the machine's IPv4 address with two
  zero bytes after it, and a socket is the UDP port of the same number.
  The broadcast node (all FFh) is UDP's broadcast, 255.255.255.255.
  The network number isn't used: every machine is on network 0.
- **Broadcasts to a list** (`datagramTargets`): with addresses given,
  a broadcast goes to each of them instead, never to the machine
  itself. That lets two copies on one machine (127.0.0.2 and
  127.0.0.3), or two over a VPN, find each other.
- **This machine's address** (`localAddress`): the one given, else its
  name's, else 127.0.0.1.

## What it leaves out

- **The modem lines**: DTR and RTS aren't carried to the far end, and
  a port's carrier is only whether the TCP connection is up. A game
  that hangs up by dropping DTR stays connected.
- **The serial line's speed**: TCP carries bytes as fast as it can. A
  port paces them at the rate its program set (the
  [UART](pc/uart.md)), but the link itself doesn't.
- **Real IPX**: Reluva's IPX speaks only to other copies of Reluva. Its
  packets aren't Novell's on the wire, nor any other emulator's
  IPX-over-UDP form *(from the code)*.
- **More than two on a cable**, and a modem's dialling: NFS's modem
  makes its own `AT` commands answer; the DOS machine has no modem.

## How it works

`StreamLink` is one non-blocking TCP socket on any `net::Sockets`,
which is `net::systemSockets()` in the programs. A listener keeps its
listening socket and the accepted stream; a connecting link redials
from `connected()`, at most once every 500 ms. A receive that finds the
other end gone closes the stream, and a listener's next `connected()`
accepts again. What the link does (listening, connecting, connected,
gone) goes to `onSay`, for the host's log.

An IPX packet is carried with its 30-byte header. On receipt, the
source's network, node and socket are written over from the UDP
sender's address, so a packet always says truly where it came from. A
datagram's own size is the packet's.

## Sources and checks

- **Confidence:** from the code: the TCP and UDP forms are Reluva's own,
  made for these links. NFS's network play was worked out on them and
  still races over them ([NFS II SE's network play](../engines/nfs/games/nfs2se/systems/network.md)).

`common.unit.sockets` runs a link on the machine's own loopback: the
link options parsed; a listener on a free port and a link connecting
to it; bytes each way; a purge; the far end gone, seen by the listener;
and a new link taken. `common.unit.ipx`'s "addressing" checks the
nodes, the broadcast and the list of targets. The NFS engine's network
tests (`nfs2se` and `nfs3` hosts) race two copies over them.

## Used by

- [The DOS machine](dos/machine.md#network): its COM ports and IPX.
- The NFS engines' Windows stand-ins: `serial=`, `modem=` and
  `broadcast=` ([NFS II SE's network play](../engines/nfs/games/nfs2se/systems/network.md#in-reluva)).
