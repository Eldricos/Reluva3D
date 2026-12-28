# Need for Speed II SE

Game id `nfs2se`, on the [Need for Speed engine](../../README.md); its own
code is in `src/engines/nfs/nfs2se/`, and what it shares with NFS III in
`src/engines/nfs/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| US CD (English and Spanish set-up, Windows), and an install from it; both executables built 23 September 1997 | `nfs2sen.exe` and the cars' data, `GameData/Sim/CarData/cardata.viv` (`detectionTable`, `src/engines/nfs/games.cpp`), the same in the install and on the CD | Plays: both programs hosted, every race type, single player and over a link |
| Other releases | `nfs2sen.exe` or `nfs2sea.exe`, with `cardata.viv` (`fallbackTable`): "unknown release" | Not checked |

Detection signatures (MD5 of the first 5000 bytes, size):

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `nfs2sen.exe` | `0b44f8449fa8889ecd5c4d17b90a3a40` | 900096 |
| `GameData/Sim/CarData/cardata.viv` | `f7cf339beaa69552581e6e1a91a82ab0` | 242816 |

The install leaves the tracks on the CD, so they can't tell it apart;
the cars' data is in both. The CD's 3dfx program, `NFS2SEA.EXE`, is in
[research/first-survey.md](research/first-survey.md).

## Where it stands

- **Recognised** in its install and on its CD, and its CD's files found
  for an install.
- **Plays** (Phases 1-8 of [PLAN.md](PLAN.md) done): the retail
  `nfs2sen.exe`, the software program, runs in the x86 emulator as NFS
  III's does: its movies, its front end with the keys and mouse, and
  races, about 39 frames a second on the machine measured
  ([systems/host.md](systems/host.md)). With
  `renderer=glide` the 3dfx program (`nfs2sea.exe`, the install's or
  the CD's) plays instead, on Reluva's Glide stand-in as a Voodoo
  Graphics. Two players race over the network (IPX), a serial link or a
  modem, as in NFS III ([systems/network.md](systems/network.md)).
  Without either program the game shows what was found of it
  (its folders, programs, music, movies, tracks and car models:
  `src/engines/nfs/nfs2se/status_page.cpp`).
- **Its files that NFS III's formats cover all read**: every archive,
  picture bank (311 on the CD), text table, font, sound bank, music
  stream and map, and the compressed `.qda` data, with NFS II SE's
  differences ([../../formats/](../../formats/)); and its own tracks,
  `.col` files, skies, lights, car models and movies
  ([formats/](formats/)).
- **The data viewer** has, beside the Status and Play pages, every track and car
  model in 3D (the Tracks and Cars pages: the tracks with the 3dfx
  program's sky, fog, shades, painted lines and placed sounds, the cars
  in any of their paints, both with their animated pictures), its pictures (the pause
  screens in the race's palette, as the software game draws them),
  strings, fonts, sounds, music, and movies with their sound. Its retail files were surveyed in
  [research/first-survey.md](research/first-survey.md).
- **Mods** play through a mod profile as NFS III's do, their files
  over the install and the CD's, the 3dfx program on the CD patched as
  the install's, its own files told from a mod's in a captured install
  ([content system, P7.3](../../../../common/content-system.md)); held
  to the content system's obligations with the real game
  ([TESTING.md](TESTING.md)).
- **Partial** in the launcher (`compatibility`): no playthrough by hand
  in Reluva is recorded, only the runs on the host and the checks in
  [TESTING.md](TESTING.md#last-checked).
- Plans, phases and decisions: [PLAN.md](PLAN.md).

## Using it

Add the install in the launcher (*Add Game...*), with a copy of its CD's
files: the game reads its tracks, music and movies from the CD. The copy
is found:

- where `cdpath=<folder>` in the game's section of `reluva.ini` says
  (relative to the install, or absolute);
- in the install itself, when the CD's files were copied into it, or
  the game was added from the CD;
- in a folder beside the install with the CD's `NFS2SEN.EXE` and its
  music (`GameData/Audio/pc`).

*Import Game...* copies both into one folder: the install, then the CD
(*Add CD or Installed Game...*) but for its setup. The CD alone can be
imported too, as it plays alone; the install alone can't.

An install whose CD's copy isn't found isn't added: *Discs Needed* says
why and offers *Add Disc...*, which imports it with the CD (Developer
Mode adds it as it is). Started without it, the game says where to put
it. The keys and mouse go to the
game, Esc included; Ctrl+F5 goes back to the launcher. A wheel's force
feedback plays once the wheel is the game's controller: in *options*,
*controls*, *setup*, re-map steering and the pedals by moving them. The game's
*Renderer* setting picks its program: *Voodoo on Glide*
(`renderer=glide` in `reluva.ini`) its 3dfx one, drawn on the GPU (or in
software with `glide=software`), the others its software one. Of the engine's other settings, *Textures*
is the data viewer's alone, as both programs draw their own; *Dolby
Surround*, *Game Controller*, *Force Feedback* and *Network Play* are
the game's too; *Movies' Black Lines* fills a picture only where every
other line is black, which isn't recorded of this game's movies. Pausing (Pause, and on losing
focus) needs *Network Play* off: with it on, Reluva never stops the
game, which a copy linked to it would be left waiting on. `reluva-viewer
<its name in the launcher>` shows its files.

### Keys, saves and split screen

*Game Controls* lists the game's ten keys (*Keyboard*: steer left and
right, accelerate, brake, handbrake, shift up and down, camera view,
look behind, horn), the game's defaults theirs. A key set there is sent
to the game as the key its own *setup* has for that control, read from
the `config.dat` it saved; one changed in the game's menu counts once
the game has been left, as it saves its controls only then
([systems/host.md](systems/host.md#controls-and-what-it-saves)).
One bound to a mouse button or a controller's input presses the game's
key while it's held, as NFS III's do. Reluva doesn't change the game's own keys, so its controls are
*Limited*.

The game saves tournaments and replays in its own *options*,
*load/save* menu, into Reluva's save folder; *Continue Game* isn't
offered, as Reluva can't start the game in one. *Manual and Documents*
has the install's readme (the manual's addendum, and the CD's too) and
licence.

The game has split screen too, two players at one machine, whose keys
are other ones (its `2PLAYER.TXT`: player one round the arrows and
Home, Insert, Delete and End, player two on E, S, D, F and the keys
round them). It hasn't been tried in Reluva. The launcher's keys are the
one player's, and would be sent as those in split screen as well, where
some are player two's; and its controller is player one's alone. So
Reluva counts one local player, and split screen is best left to the
game's own keys.

### H-pattern shifters and clutch

Reluva's controller profile can expose an H-pattern shifter to the hosted game
as DirectInput buttons 1–9 (reverse, then forward gears 1–8), with button 12
representing the clutch threshold. Neutral releases the gear buttons. Buttons
10 and 11 and the directional hat remain available for other assignments.
Connect and configure the controller before starting the hosted executable;
the guest discovers its joystick at startup. If the controller was not offered
then, restart the Play page after connecting it.

These are virtual button assignments, not direct writes to the game's
transmission. The game's own controls must support and bind the relevant gear
actions. The shared host interface provides the buttons, but direct gear and
clutch binding support in the retail executables has not been verified.
Use the standard/sequential controller configuration if the guest offers only
shift-up and shift-down actions. The clutch-required option gates the virtual
gear selection in Reluva; it does not add a native clutch simulation to the
guest. The hosted joystick is player one only.

### Network play

Two players race each other (*game setup*, *game type*) over:

- **a serial link:** `serial=listen:2300` in one copy's section of
  `reluva.ini` and `serial=<host>:2300` in the other's (an address or a
  host name) make the link one TCP connection, across the internet as
  well, the listening machine's port reachable (forwarded by its
  router);
- **a modem:** the same with `modem=`, the listening copy answering and
  the other dialling any number;
- **a network (IPX):** on the local network as it is. `broadcast=<host>`
  (addresses or host names, by commas) sends the game's searches there
  instead, for a machine outside it; the game addresses its packets by
  each machine's own address, so across the internet the two need to
  share a network, a VPN, rather than a router between them.

Each player gives a name of their own (two alike, connecting at the
same moment, give up:
[systems/network.md](systems/network.md#who-hosts-a-link)).
`network=off` leaves the network out. Play between two
machines hasn't been tried yet.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [formats/](formats/) | The game's own files: [trk.md](formats/trk.md) (tracks), [col.md](formats/col.md) (textures, objects, the virtual road), [hrz.md](formats/hrz.md) (skies and lights), [can.md](formats/can.md) (animation scripts), [geo.md](formats/geo.md) (car models), [dct.md](formats/dct.md) (movies) |
| [systems/](systems/) | How the game behaves, a page per part: [host.md](systems/host.md) (the program on Reluva's host: start-up, pictures, keys, time), [network.md](systems/network.md) (network play) |
| [research/](research/README.md) | Working notes: the first survey of the retail files and executables, the hosted program's first runs, network play, and the road driver |
| [PLAN.md](PLAN.md) | The plan, its phases and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

The formats it shares with NFS III are the engine's
([../../formats/](../../formats/)): archives, pictures, text, fonts,
sound banks and music.

## Terms

- **SE:** Special Edition, the 1997 re-release of Need for Speed II with
  3dfx support, a bonus track and more cars.
- **nfs2sen, nfs2sea:** the game's two executables: software rendering,
  and 3dfx (Glide 2) rendering.
