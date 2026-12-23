# LEGO Loco: running the game's own program

> **Status:** partial · **Code:** `src/engines/legoloco/host/game_process.cpp`, `src/engines/legoloco/tools/run.cpp` · **Checked against:** the original program running in Reluva, as far as it gets · **Confidence:** from the code unless marked

## Overview

The game is played by running its own `loco.exe` in Reluva's x86
emulator ([docs/common/x86/](../../../common/x86/README.md)), with what it
asks of Windows and DirectX stood in for: the plan's choice
([PLAN.md](../PLAN.md)). This page says how the program is set up, and
how far it gets.

## How it works

### What the program is and calls

`loco.exe` is one program of 1.1 MB, built with Visual C++ 5 and its C
runtime linked in; it loads no DLL of the game's
([the first survey](../research/first-survey.md)). It has no relocations,
so it's loaded at its own address, 0x400000. It starts threads
(`CreateThread`) and a periodic multimedia timer of 28 ms (`timeSetEvent`
at `0x406e54`), which wait on events.

### Its start, as it runs

Seen running in Reluva (`reluva-tool legoloco run`):

1. The C runtime's start-up, then a splash window: dialog 113 of its
   resources, made modeless (`CreateDialogParamA` at `0x462ed0`), a
   static control showing bitmap resource 117.
2. Its version (`VerQueryValueA`, `\StringFileInfo\080904B0\FileVersion`),
   the registry's `Path`, set again to its folder, and `LEGO.INI`
   ([below](#where-it-finds-its-files)); `0x4068d0` fails the start, with
   "An error occurred while loading", unless `Res`'s folder is there.
3. A mouse (`GetSystemMetrics(SM_MOUSEPRESENT)`), else "No mouse
   installed, this application requires a mouse."
4. Its folders for postcards under `art-res\PostBag` (`Easter`, `Sort\In`,
   `Sort\Out`, `Sort\Bag`, `AlbIndex`, `Album`, `Att_In`, `Att_Out`),
   made if they're not there; the player's name (`LEGO.INI`'s `[USER]`
   `Name`, else the Windows user's) and `<name>.usr`; `NetSettings.dat`.
5. Its window, class "LEGO LOCO", and [`EE.INI`](../formats/ee-ini.md)'s
   events.
6. DirectDraw (`0x45b516`): its cooperative level normal, for no window
   (it runs in a window on the desktop, at the desktop's colour depth);
   a primary surface and others, colour-keyed with the desktop's
   magenta (`0xf81f` at 16 bits); a clipper made for the primary when it
   has none (`GetClipper` failing with `DDERR_NOCLIPPERATTACHED`).
7. The resource file read through its own code, then its game loop: an
   event, "GameLoop", and the multimedia timer at 28 ms (`timeSetEvent`
   at `0x406e54`).
8. DirectPlay: `DPLAYX.dll`'s ordinal 4, `DirectPlayLobbyCreateA`, whose
   lobby it uses without looking at what the call returned
   (`IDirectPlayLobby3A`, `0x45e576`). Then `DirectPlayCreate` for each
   service provider, asking each `IDirectPlay4A` for the local machine's
   address (`GetPlayerAddress` for player 0, `0x45ef7c`): one that can't
   give it isn't there. The serial ports, `COM1` then `COM0`, for its
   modem and serial connections.
9. Its threads, a timer of 120 ms (`SetTimer`), the mouse captured, its
   windows shown.
10. Three movies, each in a movie window of its own, a child of its main
    window (`0x454380`): `art-res\video\legoSpin.avi`, then `IgSpin.avi`,
    then `[Video]`'s `LocoIntr.avi`. Each is opened (`MCIWNDM_OPENA`),
    placed (`MCIWNDM_PUT_DEST`) and played through `mciSendCommandA`
    with `MCI_NOTIFY`, the callback the main window's handle, its low
    word only (`0x454391`). `MM_MCINOTIFY` at its main window
    (`0x420f66`) closes the movie's window and starts the next.
11. Its sound (`0x412c50`): with `[Sound]`'s `SelectBestDevice` (1 by
    default), it lists the devices (`DirectSoundEnumerateA`) and, in its
    callback (`0x412fb0`), makes each that has a GUID and keeps the one
    with the most capabilities (`GetCaps`'s flags; a certified driver
    first). It makes that one, sets the priority level, and sets the
    primary buffer to 22,050 Hz, 16-bit stereo. Then `[Sound]`'s
    `VolumeLow`, `VolumeMed` and `VolumeHigh`.
12. The intro's last step (`0x4208f0` with 7): its two panels hidden and
    their timers killed, and `art-res\video\music.wav` played looping
    through `PlaySoundA`. The game's state (`0x4851f4`) is still 2, in
    which its main loop (`0x463253`) only waits for messages.
13. The front screen: its windows are popups made maximized (style
    `0x87000000`, the place given left unset: Windows ignores it), each
    filling the screen, the front window (`FRONTWINDOWCLASS`) over the
    main one. When the last movie's window is destroyed, the front window
    is painted again (`WM_PAINT`), and draws itself by blits onto the
    primary surface: the LEGO and LOCO logos, the station master, a case
    for one player and one for two, a way back and a tick. It draws its
    own pointer, a hand, where the mouse is. On its ticket is the
    player's name, in an edit control it makes (`0x42063d`: `EDIT`, its
    sunken edge, at most 11 characters, its window procedure its own,
    passing the rest on), filled from `LEGO.INI`'s `[USER]` `Name` and
    chosen, to be typed over; the name taken at the tick is kept there,
    and the player's profile is `art-res\<name>.usr`.
14. A case chosen and the tick clicked, the game's own loop runs: the
    first layout, and the station master's welcome, its text drawn by
    GDI. (Its main loop, in a state other than 2, peeks messages and
    draws a frame each time the 28 ms timer has set its flag,
    `0x485444`; that it's that path now is *inferred* from the frames.)
    Its states (`0x4851f4`), as seen: 2 the front screen, 1 loading a
    layout, 8 a station master's bubble, 3 playing, 4 within a layout's
    loading.

### Playing

- **The pointer on the board** is the game's own, an object at
  `0x4854c8` drawn where the mouse is while it's on (`+0x24`, switched by
  `0x411dc0`). Switching it on asks Windows where the pointer is
  (`GetCursorPos`, then `WindowFromPoint`, `0x410a40`), and switches it
  off again unless it's over the main window: so it's off while a bubble
  is up. It's switched back on by `WM_NCHITTEST` (`0x461e40`): the main
  window asks `DefWindowProcA` for the hit-test, and on its client area
  switches the pointer on, elsewhere off. Windows sends `WM_NCHITTEST`
  before each mouse message; until the stand-ins did, the pointer stayed
  off after the welcome, and the board took no clicks.
- **Windows' pointer** shows where the game's own is off. `0x411dc0`
  switching the game's pointer on hides Windows' (`ShowCursor` until its
  count is below 0); asked for the busy pointer as well, it loads
  `CURSORS\busy.ani` once (`LoadCursorFromFileA`, kept at `+0x108`),
  shows Windows' pointer (`ShowCursor` until the count's 0 or more) and
  sets the busy one. Switching off puts the arrow back if the busy
  pointer was set (`LoadCursorA(0, IDC_ARROW)`), and shows Windows'
  pointer if asked to. Its window classes have no cursor of their own, so
  Windows' pointer is whatever was set last *(from the code)*; seen in
  Reluva, it's hidden on the board and the front screen, and the arrow
  shows over the board's scroll bars.
- **The pointer and the capture:** switched on, the game's pointer takes
  the mouse for the main window (`SetCapture`, `0x411ecc`); switched off,
  it lets it go (`0x411f4a`). The main window's `WM_CAPTURECHANGED`
  (`0x46299d`) switches it off, Windows' shown, when the capture goes
  to a window other than the main one or `0x4fd38c`'s. A bubble or box
  (the base at `0x413d10`) takes the capture and hides Windows' pointer
  as it shows (`0x414290(0)`), and its own `WM_CAPTURECHANGED`
  (`0x41499f`) marks it let go when another window takes it
  (`0x414290(1)`: `+0x58` set, `ReleaseCapture` if it still holds it,
  the game's pointer off) *(from the code)*. The stand-ins sent no
  `WM_CAPTURECHANGED` before; they do now. With the welcome bubble the
  calls came out the same either way *(seen, not traced)*; a pointer
  left free after closing a bubble, as seen in a clip, hasn't been
  made to happen in Reluva yet.
- **The leave box** (Escape, `WM_KEYDOWN` at `0x461f86`, posts
  `WM_CLOSE` to the main window; `0x461dd1` shows the object at
  `0x485258`, class `MSGBOXWINDOWCLASS`) is a popup put at the screen's
  middle. Shown, it takes the capture (`0x413d10`), then
  `ShowWindow(SW_SHOWNORMAL)`, `SetFocus` on itself and a 200 ms timer;
  hidden (`0x436f70`, `0x413c10`), it lets the capture go and hides
  itself, and gives the focus back to no one *(from the code)*. On
  Windows hiding it moves the focus; until the stand-ins did too, the
  next Escape went to the hidden box and only every other one showed it
  *(seen, not traced)*.
- **Keys** (the main window's procedure, `0x4618c0`): `WM_KEYDOWN`
  gives a key outside space to Z (`0x20` to `0x5a`) to the object taking
  typing (`0x4fd3e0`, its slot `+0x40`) first, then acts on Escape,
  posting `WM_CLOSE` to its own window, which opens the leave box
  (`0x461f86`), and on Enter, which while playing (state 3) sends the
  board's command `0x2400` and goes to state 4 (`0x461fb6`)
  *(from the code)*: the Toybox opens, as from its LEGO case, its tip
  first *(seen, not traced)*.
  `WM_CHAR` gives a typed character (`0x20` to `0x7e`, a letter made a
  capital, `0x467710`) to the same object first, then takes Q as Escape
  (`0x461f1d`) and W as the windowed switch (`0x461f22`, below). In the
  leave box (`0x4143e0` passes its `WM_KEYDOWN` to `0x437180`), Enter
  and Y press one of its two buttons and Escape and N the other, by a
  table at `0x437458` *(from the code)*: Enter leaves the layout for the
  front screen, and Escape closes the box, play going on *(seen, not
  traced)*. It also takes `0x79` and `0x6e`, which
  `WM_KEYDOWN` gives for F10 and the keypad's point *(from the code)*:
  they're lower-case `y` and `n` as characters, so likely meant for
  those *(inferred)*. Nowhere does the program look for
  `WM_MOUSEWHEEL`; it takes the middle button and does nothing with it
  (`0x461bdf`), and it reads no joystick: none of winmm's `joy` calls or
  DirectInput is among its imports *(from the code)*.
- **The Toybox** (the LEGO case, top left), its buttons as their
  pictures show them: track, buildings, scenery, the eraser, the bomb,
  undo; loading and saving, backdrops, the bulldozer; the windowed mode,
  help, sound. The first press of each
  shows the station master's tip about it. A piece is picked up with a
  click and placed with another; one that can't go where it's held is
  drawn faintly.
- **Laying track** *(seen, not traced)*: the track palette has one of each
  piece (straight, signal, curve, crossing, two sets of points, buffer,
  depot...), scrolled a column at a time. A piece held is turned by a
  right click (its definition's `RMBSeq`, [dat.md](../formats/dat.md)),
  and placed by a left click with the pointer on its top left square;
  it stays held for the next, until the palette is closed. A curve
  covers 3 by 3 squares; its four turns, in order, join west and south,
  north and west, north and east, east and south, so four of them 48
  pixels apart close into a loop. The points have eight states, a
  straight along one side and a curve (the last four set the other
  way); the second points piece's straight runs north and south.
- **Trains** *(seen, not traced)* come from a depot (`track\Depot-*.dat`), joined to the
  track by its green apron with the barrier: that's where trains leave
  (on its other end the track runs into nothing). With the Toybox
  closed, a left click on the depot starts a train, which runs out onto
  the track; a right click opens its zoombox (a magnifier over the depot,
  closed by its X, and a panel in the Toybox): a new train, changing one,
  deleting one. A new train is built in four slots, each part picked
  with the arrows above and below it (the first an engine, the others
  carriages and wagons), and the green button sends it out of the depot.
  Its first placing, and the zoombox's first opening, show the station
  master's tips. A loop of three curves and points, the
  depot under the points' straight, turned twice, runs a train round.
  On straight track a train moves about a pixel a tick: 29 to 34 pixels
  a second in a recording of the original at 1280 by 1024, slowing as
  it comes to a station, and 31 to 42 in Reluva, measured at a quarter
  of a second, on the first layout's line through its station *(seen,
  not traced)*.
- **The post office** *(seen, not traced)*: a right click on it (the
  Toybox closed) opens the mail sorting room (`MAILWINDOWCLASS`), its
  pictures drawn through a clipper set to its window, under the station
  master's tip. Cards received are looked for in
  `art-res\PostBag\Sort\In\000*.crd`: one there, the shutter opens on
  a mail sack and the postman holds the card up, its message on the
  desk; clicking the card, then the book, files it in the album
  (`PostBag\Album\<n>.crd`, with `PostBag\AlbIndex\<n>.ind`). The tin
  of pencils opens the Postcard Editor, the book the Postcard Album
  (pages by the first letter of the cards' names), the door leaves.
- **The Postcard Editor** *(seen, not traced)*: backgrounds along the
  bottom, stickers by the categories down its left, each picked up with
  a click and put on the card with another (pictures from
  `art-res\Clipart`). The post box turns the card over: a message, the
  addressee (`Anyone`), a stamp; posted again, the card is written to
  `PostBag\Sort\Out\<n>.crd` (920 bytes, as the CD's cards are), for
  sending over the network.
- **Saving and loading** are the game's own panels, not Windows' dialogs:
  a list of the layouts in `art-res\savegame` (found with
  `FindFirstFileA`), and a name typed into the hidden `EDIT` control it
  made, which the typed keys reach. Saving writes
  `art-res\savegame\<name>.sav` ([sav.md](../formats/sav.md)), with the
  busy pointer (`CURSORS\busy.ani`, `LoadCursorFromFileA`) while it does;
  the layout being played is kept in `art-res\~curr` and taken up again
  at the next start.
- **The windowed mode** (`SetWindowPos` at `0x407e0a`) makes the main window framed, with
  scroll bars (style `0x92ff0000`), at 700 by 500, and back to filling
  the screen. Its switch (`0x407d00`) goes one way or the other by the
  windowed flag (`0x485210`), from the W key (`0x461f2b`) and the
  Toybox's button (`0x44a8e4`); the post office and the Postcard Editor
  fill the screen for a while with its halves (`0x407d20`, from
  `0x450240`), and the board takes the frame back after (`0x450b98`)
  *(from the code)*. In Reluva the switch is the player's own window's:
  the engine has the switch call it (`GameProcess::takeWindowedSwitch`,
  where the switch's first bytes are the release's), and the player's
  window goes between the whole screen and a window, as Alt+Enter does,
  the game filling it either way; the run tool only notes it. Left to
  the game, as on Windows, it's framed as Windows 98 frames it, the
  game's icon (101, the LEGO logo) and "LEGO LOCO" in its caption with
  its three buttons, on the teal desktop *(seen, not traced)*.
- **Leaving** (the front screen's arrow): the game closes its main window
  (`WM_CLOSE`), which takes its other windows with it, and posts
  `WM_QUIT`; the process ends with code 0.

### Network play

Followed with two copies on one network in Reluva (`reluva-tool
legoloco pair`, [below](#in-reluva)), each copy its own player; the
calls named were seen made, from the addresses given:

- **The front screen** offers it with the case of two heads: two more
  buttons then show, a grid with a pen (hosting a game) and a grid with
  binoculars (joining one, chosen at first) *(seen, not traced)*. Their click handler
  (`0x422c60`) sets the hosting flag, a byte at `+8` of the object at
  `0x4fd3a8`. The tick posts the network's start
  (`0x43f070`: the hosting flag, the number of players), handled at
  `0x439572`, which hands both to the network object at `0x48525c`
  (`0x45e700`).
- **The protocol screen:** `IPX` and `TCP` to choose from, an `I.P.`
  field, "PLEASE SELECT A NETWORK PROTOCOL..." *(seen, not traced)*. Each is a
  DirectPlay connection made with the lobby's `CreateCompoundAddress`
  and `InitializeConnection` (`0x45f9b3`, `0x45fb55`). TCP's address
  holds, after the service provider, the field's text (`DPAID_INet`) and
  `LEGO.INI`'s `[Configuration]` `Port`, 31415 unless set (`0x43a798`), as
  `DPAID_INetPort` (`0x45f831`); a host was seen given the port too, and
  listens on it in Reluva. The protocol chosen is kept in the save
  folder's `art-res\NetSettings.dat`, and the screen is passed over the
  next time, the places' spanner leading back to it *(seen, not
  traced)*.
- **The `I.P.` field:** choosing TCP shows it; a click on it makes an
  `EDIT` box (`0x44177a`) of up to 64 characters (`EM_LIMITTEXT`), given
  the text kept at `+0x6c` of the object at `0x4fd3a8`, whose own
  procedure (`0x4417e0`) passes Enter and Esc on to its parent and
  shows the I-beam pointer. The text is taken back from it
  (`GetWindowTextA` into `+0x6c`, `0x441d36` and `0x442056`) and is what
  `DPAID_INet` holds. Seen in Reluva: a joiner typing `127.0.0.1` there,
  then the tick, searched there (and only there, `run -nobroadcast`),
  found the game of a host in another process and joined it; nothing
  typed, it found none.
- **The places:** a grid of nine coloured places, the players' names on
  those taken, "SEARCHING FOR GAMES..." (the host's "SETTING UP
  GAME...") and then "PLEASE SELECT AN AREA THEN CLICK TO PROCEED";
  under it binoculars (search again) and a
  spanner (back to the protocol screen). The host's panel lists
  the arrangements of places (`3 X 3`, `2 X 2`, `2 X 1`, `3 X 1`,
  `3 X 2`, the [`.lay` files'](../formats/lay.md), the first chosen); a
  joiner's lists the games found, as `3 X 3.Player` *(seen, not traced)*;
  the original shows them alike, in a recording of a network game on
  Windows XP.
- **Hosting** (`0x45fd80`): `Open` with `DPOPEN_CREATE` and
  `DPOPEN_RETURNSTATUS` (`0x82`), retried while it says
  `DPERR_CONNECTING`; the session's flags `0xa040` (keep-alive,
  DirectPlay's protocol, latency over speed), with `0x4` (the host
  migrating) when a third flag is set, its application GUID from
  `0x479158`, its most players from the start, its name from `+0x18`
  and its password from `+0x498` when there's one.
- **Joining:** `EnumSessions` again and again while searching
  (`0x45f22a`), then `Open` with `DPOPEN_JOIN` and
  `DPOPEN_RETURNSTATUS` (`0x81`, `0x460532`).
- **Players and messages:** each copy makes one player (`CreatePlayer`,
  no event) and polls `Receive` (`0x460768`, then `0x4607b6` with a
  buffer big enough). All its messages are sent guaranteed
  (`Send` at `0x460e43`, flag 1): the host's of `0x228` bytes to
  everyone over and over while the places are chosen; `0x1c` and 4
  bytes between them; then, past the tick, messages of `0xc19` bytes
  both ways, to one player and to everyone *(seen, not traced)*.
- **The game's own messages** begin with a 16-bit type and the game's
  version, 300 (`0x12c`), stamped by its send wrapper (`0x460d40`) and
  checked as one arrives (`0x4607b6`: another version is answered as a
  failed version check); DirectPlay's own system messages are turned
  into the game's (`0x46085c`), and its types `0x3e8` to `0x3fd` are
  dispatched at `0x4398b5` *(from the code)*:

  | Type | Size | What it is |
  |---|---|---|
  | `0x3f1` | `0x228` | the host's arrangement of the nine places: a number, two bytes, then a record of `0x3c` bytes for each place (`0x440070`) |
  | `0x3f0` | `0x1c` | a joining player's name and board size in squares, to the host, which alone acts on it (`0x40acee`, `0x43998d`) |
  | `0x3f9` | columns × rows + 25 | an area's squares: its columns at `+6`, rows at `+8`, then the grid ([sav.md](../formats/sav.md#the-squares)); `0xc19` for 64 by 48, the messages past the tick |
  | `0x3f2` | `0xb1c` | a train crossing a gate: the engine, its name, and up to three cars of `0x3a8` bytes each, with its kind and the card a mail wagon carries (`0x43af0e`) |
  | `0x3ed`, `0x3fc` | 6; pieces | a card's clip art asked for, and a card's file (below) |
  | `0x3fd` | 4 | sent as a copy leaves (`0x43ac42`) *(inferred)* |
  | `0x3e8`, `0x3e9` | –, `0x18` | asked for and given: the player's number and the program's version, its file version's four numbers, 1, 0, 18, 2 (`0x439854`, `0x4062e0`); nothing in this release sends `0x3e8` |
  | `0x3ea` | – | a player's number, kept in its profile (`0x439a19`), after which it sends `0x3ec`; nothing in this release sends it |
  | `0x3ec` | `0x14` + `0x390` a card | the cards a train's cars carry; the receiver sends them on in a new train with mail wagons (`0x43cd33`, `0x43ce10`) |
  | `0x3f3` | 10 | where a train is: its id, its owner's place, the place it's in, and its heading (`0x43b60d`, `0x43b9c7`) |
  | `0x3f6` | from 17 | the trains for the map, 8 bytes each: id, two numbers, owner's place, place (`0x43bf65`, `0x43df5f`); that they're the map's is *(inferred)* |
  | `0x3f8` | 6 | calls a place's trains home: the map's button; its trains away come back, others' are let go (`0x43235e`, `0x43a6d0`) |
  | `0x3fa` | 4 | asks for an area's squares, answered with `0x3f9` (`0x43d520`) |
  | `0x3f4`, `0x3f5` | 4 | "my map is open" and "closed", sent as a player opens and closes the map; the others send their trains for the map (`0x3f6`) only to players whose map is open (`0x440310`, `0x440390`, `0x43df32`) |
  | `0x3f7` | 12 | a train gone from a board, not by a gate: its id, its owner's place and the place it was in, sent by that place's copy (`0x440410`, from the train's destructor `0x44c0d0`); the owner takes it off its trains away and turns it round (`0x43a4b0`); that it then comes back is *(inferred)* |
  | `0x3fb` | 8 | a card's attachment's number and its new one, from `LEGO.INI`'s `[POSTCARD]` `NextAttId`, to the card's addressee (`0x43b430`) |

  The arrangement (`0x3f1`) begins with the number of places and the
  columns and rows of their grid (`0x440090`). Each place's record
  (`0x3c` bytes, `0x4427d0`) holds the DirectPlay id of the player there
  (0 for none), that player's board size in squares (by their screen),
  the player's name at `+0x0c`, the area layout's file at `+0x19`
  (`Layouts\<name>`) and at `+0x39` whether that player has the map
  open;
  `+0x08` and `+0x3a` are only ever cleared *(from the code)*.

- **What crosses:** a train's message has no place for minifigures:
  trains cross with their cars and a mail wagon's card, minifigures
  don't *(from the code)*.
- **A copy leaving:** closing the game's window in a network game asks
  first, the station master beside an arrow and a cross; the arrow
  closes its DirectPlay session (`Close`) and takes it back to the
  front screen. The other plays on, on its own board, with nothing shown
  *(seen, not traced)*: `pair` with `-close 70` and a click on the arrow
  for the joiner. The host leaving is the same for the other: it plays
  on with nothing shown and becomes the host, and the one that left
  can join its game again *(seen, not traced)*: by hand, on two
  computers, and the original alike in a recording, the game still
  listed under the old host's name and its place taken back.
- **The `I.P.` field, hosting:** host and joiner build the same
  DirectPlay address: TCP/IP's provider, the field's text, and the port
  when one is set (`0x45f7f2`) *(from the code)*; a host needn't type
  anything, DirectPlay not using a host's address *(inferred)*.
- **With no connections:** the game lists the connections it could make
  (`0x45eab0`, kept at `0x4fd3a8` `+0x10`), and the front screen draws
  its network case and answers a click on it only when that list isn't
  empty (`0x4220a4`, `0x422cc0`) *(from the code)*: without any, the
  case isn't there and the one-player game plays on.
- **Modem and serial:** set up as DirectPlay's published addresses say
  (`0x45f600`) *(from the code)*. With a modem the game lists the
  modems its provider offers ("Modem selection failed" if none can be
  had) and dials the number typed in the `I.P.` field (`DPAID_Phone`),
  which a host would leave empty to answer *(inferred)*; by serial it
  uses the COM port numbered in the field, 1 to 4, at 38,400 baud, one
  stop bit, no parity, RTS flow control (`0x45f8f1`). Reluva offers
  neither.
- **The boards:** past the tick each copy shows its own area of the
  arrangement, a board of 64 by 48 squares (1024 by 768 pixels). On a
  screen of 1024 by 768 it fits; on a smaller one (800 by 600) its main
  window gets both scroll bars (style `0x93300000`, `0x407fc7`), sized
  by `AdjustWindowRect` to the screen with them inside, and `WM_VSCROLL` and `WM_HSCROLL` move the board
  (`0x462099`: a line 4 pixels, a page 256, or to the thumb's position).
  Gates (`track\global-n/s/e/w`) are placed at the middle of each edge
  that has a neighbour (`0x41d466`), and one can be laid from the track
  palette, which offers no depot or buffer in a network game *(seen, not
  traced)*. The area boards come with the track joining their gates, a
  depot on some, and a post office.
- **The map:** a right click on a gate opens it (`MAPWINDOWCLASS`): the
  nine places with the whole world's track drawn across them, the
  players' places lit, each player's trains as dots of their colour
  moving along it, the list of players by colour, the trains' button
  (`map\mwtrains`) and a magnet with a train (`map\recall`), calling
  trains home *(seen, not traced)*: in the original's recording, the
  free places' rows left empty, and the magnet bringing a player's
  train away back in through their own gate.
- **Trains crossing:** a train started from a depot runs to a gate and
  on through the places nobody has, shown on every copy's map, into
  another player's board through its gate *(seen, not traced)*, in the
  original's recording too.
- **Postcards between players:** the back of a card made in the Postcard
  Editor lists the other players to send it to (a click on the address
  box shows the list, a double click picks one); posted, it's written to
  `PostBag\Sort\Out` with the addressee's name at `+0x0c` and the
  sender's at `+0x21`. A train with a mail wagon (the red one, the
  second slot's first choice in the depot's new train) collects it at
  the sender's post office, and the card's gone from `Sort\Out`; where
  the train reaches the addressee's post office, the card arrives in
  their `Sort\In`, numbered from 10000, on the in-memory network and
  over UDP alike *(seen, not traced)*. The original's recording shows
  the same: posted, the card waits at the sender's post office, its
  hatch open with a mail sack, until a train comes by, and where the
  train passes the addressee's post office the clerk holds the card up. A lone
  engine, the depot's quick start, collects none. The card's file goes
  between the copies in pieces (message `0x3fc`, `0x439df0`), from the
  sender's `Att_Out` when the other side asks for it (`0x439bcf`).
  The players' names are `LEGO.INI`'s `[USER]` `Name`, "Player" unless
  set: two copies both called that can't tell each other apart in the
  list.

### Where it finds its files

- The registry's `HKEY_LOCAL_MACHINE\SOFTWARE\Intelligent Games\LEGO
  LOCO`, `Path`: the program's folder, as the installer writes it.
- `Exe\LEGO.INI`, read through `GetPrivateProfileStringA` (`0x446070`):
  `[DIRECTORIES]`'s `Res` (the `art-res` folder) and `ResFile` (the
  [resource file](../formats/resource.md)), `[Video]`'s `Dir` (the intro
  movie) and `[Locale]`'s `Language`. It keeps its own state there too:
  `[WINDOW_ATTRIBUTES]` (the window's place), `[PROCESS]` `CleanExit`,
  `[CLIENT]` `NextId`, `[MOUSE]` `Setting1`, `[USER]` `Name`. The installer writes the folder it
  installed to into them (`C:\Program Files\LEGO Media\Constructive\LEGO
  LOCO\...`); the CD's copy names `d:\loco\...`.
- The language, `[Locale]`'s `Language` (`0x4463c0`): `DANISH`, `DUTCH`,
  `ENGLISH`, `FRENCH`, `GERMAN`, `ITALIAN`, `NORWEGIAN`, `SPANISH` or
  `SWEDISH`, matched with case. Without one (it reads `NONE` then, as from
  the CD's copy) or with another word, it goes by Windows' own language
  (`GetSystemDefaultLCID`), and English where that's none of the nine
  *(from the code)*.

### The setup

The CD's InstallShield setup asks for one of its nine languages
(`setup.lid`, English the default) *(seen, not traced)*. Its script,
`setup.ins`, names what it writes; its order there, and that it's run so,
is *(inferred)*:

- the game's files, by the list in `data1.cab`: `Exe`, `art-res` and
  `Video`, all but the layout `art-res\SAVEGAME\BUSYTOWN.SAV`, which the
  list leaves out, and the licences and `LEGO.ICO` from the CD's top;
- into `Exe\LEGO.INI`: the folders it installed to (`[DIRECTORIES]`
  `Res` and `ResFile`, `[Video]` `Dir`) and `[Locale]` `Language`, one of
  the nine words above;
- the registry's `Path`, a shortcut, the screen saver, Winsock 2
  (`ws2setup.exe`), DCOM and DirectX Media.

No patch or expansion for the game was found.

## In Reluva

- `src/engines/legoloco/legoloco.cpp`: Import Game copies what the
  setup does, and writes its `[Locale]` into `Exe\LEGO.INI` for the
  language chosen; its folders are left the CD's, as Reluva names its own
  at each start (below).
- `src/engines/legoloco/host/game_process.cpp`: `GameProcess` sets up the
  process:
  - the game's folder is drive C:, the program `C:\Exe\Loco.exe`, and what
    it writes goes to the save folder (`GameTarget::savePath`), read back
    from there first;
  - the registry's `Path` is `C:\Exe\`;
  - the save folder's `Exe\LEGO.INI`, which the program reads first, is
    made from the copy's own the first time, then kept with what the game
    and the player write there, its folders made C:'s at each start
    ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice));
  - its threads run on host threads of their own
    (`Win32Process::useHostThreads`), and DirectDraw is stood in for by
    the shared `x86::DirectX`.
- `src/engines/legoloco/host/player.cpp`: `Player` runs it on a thread of
  its own, for the engine (`legoloco.cpp`), which shows its screen, a
  desktop of 1024 by 768 (as a recording of the original was played,
  the boards fitting it) or, by the engine's "Screen Size" setting
  (`desktop`), 800 by 600 or 1280 by 1024 (a board of 80 by 64 squares,
  the first layout and the station master's welcome in its middle, as
  in three recordings of the original played so, and in Reluva *(seen,
  not traced)*); Windows' colours by its "Windows Colours"
  setting (`colours`: `98` or `xp`), and the text in the player's own
  Arial where it's installed by its "Text Font" setting (`font`:
  `arial` or `liberation`), and a season whatever the date by its
  "Season" setting (`season`: the word the game's command line takes,
  [ee-ini.md](../formats/ee-ini.md#the-season-on-the-command-line)):
  - each frame presented (a blit or flip onto the primary surface, in the
    game's window) is kept for the engine; a movie's frames, drawn into
    the screen's pixels, are presented as they're drawn
    (`DirectX::show`);
  - its sound, DirectSound's buffers with `PlaySoundA`'s music, plays on
    the engine's mixer, as do the movies';
  - the mouse is passed on where it is on the screen (the frame's corner
    on the screen is added, for the windowed mode), with its buttons, the
    wheel and the keys, when the program looks for a message and finds
    none or when it presents a frame;
  - the player's controls (`host/controls.cpp`), as the launcher's Game
    Controls lists them, come through the shared pointer input
    (`src/common/pointer_input.h`, which LEGO Alpha Team's also uses):
    the pointer, moved where the game reads it by any input bound to it
    (a controller's left stick and pad by default) at 480 pixels a second
    no further than the screen's edge, the system's pointer put with it;
    the left and right buttons; Escape (the leave box, and staying in
    it), Enter (the Toybox, and leaving from the box) and W (the windowed
    mode), each by its key or a controller's button. The mouse and keyboard still work as
    themselves, but an input the player binds to an action is that
    action's only, typing too: a letter bound to a click no longer types.
    Q, Y and N aren't listed, as Escape and Enter do what they do and
    the letters are also typed into names and postcards;
  - the game is held while the engine's window is out of focus, or on
    Pause/Break (`System::setPauseHandshake`, `Player::pause`): its
    thread parks at the next slice of instructions, or as its threads
    all wait, at the process's shared gate (`x86::PauseGate`), and its
    clock (`GetTickCount`, `timeGetTime`, the timers, the movies and
    the scroll bars' repeat, all `Win32Process::milliseconds`) stops
    with it, so its trains and minifigures pick up where they were.
    The computer's date (`time()`, `GetLocalTime`) isn't held: the
    game goes by it for a minifigure's hour at work and the openings
    ([formats/dat.md](../formats/dat.md#who-goes-where)), and holding it
    would put the game's date behind the computer's, its seasons and
    surprises with it ([ee-ini.md](../formats/ee-ini.md)), where a game
    closed and started again sees the whole time pass; so an hour at
    work still ends when the hour is up. While the game is in a network
    game (`DirectPlay4::inSession`, `Player::inNetworkGame`) it isn't
    held, as the other players' copies go on (`setFocusPauseAllowed`).
    A button held when the focus goes is let go where the pointer is,
    once the game's back, its release having been lost while it was held;
  - the system's pointer is hidden while the game draws its own, and
    shows Windows' when the game shows that (`Win32Process::pointer`:
    the busy pointer, or an arrow of Reluva's own), taken at the same
    times; `run`'s screenshots draw it too.
- `reluva-tool legoloco run <game folder> -save <folder>` runs the
  program and reports how far it gets: the imports nothing stands in for,
  and where it stopped, with the last stand-ins called (`-log` prints each
  call, `-limit` stops after so many million instructions, `-seconds`
  once the program's clock has passed so many seconds). The program's
  clock times what's done to it, as a player would, in any number:
  `-click s x y` and `-rclick s x y` click at (x, y) once it has passed s
  seconds, `-move s x y` moves the pointer, `-drag s x1 y1 x2 y2` drags,
  `-key s vk` presses a key (a virtual-key code in hex), `-close s`
  closes the game's window as Windows would (`WM_CLOSE`), `-pause s n`
  holds the game for n seconds of real time as the player's pause does,
  saying whether it was held and how far its clock moved meanwhile, and
  `-shot s file.ppm` saves the screen (`-shot file.ppm` at the end).
  `-nomovies` ends each movie as it starts. `-desktop 1024x768` gives
  the program a desktop of that size, as the engine does; the tool's
  is 800 by 600 otherwise, which the clicks in these pages are for.
  `-season word` gives it a season whatever the date, `-xp` Windows XP's
  colours and `-arial` the player's own Arial; without them the tool's are Windows 98's and Liberation Sans,
  as the game-files test needs.
  `-deterministic n` gives the program a clock of n instructions a
  millisecond, moved on a millisecond whenever every thread waits, and a
  date of its own from noon on 1 March 2026, UTC, moving with it, and
  ends the run where the steps are taken: the same run every time, as
  the game-files test needs ([TESTING.md](../TESTING.md)).
- Network games: the engine plays them over the system's UDP sockets
  ([dplay.md](../../../common/x86/dplay4.md)), searching each network the
  computer is on, and this computer's other copies. The game's
  `meeting_server` setting (`host` or `host:port`, written into
  Reluva's config file: the game has nowhere to type it) lists hosted
  games on a [meeting server](../../../common/meeting-server.md) and
  finds others' there, for players across the Internet; the launcher's
  "Open the Port on the Router When Hosting" (`map_port`, on unless
  turned off) asks the router to pass the host's port on. DirectPlay
  says in Reluva's output when it hosts (and on which port) or joins.
- `run -udp` plays a copy's network games over the system's UDP, so
  copies in separate processes, or on separate computers, can play;
  `-meeting host[:port]` adds a meeting server (`reluva-tool
  meet-server` runs one), `-nobroadcast` searches only at the
  address typed into the game's `I.P.` field, and `-original` also
  finds the original program's games, and lets them be joined and the
  original join its own, by DirectPlay's own protocol (as the engine's
  "Find Games of the Original on Windows" setting, `find_original`,
  does; [dplay.md](../../../common/x86/dplay4.md); untried against
  Windows).
- `reluva-tool legoloco pair <game folder> [options] [A's steps] --
  [B's steps]` runs two copies, A and B, each on a thread of its own,
  their DirectPlay on one network, in memory unless `-udp` is given
  ([dplay.md](../../../common/x86/dplay4.md)), so one can host a network
  game and the other join it. The options are `run`'s; each copy's
  steps are as `run`'s, with its own `-save` folder (B's after the
  `--`) and `-log`; what each reports is marked `[A]` or `[B]`.

  ```bash
  reluva-tool legoloco pair <game folder> -seconds 30 -nomovies -save <A's folder> -click 5 550 345 -click 6.5 718 280 -click 8 718 520 -click 11 390 170 -click 13.5 510 540 -- -save <B's folder> -click 5 550 345 -click 8 718 520 -click 11 390 170 -click 13.5 510 540
  ```

  A picks the two heads, hosting, the tick, TCP, the tick; B the same
  but joining. Their clocks run apart, so where a step lands can differ
  between runs.

### How far it gets

The program runs through its start ([above](#its-start-as-it-runs)),
plays its three movies (by the clock: about two minutes;
[mci.md](../../../common/x86/mci.md)), sets up its sound and starts its
music ([dsound.md](../../../common/x86/dsound.md)), and shows its front
screen, about 509 million instructions. Played from there with the
mouse and keys, as [above](#playing): the first layout and its train,
the station master's bubbles, the Toybox and its panels, a loop of
track laid with a depot, a train started on it and one built in the
depot, the post office, a postcard made and posted, one received and
filed in the album, a layout saved and
loaded again, the windowed mode's switch (noted), and leaving. For example, past the movies to the board, its
welcome closed:

```bash
reluva-tool legoloco run <game folder> -save <folder> -limit 4000000 -seconds 40 -nomovies -click 5 365 345 -click 7 718 520 -click 30 586 378 -shot board.ppm
```

DirectPlay is stood in for with no network unless one's given
([dplay.md](../../../common/x86/dplay4.md)), so `run` finds no network
connection without `-udp`. Two copies get through the network screens
into a game, one hosting and one joining ([above](#network-play)): in
one process on the in-memory network or over UDP, and in two processes
over UDP on one computer, with a meeting server listing the host's
game. In the game, their boards scroll, a train crosses from one
player's board into the other's, and a postcard goes from one player to
the other by mail train, on the in-memory network and over UDP. Of its 115 imports that had nothing at first, none are left:
the last, comdlg32's Open and Save dialogs and SHELL32's
`ShellExecuteA`, haven't been seen called. The Open dialog (`0x419cc1`,
"all (\*.\*)", the file to exist) and the Save one (`0x42f117`) are
among the postcards' code, beside the strings `To:` and `wav`: a file
attached to a card, and one received kept *(inferred)*. `ShellExecuteA`
(`0x43ca68`) opens `http:\\` and a name sent with a message whose
first flag is clear (`0x43c860`, from the message handler at
`0x439a5d`), once its characters are checked *(from the code; what
sends it isn't known)*.

The rest are stood in for in the shared code: KERNEL32's, ADVAPI32's,
VERSION.dll's and USER32's ([windows.md](../../../common/x86/windows.md)),
GDI32's ([gdi.md](../../../common/x86/gdi.md)), the movie window's and
MCI's ([mci.md](../../../common/x86/mci.md)), and DirectSound's and
`PlaySoundA` ([dsound.md](../../../common/x86/dsound.md)). Not tried
yet: changing and deleting trains, and the minifigures' and vehicles'
doings.

## Sources and checks

- **Where the facts come from:** `loco.exe`'s imports and strings, and
  what it asks for running; `LEGO.INI` as the installer leaves it.
- **How it was checked:** `reluva-tool legoloco run` on the English
  install, its frames saved (`-shot`) and looked at.

## Open questions

None now.
