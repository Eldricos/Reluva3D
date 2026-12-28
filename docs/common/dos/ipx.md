# IPX

## What it is

Novell's IPX driver as a DOS game calls it: in
`src/emulation/dos/ipx.cpp` (`dos::Ipx`), found by interrupt 2Fh's
7A00h and called at its entry point with event control blocks (ECBs)
in DOS memory. Its packets go to other copies of Reluva as UDP
datagrams ([network links](../net-links.md)). It's in
[the DOS machine](machine.md#network) when its settings ask for it, and
it's item D20 of the [expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **Finding it** *(published)*: 2Fh's 7A00h gives AL FFh and ES:DI the
  entry point, F000:F000. A protected-mode program asks through
  [DPMI](dpmi.md)'s 0300h, and calls the entry point through 0301h,
  which the machine serves in place of the real-mode code there.
  Interrupt 7Ah, the older entry, does the same through 0300h.
- **The functions**, by BX *(published)*:
  - 0000h opens a socket: DX its number, high byte first, or 0 for one
    given out (from 4000h); AL 00h, FFh if it's open, FEh if no socket
    can be had.
  - 0001h closes one, cancelling its ECBs (FCh).
  - 0002h gives the immediate address for a target: its node, as every
    machine is on one network.
  - 0003h sends: the ECB's fragments gathered into one packet, the
    checksum (FFFFh), length and source filled in, to the immediate
    address's node at the header's destination socket.
  - 0004h listens: the ECB is in use (FEh) until a packet comes.
  - 0005h schedules an event, AX ticks on (18.2 a second), the ECB in
    use (FDh) till then; 0006h cancels an ECB (completion FCh).
  - 0008h gives the interval marker, the BIOS's tick count.
  - 0009h writes the internetwork address, network 0 and the node.
  - 000Ah gives the driver time, and 000Bh disconnects (nothing to do).
  - 0010h, SPX's check: AL 00h, not there.
- **ESRs** *(published)*: an ECB done with an ESR is queued, and the
  machine calls it between two of the program's instructions, through
  its callback, AL FFh and ES:SI the ECB, IF clear.
- **ECBs** *(published)*: the in-use byte at 08h, the completion code
  at 09h (00h, FCh cancelled, FDh too big for the fragments, FEh
  undeliverable, FFh no such socket), the socket at 0Ah, the immediate
  address at 1Ch and the fragments from 22h.
- **Receiving**: each packet to the first ECB listening on its socket,
  scattered over its fragments; its immediate address the sender's
  node. A packet arrives only when the program calls IPX or the driver
  polls, once a millisecond, as a real driver's interrupt would.
- **Broadcasts**: to the node FFFFFFFFFFFFh, every copy on the network
  hears it but the sender, or each machine on the `broadcastTo` list.

## What it leaves out

- **Event service routines** in real-mode code: an ECB's ESR (its far
  pointer at 04h) is called only if it's a DPMI real-mode callback
  ([the host](dpmi.md#callbacks)); one that isn't is told
  (`onRealCode`), for `reluva-tool dos-run` to list. The ECB's in-use
  byte and completion code are set either way, so a program that polls
  them works.
- **SPX**: none.
- **The ECBs' link field** is ignored, and so are network numbers and
  routing: every machine is on network 0, one hop away.
- **Novell's real IPX**: these are Reluva's datagrams
  ([network links](../net-links.md#what-it-leaves-out)).
- **Packets beyond 576 bytes** are sent as they are; a real network
  limits them.

## How it works

Each socket is a UDP socket bound to the machine's address at the same
port, with broadcast on. A send's packet is gathered from DOS memory,
its header completed, and sent at once; its ECB is finished (in use 0)
before the call returns. A poll reads every socket's waiting datagrams
and finishes the first listening ECB for each. Events are kept on the
scheduler's ticks, so a run's timing is the same each time.

## Sources and checks

- **The functions, ECB and header**: Ralf Brown's Interrupt List: INT
  2F/AX=7A00h, INT 7A and the IPX driver's functions (BX 0000h to
  0010h), and its tables of the ECB and IPX packet header.
- **The node and socket over UDP**: Reluva's own *(from the code)*.
- **Confidence:** published, but for what's marked *(from the code)*,
  and confirmed with a game: two copies of Quake 1.06's shareware, at 127.0.0.2 and
  127.0.0.3, found each other's game and played a deathmatch on E1M1,
  the client in the server's level.

`common.unit.ipx` checks it as a protected-mode program calls it,
through DPMI:

- **Found**: 7A00h through 0300h, the far return at the entry, 7Ah
  through 0300h giving the address, and 0301h anywhere else refused.
- **Exchange**, between two machines on a network in memory: a socket
  opened, again (FFh) and given out; a broadcast heard by the other,
  its header, source and immediate address, and not by the sender; an
  answer to the node, too big for the listener (FDh); a listen
  cancelled, a socket closed cancelling its ECBs and then refusing
  (FFh); the immediate address for a target.
- **Events**: one two ticks on, the interval marker, an ESR queued once,
  an unknown function told, and SPX not there.

`common.unit.dos_machine`'s "network" case has a program on the machine
find IPX through 7A00h, and not find it when the settings leave it out.

## Used by

- [The DOS machine](machine.md#network), with `-ipx` on
  `reluva-tool dos-run`.
