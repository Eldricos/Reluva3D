# Need for Speed III: Hot Pursuit

Game id `nfs3`, on the [Need for Speed engine](../../README.md); its own
code is in `src/engines/nfs/nfs3/`, and what it shares with the engine's
other games in `src/engines/nfs/` (the game's own executable run in the
x86 emulator in `host/`).

## Releases

| Release | Recognised by | State |
|---|---|---|
| US "Need for Speed III Classics" CD (English, Windows), and an install from it; `nfs3.exe` file version `27, 2.0` | `nfs3.exe` and the first track's `tr00.frd` (`detectionTable`, `src/engines/nfs/games.cpp`) | Plays: the retail game hosted, from the menus to every race type, single player and network; every file read by the viewers |
| Other releases (the 1998 retail, other languages, patched) | `nfs3.exe` and `tr00.frd` present (`fallbackTable`): "unknown release" | Not checked |

Detection signatures (MD5 of the first 5000 bytes, size):

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `nfs3.exe` | `5cbf7d80f6b993926f7b41a0aa3ffc99` | 1589248 |
| `GameData/Tracks/trk000/tr00.frd` | `42ac1185877f2c7fbaa0de8c7b0d6351` | 1422739 |
| `FeData/text/text.eng` | `9295f24e9ca2d3b193fc39ec2429d7cd` | 35402 |
| CD `gamedata/audio/pc/alpirock.mus` | `612967aa448ea3538b53e63e2061b3dc` | 14376248 |

## Where it stands

- **The data viewer** (`reluva-viewer`): the folders found, every track
  and car in 3D, the pictures, strings, fonts, sounds, music and movies.
- **The game itself:** the retail `nfs3.exe` runs in the x86 emulator, on
  the Play page: its menus, movies, every race type, network play over
  TCP, IPX, serial and modem links, force feedback and game controllers.
  It draws through Reluva's own THRASH renderer (on the GPU, or natively
  in software), or its own Voodoo renderers on the Glide stand-in.
- **Mod profiles** (Reluva's own,
  [content system](../../../../common/content-system.md), P5.4 and
  P5.5): with a
  profile selected in the launcher's Mods window, its mods' folders are
  read over the install as if their files were the game's, in the
  profile's order, through every Windows function the game reaches files
  with ([files.md](systems/files.md)). The CD is never changed by them,
  and a mod's DLLs are never run. Each profile keeps its own saves and
  records; its settings start as the game's. What the game deletes or
  moves is gone from that profile alone; the install and the mods keep
  their files. A file several mods have can be taken from the one the
  player picks, or from the install (P6.1); *Start in Safe Mode* plays
  the game without the profile, and is offered after a start with it
  crashed or failed (P6.2). A mod can change files inside a `.viv`
  archive (a car's `car.viv`) with a folder named as the archive
  holding them: the game reads the archive rebuilt with them, kept in
  the profile's folder (P6.6). A mod's patch to the program
  (`nfs3.exe.rpatch`) is applied in memory once the player has agreed
  to it at the start (P6.7); the program file is never changed. A
  mod's Lua script (`reluva.mod.lua`) runs at the start at the level
  the player allows, its files or its files and settings, within the
  engine's limits; what it writes sits just above its mod (P6.8). In
  network play, copies of Reluva compare what they play beside the
  game's own messages, and tell the player of one with other files, or
  cut it off with *Network Play: Only Players with the Same Files*
  (P7.2b, [net.md](systems/net.md)). A changed install can be taken as
  a mod, the release's own files told by the CD's list (P7.2b).
- Plans, phases and decisions: [PLAN.md](PLAN.md).

## Using it

Need for Speed III is found from its install folder or a copy of its CD. It reads
the music and movies from the CD's files: in the install if they were copied there,
in a copy of the CD beside the install (a folder with `nfs3.exe` and
`GameData/Audio/pc`), or wherever `cdpath=` in the game's section of `reluva.ini`
says. The game won't start without its CD, so Add Game won't take an install
whose CD's files aren't found: *Discs Needed* offers to import it with them.
*Import Game...* copies the install and the CD (but for its setup)
into one folder, or the CD alone; not the install alone. *Manual and Documents* offers its `readme.txt`, and, in an import, the CD's `Patch/README.txt`. It starts straight into the game: the retail `nfs3.exe` in the x86
interpreter. The keyboard and mouse go to the game, **Esc** included; **Ctrl+F5**
goes back to the launcher. If the game can't start, or stops, the launcher says why.
The data viewer is `reluva-viewer` (`reluva-viewer <its name in the launcher>`, or
`reluva-viewer <the install>`): **Tab** switches between what it found (the folders, tracks
and cars), the game itself (the **Play** page, started when first shown), the
tracks and cars in 3D, textures, strings, fonts, sounds, music and movies; **Esc**
leaves it, but for the Play page's (Ctrl+F5 there). It writes its saves and
settings, tournaments and knockouts to Reluva's save folder for the game, never
to the install; it loads them from its own menus. It plays its
own movies (Esc skips the intro), and races run at about real time. With a GPU
the game is drawn with it, at twice its 640x480 unless `renderscale=` (1 to 4) in
the game's section of `reluva.ini` says otherwise. Its textures are filtered, as
the game's renderers ask for; `texturefilter=point` point-samples them instead. The game is told it has a Voodoo 2 and draws as for one (with fog);
`renderer=direct3d` tells it it has its Direct3D renderer instead, and it draws its
Direct3D look (no fog, flatter clouds, filtered textures), and `renderer=glide` runs
its own Voodoo 2 renderer on Reluva's Glide stand-in (or, with the Classic CD's
Voodoo3 patch applied, by *Apply Patch...* or *Add Voodoo3 Patch...* in an import, the
patch's renderer on a Voodoo3). A game controller connected when the game starts is offered to it as a
joystick (a racing wheel as a wheel), and the game's own Controllers screen binds it
(`joystick=off` leaves it out). Player 2's controller, set in Game Settings, is
offered as a second joystick, which the game gives player 2 in split screen; Game
Controls' *Bindings For* Player 2 sets what it does. **Pause/Break** pauses the game
(with *Manual Pause* on), and so does leaving the window, but not in a race over a
modem, a serial link or the network. The window holds the mouse while the game is shown,
the game drawing its own pointer. The black lines the game leaves between a movie's
are filled in (`movielines=keep` keeps them). Exit Game goes back to the launcher. The game's force feedback goes to a wheel's motor or a
pad's rumble (`forcefeedback=off` leaves it out); `wheelpedals=2,3` names a wheel's
accelerator and brake axes if they aren't found.

The window title can show the version, `27, 2.0`: the file version in
`nfs3.exe`'s version resource. Verify Game Files checks the release's files and
the install's `.viv` archives; in an import, or the CD, it reads every music file
and movie too. The cars and tracks once offered as downloads for the game aren't
offered as an expansion: they were single cars and tracks, not a release Reluva
can recognise, and *Add Expansion...* says a car's folder isn't one it knows. The
game reads every car folder in `GameData/CarModel` itself
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md), Added cars), so a car comes
in as a mod: *Add Mod Package* takes a car's .zip, or EA's own installer of a
downloaded car ([ea-car-installer.md](../../../../common/ea-car-installer.md)),
and asks for the car's folder's name. A fan's car (KITT) and EA's Ferrari 456M
GT were read by the game that way under a profile
([T65](../../../../common/translation.md#t65-a-real-mod-2027-01-01)).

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

Its network play (Connect Players,
Network (TCP)) uses the machine's network, other players joining on TCP port 1030
(`network=off` leaves it out); Network (IPX) works on the local network too, and
`broadcast=<host>` (addresses or host names, by commas) sends its searches to
machines outside it, such as over a VPN.
`serial=listen:2300` on one machine and `serial=host:2300` on the other make
Serial a link between them, and `modem=listen:2400` / `modem=host:2400` do the
same for Modem (Answer and Dial). `positionalupdates=on` has network races use the
game's positional updates, meant for slow links and the internet (each copy runs its
own car and places the others from their reports); every player needs it alike, and
the game then leaves Hot Pursuit out of the race types.

The game's Dolby Surround sound mode
encodes sounds behind into the stereo; `surround=prologic` decodes it with a model
of a Pro Logic decoder, written from the public description, and plays it on a 4.0
or 5.1 device when the default one has that many channels (stereo, unchanged,
otherwise). `surround=passive` uses the passive matrix alone, and
`surround=headphones` folds the decoded channels back to stereo. Without the
setting the sound plays as mixed.

The 3D pages
need a GPU with Vulkan (Linux, Windows) or Metal (macOS). On tracks, **PageUp/PageDown**
pick one, **W/A/S/D** move, the arrows or a drag look, **Space/C** go up and down,
**Shift** goes faster, **N/B** jump to the next or previous piece of road, **1/2/3** pick
the road's detail, **H** cycles day, night, weather and night with weather, **G** shows
the walls the game keeps cars within, **X** steps through the texture sets (the two
16-bit ones, then their 8-bit versions), and **T/V/L/O/F/Y/M** turn textures, vertex
lighting, lane markings, objects, back faces, fog, and the lights and placed sounds off
and on. The sky has its clouds, sun or moon, fog and lightning; the lights glow and the
placed sounds play as the camera nears them. On cars,
**Left/Right** pick one, drag or **W/A/S/D** turn it, the wheel zooms, **L** changes the
detail, **T** the skin, **C** back faces and **Space** spins it. For textures, **Up/Down** pick a file
(**PageUp/PageDown** by 10), **Left/Right** a picture in it (**Home/End** the first and
last), **B** changes the background and **A** turns alpha off and on. For strings,
**Left/Right** pick a language, **Up/Down**, **PageUp/PageDown** and **Home/End** scroll,
and **F** switches between the game's font and Reluva's. For fonts, **Left/Right** pick
one and **+/-** change the size. For sounds, **PageUp/PageDown** pick a bank, **Up/Down**
a sound in it (played as it's picked; **P** turns that off), **Space** plays it and **S**
stops it; sounds with a loop (engines) loop until stopped, and **Left/Right** move the
pitch a semitone. For music, **Up/Down** pick a stream and **Space** plays it from its
start section (a race's intro), each section leading straight into the next as its map
says for the intensity, which
**Left/Right** change; **N** moves on at once and **L** switches between the map and the
linear order. For movies, **Up/Down** pick one, **Space** pauses, **Left/Right** jump 5
seconds and **PageUp/PageDown** step a frame.

The settings with a few choices (`renderer`, `texturefilter`,
`surround`, `joystick`, `forcefeedback`, `network`, `movielines`) are in
the launcher, under **Settings...** for all Need for Speed games and with
the game; `renderscale` and `positionalupdates`, which NFS II SE has no
use for, with the game alone; the ones
naming something of the machine's (`cdpath`, `serial`, `modem`,
`wheelpedals`, `glidedll`, `glideboard`) go in the game's section of
`reluva.ini`. The master volume is the launcher's, as every engine's.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [formats/](formats/) | The game's own files, a page each: [fce.md](formats/fce.md), [frd.md](formats/frd.md), [col.md](formats/col.md), [hrz.md](formats/hrz.md), [tracks.md](formats/tracks.md), [mad.md](formats/mad.md), [3ddata.md](formats/3ddata.md); those it shares with NFS II SE are the engine's ([../../formats/](../../formats/)): [viv.md](../../formats/viv.md), [refpack.md](../../formats/refpack.md), [fsh.md](../../formats/fsh.md), [text.md](../../formats/text.md), [ffn.md](../../formats/ffn.md), [bnk.md](../../formats/bnk.md), [mus.md](../../formats/mus.md) |
| [systems/](systems/) | How the game behaves, a page per part: [threads.md](systems/threads.md) (threads and the timer), [physics.md](systems/physics.md) (car handling), [net.md](systems/net.md) (network play), [thrash.md](systems/thrash.md) (the renderer interface), [files.md](systems/files.md) (every way the game names a file) |
| [research/](research/README.md) | Working notes |
| [PLAN.md](PLAN.md) | The plan, its phases (with the hosted game's progress in detail) and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

Shared code it uses: the x86 emulator ([docs/common/x86/](../../../../common/x86/README.md)),
with its host threads and drives, and the Glide stand-in
([docs/common/graphics/glide.md](../../../../common/graphics/glide.md)).

## Terms

- **THRASH:** the game's renderer interface, 34 functions every renderer
  DLL exports ([systems/thrash.md](systems/thrash.md)).
- **iSND:** the game's sound interface, `eacsnd.dll` over DirectSound.
- **Hosted:** the retail `nfs3.exe` run in Reluva's x86 emulator, with
  stand-ins for Windows, DirectX, THRASH and iSND ([PLAN.md](PLAN.md)).
- **Virtual road:** the track's road as a line of points with their
  lanes and walls, in the `.col` files ([formats/col.md](formats/col.md)).
- **Pathfinder map:** a `.map` choosing the next music section as the race
  goes ([mus.md](../../formats/mus.md)).
