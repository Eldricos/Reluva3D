# Streets of SimCity: plan

## Goal

The English retail release played from its own files, as the original
plays: its menus, the garage and car lot, the five careers, races and
missions in every city on the CD and in cities imported from SimCity
2000, the radio, saving, both its renderers (software and 3dfx), and
network play between copies of Reluva.

### What the files are

- **One program,** `Streets.exe`: 32-bit, built with Microsoft Visual
  C++, the same file on the CD (`exe\`) and in the install. It keeps
  the names of 237 classes (`CSparkalApp`, `CStreetsCamera`,
  `CAIDriver`, `GameModePlayData`...).
- **What it calls:** KERNEL32, USER32, GDI32, WINMM (joystick, `mmio`,
  timers), ADVAPI32 (the registry), VERSION, comdlg32, MSACM32,
  `smackw32.DLL` (Smacker movies), `glide2x.dll` (3dfx, 36 of Glide 2's
  calls), OPENGL32 and GLU32 (32 of OpenGL 1.1's calls, three of
  `wgl`'s and `gluOrtho2D`), DDRAW (`DirectDrawCreate`), DSOUND, DPLAYX and WSOCK32.
- **The CD** holds most of the game's data as loose files:
  `Cities\*.sc2` (SimCity 2000 cities), `GEO\SIM3D1.MAX` to
  `SIM3D3.MAX` (the 3D models), `BMP\` (the dashboard, the steering
  wheel), `SMK\` (Smacker movies), `SOUND\` (effects, engines, the radio
  stations and their commercials), `FONTS\` (bitmap fonts, `.DEF` with
  `.BMP`), `Games\` (cars, skins, careers), `scenarios\`, `Weapons\`
  and `HELP\STREETS.HLP`. Beside the game it has SCURK
  (`WINSCURK.EXE`, `TILES.DB`), the course editor (`RaceEdit.exe`),
  DirectX 5, and other programs the game doesn't need.
- **The install** holds the programs, the cities, the scenarios, the
  engine sounds and the weapons; the rest is read from the CD.

### Approach

`Streets.exe` is to be run in the x86 interpreter, as LEGO Island,
Jedi Knight and Need for Speed are, its data read by Reluva's own
readers for the data viewer and the tests. Most of what it calls is
stood in for already:

| It calls | In Reluva |
|---|---|
| Windows: files, registry, threads, timers, joystick | `src/emulation/x86/win32.cpp` and the files beside it |
| DirectDraw, 640x480 in 256 colours | `src/emulation/x86/directx/ddraw.cpp` |
| DirectSound | `src/emulation/x86/directx/dsound.cpp` |
| DirectPlay | `src/emulation/x86/dplay.cpp` |
| Glide 2 | `src/emulation/x86/glide/glide2_x86.cpp` |
| Smacker | the game's own `SMACKW32.DLL`, run as `sith` runs Jedi Knight's |
| WinSock | `src/engines/nfs/host/winsock.cpp`, to be moved to shared code if the game needs it |
| OpenGL 1.1 and GLU | `src/emulation/x86/opengl/opengl_x86.cpp`, over `src/graphics/opengl/` |

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, laid out for a family of
   games, these pages, the plan.
2. **Detection and import** (done): `kVariants` for the English 1.0
   release, by `Streets.exe` and `geo/SIM3D1.MAX`; *Import Game...*
   from the CD, or the CD and an install, into one folder
   ([systems/game-files.md](systems/game-files.md)). Which file the
   game looks for on the CD is left for when it runs.
3. **Readers and the data viewer** (done), a format page each: the
   `.sc2` cities (done: [formats/sc2.md](formats/sc2.md), read on every
   city on the CD and drawn by the viewer); the `.MAX` models (done:
   [formats/max.md](formats/max.md), every model of the three files
   read and drawn); the bitmaps and textures (done:
   [formats/textures.md](formats/textures.md), the models drawn with
   them); the bitmap fonts (done: [formats/fonts.md](formats/fonts.md),
   all eight read and set in the viewer); `TILES.DB`, SCURK's tiles
   (done: [formats/tiles.md](formats/tiles.md), all 1,500 read and
   drawn in WinSCURK's palette); the scenarios and cars in
   `scenarios\` and `Games\`, chunked binary files, not text (started:
   [formats/miff.md](formats/miff.md), all 51 read, their checkpoints and
   events' texts; much of what their numbers mean still to find); the
   `.DAP` and `.DAW` files (done: [formats/menu-files.md](formats/menu-files.md),
   the CD menus' bitmaps and WAVs under other names, not the game's
   and not imported, so nothing to read); and the viewer's pages for
   them.
4. **A hosted spike** (done): `Streets.exe` and `SMACKW32.DLL` run in
   the x86 interpreter, a `reluva-tool sparkal` command saying how far
   they get. The gate: the intro movie and the main menu at a usable
   speed, drawn by the game's software renderer. `reluva-tool sparkal
   host` runs them to the main menu, the movie at about 13 of its 15
   frames a second ([systems/hosting.md](systems/hosting.md)).
5. **Menus, sound and input** (done): the game on a thread of its own,
   its frames shown, the keyboard, mouse and joystick passed on, its
   sound and radio through DirectSound; the garage, the car lot, the
   careers and Player's Choice, which drives a city of SimCity 2000's,
   chosen in Reluva's own box for Windows' Open dialog
   ([systems/playing.md](systems/playing.md)). The radio needed nothing
   more: it plays a few seconds into a drive
   ([systems/radio.md](systems/radio.md)).
6. **Driving, in software** (done): a city driven, missions, the
   drivers the computer plays, saves and settings, at the speed the
   game was made for. Driving, the keys and views, targeting the other
   drivers, the settings panel, the settings kept, and a career saved
   at New Game and when an episode ends, and loaded, all work; the
   game keeps time by the clock, at 30 to 60 frames a second
   ([systems/driving.md](systems/driving.md)).
7. **3dfx** (done): the game's Glide 2 renderer through the shared
   stand-in, on a Voodoo Graphics board, chosen by the launcher's
   Renderer setting. A drive is drawn with Glide, its dashboard written
   through the pixel pipeline; Esc's panel and the menus in software,
   Glide's frames shown while its screen is open. In software, about 15
   frames a second ([systems/glide.md](systems/glide.md)). Its OpenGL
   renderer too, after the plan's phases: chosen by the same setting,
   run with the program's own `-o2` on a clean-room OpenGL 1.1 stand-in,
   about 13 frames a second ([systems/opengl.md](systems/opengl.md)).
8. **Network play** (done): DirectPlay 2 between copies of Reluva,
   through the shared stand-in. A game hosted in a city and joined, the
   city found by the joiner or downloaded from the host, and both
   driving in it, on one machine; the game's network thread given turns
   as Windows gives a starved thread
   ([systems/network.md](systems/network.md)).
9. **A full playthrough** (done), by the checklist in
   [TESTING.md](TESTING.md#a-playthrough-by-hand), and a game-files
   test of eleven steps (twelve, with `opengl`). Closing the window lets the game ask whether
   to quit, and text past ASCII is drawn as Windows-1252. Compared
   against recordings of the original, a career played on Windows:
   the screens and drives alike, day and night by the clock as in the
   original, and the rear-view mirror on at a drive's start as on
   Windows. No episode
   was finished by scripted input
   ([TESTING.md](TESTING.md#last-checked)).

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-15 | The engine is `sparkal`, for a family of games, with Streets of SimCity as `streets` | The readme says its 3D engine came from SimCopter's, and the program keeps SimCopter's class names, so SimCopter can follow on the same engine. "Sparkal" is the engine's own name in those classes. A `streets` engine for one game was the other choice |
| 2026-12-15 | The game's own program run in the x86 interpreter, not its logic rewritten | Almost everything it calls is stood in for already, so it can run long before a rewrite could; what's worth rewriting can be chosen once it runs |
| 2026-12-15 | The software renderer first, then Glide 2; OpenGL left for now | The two are what players saw, and the program chooses Glide when it finds a 3dfx card. What the game draws with OpenGL isn't known yet, and Reluva has no stand-in for it |
| 2026-12-16 | What the program asks of Windows goes in the shared emulator; only what no other program would ask (`acmMetrics`, no 3dfx board) in the engine's host | Temporary files, `.INI` files, `mmio`, `DrawTextA`, file versions and the rest are Windows' own, which the next game will want too; the version stand-in NFS had moved there with them |
| 2026-12-16 | Windows' Open and Save dialogs answered by the host: the emulator lists what the dialog would, the engine shows its own box for it | The game's file dialog is Windows' own, which isn't in the emulator; the list and the answer are Windows' behaviour, for any program, and how to show it is the engine's |
| 2026-12-16 | The engine's box for a file dialog in the green of the game's menus, over its frame, rather than Windows' grey | The game shows Windows' dialog over its fullscreen menus; one in the game's colours fits there better than a copy of Windows' |
| 2026-12-16 | The careers' folder made in the save folder by the engine as the game starts, not by the import | The installer makes `games\careers\` empty and the game writes a career there at New Game; an import holds files, not empty folders, and making the folder at the start also mends games imported before |
| 2026-12-16 | The 3dfx renderer on a Voodoo Graphics board, chosen in the launcher, the software renderer the default | The Voodoo Graphics was the 3dfx card of 1997, which the game was made for; Glide in software draws a drive at about 15 frames a second where the game's own renderer draws 30 to 60 |
| 2026-12-16 | Glide's frames shown while its screen is open, DirectDraw's otherwise | So the Voodoo Graphics did, its output passed through from the Windows card's while Glide's screen was closed; the game keeps presenting DirectDraw's frames, black, during a drive |
| 2026-12-17 | The OpenGL renderer on a stand-in of Reluva's own, written from the OpenGL 1.1 specification, offered as a third Renderer choice | The program imports it and runs it with `-o2`; a clean-room context keeps to what may be used, and serves any later program's OpenGL 1.1 too. In software, as the game's Glide frames are here |
| 2026-12-17 | The game's OpenGL frames drawn as the specification takes its calls: no fog, the text on black, the map screen without its map | Each follows from what the game asks of OpenGL; drawing them as its Glide frames are would be guessing at what a driver did. The Glide renderer is there for the game as it was meant to look |
| 2026-12-16 | On an 8-bit screen in DirectDraw's fullscreen, a window's GDI drawing lands on the primary surface, in the palette last realized | So it is on the hardware: the game draws its television with DirectDraw and the movie into it with Smacker and GDI, and shows its movies' colours only by realizing GDI palettes |
| 2026-12-16 | DirectPlay 2's two functions (`DirectPlayEnumerate`, `DirectPlayCreate`) and WSOCK32's byte order in the shared emulator; the game's own socket driver left out | They're DirectPlay's and Winsock's, for any program; the game plays over DirectPlay, and its socket driver isn't reached from its menus' TCP/IP |
| 2026-12-16 | A thread kept from running gets a turn after a time the engine sets, in the shared scheduler, off unless set | Windows does this for every program, but only Streets is known to need it, and other games' runs were checked with priority alone; 20 ms for Streets, a guess, since how often Windows 95 did it isn't published |
| 2026-12-16 | DirectPlay's messages up to 65,000 bytes, about one UDP datagram, rather than 1,300 | Streets sends a city's file in pieces of up to 4.5 KB, and drops a player whose `Send` fails; IP breaks a large datagram up on the way |
| 2026-12-16 | The game-files test's hosted steps keep each file opened once, in the order first opened, up to a file named | The game opens some files at every frame, so how many times depends on the machine's speed; which files and in which order, up to a point every run reaches, doesn't |
| 2026-12-16 | Closing the window closes the game's, and the game asks whether to quit; Reluva's own question only with a file dialog open, or a second close within 10 seconds | So it is on Windows, and the game's Yes saves its settings; Reluva's question, asked first, left the game's unanswered and the settings unsaved |
| 2026-12-17 | The rear-view mirror's field set by the host once the drive's view is made, rather than the emulator's heap filled with bytes not zero | The mirror on is what Windows gives, but from memory its heap happened to leave; filling the heap with anything but zeros wouldn't give Windows' bytes and could change what else the program does with memory it never set. Setting the one field, once, in a view of this release's class, gives what the player saw |
| 2026-12-17 | The game-files test's drives run with the clock near noon (`TZ`) | The game draws by night from 18 to 6 by the local clock and opens other files for it, so a record made by day failed at night; noon is where the recordings of the original were too |
| 2026-12-17 | F1's help shown in Reluva's help viewer over the game, the game's thread waiting in `WinHelpA` until it's closed | Windows' viewer was a program of its own beside the game; in full screen it took the player to the desktop, out of the game, so the game wasn't played meanwhile. Waiting, as for the file dialog, keeps a drive from going on unseen behind the help. The viewer is the one Yahtzee's and Midtown Madness 2's help use, so it looks the same in each game |
| 2026-12-17 | `WinHelpA` passes what's asked to the host in the shared emulator (`Win32Process::help`), rather than in the engine's host | What a program asks of Windows' help is any program's; how to show it is the engine's, as with file dialogs |
| 2026-12-17 | GDI's text in TrueType faces in the shared emulator, turned on by the engine (`Win32Process::trueTypeText`); other engines keep the built-in font | Sizing and drawing TrueType text is Windows' for any program, but other games' game-files checks were made against the built-in font (Lego Island's frames' checksums, Yahtzee's numbers read off its scorecards), so each engine turns it on once checked against its game |
| 2026-12-17 | Arial from this computer, or Liberation Sans, which has its widths; nothing of Arial's in Reluva | Arial is Windows', not the game's, and can't be shipped; Liberation Sans is free and made to Arial's widths, so the text breaks and fits as on Windows |
| 2026-12-17 | A face Windows wouldn't have mapped to Arial; a font with no face to the built-in font | Windows' font mapper chose by rules not published; Arial is the recordings' face for the game's two fonts named by stray bytes. With no face, Windows gave a raster font, which the built-in font stands in for |
| 2026-12-17 | For a font with no VDMX table, the cell measured from its glyphs as hinted in black and white | VDMX records what Windows measures of a font's hinted glyphs; measured so, Hatten.ttf gives its own VDMX's figures, and Liberation Sans the sizes the recordings show Arial at, where its Windows metrics scaled give an em a pixel larger |
| 2026-12-17 | The game's pointer given to the window as the system's (`System::setMouseCursor`), not drawn into its frames | So it moves as this computer's pointer does, at its rate, as Windows' did over the game's screen, and the frames stay the game's own. Over Reluva's file box and help, which stand for Windows' own dialogs, this computer's pointer |
| 2026-12-18 | Glide's pixels drawn on the GPU by default, on the processor where there's none or with `glide=software`, as NFS's are | The board drew them, not the program; on the processor the game waits on each frame. The GPU backend is the shared stand-in's, checked against the processor's frame by frame (`-glidegpucompare`), so the setting changes only where they're drawn |
