# X-Wing Alliance: plan

## Goal

The English retail release, version 1.0, played from the player's own
two CDs or install: the prologue and the seven battles, the family's
ship and messages between them, the simulator's training, yard and melee
missions, skirmishes, the movies, saves, and multiplayer between copies
of Reluva.

The copy studied, and what its files hold, is in the
[README](README.md#the-install-and-the-cds).

### Two ways to play the game

**A. Native.** Rebuild the engine in Reluva: missions and their
triggers, flight, weapons and collisions, the computer pilots, the
cockpits, the front end, music that follows the action, multiplayer.

- For: portable, a renderer of Reluva's own, open to the earlier games.
- Against: the whole game's behaviour is in a program of 2 MB, each part
  to be matched by reading it and watching the game.

**B. Hosted.** Run the retail `XWINGALLIANCE.EXE` in the x86 emulator
([docs/common/x86/](../../../../common/x86/README.md)), as Jedi Knight,
Need for Speed III and LEGO Island are.

- For: the game exactly, sooner. Its movies (`TGSMUSH.DLL`) and its music
  play by its own code, neither format needing a decoder of Reluva's.
- Against: it's tied to this release of the program, and what the
  emulator lacks has to be added.

**Recommendation: B**, with readers for the game's files and a data
viewer beside it: the reference to check the hosted game against, and
the start of A if it's ever wanted.

### The gate

House practice is a hosting trial before choosing. It was done first
here, in December 2026, with a small host outside the repository. In the
emulator, the retail program:

| Part | What was seen |
|---|---|
| Start | Loads, and passes its CD check with CD 1's files in the drive |
| Movies | The logos and the opening played to their end, 15 frames a second |
| Front end | A pilot made and saved; the family's ship, the briefing with its map, the simulator, the skirmish setup and the options drawn and clicked, about 24 frames a second |
| Campaign | The first prologue mission entered: the hangar, the launch and flight, about 30 frames a second |
| Skirmish | Eight TIE fighters fought each other and scored, about 31 frames a second |
| Direct3D | The same mission at about 30 frames a second, but large surfaces plain white |
| Speed | 250 to 400 million instructions a second in flight, 800 in the movies |

What it needed, all of it shared code of use to other games:

- **Missing Windows calls:** `GlobalReAlloc`, `ShowWindowAsync`,
  `SetTextCharacterExtra`, `CreateDCA`, `ShellExecuteA`, and DirectPlay's
  first export (`DPLAYX.dll` number 1, called at `0x532c7b`).
  `DrawTextA`, `SetMapMode` and `Rectangle` were missing too, and are now
  in the emulator's optional GDI set, which the engine would switch on.
- **The vertical blank:** flight waits (`0x506ab6`) for
  `GetVerticalBlankStatus` to change, and the emulator's never does. A
  60 Hz clock let it go on.
- **`_hread`** on a file in one of the emulator's drives, which only
  `_lread` serves so far. Without it, flight stops loading its pictures.
- **White surfaces through Direct3D**, with the game's texture detail at
  its highest, a new pilot's setting. Phase 6 found the cause
  ([UNCONFIRMED.md](UNCONFIRMED.md#settled)).

**What the trial didn't show**, and the phases have to:

- **Sound:** its calls succeed; nobody has heard it.
- **Flying by joystick**, which the readme says the game needs. It was
  only shown a pad at rest.
- **A mission's end**, its debriefing, going on to the next, and loading
  a pilot.
- **CD 2:** the change of CD, and battles 1 to 7.
- **Multiplayer:** the program asks for `IDirectPlay4` and
  `IDirectPlayLobby3`, which weren't there to be had.
- **Force feedback** through DirectInput, and 3D sound.

## Phases

1. **Skeleton, detection and import** (done): the engine from the
   template, the release recognised, the two CDs told apart, *Import
   Game...* from the CDs or their images, and *Discs Needed*
   ([README.md](README.md#using-it)). An install made from the two images
   is recognised, and every file the game has in the retail one is the
   same.
2. **The emulator's gaps** (done): the calls above, the vertical blank and
   `_hread`, each with a unit test. A `host` command in `reluva-tool`
   repeats the trial from the repository's code alone
   ([systems/hosting.md](systems/hosting.md)). Jedi Knight's and the other
   hosted games' game-files tests are still to be run with these changes.
3. **The first playable game** (built; to be played by a person): Reluva's window, sound, keyboard and
   mouse; a joystick from the player's controller, or from the mouse or
   keys for a player with none; the save folder; each CD put in the
   drive as the game asks for it. Software drawing, as the game's
   default is.
   *Done when* a person has flown the prologue, heard it, saved, quit
   and gone on into battle 1 from CD 2.
4. **Files and the data viewer** (done): text and lists, pictures and fonts,
   models, missions, sounds and music, movies; each with its page in
   `formats/` and read on every retail file. It needs nothing from
   phase 3, so the two can go side by side.
   *Done when* the game-files test reads every file of every kind.
5. **The launcher's checklist** (done, but for what
   [TESTING.md](TESTING.md#the-launchers-checklist) leaves to a person)
   ([docs/launcher-integration.md](../../../../launcher-integration.md#checklist)):
   metadata, icon, controls, saves, options, documents, pause, files
   verified; and the game-files test's runs of the program.
   *Done when* each item is done or explained.
6. **Direct3D and enhanced graphics** (built; to be seen on a real
   graphics card): the white surfaces first, then the 3D on the graphics
   card, larger and smoothed, then widescreen. The frame rate stays the
   game's ([systems/hosting.md](systems/hosting.md#its-frame-rate)).
   *Done when* hardware drawing matches software's at 640 by 480, and
   each option has been flown.
7. **Multiplayer and force feedback** (done; to be tried between two
   machines, and with a real controller): DirectPlay 4 and its lobby on
   the emulator's DirectPlay, over TCP/IP between copies of Reluva
   ([systems/multiplayer.md](systems/multiplayer.md)); the game's forces
   given to the controller ([systems/controls.md](systems/controls.md#its-forces)).
   *Done when* two copies have flown a skirmish together to its end.
8. **A full playthrough** (next, and ready for) by a person, the prologue
   to battle 7, against the original or a recording of it:
   [how it's done](TESTING.md#a-playthrough-by-hand). Scripts have flown
   the start of every mission, and gone through the campaign with the
   missions changed to be won at once; and the start of missions 0 to 9
   was compared with [a recording](TESTING.md#against-a-recording).
   *Done when* what differs is fixed or on
   [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md).

The largest risks are the campaign's length, which no automated test
covers, and frame rates above the game's own, which may change how it
plays. The earlier games (X-Wing, TIE Fighter, X-Wing vs. TIE Fighter)
would each get a plan of their own; how much they share with this one
hasn't been looked at.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Way B, hosting `XWINGALLIANCE.EXE`; readers and a viewer beside it | The trial flew a mission with a handful of small additions to shared code, where A's cost is the whole engine ([The gate](#the-gate)) |
| December 2026 | Engine id `xwing`, game id `xwa`, the layout for a family of games | The studio's earlier X-Wing games are the natural next ones; moving to that layout later means moving every page |
| December 2026 | The frame rate stays the game's own, 31 a second at most | Its step of 32 ms is meant, and nothing here can show that turning, the computer pilots and hits stay the same at a shorter one ([systems/hosting.md](systems/hosting.md#its-frame-rate)) |
| December 2026 | Published write-ups of the formats are used for facts only, each checked on the game's files | Allowed by CONTRIBUTING.md, and done so for Jedi Knight |
| December 2026 | Decompilations of the game, and the code of mods that patch its program, aren't read, for facts or code | It's a function-for-function account of the program; reading it would make copying hard to rule out. The same choice as Jedi Knight's |
| December 2026 | Only version 1.0 is supported at first | It's the only one seen. Hosting reaches into the program at fixed addresses, so another version is work of its own |
| December 2026 | An import holds both CDs' speech and movies, under the CDs' own paths | The game reads them from the CDs, and a player then has no CD to change |
