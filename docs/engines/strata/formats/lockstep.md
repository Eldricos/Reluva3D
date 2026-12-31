# Strata: lockstep packets

> **Status:** decoded · **Code:** `src/engines/strata/net/lockstep.cpp` · **Checked on:** the loopback network the tests and the Lockstep Test play over · **Confidence:** from the code unless marked

## Overview

Network play keeps every player's machine playing the same world, the
way games of the kind did it: each machine plays its own copy of the
world, and plays a tick only once it has every player's input for that
tick. The world is deterministic
([random.md](../../../common/random.md)), so worlds given the same start
and the same inputs go through the same ticks. A demo
([recordings.md](recordings.md)) works the same way for one player.

So only inputs travel, never the world. Each machine sends its own
player's input for a tick `delay` ticks before it plays that tick, so
the input reaches the others in time. Every few ticks each machine also
sends a checksum of its world, so a world that comes out differently
(a bug, or a machine that played something the others didn't) is found
at the tick it happened, not left to drift.

A network game carries these packets over UDP, through the host
([network.md](network.md)). The split screen menu's **Lockstep Test**
plays each player's world on its own over `net::LoopbackNetwork`, in
memory ([interface.md](../systems/interface.md#split-screen)).

## Layout

All numbers little-endian. A packet goes from one machine to one other,
whole, as a UDP datagram.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | `SL` |
| 2 | 1 | The version: 2 (1 had no second byte of buttons) |
| 3 | 1 | The kind: 1, inputs and checksums (the only one so far) |
| 4 | 4 | The game's number: the world's seed, the same on every machine |
| 8 | 1 | The sender's player, from 0 |
| 9 | 1 | How many players |
| 10 | 4 | The receiver's first tick the sender doesn't have (an acknowledgement) |
| 14 | 4 | The tick of the first input carried |
| 18 | 1 | How many inputs, at most 48 |
| 19 | 20 each | The inputs (below), for that tick and those after it |
| | 1 | How many checksums, at most 4 |
| | 8 each | The checksums: a tick (4), then the world's checksum after it (4) |

The packet ends there; one with more bytes, or fewer, is refused.

### An input

| Field | Size |
|---|---|
| Forward and strafe, from -1 to 1; turn and look, radians and heights of the picture, at most 10 either way | 4 floats, as IEEE 754 bits |
| Buttons: 1 run, 2 fire, 4 use, 8 jump, 16 centre the view, 32 use the pack's chosen item, 64 the pack's next item, 128 the one before; not both of the last two | 1 |
| The weapon chosen, from 0, or -1 for none (a signed byte) | 1 |
| A weapon cycle: -1, 0 or 1 (a signed byte) | 1 |
| More buttons: 1 crouch; no others | 1 |

An input with a value outside these ranges, or a float that isn't a
number, is refused: no machine sends one.

## Behaviour

- **The start.** Every machine starts from the same world: made from
  the same map with the same seed and rules. When play begins anywhere
  but a map's start (carried items, a floor come back to), the others
  start from the first world's bytes, as a save keeps them
  ([saves.md](saves.md)). Every player's first `delay` ticks are known
  to all machines (no input), while the first real inputs are on their
  way.
- **Inputs.** A machine gives its player's input for tick `next`, and
  may give no more than `delay` ticks ahead of the tick it plays. It
  plays tick `t` only once it has every player's input for `t`, and
  then it plays exactly those inputs.
- **Lost packets.** Each packet carries every input the receiver hasn't
  acknowledged, up to 48 of them. A lost packet is made up by the next
  one, which goes when there's a new input, or 50 milliseconds after the
  last if there isn't. Inputs are taken in order: an input past one
  missing is dropped, and comes again.
- **Delay.** The Lockstep Test's delay is the lag's ticks, rounded up,
  plus 2: one for the frame the input waits for, one to spare. With no
  lag the delay is 2 ticks; with 100 ms each way it's 8.
- **Checksums.** Every 15 ticks each machine takes a checksum of its
  world (FNV-1a over the state play goes on from: actors, players,
  sector heights, walls, movers, the time and the random state) and
  sends its latest 4. A machine keeps its own latest 8, and keeps
  another's that are ahead of its own until it gets there. The first
  pair that differs is the desync: its tick, the other player and both
  checksums. Play goes on; the Lockstep Test says "Out of step with
  player N's world at tick T."
- **What only shows** isn't in the checksum: messages, flashes, the
  view between ticks, the sectors' light (an option may steady it on
  one machine alone), and which walls have been seen for the automap
  (marked by the view, on the machine that draws it).
- **Ignored packets.** A packet of another version, kind, game or number
  of players, cut short or too long, from an address that isn't the
  player it says, or carrying an input out of range, is ignored whole,
  and counted.

## In Reluva

`Lockstep` (`src/engines/strata/net/lockstep.h`) is one machine's part,
over any `net::UdpSocket`. `encodeInput` and `decodeInput` are the input
bytes, and `World::checksum` (`src/engines/strata/game/world.cpp`) is the
checksum. `DelayedSocket` holds each datagram back for a lag.
`LoopbackPlay` (`src/engines/strata/net/loopback_play.h`) plays every
player's world over a `net::LoopbackNetwork` in one process, and is what
the game's Lockstep Test runs (`Game::startLockstep`,
`src/engines/strata/app/game.cpp`). Only the first world is drawn and
heard.

## Sources and checks

- **Where the facts come from:** Strata's own code; the packets are its
  own. Playing inputs in lockstep is how games of the kind played over a
  network.
- **How it was checked:** `strata.unit.lockstep` sends inputs and reads
  them back bit for bit, and refuses one cut short, out of range or
  with unknown buttons. It plays two machines 300 ticks, with every third
  packet lost and without, and checks both played the same inputs, each
  the one given. It checks a machine with no word from the other waits,
  and ignores packets of another game, cut short, out of range or from
  the wrong address. It plays the demo's first map with two to four
  players in co-op and deathmatch for 20 seconds of made-up input, and
  for 10 with 100 ms of lag, and checks every world ends the same and no
  desync is found. A world moved half a unit on one machine is found
  within a check, at the right tick, and a message or steadied lights on
  one machine alone are not counted. `strata.unit.frontend` plays the
  Lockstep Test with three players and 50 ms of lag through the game,
  pads and all: no desync through play, a moved world told of in the
  message, and the next map played in lockstep as well
  ([TESTING.md](../TESTING.md#automated-checks)).

## Open questions

- **A desync isn't mended.** It's found and told of; play goes on apart.
  A machine could be sent the others' world to go on from.
- **The delay is fixed** for a game, chosen from the lag, not measured
  from the round trip as it changes.
- **A machine that stops** stops everyone, waiting for its input. In a
  network game, ten seconds of silence ends the game
  ([network.md](network.md#behaviour)); no player is dropped while the
  others go on.
