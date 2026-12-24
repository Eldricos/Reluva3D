# Star Trek: Starfleet Academy: network play

> **Status:** partial · **Code:** `src/emulation/x86/winsock.cpp`, `src/engines/stacademy/host/game_process.cpp`, `src/engines/stacademy/stacademy.cpp` · **Checked against:** `sfa.exe` and `sfad3d.exe` (1.00), copies of them playing each other · **Confidence:** confirmed unless marked

## Overview

The Network page of the main menu plays over IPX, a modem or a direct cable.
Reluva carries IPX over the machine's own network. The modem and the cable
aren't there: each says there's no device.

## How it works

### The kinds of game

| On the menu | In `readme.txt` | What it is |
|---|---|---|
| Neo Anarchy | Neo-Anarchy | Every player against every other, in any of 13 ships |
| Dogfight | Neo-Anarchy (Light) | The same, in the four smallest |
| Assault | Neo-Anarchy (Medium) | The same, in seven of middling size |
| Siege | Neo-Anarchy (Heavy) | The same, in the four largest |
| Galactic War | Galactic War | Two teams, Klingons and the Federation, taking planets |
| Net Profit | Net Profit | Freighters competing for contracts (`netproft.txt`) |

Siege calls itself *NeoAnarchy Heavy*; that Dogfight is Light and Assault
Medium is from their ships *(inferred)*.

### Starting one

*Start Game* asks for the kind, a callsign and a ship, or for Galactic War a
team with the ship. Others who press *Join Game* then see it listed by the
host's callsign, and choose theirs. The host starts it for all who joined.
Neo Anarchy can be joined once begun; `readme.txt` says the last two kinds
can't.

*Setup* has ten channels, Subspace 0 to 9: only those on the same one see
each other.

In play, Enter opens a line to type a message, which all see. A player who
leaves by the game's menu is announced, and the others play on without
them, even without the host.

### On the wire

- **The socket** is 0x6446 (25670) and the channel's number added
  (`0x456892`). It's opened by *Start Game* or *Join Game* and closed on
  leaving, and at no other time.
- **Finding games:** who is joining broadcasts a packet every two seconds or
  so, and each host answers it alone.
- **A player's number** is 0x1ADD1BE2 and the sum of the six bytes of the
  machine's IPX node (`0x456a07`). Every packet carries the sender's, and the
  others answer by it, so two players with one number can't play together.
- **A packet** starts with a count of those sent (4 bytes), the length of
  what follows (2) and the sender's number (4). Each copy sends its ship's
  position, heading and speed about 19 times a second, in 85 bytes: the
  heading at byte 17, a turn's axis times its angle in radians, and the
  position at byte 29, as three floats each.
- **A lost packet:** with one in five lost from the start of play on, a game
  went on, and could be joined. The request to join is sent once; if it's
  lost, *Failed to hear from the game's host* comes up and Join Game has to
  be pressed again.
- **How many** can play isn't settled ([UNCONFIRMED.md](../UNCONFIRMED.md)).

## In Reluva

- **On a local network** nothing has to be set: broadcasts reach the other
  machines, whose firewalls have to let UDP ports 25670 to 25679 in. All play
  on Reluva, as a real IPX game can't be reached
  ([winsock.md](../../../common/x86/winsock.md)). `sfa.exe` and `sfad3d.exe`
  play together.
- **Beyond it,** each player gives the addresses of all the others in *Other
  Players' Addresses*, in the game's settings in the launcher, and has to be
  reachable at them, as over a VPN *(tried only between addresses of one
  machine)*. Two whose addresses' four numbers have the same sum get the same
  player's number, and can't play together; on a network of 254 addresses
  or fewer no two have.
- **The pause is refused** while the game's socket is open, whether asked for
  or by the window losing the focus: the others' game would go on. It opens
  only for a network game, so the rest of the game pauses as before.
- **Closing Reluva** in a network game doesn't tell the others: 40 seconds
  later a copy was still sending to the one gone. Leave by the game's menu.
- **Off** in the launcher (*Network Play*), IPX says *Unknown error*, as with
  no network.

### Two copies on one machine

Give each an address of its own, and both as what broadcasts go to:

```sh
reluva-tool stacademy run <game folder> host.txt -realtime -net \
    -netaddr 127.0.0.2 -broadcast 127.0.0.2 -broadcast 127.0.0.3
```

and the same with `-netaddr 127.0.0.3` for the other. With `-realtime` the
game goes on while a script on standard input, or in a pipe, has no line to
give. `-netlog` writes every packet to a file, and `-netdrop 5:45000` loses
every fifth from the 45th second on.

## Sources and checks

- `readme.txt` (section 5) and `netproft.txt`, in the game's folder.
- `sfa.exe`: its imports from WSOCK32 (by number: 2, 3, 6, 9, 12, 17, 20, 21,
  23, 111, 115 and 116), the addresses above, and its packets, logged.
- Played by scripts, two copies at a time and once three, in December 2026:
  all six kinds started and joined; messages; a ship followed, shot at and
  destroyed, announced to both and back again; a warp in Galactic War; a
  contract taken in Net Profit; the host leaving; one copy ended without
  warning; a third joining a game under way.
- One copy in Reluva's window and one in `reluva-tool`, each in a network
  namespace of Linux's, as two machines on a local network with real
  broadcasts: joined, a message sent with letters that Game Controls had
  given to commands, and a pause refused.
- `stacademy.gamedata.network` ([TESTING.md](../TESTING.md)).

## Open questions

- How many can play, and whether the program ever gives up on a player gone
  silent.
- The rest of the packets.
- Taking a planet, delivering for Geetus and how each kind is won: not
  played.
