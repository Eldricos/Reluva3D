# Winsock

## What it is

`src/emulation/x86/winsock.cpp`: WSOCK32, Windows Sockets 1.1, for programs
run in the [x86 emulator](README.md) that make their own socket calls. They
go to real sockets of the machine's (`net::Sockets`).

## What Reluva supports

- **Sockets** of TCP and UDP over IPv4, blocking or not, `select`, and the
  options games set (`SO_BROADCAST`, `SO_REUSEADDR`, `SO_KEEPALIVE`,
  `SO_LINGER`, the buffers' sizes, `TCP_NODELAY`); others are taken and
  ignored. While a call waits, the program's other threads run.
- **IPX datagrams** (`AF_IPX`), carried over UDP: a node is an IPv4 address,
  its first four bytes; a socket number is a UDP port; the node of all FF is
  a UDP broadcast. A socket bound to any node gets the address its
  broadcasts leave from: the address of the machine's name is 127.0.0.1 on
  many, and games tell players apart by the node. So two copies find each other on one local network, or
  where `broadcastTo` says. `getsockopt` tells of one adapter.
- **Names:** `gethostname`, `gethostbyname`, `inet_addr`, `inet_ntoa` and the
  byte orders.
- **Without a network** `WSAStartup` says `WSASYSNOTREADY`, and a program
  offers no network play.
- **For studying a game:** an address for each copy on one machine
  (`address`), a log of every message (`log`), and packets lost on purpose
  (`drop`).

## What it doesn't

- SPX, and the calls that answer by window messages (`WSAAsyncSelect` and
  the like).
- Real IPX: a copy on Reluva can't meet one on Windows 95.
- Out-of-band data.

## Sources and checks

- The Windows Sockets 1.1 specification, and Microsoft's documentation of
  `AF_IPX` (`wsipx.h`, `wsnwlink.h`).
- `common.unit.winsock` calls the functions as a program does: IPX on a made-up
  network, and a TCP connection on the machine's loopback.
- Two copies of each Need for Speed raced each other on it, by IPX and TCP
  ([net.md](../../engines/nfs/games/nfs3/systems/net.md)), before a socket's
  own address was found as above.
- Copies of Starfleet Academy played each other since, on one machine and
  across a virtual network
  ([network.md](../../engines/stacademy/systems/network.md)).
- **Confidence:** confirmed for IPX and TCP as those games use them,
  published for the other calls.

## Used by

- [Need for Speed III and II SE](../../engines/nfs/README.md)
- [Starfleet Academy](../../engines/stacademy/README.md)
