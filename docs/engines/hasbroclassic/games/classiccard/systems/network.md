# Parker Brothers Classic Card Games: playing over a network

> **Status:** partial · **Code:** `src/engines/hasbroclassic/host/`, `src/engines/hasbroclassic/hasbroclassic.cpp`, `src/engines/hasbroclassic/tools/together.cpp`, `src/emulation/x86/dplay.cpp` · **Checked against:** the code of the English CD's `ClassicCard.exe`, and two copies of it at one table in Reluva; not the original on Windows · **Confidence:** confirmed by those runs unless marked

## Overview

All the games but Solitaire can be played by people at different
computers, through DirectPlay. This page says what the program's own
screens do, what it asks of DirectPlay, and how Reluva has two copies of
it meet.

## How it works

### Choosing a connection

*Multiplayer* lists the connections DirectPlay has (`EnumConnections`,
0x57594a), trying each, and greys out the buttons of those it lacks:
Modem, IPX, TCP/IP. For the modems it asks the modem's own service
provider (`DirectPlayCreate`, `DPLAYX.dll` by number, 1, at 0x57550c).

### The TCP/IP page

| Part | What it does |
|---|---|
| *IP Address* | This computer's, asked of Windows Sockets, till another is typed. It's taken when **Enter** is pressed, if it's four numbers with points between (0x56f754); a name isn't taken |
| *Session Name* | The player's name at first. Others see it with the game and its level: "Tom Gin Rummy Beginner" |
| *Current Games* | The sessions found |
| *Refresh* | Looks again on the same connection (0x569e26); it doesn't take a new address |
| *Host*, *Join* | *Host* is chosen at first. Choosing one of the games listed chooses *Join*, which can't be chosen while there are none |

An address taken makes a new connection (0x56b5e4), no sooner than six
seconds after the last one (0x56b62e). With no address at all the page
can't be left by the forward arrow.

### At the table

The **staging area** shows who has come, and computers in the other seats.
The host chooses forward when all are there; computers play the seats left
over. What's typed is chat, there and in the game, and Enter sends it.

- **Saving** is greyed out in the **?** menu.
- **When a player leaves,** or isn't heard from, a computer takes the seat
  and the game goes on.
- **When the host goes,** another player is told they're "now the Host",
  and the same happens.

### *Go* in Cribbage

Before a card is picked up, the program checks that it's the turn of a
player at this computer (0x52b29c). The *Go* button has no such check
(0x52b301): in the other player's turn, if they have no card that fits, it
says *Go* for them. If they say it too, one of the two comes out of turn.
The other copy keeps a move that isn't the one its turn is for
(0x52c1bf), and takes this one in that player's next turn. The two tables
are then no longer the same, and the game can stop for good, each waiting
for the other. In two games with *Go* clicked at both ends all along, that
was in the eighth and the ninth hand. On Windows it should be the same
*(inferred)*.

### *Second Chance* in Free Parking

One *Second Chance* card lets its player play a point card from the hand.
The program also takes a special card for it, one of those numbered 12 to
15. That player's own copy then only discards it (0x4e5ba3).

The other copies get the card's place in the hand with the turn's message,
and add its number to the score whatever its kind (0x4eb3c6). So *Free
Parking* counted as 12 points there, and *Talk your way out of it* as 14,
and the scores differed for the rest of the game, though it went on. Every
other card of a turn goes through the same code in all copies (0x4e5636).
On Windows it should be the same *(inferred)*.

### Its messages

It has a thread that waits for messages (0x574640), with a buffer of
20,480 bytes, and sends its own with `IDirectPlay4`'s `SendEx`
(0x5745ca), guaranteed. In two copies' games each message begins with 12
bytes: 0, its kind, and a number that goes up by one for each message of
the game, whoever sends it. Each one is answered with a message of kind 2
that has the same number. The longest seen was 283 bytes, a move.

A session is made with DirectPlay's own protocol, host migration and
keep-alives asked for (flags 0x2044) *(from the code)*.

## In Reluva

- **DirectPlay** is [Reluva's stand-in](../../../../../common/x86/dplay.md),
  over UDP by a protocol of its own. It offers TCP/IP only, so Modem and
  IPX stay grey, and a copy in Reluva doesn't meet one on Windows.
- **Where games are looked for:** the local networks and this computer, or
  only the address typed, once one is taken.
- **The host's port** is UDP 47624. For a player beyond the local network,
  the host's router has to pass it on.
- **No socket is opened** before *Multiplayer* leads to the TCP/IP page,
  which looks for games.
- **The network is answered** every 10 ms of the program's clock
  (`GameProcess`), whatever the program is doing.
- **`mendSayingGo`** has the *Go* button first ask whether it's the turn of
  a player at another computer (0x55a2f2), and do nothing if it is, if the
  program's code there is as expected. Hot Seat, and play against the
  computer, whose *Go* can be said for it, stay as they were.
- **`mendSecondChance`** has the other copies discard a special card chosen
  for a *Second Chance* card, and score nothing, as the player's own does,
  if the program's code there is as expected.
- **Neither leaving the window nor Pause/Break** holds the game while it's
  in a session, as the other players wouldn't wait (`Player::inSession`).
- **`reluva-tool hasbroclassic play -network`** plays over this machine's
  sockets and finds other copies on it. Don't add `-hurry`: the program's
  clock then runs ahead of the network's.
- **`reluva-tool hasbroclassic together`** plays two copies in one process,
  over a network in memory. Each has its own thread, and the one whose
  program's clock is behind goes on while the other waits. So a run
  repeats exactly, with `-hurry` too.

## Sources and checks

- **The code** of `ClassicCard.exe`, at the addresses given, read for what
  it asks of DirectPlay and when. What DirectPlay's calls mean is from
  Microsoft's documentation
  ([dplay.md](../../../../../common/x86/dplay.md#sources-and-checks)).
- **Two copies on one computer,** with clicks at set times
  (`play -network`): each of the eight games joined and dealt, both
  showing the same table.
- **Longer games** (`together -hurry`), every place clicked over and over
  at both ends: Cribbage, Rook and Mille Bornes went on till they were
  counted as played. Gin Rummy, Hearts, Rack-O, Free Parking and Spades
  were still going after 1,500 to 2,000 seconds of the program's clock.
  Wherever they were looked at both ends had the same table.
- `hasbroclassic.gamedata.network`: a game hosted, found and joined, chat
  both ways, the cards dealt, and the host's copy stopped
  ([TESTING.md](../TESTING.md#the-game-files-test)).
- `hasbroclassic.gamedata.whole_network`: a whole game of Cribbage, *Go*
  clicked at both ends whoever's turn it is.
- `hasbroclassic.unit.saying_go`: the *Go* button as it is, put right, and
  another release's code left alone.
- `hasbroclassic.unit.second_chance`: a special card and a point card
  chosen, with the code as it is and put right, and another release's code
  left alone.
- `common.unit.windows`' *directplay 4*: the calls this program makes that
  no other here had.
- **Not tried:** two computers, more than two people, and the original on
  Windows.
