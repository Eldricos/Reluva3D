# Strata: network game packets

> **Status:** decoded · **Code:** `src/engines/strata/net/session.cpp` · **Checked on:** a loopback network, and a meeting server on one · **Confidence:** from the code unless marked

## Overview

A network game is played by two to four machines, one of them the host.
The others find the host by asking the local network or a meeting
server ([meeting-server.md](../../../common/meeting-server.md)), or by
its address. They join its lobby and wait there while the host chooses
the game. When the host starts it, every machine is sent what it needs
to make the same world: the map, rules, skill, autoaim and seed. From
then on the game is played in lockstep ([lockstep.md](lockstep.md)).

Every packet goes between the host and one other machine. The host
passes each player's lockstep packets on to the others, so a player only
needs a way to the host and back. That is all a meeting server gives a
player behind a router.

The host listens on UDP port 27990.

## Layout

All numbers little-endian. A string is its length (1 byte, at most 200)
and its bytes. Every packet begins the same way:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | `SN` |
| 2 | 1 | The version: 1 |
| 3 | 1 | The kind (below) |
| 4 | | The kind's fields |

| Kind | From | Fields |
|---|---|---|
| 1 Query | anyone | none |
| 2 Info | the host | the host's name, the project's title, the project's check (4), how many players (1), whether it's playing (1) |
| 3 Join | a player | their name, the project's title, the project's check (4) |
| 4 Welcome | the host | the player they are, from 1 (1) |
| 5 Refuse | the host | why, as the player reads it |
| 6 Lobby | the host | the player they are (1), how many players (1), each one's name, the settings (below) |
| 7 Start | the host | the same as Lobby, the settings now the game's |
| 8 Started | a player | none |
| 9 Hello | a player | none |
| 10 Bye | either | the player gone (1): a player's own number, or, from the host, the one who left (0 the host) |
| 11 Play | either | the player it's from (1), the player it's to (1), then a lockstep packet ([lockstep.md](lockstep.md#layout)) |

### The settings

| Field | Size |
|---|---|
| Co-op 1 or deathmatch 2 | 1 |
| How many players | 1 |
| Whether there are monsters | 1 |
| The frag limit, 0 for none | 2 |
| The time limit in minutes, 0 for none | 2 |
| The map's name | string |
| The skill, 0 to 4 | 1 |
| Whether autoaim is on | 1 |
| The game's seed | 4 |
| The lockstep delay in ticks, 1 to 60 | 1 |

A packet with fields missing or left over, or a value out of range, is
ignored.

## Behaviour

- **Finding a game.** A player looking for games broadcasts Query to
  port 27990 every second, on each of the machine's networks, and any
  host answers with Info. A host quiet for four seconds is dropped from
  the list. A host with a meeting server set lists itself there with the
  same Info bytes, every three seconds until play starts, under the game
  `strata`. A player asks the server for that list every two seconds.
- **The project's check.** This is FNV-1a over each map's own check, in
  map order. A map's check is the one a demo keeps: its file and
  `things.ini` ([recordings.md](recordings.md#behaviour)). A host whose
  project title or check differs from the player's is shown as "other
  files" and can't be joined. If a player asks anyway, the host refuses:
  "The host plays another game, or other files of it."
- **Joining.** A player sends Join every half second until the host
  answers. With no answer in ten seconds, the attempt ends: "The host at
  address doesn't answer." The host refuses a fifth player ("The game is
  full.") and anyone once play has started ("The game has started.").
  Otherwise it answers Welcome, with the player's number in join order.
- **The lobby.** The host sends Lobby to each player every half second,
  and whenever someone joins or leaves. A player sends Hello every half
  second. A player who leaves or is quiet for ten seconds is taken off
  the list, and those after them move up a number.
- **Starting.** The host sends Start to each player every half second
  until that player answers Started or sends play of their own. The seed
  is from the host's clock. Each world a game makes (its first map, each
  map after, each floor travelled to) has a seed mixed from that seed
  and the world's count, so every machine makes the same one. The
  lockstep delay is 6 ticks (100 ms), enough for one player's input to
  reach another through the host. Autoaim is the host's, for everyone.
- **Play.** A Play packet goes to the host, which delivers those for its
  own player to its game and sends the others on as from the player they
  came from. Each world has its own lockstep game number (its seed). A
  packet for a world not yet begun on a machine is dropped and comes
  again. A machine keeps sending for the last world until every player
  has sent input for the new one, so none is left waiting for the old.
- **Leaving.** A player who quits, goes to the title or loads a game
  sends Bye. The host's Bye goes to everyone. A Bye during play ends the
  game on every machine, saying who left ("Bo left the game."). So does
  ten seconds without a word: "Lost touch with Bo.", or "Lost touch with
  the host." on a player's machine.
- **The tally** moves on by itself after ten seconds, or sooner with a
  key, so that no one waits on a player who has walked away from it.

## In Reluva

`NetSession` (`src/engines/strata/net/session.h`) is one machine's part,
host or player, over any `net::UdpSocket`, a `net::MeetingSocket`
included. `NetBrowser` asks the network, and `netInfo` and
`parseNetInfo` read and write Info. In `src/engines/strata/app/game.cpp`:

- `Game::hostNetwork` and `Game::joinNetwork` set a game up, and the
  Network Game menus are their way in.
- `Game::netTicks` plays the ticks.
- `Game::projectCheck` is the project's check.

## Sources and checks

- **Where the facts come from:** Strata's own code; the packets are its
  own.
- **How it was checked:** `strata.unit.network` checks:
  - Info read back, and damaged Info refused.
  - A host found by broadcast, and forgotten once quiet.
  - Two players joining a deathmatch lobby, seeing each other and the
    host's choices, then playing twenty seconds of made-up input in
    step, with a quarter of the packets lost and without.
  - A next map played in step.
  - Refusals: a player with other files, a fifth player, and a late
    one.
  - Leaving: from the lobby, during play, and going quiet, for the host
    and for a player.
  - A game listed at a meeting server, joined from its list and played
    through it.

  `strata.unit.frontend` plays two games against each other over a
  loopback network. They host and join, then start. Each player is
  moved by their own keys in both worlds, and each machine sees from its
  own player. Play goes on under a menu, saving is refused, and both
  machines go through the tally to the next map. When one machine quits,
  the other is told ([TESTING.md](../TESTING.md#automated-checks)).

## Open questions

- **Every packet goes through the host.** Between two players, it takes
  two trips where one would do. Players who can reach each other could
  send straight.
- **A game can't be joined once it has started**, nor rejoined after a
  player is lost. A player who leaves ends the game for everyone.
- **The delay is fixed at 100 ms**, so a far-off player makes everyone
  wait. It could follow the round trip.
- **Nothing is encrypted or signed.** A host takes a player's packets
  from that player's address, and nothing more.
