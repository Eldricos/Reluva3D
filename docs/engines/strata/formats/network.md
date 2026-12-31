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

The host passes each player's lockstep packets on to the others, so a
player only needs a way to the host and back. That is all a meeting
server gives a player behind a router. Players who can reach each other
send their play straight instead, once each has heard the other.

The host listens on UDP port 27990.

## Layout

All numbers little-endian. A string is its length (1 byte, at most 200)
and its bytes. Every packet begins the same way:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | `SN` |
| 2 | 1 | The version: 3, which plays lockstep version 2 ([lockstep.md](lockstep.md)) |
| 3 | 1 | The kind (below) |
| 4 | | The kind's fields |

| Kind | From | Fields |
|---|---|---|
| 1 Query | anyone | none |
| 2 Info | the host | the host's name, the project's title, the project's check (4), how many players (1), whether it's playing (1) |
| 3 Join | a player | their name, the project's title, the project's check (4) |
| 4 Welcome | the host | the player they are, from 1 (1) |
| 5 Refuse | the host | why, as the player reads it |
| 6 Lobby | the host | the player they are (1), how many players (1), each one's name, each one's round trip to the host in milliseconds plus 1, 0 for not known (2 each), the settings (below) |
| 7 Start | the host | the player they are (1), how many players (1), each one's name, the settings, now the game's, then where the host reaches each player: an IPv4 address (4) and port (2), all 0 for the host and for one reached through a meeting server |
| 8 Started | a player | none |
| 9 Hello | a player | none |
| 10 Bye | either | the player gone (1): a player's own number, or, from the host, the one who left (0 the host) |
| 11 Play | any | the player it's from (1), the player it's to (1), then a lockstep packet ([lockstep.md](lockstep.md#layout)) |
| 12 Ping | the host | its clock in milliseconds (4) |
| 13 Pong | a player | the Ping's clock, as it came (4) |
| 14 Chat | either | the player who said it (1), their line's number (2), the line, at most 120 bytes |
| 15 Probe | a player, to another | the player it's from (1), the game's seed (4), whether it hears the other straight (1) |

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
  the list, and those after them move up a number. A name someone has
  already is given the player's number ("Bo 3"), and no name is
  "Player".
- **Round trips.** The host sends each player Ping every half second,
  and they answer Pong at once. Each round trip is taken three parts the
  last to one the new, and shown in the lobby.
- **Starting.** The host sends Start to each player every half second
  until that player answers Started or sends play of their own. The seed
  is from the host's clock. Each world a game makes (its first map, each
  map after, each floor travelled to) has a seed mixed from that seed
  and the world's count, so every machine makes the same one. Autoaim is
  the host's, for everyone.
- **The delay** is chosen at the start from the two longest round trips
  (a player's not known yet is taken as 200 ms): half their sum is how
  long an input takes from one of them through the host to the other.
  It's that in ticks, rounded up, and two more: one for the frame that
  waits for it, one to spare. It's at least 3 ticks (50 ms) and at most
  60 (one second). Two players a few milliseconds from the host play 3
  ticks late; two 100 ms from it, 9.
- **Play.** A Play packet goes to the host, which delivers those for its
  own player to its game and sends the others on as from the player they
  came from. Two players who reach each other send it straight instead
  (below). Each world has its own lockstep game number (its seed). A
  packet for a world not yet begun on a machine is dropped and comes
  again. A machine keeps sending for the last world until every player
  has sent input for the new one, so none is left waiting for the old.
- **Straight between players.** Once play starts, each player sends a
  Probe every half second to each other player, at the address the
  host's Start gave. The seed in it shows it's from the game: only its
  players were sent that. A Probe heard is where that player is
  reached, whatever address the host saw. It says whether this side
  hears the other. Once a player has heard the other's Probe in the
  last three seconds, and that Probe said it hears them, Play to that
  player goes straight. When the Probes stop, it goes through the host
  again. Play is taken straight only from where a player's Probe came
  from.
- **Chat.** A line is sent three times, so one lost packet doesn't lose
  it, to the host, which sends each to the others three times as well.
  Each player's lines are numbered, so a copy is taken once. It can be
  said in the lobby or in play.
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
  - Repeated names numbered, and no name a player.
  - Chat in the lobby and in play, a quarter of the packets lost, each
    line once, and a long one cut.
  - Round trips through 100 ms of lag measured, shown to everyone, and
    the delay chosen from them, as in play.
  - Players who reach each other going straight, and walled off from
    each other, through the host, the worlds in step either way.

  `strata.unit.frontend` plays two games against each other over a
  loopback network. They host and join, then start. Each player is
  moved by their own keys in both worlds, and each machine sees from its
  own player. Play goes on under a menu, saving is refused, and both
  machines go through the tally to the next map. A line said reaches
  both, while play goes on. When one machine quits, the other is told. A
  deathmatch chosen in the host's lobby reaches the other machine and is
  played ([TESTING.md](../TESTING.md#automated-checks)).

## Open questions

- **Straight play is tried only at the address the host saw.** Two
  players behind the same router, or one reached through a meeting
  server, play through the host. The meeting server could introduce
  them.
- **Chat isn't sure to arrive.** It goes three times, but isn't
  answered.
- **A game can't be joined once it has started**, nor rejoined after a
  player is lost. A player who leaves ends the game for everyone.
- **The delay is chosen once**, from the lobby's round trips, and isn't
  changed in play. A connection that gets slower makes everyone wait.
- **Nothing is encrypted or signed.** A host takes a player's packets
  from that player's address, and nothing more.
