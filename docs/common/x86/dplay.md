# DirectPlay

## What it is

`src/emulation/x86/dplay.cpp`: DirectPlay 4, Microsoft's multiplayer
API of 1997 and 1998, and the versions before it, for programs run in the [x86 emulator](README.md), made
through `CoCreateInstance` as the DirectPlay COM class; and its lobby,
made by its own COM class or by `DPLAYX.dll`'s `DirectPlayLobbyCreateA`
and `W`. Its sessions are
played between copies of Reluva, over a protocol of Reluva's own on UDP;
it doesn't talk to Microsoft's DirectPlay.

## What Reluva supports

- `IDirectPlay2`, `IDirectPlay3` and `IDirectPlay4`, each in its Unicode
  and ANSI form, every method but some that version 4 added (*Not yet*,
  below). Text is kept as 8-bit characters: a Unicode character
  past 255 reads as `?`.
- **Connections:** one, TCP/IP, when the engine gives it a network
  (`DirectPlay::network`): a way to open UDP sockets, and where to look
  for sessions. Without a network `EnumConnections` lists none, as on a
  machine without one. `InitializeConnection` takes the address
  `EnumConnections` gave, or any DirectPlay address whose service
  provider is TCP/IP's. One that names a host (`DPAID_INet`), as a name
  or an IP, has sessions looked for there only, on port 47624
  (`network.resolve` finds its IP). `Initialize` answers
  `DPERR_ALREADYINITIALIZED`, the object having been made through COM.
- **Sessions:** `EnumSessions`, waiting or not (`DPENUMSESSIONS_ASYNC`:
  each call lists what has answered so far, and asks again each second);
  `Open` to create one or to join one listed, and `SecureOpen` as `Open`
  when no security is asked for (a secure session it can't make:
  `DPERR_UNSUPPORTED`); `Close`, which first gives the guaranteed
  messages sent by then up to two seconds to arrive; `GetSessionDesc`, and
  `SetSessionDesc` by the host, which reaches everyone. A session with a
  password is
  listed only with `DPENUMSESSIONS_PASSWORDREQUIRED`, and joined only
  with it.
- **Players and groups:** `CreatePlayer`, `DestroyPlayer`, `CreateGroup`,
  `CreateGroupInGroup`, `DestroyGroup` (and with it the groups made in
  it), `AddPlayerToGroup`, `DeletePlayerFromGroup`, `AddGroupToGroup` and
  `DeleteGroupFromGroup` (a group added to another is listed there as a
  shortcut, `DPENUMGROUPS_SHORTCUT`); `EnumPlayers` (of the open session,
  or with `DPENUMPLAYERS_SESSION` of one listed, before joining),
  `EnumGroups` (those not made in another; a listed session tells its
  players but not its groups, so with `DPENUMGROUPS_SESSION` it lists
  none), `EnumGroupsInGroup`, `EnumGroupPlayers`, `GetCaps`,
  `GetPlayerCaps` (`DPCAPS_ISHOST` for the host's players,
  `DPPLAYERCAPS_LOCAL` for this end's), `GetPlayerFlags` and
  `GetGroupFlags` (the flags it was made with, and `DPPLAYER_LOCAL`),
  `GetGroupParent`. A session made for so many players (`dwMaxPlayers`; 0
  for no most) takes no more: `CreatePlayer` answers
  `DPERR_CANTADDPLAYER`, and of two made at once at different ends, the
  one the host hears of last is gone again
  (`DPSYS_DESTROYPLAYERORGROUP`).
- **Names and data:** `Get`/`SetPlayerName`, `Get`/`SetGroupName`,
  `Get`/`SetPlayerData`, `Get`/`SetGroupData`. Names, and the data
  everyone sees (`DPSET_REMOTE`), are their owner's to change
  (`DPERR_ACCESSDENIED` for another's), and reach everyone. This end's
  own data (`DPSET_LOCAL`, read with `DPGET_LOCAL`) may be kept for any
  player or group, and is never sent; it comes back in
  `DPSYS_DESTROYPLAYERORGROUP`.
- **A player's event:** the Win32 event `CreatePlayer` is given is set
  when a message for that player is queued: its own, a chat to it, or
  any system message (which is for all of this end's players).
- **`GetPlayerAddress`:** for another end's player, a DirectPlay address
  of the TCP/IP service provider and that end's IP (`DPAID_INet`, or
  `DPAID_INetW` through the Unicode interfaces), as it's reached from
  here. For this end's own players, and for an end this one has no word
  of, it answers `DPERR_UNAVAILABLE`: the network gives no socket's own
  address.
- **Messages:** `Send` to a player, a group or everyone, guaranteed or
  not; `SendEx`, which is `Send`: messages go in the order they're sent,
  whatever their priority, and have no time limit; `SendChatMessage`, always guaranteed; `Receive` (from or to a
  player, or peeking); `GetMessageCount`. A message, or a player's or
  group's data, is at most 1,300 bytes (`GetCaps`); a larger one is
  refused with `DPERR_SENDTOOBIG`. A guaranteed `Send`, and any other
  call that tells the others of a change, waits while 1 MB of this end's
  isn't acknowledged yet, as DirectPlay's waited for TCP to take it. An
  end with no room for more messages to `Receive` waits only at 16 MB:
  ends that all send much before they read would wait for each other.
- **System messages:** a player or group made or gone
  (`DPSYS_CREATEPLAYERORGROUP`, with the group it was made in, and
  `DPSYS_DESTROYPLAYERORGROUP`); a player added to or taken from a group,
  and a group to or from another (`DPSYS_ADDGROUPTOGROUP`,
  `DPSYS_DELETEGROUPFROMGROUP`); a name or data changed
  (`DPSYS_SETPLAYERORGROUPNAME`, `DPSYS_SETPLAYERORGROUPDATA`, unless
  the session has `DPSESSION_NODATAMESSAGES`); the session's description
  changed (`DPSYS_SETSESSIONDESC`); a chat (`DPSYS_CHAT`); this end made
  the host (`DPSYS_HOST`); and the session lost (`DPSYS_SESSIONLOST`),
  when the host has gone from a session without host migration. They're
  for others' changes only, and not for what was there when joining,
  which `EnumPlayers` lists. Their layouts are dplay.h's.
- **Host migration:** in a session made with `DPSESSION_MIGRATEHOST`,
  when the host leaves or is lost, the one who joined with the lowest
  link number hosts from then on, and the others play on through it
  ([The protocol](#the-protocol)).
- **What needs security or a lobby's staging areas:**
  `GetPlayerAccount` answers `DPERR_UNSUPPORTED` (no session here is
  secure); `Get`/`SetGroupConnectionSettings` and `StartSession`
  answer `DPERR_UNSUPPORTED` for a group (`DPERR_INVALIDGROUP` for none),
  so no `DPSYS_STARTSESSION` is ever sent.
- **The lobby:** `DirectPlayLobbyCreateA` (ordinal 4, as Jedi Knight
  imports it), `DirectPlayLobbyCreateW` (by name) and `CoCreateInstance`
  with the lobby's class make an `IDirectPlayLobby`, which answers for `IDirectPlayLobby2` too, ANSI or
  Unicode. No lobby started the program, and none is installed:
  `GetConnectionSettings`, `Connect` and the program's own
  `SetConnectionSettings`, lobby messages and message event answer
  `DPERR_NOTLOBBIED` (for another application, `DPERR_INVALIDPARAMS`);
  `RunApplication` answers `DPERR_UNKNOWNAPPLICATION`;
  `EnumLocalApplications` lists none. Its address helpers work:
  `CreateAddress`, `CreateCompoundAddress`, `EnumAddress`, and
  `EnumAddressTypes` (TCP/IP's is `DPAID_INet`; the other service
  providers answer `DPERR_UNAVAILABLE`, as not installed).
- **Not yet:** of version 4, `SendEx` without waiting (`DPSEND_ASYNC`),
  `GetMessageQueue`, `CancelMessage`, `CancelPriority` and a group's owner
  (`DPERR_UNSUPPORTED`). A secure session (`DPSESSION_SECURESERVER`, `SecureOpen`'s
  security and credentials), which needs Windows' security packages, and
  a lobby's staging areas and the starting of applications through it,
  which need a lobby server. No program run here has asked for any of these.
  `DirectPlayLobbyCreateW` is offered by name only, its ordinal not
  having been seen in a program's imports.

### The protocol

Datagrams on UDP, each starting `RvDP`, the protocol's version (1) and
its kind. A session's host listens on port 47624, DirectPlay's own
TCP/IP port; the others use any port.

- **Finding sessions:** an enumeration request (the application's GUID,
  or none for any) goes to each address of `network.search`: the local
  networks' broadcast addresses, this machine and a host the player
  named; or only to the host the program's connection names. A host of that application answers with its session: its
  description and its players' names (the data that goes with them is
  left empty), as many as go into 1,300 bytes, so the datagram isn't
  broken up.
- **Joining:** a join (the session's instance, its password and a number
  of the joiner's) goes to the host, again every half second until it's
  answered, for up to five seconds. The host refuses it (with the
  HRESULT `Open` returns) or welcomes it with a link number (and its
  own: 1, unless it became the host by migration), and sends one small
  event, again each half second for five seconds, or less often when it
  waits for more than 256 to answer: 512 a second go to all of them. It
  tells the joiner where it is itself: something to acknowledge that
  means nothing to it. Till it has, its address may be made up: it has
  no link, and nothing else is taken from it. Once it has, the host
  tells the others of it, and it of the session: the description, where
  each other who joined is, the players, groups and memberships, and a
  last message saying that's all, 192 KB of it at once however much the
  others change meanwhile; `Open` returns once that has come. It gives
  up, with a goodbye, when nothing more of the session has come for 15
  seconds, or after two minutes: the largest there is takes up to a
  minute on a line that loses three datagrams in ten. What changes
  meanwhile the joiner is told of as it happens, so it may hear of a
  player twice. Link numbers go up to 65,535 and come round again, past
  those in use.
- **Links:** each joiner has one, to the host. Guaranteed messages, and
  the session's changes, go over it numbered, and are taken in order.
  192 KB of them are on their way at once, and the rest wait till those
  are acknowledged. An end acknowledges the last one taken, once an
  update, whatever came. One that isn't acknowledged for a quarter of a
  second goes again, as far as so many may: four for each acknowledged
  since, and eight each time the first of those on their way is late. So
  a line that loses many is sent all it needs, and a slow one isn't
  filled with what it has already. When the first has been late three
  times and still nothing is acknowledged, only the eight go, and twice
  as long passes each time, up to two seconds. An end that has no room
  for an event doesn't acknowledge it, and it comes again. Other
  messages go as they are, and may be lost, as DirectPlay's were. A link
  with nothing to send sends a keep-alive each second.
- **When a link is lost:** when nothing is heard from the other end for
  15 seconds; and when it's heard from but acknowledges nothing of what
  waits for that, for 15 seconds, or 30 if it never has since the host
  changed or it's the host, which may be waiting for another joiner to be
  lost. One that goes on acknowledging stays, however slow it is and
  however much waits, unless that holds others up: while this end's own
  `Send`, or another's event, waits for room, a link that hasn't
  acknowledged an event for 22.5 seconds since it was queued is lost (45
  when it's the host). So a program that sends guaranteed messages as
  fast as it can needs a line to each player that takes some 45 KB a
  second, 512 bytes more counted for each message.
- **Players:** an id is the link's number and a count
  (`link << 16 | n`), so each end makes its own without asking. A joiner
  sends its players' changes to the host, which passes them on to the
  others. Messages go through the host too: it passes each one to the
  links of the players it's for.
- **The changes sent over a link,** each an event, its kind first: a
  player or group made (its id, link, name, data, then the group it was
  made in and its flags), destroyed, a player into or out of a group,
  the session's description, a guaranteed message, the session complete
  (when joining); a name changed (id, short and long name), data changed
  (id, bytes), a group added to or taken from another (the group, the
  one added, 1 or 0), a chat (from, to, text), and another who joined
  (link, IP, port) or has gone (link). The last six kinds, the fields
  after a player's flags, and the host's link in a welcome came after the
  protocol's first form, in the same version: an end of the first form
  passes over the kinds it doesn't know and the fields after those it
  reads, so the two still play together, without what's new.
- **Limits on what's taken,** so that strangers, on every link there is
  and with addresses that are made up, can't use up an end's memory (tens
  of MB at the limits below) or its time, nor keep others out for good:
  - Names, passwords and a session's name are at most 256 letters, data
    and messages at most 1,300 bytes, as an end sends them. What has a
    longer one is passed over whole, and the rest goes on.
  - **Links:** 256, and 64 with one IP. When there are no more, one who
    joins waits for a place, which its `Open` does for 15 seconds.
  - **Those welcomed who haven't answered yet:** 8,192, and none of them
    takes a link's place. When there's no room for more, the older ones
    are forgotten, about half. So however many join from addresses that
    are made up, one who joins has a quarter of a second to answer: a
    system's buffer lets some 16,000 a second through, at 60 updates.
  - **Players and groups:** 2,048, players only up to the session's most;
    and 4,096 memberships, of a player or group in a group. The host
    tells the end whose player or group had no room that it's gone; a
    membership without room is passed over.
  - **Waiting to be acknowledged:** 1 MB of an end's own; and at the
    host as much passed on for each of the others, 8 MB in all, but no
    more than 192 KB of one's on any link, as what the rest send waits
    behind it. A link that has left an event unacknowledged for 2
    seconds is stuck: the others go on without waiting for it, till it
    has caught up. An event counts for its bytes, 512 more and, in all,
    40 for each link it goes over. What one who joins is told of the
    session counts as passed on for it, 192 KB at most. Past that the
    host takes no more events from the link.
  - **Waiting for `Receive`:** 16 MB of guaranteed and system messages,
    and 8 MB of the others.
  - **Ahead of their turn:** 4 MB on all links. Past that, whoever has
    the most gives up its last for another with less; it comes again, as
    it isn't acknowledged.
  - **Sessions found:** 256, 64 with one IP and one at an address, each
    with 256 players at most; and only while searching. When there are no
    more, one makes way for another: of those heard of only once, if
    there are any, as a host answers each second, the one heard of
    longest ago; and with 64 of one IP, one of those.
  - **Answers to strangers:** 64 a second list the players, and any more
    only the session; and 16 KB a second go to one IP, with the welcomes
    and the first event after them, as a search or a join may name
    another's address as its own.
  - **Time:** an update goes on for some 15 ms, and leaves the rest for
    the next.

  For players and groups, memberships, events passed on and guaranteed
  messages, more is kept for links with little of their own: 2, 4 (that
  the link itself made, whoever's player it is), 12.5 KB (the largest
  event there is, passed on to all) and 16 KB each. So whoever has taken
  all the rest, another who joins can still play. An end that joined
  takes as many players, groups and memberships as its host may have let
  in, whoever's they are.
- **What is lost** when a program doesn't read its messages, as while it
  loads a level: of those not guaranteed, past 8 MB, all that wait from
  whoever has the most, and from the next till a sixteenth of the 8 MB is
  free, so a flood pushes out its own. Guaranteed ones, and word of
  players and groups, aren't: past 16 MB they're not acknowledged, so they
  come again, and their sender's `Send` waits. But a sender gives up an
  end that acknowledges nothing for 15 seconds. So when a program has read
  nothing for 7.5 seconds with no room left, what comes is acknowledged
  and makes room as the others do, till it reads again: what waits from
  whoever has the most is lost, and what they send after it, but not
  what another does; and the program stays in its session. The same goes
  for ends that all send before they read: more than the 16 MB that wait
  to be read at one end and the 16 MB that wait to be acknowledged at the
  other is lost, silently. What a program sends its own players past 16 MB
  is lost at once.
- **What a stranger can still do:**
  - Join, if there's no password, and take the places of the players
    still to come, as anyone may.
  - Answer a search with the instance of another's session, so that those
    who join it come to the stranger instead.
  - Say what another's address would, if it can send from that address:
    the protocol has no secret. So it can end that one's link with a
    goodbye; have a host spend the 16 KB a second for that one's IP on
    answers, so that nobody joins from there meanwhile; or acknowledge
    what it can't see and have the host send there what one who joins is
    sent: 192 KB at once, eight events at a time after that for 15
    seconds, and more if it acknowledges more.
  - Do so from many addresses. Joins that are acknowledged unseen, some
    hundreds a second, take each place as it comes free, and with some 10
    KB a second it can go on acknowledging and keep all the links it got
    so: then nobody else joins. With 64 of them to one IP, each message it
    sends to all goes there 64 times, as the 16 KB a second are only for
    addresses that haven't answered. Preventing all this takes a number in
    the welcome that a join's end has to say back, which an end of the
    present form wouldn't.
  - Join and acknowledge little or nothing: a program that sends more than
    1 MB of guaranteed messages at once then waits in `Send` till that
    link is lost, up to 22.5 seconds (45 if the stranger is the host). And
    while strangers on nine links or more leave 8 MB unacknowledged,
    another's guaranteed messages go on 12.5 KB at a time, or, with
    thousands more who join and leave, not at all till those links are
    lost; if new ones keep coming to do it, a sound link that's too slow
    for what waits for it is lost after 22.5 seconds too.
- **Leaving:** `Close` waits till all that was guaranteed and sent before it
  is acknowledged, for up to two seconds, and says goodbye to the other
  end. What isn't acknowledged by then is lost. When a joiner leaves
  or is lost, the host removes its players, tells the others, and tells
  them that link has gone. When the host does, those who joined have
  lost the session, unless it was made with `DPSESSION_MIGRATEHOST`.
- **Host migration:** every joiner knows the others' links and addresses
  (the host tells each of the others as they come and go), so when the
  host goes each chooses alike, without asking: the one with the lowest
  link number, or itself if it's the lowest. The old host's players and
  groups go, as for any who leave. The new host keeps its socket, which
  the others know, makes a link for each of them, says `DPSYS_HOST` to
  its program, and opens a second socket on port 47624 for those still
  to find and join the session (if the port can't be had, as when the
  old host is lost but still holds it on the same machine, the session
  goes on but can't be found). The others link to the new host's
  address, numbering afresh from 1 at both ends. If the one chosen has
  gone too, the others lose their link to it in 30 seconds and choose
  again: an end new to them has twice as long to answer, as it may notice
  up to 15 seconds later that the old host has gone. A change sent to the
  old host that hadn't reached the others
  when it went is lost. A joiner keeps the password it joined with, for
  should it become the host.

Calls answer the network as they're made. `DirectPlay::update` does it
between calls (the engine calls it as the program runs and while it
waits), so a host whose program isn't calling still answers. A player's
event is set from there too, so `update` is called where the process's
events may be set: on the program's own turn (the engine's `onSlice`),
or by a test's one thread.

## Sources and checks

- **Where the facts come from:** the DirectX 5 and 6 documentation and SDK
  headers (`dplay.h`, `dplobby.h`): the class and interface identifiers,
  the methods' order and arguments, the structures (`DPSESSIONDESC2`,
  `DPNAME`, `DPCAPS`, `DPCHAT`, `DPCOMPOUNDADDRESSELEMENT`, the system
  messages), the address data types, flags and error codes; that a
  `dwMaxPlayers` of 0 is no most; and that the TCP/IP connection sent
  guaranteed messages over TCP and the others over UDP. That the host
  refuses a player past the most is from Microsoft's published
  specification of its protocol (MC-DPL4CS). Jedi
  Knight's code confirms what it uses: `DPERR_BUFFERTOOSMALL` and
  `DPERR_NOMESSAGES`, the system messages' types and fields it reads,
  the address identifiers and the lobby's interface identifiers in its
  data, `DirectPlayLobbyCreateA` as `DPLAYX.dll`'s ordinal 4 with its
  five arguments, and the lobby's methods it calls by their place in the
  vtable ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **The protocol** is Reluva's own, not Microsoft's.
- `common.unit.windows`'s DirectPlay cases, over the loopback network
  (`net::LoopbackNetwork`), each end a process of its own:
  - `directplay`: without a network, no connection; one process hosts,
    the other finds the session and its player, joins and makes a
    player; messages go to a player, to everyone (not back to the
    sender, guaranteed) and to a group; the host's change to the session
    reaches the other, who may not change it; the host sees the player
    come and go.
  - `directplay changes`: names and data changed by each side reach the
    other with their system messages, and not with
    `DPSESSION_NODATAMESSAGES`; another's may not be changed; local data
    stays; flags, caps and the host's address; chat to everyone and to a
    player; groups made in and added to groups, listed, taken out,
    renamed and destroyed; the session's description changed; the
    player's event set by a message; `SecureOpen`, `Initialize`,
    `GetPlayerAccount` and the staging areas' methods.
  - `directplay migration`: four ends of a migrating session; the host
    leaves, the first who joined hosts and the other plays on through
    it; a newcomer finds and joins the new host; that host leaves, and
    the two left play on.
  - `directplay strangers`, and the cases after it to `directplay strange
    host`: one end, with the test for all the others, sending datagrams
    of its own making and moving the clock on. What no end sends passed
    over, with what follows still taken; who joins, answering or not, or
    among thousands who don't, and the whole of a large session reaching
    them; the limits on players, groups and memberships, on messages
    nobody reads, on what isn't acknowledged and on what's ahead of its
    turn, each with what's left for others, and what is lost; a burst of
    6 MB of guaranteed messages arriving whole; what's sent again, how
    often, and when a link is lost; what `Close` waits for; an update's
    time; searches; and the same from a host that's a stranger.
  - `directplay poor lines`: four ends on a network that loses a fifth of
    the datagrams (the same each run) and takes 100 ms over the others:
    all join, 300 guaranteed messages at once arrive in order, 30 a second
    from each and those sent just before a `Close` all arrive, and a
    session of 1.3 MB reaches one who joins within 15 seconds.
  - `directplay lobby`: not lobbied, as Jedi Knight asks; no
    applications; an address made, read, made again from its elements
    and taken by `InitializeConnection`.
  - `directplay 4`: `IDirectPlay4A`, and the lobby by its class; a host's
    address is the only place searched, and without one the network's are;
    `SendEx`; and whether the program is in a session.
- Parker Brothers Classic Card Games' `ClassicCard.exe` calls `SendEx` by
  its place in the vtable, hosted and joined between two copies, and had
  its table handed on when the host went
  ([network.md](../../engines/hasbroclassic/games/classiccard/systems/network.md)).
- Jedi Knight hosted and joined between two copies on one machine; with
  the lobby it asks whether a lobby started it, is told not, and goes on
  to its menus ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **Confidence:** published for the API; the protocol is Reluva's own.

## Used by

- **`sith`**: Jedi Knight's multiplayer
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`hasbroclassic`**: Parker Brothers Classic Card Games over a network
  ([network.md](../../engines/hasbroclassic/games/classiccard/systems/network.md)).
