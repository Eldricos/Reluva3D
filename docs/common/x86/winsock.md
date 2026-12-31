# Winsock

## What it is

`src/emulation/x86/winsock.cpp` and `winsock_names.cpp`: Windows Sockets,
for programs run in the [x86 emulator](README.md) that use the network
themselves. An engine that wants it makes a `Winsock` and gives it the
network, `net::Sockets` (`src/common/net.h`); the system's own is
`net::systemSockets()`. The program then talks to whatever it did on
Windows: other copies of the game, Reluva's or not.

## What Reluva supports

- **Both versions:** 1.1 (`WSOCK32.dll`) and 2.2 (`WS2_32.dll`), whose
  calls programs import by number. The version is the one the program asks
  for, as Windows XP's DLLs have it. Without a network `WSAStartup` answers
  `WSASYSNOTREADY`.
- **TCP and UDP over IPv4,** each call waiting or not as the program has
  set the socket.
- **Knowing when:** `select`; `WSAAsyncSelect`'s messages; and
  `WSAEventSelect`'s events, with `WSAEnumNetworkEvents` and
  `WSAWaitForMultipleEvents`. What's told, and when it's told again, is as
  Microsoft's pages of the two lay down.
- **Overlapped calls:** `WSASend`, `WSASendTo`, `WSARecv` and
  `WSARecvFrom`, with several buffers, an event, and
  `WSAGetOverlappedResult`.
- **Options:** broadcasting, address reuse, keep-alive, lingering, the
  buffers' sizes, time limits and `TCP_NODELAY` do what they say. Others
  are kept and read back, but do nothing.
- **Names:** `gethostbyname`, `getaddrinfo` and their like, also as
  messages (`WSAAsyncGetHostByName`). The game waits while a name is looked
  up. A few services' and protocols' numbers are known.
- **This machine's address,** which games show to the player to pass on, is
  the one it would send from, not the loopback address that some systems
  give for its name. `Winsock::address` sets another.
- **Broadcasts** leave by one network only on most systems;
  `Winsock::broadcastTo` can list each network's own broadcast address
  (`net::systemBroadcastAddresses`).

The windows engine gives it no network, or, where a game's record asks,
the machine's own (below). Need for Speed III has a Winsock 1.1 of its own
(`src/engines/nfs/host/winsock.cpp`), with IPX carried over UDP as
[the network links](../net-links.md) carry it, and datagrams lost on
purpose for its tests.

### Not supported

Each is refused with Winsock's error for it, and told to `Winsock::log`:

- IPX and SPX, IPv6, raw sockets (`ping`), multicast.
- Urgent (out-of-band) data.
- Completion routines and completion ports; `WSAAccept`'s condition.
- A name for another machine's address (`gethostbyaddr`).

And, not refused:

- A socket isn't a file handle: `ReadFile` and `CloseHandle` don't know it.
- Winsock 1.1's blocking hook is kept but never called.
- Without host threads ([windows.md](windows.md)), a call that waits in a
  thread of the program's other than the main one holds up them all.

## The machine's own network

`net::LocalSockets` (`src/common/local_sockets.h`) is the network of a PC
with its network software and no card: `WSAStartup` succeeds, and
sockets reach each other in memory, at 127.0.0.1 and the machine's own
name, `reluva`. A game that talks to its own server through its
sockets, as Quake II does, plays alone on it, and nothing leaves the
machine.

- **Datagrams** reach the socket bound to their port, at the any-address
  or 127.0.0.1; one to a port nothing is bound to is lost. One sent to
  another address, a broadcast among them, is refused with
  `WSAENETUNREACH`, as there's no network for it to go on.
- **Streams** connect to a socket listening on their port, are refused
  where none is, and end as each end closes or shuts its sending.
- **Binding** to an address other than the machine's own is refused with
  `WSAEADDRNOTAVAIL`. Ports given out start at 1025 and end at 5000, as
  Windows of the time gave them.
- **Names:** `localhost`, `reluva` and dotted addresses are found;
  others aren't.
- A real PC without a card may have answered otherwise *(inferred)*: the
  refusals are the ones Microsoft's pages of `sendto` and `bind` give
  for a network that can't be reached and an address not the machine's.

## How it works

The network's calls never wait. One that has to is tried again when the
socket is ready, by `Win32Process::wait`, so that the program's other
threads run meanwhile; without host threads, the threads that take turns
get theirs every millisecond.

Messages, events and overlapped calls are seen to when the program waits
or looks for messages (`Win32Process::addEventSource` and `addMessageSource`).
Until then nothing changes in its memory.

A socket keeps two sets of the events that the program asked for: all of
them, and those it may be told of now. Telling takes one out of the second,
and the call that Microsoft's table names puts it back: `recv` for
`FD_READ`, `accept` for `FD_ACCEPT`, a `send` that found no room for
`FD_WRITE`. The end of the connection is told once there's nothing left to
read, which takes a look at the next byte.

The system tells why a connection failed only once
(`net::Sockets::Ready::why`), so the socket keeps it: for `SO_ERROR`, for
`FD_CONNECT`, and for each call after. Windows tells of a connection that
is cut off by the call that finds it so, and that is kept as well.

An `OVERLAPPED` holds `STATUS_PENDING` in its first word while its call is
under way, which `HasOverlappedIoCompleted` reads. After it, the words are
the error, the bytes and the flags; that's Reluva's own choice.

## Sources and checks

- **Sources:** Microsoft's documentation of each function; the Windows
  SDK's headers for the structures, numbers and errors; and its import
  libraries for both DLLs' ordinals, three of which differ, and the
  arguments' sizes. The services' numbers are IANA's.
- *(inferred)*:
  - a call waiting on a socket that another thread closes ends with
    `WSAEINTR`;
  - `getaddrinfo` gives one address, of the kind asked for or of none;
  - what the DLLs answer for a description, and 32767 sockets.
- `tests/common/winsock.cpp` (`common.unit.winsock`) has a program talk to
  itself over this machine's sockets: connections made, refused, ended and
  cut off; transfers larger than the system keeps; datagrams; messages,
  events and overlapped calls; names; and threads. Its "own network" case
  does the same over `LocalSockets`, as Quake II's test's player and
  server talk, and has what would leave the machine refused.
- A program compiled by clang with the SDK's headers and import libraries,
  for each version of Winsock, was run on it with and without host threads.
  It checks the structures' layouts. No game has been.
- **Confidence:** published unless marked.

## Used by

- The [windows engine](../../engines/windows/README.md): its games get
  no network, and Quake II's test the machine's own
  ([its record](../../engines/windows/records.md#parts)).
