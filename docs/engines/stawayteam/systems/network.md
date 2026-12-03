# Star Trek: Away Team: network games

> **Status:** partial · **Code:** `src/engines/stawayteam/ui/net_menus.cpp`, `src/engines/stawayteam/game/netplay.cpp` · **Checked against:** the code only; Reluva's run on the US English retail install's files · **Confidence:** from the code unless marked

## Overview

PLAY NETWORK GAME on the main menu opens Choose Netgame, a window over
the menu where the player types their name and makes a game or joins one
found on the local network. Either way they come to the Net Lobby, where
the two players talk, the one who made the game chooses the mission, and
START GAME counts down five seconds to it. The program's games are
DirectPlay sessions, over IPX or TCP/IP; a network game is two players.
Reluva has its own protocol, between copies of Reluva. Its countdown
begins the mission in both copies, with a team selection the host
decides; the host then runs the mission, as the program's does, and
the other's copy shows it and sends its commands.
In the program the host runs the mission and the other player's copy
shows it and sends its commands ([below](#a-mission-over-the-network));
[Reluva's design](#missions-over-the-network-reluvas-design) follows it.

## How it works

### Choose Netgame

Its layout is `Rules.txt`'s `Choose Netgame` menu
(`CStarTrekChooseNetGameMenu`, set up at `0x5119f0`); its pictures are
`Cache/Interface/Screens/Start Netgame Menu/`, the background 428 by 247.
On it:

- **The games found**, under "Available Games" (`0x640e3c`), the label
  at `List Pos` and the list `List Size`, starting its font's height and
  2 below the label (`0x512150`). A game is named for the one who made
  it, "%s's Game" (`0x640e10`). The list is the toolkit's (`0x511714`):
  its rows the font's baseline and 2 fifths of it apart (`0x40222c`,
  `0x405050`), the one chosen on the toolkit's selection bar
  ([menus.md](menus.md#saved-games), `0x4029a0`).
- **The name**, "Name: " (`0x640e4c`) at `Name Pos`, the field 2 after
  it, taking 16 characters (`0x511aae`). It's kept between runs, under
  `Net Game`, `Net Player Name` (`0x511e91`). "Please enter your name"
  (`0x640e24`) is centred on `EnterNameText Pos`.
- **The protocol**, the TCP/IP and IPX buttons, under "Select type of
  LAN Game" (a static text of the menu).
- **CREATE GAME**, wanting a name, and **JOIN GAME**, wanting a name and
  a game chosen (`0x512240`); **REFRESH LIST**; and **CANCEL**.

The list is looked for again every 20 seconds (`0x51210b`). Without a
network it says "No Network Detected" (`0x640dfc`); a game that can't be
joined, "Cannot join selected game.  The selected game is full, already
started, or has exited." (`0x640da4`).

### Net Lobby

Its layout is `Rules.txt`'s `Net Lobby` menu (`CStarTrekNetLobbyMenu`);
its pictures are `Cache/Interface/Screens/Net Lobby/`, each window's
background at its place:

| Part | Place | What's in it |
|---|---|---|
| Chat Window Background | `Chat Pos` | The chat, inside `ChatMargin Size` |
| Player List Background | `PlayerList Pos` | The players' names, from `PlayerName Pos` in it |
| Mission List Window | `MissionList Pos` | The missions |
| Mission Description Window | `MissionDesc Pos` | The chosen one's description, from `MissionDescText Pos` in it |
| Chat Input Background | `ChatInput Pos` | What's typed, at `ChatFieldInput Pos` in it, and SEND at `SendChatButton Pos` in it |

The missions listed are those whose `.MDS` has `Available in Net Game`
(all 18), in the toolkit's list (`0x514fb5`): its rows the font's
baseline and 1 apart (`0x514fc0`), the one chosen on the selection bar
as the games'. A mission's description is the entry `Net Lobby Text` of the
script `Net Lobby Script` (`Levels/Net Game Descriptions.RDS`, an entry
for each mission: its place, the mission, the team's size and its
objectives).

Only the host has START GAME: it's made only when the session was
created here, not joined (`0x5155de`, the flag set at `0x512900` and
cleared at `0x512a90`). The lobby's font, for its lists and
chat, is `Trek Small`, named by the program (`0x514f4a`); the mission list, can be clicked only by the host (`0x515047`), and starts
with none chosen: START GAME is on only once one is, and not while
counting (`0x5162b2`).

START GAME counts down: it's turned off, and "Mission starting in %d
seconds." (`0x642368`) shows at `Countdown Pos` from 5 seconds
(`0x515c6c`), counted in whole seconds (`0x5160a7`). The host tells
every player, itself too, the seconds left and the chosen mission as
each second passes (`0x516111`), and each answers (`0x51414d`). Nothing
stops the countdown: only making the lobby clears it (`0x5159b9`). A
mission chosen meanwhile goes in the next second's message; a player
who leaves isn't waited for. At nought the host waits for every player
still there to have answered (`0x51617a`), tells them the mission
(`0x5161f7`) and shuts the game to joining (`0x512c30`). Before that it
shuts it with two players and opens it again with fewer (`0x516254`).
EXIT TO MAIN MENU leaves.

A chat line is sent to the host as typed (`0x515cc2`). The host puts
the sayer's name and ": " (`0x63be40`) before it and sends it to every
player, itself too (`0x5c1080`), and each adds it to its chat window
(`0x515c10`). The field takes any length: the lobby doesn't set its
limit (`0x515365`), and none is kept (`0x4e5202`, `0x4e5880`). A line
longer than the field scrolls by pixels to keep the caret in it, cut at
the field's edges (`0x4e5481`, `0x4e5389`): typing at its end, the end
shows.

The program keeps a table of two players (`0x72e738`, 44 bytes each):
whether the place is taken, a number, and the name.

### A mission over the network

**Starting.** As the countdown ends the host tells every player the
mission, itself too (`0x5161f7`, its message `0x72e734`), and shuts the
game to joining (`0x512c30`). The team selection is shared: the host
sends every player the team as it's chosen, a count then each officer's
number in the roster as a byte (`0x5eb540`, message `0xb8b244`); a
joined player's choices go to the host as two requests of its own
(`0x5ebc92`, messages `0xb8b238` and `0xb8b240`), and the host decides.

**Messages.** Everything in a network game goes as typed messages. A
kind is a static object registered on each player's stream (`0x516650`):
its number is its place in the registered list, written as a byte,
`0xff` adding 254 for each before it (`0x516660`), then its data, whole
numbers, bytes and strings (`0x517060`, `0x516f50`, `0x516e20`). Read
back, each kind's object runs the message (its slot `8`, `0x5167c0`).
There are 105 registrations, by where their code is:

| Code | Kinds | What they carry |
|---|---|---|
| `0x514`, `0x516` | 5 | The lobby: the chat, the countdown, the mission |
| `0x5eb` | 3 | The team selection, above |
| `0x482`, `0x48b`, `0x474` | 32 | The player's commands to the host: the mouse's buttons pressed, let go and double-clicked (`0x482ca0`), a weapon's setting (`0x482630`), the difficulty window, the briefing |
| `0x55d`, `0x55e` | 32 | The host to a player's interface: the cursor (`0x55edb0`), the tricorder's words (`0x55d410`), the info line, the process lists |
| `0x4fa` | 3 | Players coming and going (`0x4faa80` makes one) |
| `0x4fb`, `0x4f3`, `0x500` | 7 | The maps: a view of a map and its place (`0x4fb500`), parts |
| `0x490` to `0x4a9`, `0x563`, `0x5cd`, `0x510` | 21 | Items, their effects and the interface's buttons |
| `0x50d`, `0x5bb` | 2 | The end of the game, the credits |

**Each frame** (`0x5c16b0`) a joined player's copy runs no world of its
own: only its game data's own update (`0x5b5970`), its input and cursor
(`0x5bf3a0`) and the exchange with the host (`0x4f7270`), sending what
it has written for the host and reading what came. The host
(`0x4f69d0`) runs the world, runs its own messages, then each joined
player's with that player as the current one (`0x4fa9d0`, kept at
`0x721124`), so a command acts for whoever sent it: a weapon's setting
is set on that player's chosen officers (`0x482630` to `0x5c63d0`).
Then it sends each joined player what it has written for them
(`0x4f6b84`, through `0x513a40` and DirectPlay's `Send` with flags 4,
`0x513930`). A player whose sends fail more than ten times is taken
to have gone (`0x51398d`).

**Each player's own:** the game keeps a `CStarTrekNetSaveData` for each
(`Net Player Info`): the officers they've chosen and their groups, the
alert shown, and the vision cone and its state. The team is the two
players' together; each chooses and orders officers of it. Items are
found in a network game by `Points to Discover in Netgame`.

### Reluva's protocol

DirectPlay's sessions can't be reached from Reluva, so Reluva's copies
speak their own protocol, over UDP on port 23418. Every datagram starts
`RSAT` and a type; numbers are little-endian, strings a length byte and
their bytes:

| Type | Sent by | What it holds |
|---|---|---|
| 1 Ask | One looking | Nothing: broadcast, and to this machine |
| 2 Here | The host | Players, whether it can be joined, the game's name |
| 3 Join | One joining | A number of its own, its name |
| 4 Welcome, 5 Refuse | The host | The join's number |
| 6 State | The host | The players' names, the mission, whether it's started, the countdown's ms left, how many of the other's lines it has, the chat's last 16 lines (the first's number, then each one's speaker and text); then the team selection: the team (a count, each officer's roster id), whether the host has begun the mission, and how many of the other's requests it has; then how many of its commands it has, and the round, the missions begun since the lobby's |
| 7 Chat | The other | The number of its first line not yet had, and up to 8 lines; then the number of its first team request not yet had, and up to 8 (whether to add, and the officer's roster id); then the number of its first command not yet had, and up to 16 (the map's name, the command's kind and player, two whole numbers, four floats, its text); then the number of the world it has whole, of the one coming in, and up to 32 of that one's chunks it lacks; then how many restarts it's asked for, all told |
| 8 Bye | Either | Nothing: gone |
| 9 World | The host | A chunk of the world: its number, the number of the one it's the change from, the change's size, how many of the other's commands it had carried out as it wrote it, the chunk's number, and up to 1,000 bytes of it |

The host sends its state four times a second and as it changes; the
other sends its lines not yet had (or none) as often, and at once when
it has a command or a world's come whole. Each takes the other to have
gone after 10 seconds without a word, and a join without an answer for
5 is refused.

**The world** is the game as the main menu would save it
(`MainMenu::writeWorld`): the maps opened, by name, each as
`MapScreen::state` writes it, and the mission's progress, about half a
megabyte. It goes as its change from the last the other has whole (the
first from nothing): its size, then pairs of runs, so many bytes the
same and so many changed, each changed byte XORed with the old, the
counts 7 bits a byte (`encodeDelta`). On the retail files the first
comes to about 160 KB and each after to 1 to 2 KB, at most some tens.
It's cut into chunks; the other asks again for those it lacks, and the
whole is sent again if none has been heard of after a second. The host
sends the next only once the other has the last, at most ten a second.

## In Reluva

`ChooseNetGameScreen` and `NetLobbyScreen` (`ui/net_menus.cpp`) are the
two screens, over `netplay::Session` (`game/netplay.cpp`). The main menu
opens Choose Netgame with its network: sockets from `System::openUdp`,
and games looked for at the local network's broadcasts and this machine:
asked three times half a second apart, then every 2 seconds, so a game
made after the screen asked is listed within a couple of seconds, not
at its next refresh; the list's refresh every 20 seconds and REFRESH
LIST clear it and ask again, as the program's do. TCP/IP is the one
protocol chosen; IPX can't be. The name typed is kept
in the options' file. A chat line is at most 200 characters, Reluva's
own limit, and while typed scrolls as the game's field does, its end
showing, cut at SEND. As the countdown runs out, the main menu keeps the
session and both copies begin the lobby's mission, from its briefing
(below, step 3).

### Missions over the network: Reluva's design

All five steps are built. The plan follows the program: the host runs the
mission, the joined copy shows it and sends its commands.

1. **Commands** (built). Everything the player does to the game on a
   map becomes a `Command` (`game/command.h`): the Move and Action
   Buttons' clicks where they're let go, as the program sends the
   buttons themselves, the box, and each key and button that chooses,
   orders, uses or sets something. `MapScreen::apply` carries one out;
   `MapScreen::setCommandSink` sends the player's elsewhere instead.
   Alone, a command is applied as it's made; the unit tests drive the
   map by commands.
2. **Each player's own** (built). A command says whose it is: 0 the
   host's, then the players who've joined. `MapScreen::setPlayers`
   gives the map its players and which is at this copy; each has their
   own chosen officers and the one first among them, the melded enemy
   chosen, the vision button's state and the enemy whose sight it
   shows, and the sound cones. The local player's are the ones in
   place, shown and used by their input; another's are put in place
   while their command runs, as the host runs each player's with them
   as the current player (`0x4fa9d0`), and put away again. The team is
   the players' together. Not per player yet: the cursor, worked out
   from the local mouse, and selection groups and the alert, which
   Reluva hasn't got.
3. **Starting** (built). The lobby's countdown ends in both copies'
   main menus beginning the mission (`MainMenu::updateNetScreens`), a
   fresh campaign, each with the briefing alone. Then the team
   selection, which the host decides, as the program does (`0x5eb540`,
   `0x5ebc92`): the host's screen is the team, sent as it changes; the
   other's ADD and REMOVE go to the host as requests, which the host's
   screen takes by its own rules (`TeamSelectionScreen::request`), and
   its START MISSION is the host's alone (`followHost`). The host's
   start, or its team for a mission without a selection, begins the
   mission in both, the other's wherever it is in the briefing or the
   selection. Each map has the two players, this copy's one of them.
   A player who leaves the mission leaves the game; the other's ends
   too.
4. **The host runs it** (built). The joined copy's commands go to the
   host, numbered and sent again until taken in, with the map they're
   for, and the host carries them out there as that player's. The host
   sends the world as it stands (above). The joined copy takes it in
   over its maps as it comes whole (`MapScreen::readWorld`), opening
   any it hasn't, and keeps its own: the camera and zoom, its chosen
   officers and vision, the interface, the windows, the keys held, a
   drag under way, the voice speaking. Between worlds it runs its maps
   itself and carries out its own commands at once as well as sending
   them, so what it shows moves smoothly and answers the player at
   once, the host's next world putting right where the two part. A
   world says how many of the joined copy's commands the host had
   carried out as it wrote it, and the joined copy carries out those
   after again over it, without their sounds, so an order just given
   isn't undone by a world from before the host had it. It doesn't end
   the mission itself (`MapScreen::setFollowing`) or move officers
   between maps: the host's world brings those. Nor does it begin
   voice-overs, the dialogs' or the sounds' under `Voice Overs` and
   `ENEMIES`: each map's state counts those begun and keeps the last 8,
   and the joined copy plays those the host's world has that the one
   before didn't, so each is heard once, as the host begins it, and not
   again as its own maps and the host's part. Of a map first opened
   from a world, none before it is heard. Where this
   goes beyond the program, whose joined copy runs nothing of its own
   (`0x5c16b0`): Reluva sends the game whole rather than the program's
   own messages for each change, and guesses between.
5. **Leaving and ending** (built). The host's world brings the
   mission's end to the other, whose End Game Menu shows it. What follows
   goes by rounds: the host begins the mission again, or the next one, as
   a new round, its team to choose again, and the State carries the
   round's number; the other follows it, once it's through its
   debriefing, waiting after it till the host's round comes. The other's
   RESTART (the End Game Menu's or the escape menu's) asks the host, its
   requests counted in its Chat, and the host's restart is both's, as the
   program's RESTART is every player's (`0x50d8f6`, `0x50cd80`). A
   player who leaves (END GAME, or gone 10 seconds) leaves the game: the
   host plays on with the whole team; the other, its host gone, goes to
   the main menu and is told so. A network game isn't saved or loaded.

Each step is tested over the in-memory network, two copies of the
engine in one process, as the lobby's are. On the game's own files, the
game-files test's `netplay` step plays a network game with two copies
of the main menu over UDP on one machine: its start, a restart, each
player leaving, and a mission won and the next begun for both
([TESTING.md](../TESTING.md#the-game-files-test)).

## Sources and checks

- The layouts and the words from `Rules.txt` and the program, at the
  addresses above.
- That a network game is two players: the program's table of them.
- The unit tests: two copies over the in-memory network, finding,
  joining, a third refused, the chat, the mission and countdown, losing a
  third of what's sent, and either leaving; the screens with them
  ([TESTING.md](../TESTING.md#unit-tests)).
- Both screens drawn from the real files and looked at.

## Open questions

- The program's own messages as a player comes or goes aren't traced.
- Each message kind's data: they're grouped above by where their code
  is, not read one by one.
- How the host's messages show the world in a joined copy that runs
  none: which parts' changes go, and how often.
