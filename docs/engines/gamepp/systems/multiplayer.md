# Game++: games between players

> **Status:** done · **Code:** `src/engines/gamepp/net/`, `src/engines/gamepp/commands/session.cpp`, `src/engines/gamepp/script/machine.cpp` · **Checked against:** the game's scripts and its program's code; two copies of the original haven't been seen playing · **Confidence:** from the code

Up to four people, and the computer in the places left, in one battle.
Each PC plays the whole battle by itself. Only what the players order is
sent, and each PC does the same orders in the same frame, so that all stay
the same. A skirmish against the computer is such a game with one person.

## Overview

The program does this with DirectPlay, over TCP/IP, IPX, a modem, a serial
cable or the MSN Gaming Zone. Its scripts do the rest with Network
(`0x3a8`): the screens, the settings, who's in and who has won.

Reluva has TCP/IP alone, and its own messages over UDP: a copy of Reluva
can't play with the original program.

Of the 31 folders of maps, the scripts offer 23. Seven of those can be
played against the computer: for the others they say that it isn't
allowed, and only people can play them.

## How it works

### What's shared

A script makes an object in one of two ways. Made *for the net* (`0x3b`,
commands `0x28` to `0x2b`), every PC has it: units, buildings, the
computer player, who has won. Made otherwise it's that PC's own: the
pointer, the panels, a unit's picture. The two are numbered apart
(0x537b80), so that a shared one has the same number everywhere. While no
game between players is on, there's only the second kind (0x404430).

A message can be sent over the net too (`0x39`, `0x14` and `0x19`). To a
shared object it's then given on every PC, in a later frame (0x485ba0). To
any other it's as if sent without the net.

### Chance

There are two rows of random numbers (0x50eb20). One is the same on every
PC: the program starts it at the same place with each game, and Reluva
where the host says, so that no two games are alike. It's drawn from
only when two things are so:

- the script that runs is a shared object's, in its turn in a frame;
- the line has a mark: bit 28 of its header
  ([code-bin.md](../formats/code-bin.md#a-line)).

In the game's scripts 51 of the 152 lines that draw have it. How a shot
spreads is marked. Which line a voice says isn't, as only the PC of the
unit's player gets to it.

### Waiting

When a PC is late, the others wait. Only what's shared stands still
(0x492100): a player can still look about and give orders. The scripts
show how long someone has been missing after 10 seconds; the host can put
them out with Ctrl and a key, and the scripts do it after 60.

### Settings

They're asked for, and not just changed. A PC asks for a number or a text
by its name (`0x6400c3`, `0x6400c2`); the host's scripts get event 21 or
20, and approve what they allow (`0x6400c9`, `0x6400c7`). Everyone then
gets event 32. One request is answered before the next is taken.

### Events

| Event | When | Its values |
|---|---|---|
| 15 | The PCs are to be compared | |
| 16, 27 | A game starts, ends | |
| 17 | Someone says something | 10 who, 20 what |
| 18 | A new player | 10 their number, 20 their name |
| 19 | A player is gone | the same |
| 20, 21 | A text or a number is asked for | 10 who asks, 20 its name, 30 the value |
| 24, 25 | A game is found, or is no more | 10 its number, 20 its name |
| 29, 30, 31 | They quit, were put out, or vanished | as 19 |
| 32 | The settings have changed | |

One of 29 to 31 comes before 19 *(inferred)*: the scripts that decide who
has won answer those, and the others 19.

### Whether they agree

At event 15 each object adds what it has to a sum: places, armour,
threads. The program compares the sums, and its scripts put *Out of Sync*
on the screen if they differ. But in the retail program this is off: how
often it's done starts as 0, and the command to change that isn't in it.

## In Reluva

**One PC leads.** `NetGame` has a host, the PC that made the game. It
takes in everyone's orders, puts them into numbered frames, 8 a second,
and sends each frame to all. A PC plays a frame when it has it. The host
waits for one that's more than 8 frames behind, and a PC that's late
hurries until it's with the others.

**Datagrams get lost.** `Link` sends what wasn't confirmed again, so that
all arrives, once and in order.

**The host can go.** In a battle the player with the lowest number leads
from then on: the others give it the frames it lacks, and send again the
orders that were in no frame yet. Before a battle, the game is over.

| | |
|---|---|
| Ports | UDP 23410 to 23413: the first that's free, for the host |
| A PC that searches | asks its own network, and its own PC, at all four |
| Gone before a battle | 15 seconds without a word |
| The host gone in a battle | 45 seconds |
| A player gone in a battle | 90 seconds, if the scripts haven't put them out |

To play over the Internet, the host's router has to let UDP port 23410
through to its PC. *Enter IP* takes an address or a name, with a port
after a colon if it's another.

**They're compared every second**, unlike in the original, by the scripts'
own sums with the shared random numbers added. Nothing is put right if
they differ: the scripts' sign comes on, as the makers meant it.

**Different files.** A PC whose archive has other files in it can join,
but the scripts then say that the versions differ.

**No pause and no saved games** while other people play. A skirmish has
both.

`reluva-tool gamepp run <folder> <frames> -pcs 2` runs several PCs in one
network of its own, with `-do "2@300:click 489,161"` for the second.

## Sources and checks

- **Where the facts come from:** the scripts, and the program's code at
  the addresses given.
- **How it was checked:**
  - `gamepp.unit.net_game` has up to four PCs on a network that loses
    datagrams: joining, playing, the host quitting and vanishing, and
    damaged messages. `gamepp.unit.machine` and `gamepp.unit.commands` try
    what's shared, and the commands.
  - `gamepp.gamedata.players` has two PCs go through the game's own
    screens into a battle, and give orders.
  - Every shared random number, and every shared object's place, armour
    and posture, was compared in each frame. They were the same: for two
    players on each of the 23 maps for 570 frames; for two with two
    computer players until one had lost, after about 2,400; for four players
    for 1,870 frames with a fifth of the datagrams lost; and with PCs that
    stuttered.
  - It was played over the system's own UDP, on one PC.
  - A skirmish was started in the hosted original too, on the Dune Sea:
    its settings, and the units, points and view it opens with, are the
    same by eye.
- **Confidence:** from the code. Nobody has played it yet between two PCs,
  or over the Internet.

## Open questions

- How many frames later the original does an order. Reluva does it in the
  next one the host makes.
- Two who join have the same colour until one of them clicks on theirs.
  The scripts give a colour only to a computer player; whether the
  original's screens show the same hasn't been seen.
