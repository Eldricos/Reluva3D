# Star Wars Battlefront: Reluva's network protocol

> **Status:** done · **Code:** `src/engines/zero/net/` · **Checked on:** Reluva's own · **Confidence:** confirmed

## Overview

What two copies of Reluva say to each other when they
[play together](multiplayer.md). It's Reluva's own design; nothing in it is
the original's. It's version 1: a machine with another version isn't let in.

## How it works

Everything's in UDP datagrams, to the host's port 28540 or whichever it got.
Numbers are little-endian. A text is a byte for its length, then its UTF-8.
Every datagram begins `RZ` and a byte for its kind.

### Before there's a key

| Kind | Name | After it |
|---|---|---|
| 1 | Query | The version (16 bits), and a number to have back |
| 2 | Info | The version, that number, a session's description |
| 3 | Hello | The version, a fingerprint of the game's files, the guest's public key |
| 4 | Answer | The guest's key, the link's number, the host's public key |
| 5 | Refusal | The guest's key, and why |

A session's description is its number (32 bits), its name, its map, how many
people are in it, a byte of flags (1 a password, 2 dedicated) and its rules:
most people, most computers' soldiers a side, the difficulty, the start
count, and flags (1 team damage, 2 heroes, 4 auto-assign, 8 names).

The reasons are 1 full, 2 the password, 3 the version or the files, 4 sent
away, 5 the host is gone, 6 nothing's there, 7 the battles came apart.

### A link

Both ends make a new pair of X25519 keys. The link's key is an HMAC-MD5,
twice for its two halves, by the secret they share, over both public keys
and the password. So a guest with another password has another key, and
nothing they send can be read; the password itself is never sent.

A sealed datagram (kind 7) is the link's number, the datagram's own number,
and the rest sealed with ChaCha20-Poly1305
([crypto.md](../../../../../common/crypto.md)). One that has come already, or
is more than 64 behind the latest, is dropped. Inside:

| Bytes | Field |
|---|---|
| 4 | The sender's clock, in milliseconds |
| 4 | The other's clock as last heard, with the time since: what's left is the ping |
| 4 | The number of the next message it expects |
| 4 | The number of the first message here |
| 1, then each | How many messages, and each with its length (16 bits) |
| the rest | Beats or moves, below |

Messages are sent again with each datagram until the other end says it has
them, and are taken in order.

| From the host | After it |
|---|---|
| 1 Welcome | The guest's seat, 0 to 31, and the session's description |
| 2 Members | How many, then each one's seat, name and ping |
| 3 Battle | Its number, map and seed, and the rules |
| 4 Said | Its kind (chat, to a side, joined, left), a name, a text |
| 5 Voting | Whose seat (255 for none), how many said yes, the seconds left |
| 6 Bye | Why |

| From a guest | After it |
|---|---|
| 1 Enter | Their name |
| 2 Say | Whether it's for their side, and a text |
| 3 Boot | A seat |
| 4 Gone | |

### Moves

What somebody does in a thirtieth of a second, as what's changed since the
last: a byte for which parts follow.

| Bit | Part |
|---|---|
| 1 | Forward and to the side: four bits each, -7 to 7 |
| 2, 4 | The turn, and the look up: 16 bits each, in 8,192nds of a radian |
| 8 | What's held or pressed: 10 bits in 16 |
| 16 | The next or last weapon, the other weapon, and seat: two bits each |
| 32 | The side, class and post chosen: a byte each, 255 for no post |

### Beats

A beat has a byte of flags (1 no time passes in it, 2 people come or go);
then, with the second, how many come or go, and each one's seat, whether
they come, and with that their side and name; then the seats whose moves
aren't just the last ones held on, and those moves.

The rest of a **guest's** datagram: the battle's number, the first beat it
still needs, the last checksum with the number of beats it's after, and its
moves that the host doesn't have yet, by number. It's sent with each new
move.

The rest of a **host's**: the battle's number, the next move it expects from
the guest, how many beats there are, and as many as fit from the first the
guest hasn't been sent, each with the number of the first of the guest's
moves that isn't in it or any before. They go as often as the host's option
for ticks says, 20 times a second as it is. What hasn't been had after 0.4
seconds is sent again. A guest far behind gets ten datagrams at a time.

### Time

- A guest's moves wait at the host until their beat. If two or more have
  waited all through the last second, two are put together, so the wait
  doesn't stay long.
- An end that's heard nothing for 15 seconds gives up.
- Someone who said hello has 5 seconds to show that they have the password.

## In Reluva

`link.cpp` has the link, `beats.cpp` the moves and beats, `session.cpp` both
ends, and `shared_battle.cpp` the battle played by them. Sessions don't know
how a battle works, and a battle doesn't know of a network.

With 32 people, all walking and turning, some 6 KB a second go between the
host and each guest, both ways together. It was measured once, in
`zero.unit.network`'s session with 3% lost and 20 to 60 ms each way.

## Sources and checks

`zero.unit.network` tests the moves, beats and links each by itself, and
whole sessions with up to a fifth of all datagrams lost. In another, guests
and a host send bytes by chance, sealed and not, and moves that ask for
what isn't there: the others' battle goes on, the same for all.

## Open questions

None.
