# Star Wars Battlefront: playing with others

> **Status:** partial · **Code:** `src/engines/zero/net/`, `src/engines/zero/battle/engagement.cpp`, `src/engines/zero/swbf/network.cpp`, `src/engines/zero/swbf/shell_network.cpp` · **Checked on:** English 1.0 · **Confidence:** confirmed unless marked

## Overview

Up to 32 people fight a battle over a LAN or the Internet, with the
computer's soldiers beside them. One of them hosts: they choose the maps
and the rules. The menus are the game's own scripts; how the machines talk
is Reluva's own, so people play with others who have Reluva, not with the
original ([PLAN.md](../PLAN.md#decisions)).

## How it works

### The menus

The scripts do these by the program's `ScriptCB_` functions:

- **Multiplayer** (`ifs_mp`) asks how: *LAN* or the Internet
  (`SetConnectType`, "lan" or "wan"). The Internet's way leads through the
  screens of a GameSpy account when `GetOnlineService` says "GameSpy".
- **To host** (`ifs_missionselect_pcMulti`), the maps are chosen, with the
  session's name, a password and the options (`ifs_mp_gameopts`):
  `SetMissionNames`, `SetNetGameDefaults`, `SetDedicated`, `SetGameName`,
  then `BeginLobby`, and `LaunchLobby` each frame until the battle begins.
- **To join**, `ifs_mp_sessionlist` shows what `BeginSessionList` finds, in
  the global `mpsessionlist_listbox_contents`, sorted by people, name, kind
  or ping. `BeginJoin` takes the password, and `IsJoinDone` says 1 when it's
  done and -1 when it failed. Joining by an address is `BeginJoinIP` and
  `IsQuickmatchDone`, given up after 15 seconds.
- **In a battle**, the pause menu has a list of players (`ifs_mp_lobby`)
  with each one's side, kills and ping, where one can be sent away, or voted
  on. The key for the list of players opens it while it's held.

A row of the list of sessions has `namestr`, `mapname`, `numplayers`,
`pingvalue`, `reinforcements`, `teamdamage`, `numAIUnits`, `heroes`,
`autoteams`, `servertype` (1 a player's machine, 2 a dedicated one, and the
consoles' after those) and `lockedgame` (0x429120).

### The rules

- **Computers' soldiers.** One of theirs doesn't come while its side has as
  many of them alive as the host allows; it tries again after a second.
  People don't count (0x4f0196).
- **The start.** No time passes until there are as many people as the host
  asks for; after that it goes on, whoever leaves (0x534030). *WAITING FOR
  PLAYERS ...* shows, fading in and out once a second (0x55bb0c).
- **How many.** The readme says 2 to 32 people; the program has up to 50, and 32 of the computer's
  soldiers a side (0x6d5984, 0x6d5990). The options begin with the most of
  each, by their script.
- **Team damage** is all or nothing (0x44ee00). Alone, it's the share in the
  player's options.
- **Sides.** With *auto-assign* on, nobody can change sides (0x51a134).
- **Names** show over people's soldiers if the host allows it: over friends,
  and over an enemy the player aims at *(inferred)* (0x513760).
- **Votes.** Who's to be sent away is voted on for 60 seconds, by their own
  side alone, them included; the script lets nobody else ask for it. At half
  or more they go (0x532fc0). The text's
  at the top left, 20 across and 100 down (0x506490). A host just does it.
- **Messages.** The readme has those to everybody yellow, and those to one's
  own side green.

## In Reluva

**Everyone plays the same battle.** `Engagement` is a battle with
everything that decides how it goes, and learns of people only by their
`Orders`. The same orders in the same steps from the same seed give the
same battle on every machine, so only the orders are sent, whatever the
number of soldiers. That needs sums that come out the same everywhere, which
is what [common/maths.md](../../../../../common/maths.md) and
[common/random.md](../../../../../common/random.md) are for.

1. Each player's moves for a thirtieth of a second go to the host.
2. The host puts everybody's into a **beat**, and sends the beats to all.
3. Each machine plays a beat in two steps (`SharedBattle`), at an even pace.
   A machine for which beats are late waits a little more from then on.
4. Every second they compare a checksum with the host's. One whose battle
   has come apart from it leaves, and is told so.

**The player's own soldier is ahead** of the battle, worked out from their
moves that aren't in a beat yet, so that they walk and turn at once. What
they shoot comes a little later, as the host has it. In a vehicle nothing
is ahead.

**Who comes late** gets all the beats and plays them, as fast as their
machine can, behind the loading screen. On the one it was measured on
that's some five times as fast as they were fought, so for ten minutes
they wait about two.

**The session lasts** as long as its host stays. After a battle everybody
sees how it went for 20 seconds, or until the host closes that, and the next
map begins, the first again after the last. The original goes back through
the menus instead.

**Finding one another.** On a LAN, by asking everybody on it. On the
Internet, from a [meeting server](../../../../../common/meeting-server.md),
which the launcher has an option for, or by an IP address. A host on the
Internet also has their router pass its port on, where it can.

The protocol is on [its own page](network-protocol.md).

What's different or missing:

- The account screens aren't shown, as there's nothing to have an account
  with, and neither are the friends' list, the ranking or voices.
- The eight short messages on keys (`commchat0` to `7`) aren't in.
- Galactic Conquest can't be played with others.
- A dedicated host shows the battlefield from one of the map's own places.
- Up to 32 people can be in a session, not 50.
- Opening the pause menu while waiting to come to the battle gives the
  place up; looking at the list of players doesn't.

## Sources and checks

- The game's scripts, the program at the addresses given, its texts, and the
  readme of English 1.0.
- `zero.unit.network` plays sessions on a network that loses, delays and
  reorders what's sent: finding, passwords, 32 people, late ones, votes, the
  next map, the host leaving, and a battle that comes apart.
- `zero.gamedata.together-battle` and `together-people` host and join
  through the game's own menus, and fight on the game's own map
  ([TESTING.md](../TESTING.md)).
- Nobody has played it over a real network yet.

## Open questions

- How the original counts time for the people who wait for a map to load.
- What `reinforcements` in the list of sessions is; Reluva says "100%".
- How high above a soldier the name is; 2.1 m is a guess.
- What the short messages do besides being shown.
