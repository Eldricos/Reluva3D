# Winsock

## What it is

`src/emulation/x86/winsock.cpp`: `WSOCK32.dll`, Windows Sockets 1.1, for
programs run in the [x86 emulator](README.md), on the network the engine
gives it (`net::Sockets`: the machine's, from `System::sockets()`).

## What Reluva supports

- **By ordinal,** as programs import it, or ask `GetProcAddress` for it: the
  sockets' own calls, `select`, `WSAStartup` and `WSACleanup`, the last
  error of each thread, and a machine's name and address.
- **TCP and UDP** over IPv4, blocking or not. While a call blocks, the
  program's other threads run.
- **IPX datagrams, carried over UDP.** A node is the machine's IPv4 address
  (its first four bytes), a socket number the UDP port, and the node of all
  FF a broadcast. The one adapter says it carries 1,470 bytes.
- **`Options`:** an address for each of several copies on one machine;
  machines that broadcasts are sent to instead, for one that broadcasts
  don't reach; IPX alone, without the program's own TCP, UDP or names; and
  hooks that hear each message, or lose it as a bad network would.
- **Without a network,** `WSAStartup` fails, as Windows' does with none
  installed.
- **Not supported:** SPX, the `WSAAsync` calls, out-of-band data, and IPX
  with a real IPX network or another program's way of carrying it. A
  program addresses its packets by each machine's own address, so machines
  with a router between them need to share a network (a VPN).

## Sources and checks

- **Where the facts come from:** the Windows Sockets 1.1 specification, and
  Microsoft's documentation of IPX's addresses (`SOCKADDR_IPX`) and options.
- How IPX is carried over UDP is Reluva's own.
- `common.unit.winsock` finds the functions as a program does, sends an IPX
  broadcast from one socket to another, and checks what's refused.
- Need for Speed II SE's and III's network play, and StarCraft's, were run
  on it, two copies on one machine; StarCraft's four too.
- **Confidence:** published unless marked.

## Used by

- **`nfs`:** Need for Speed II SE and III
  ([network.md](../../engines/nfs/games/nfs2se/systems/network.md)).
- **`starcraft`**
  ([network.md](../../engines/starcraft/systems/network.md)).
