# Battleship: Surface Thunder: plan

## Goal

The English retail release (1.0, August 2000) played from its own files,
as the original plays: the intro, the menus and options, Classic
Battleship against the computer and over the network, and Arcade
Battleship's officers and missions, with the CD's music and movies.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, these pages, the plan.
2. **Detection and import** (done): `kVariants` for the 1.0 release,
   keyed on `Battleship2.exe` and `Data.mgf`, a fallback for other
   releases by their files' names, and *Import Game...* from the CD or an
   install into one folder, with the CD's `RESOURCE` archives beside the
   game, so it runs with no CD ([systems/game-files.md](systems/game-files.md)).
   The shared cabinet reader learnt InstallShield 5's layout for it
   ([installshield.md](../../common/installshield.md#version-5)).
3. **Readers and the data viewer** (done): the `MGFs` archives
   every data file is kept in and `reluva-tool` commands to list and
   take them apart ([formats/mgf.md](formats/mgf.md)); readers and
   pages for the pictures and their compression
   ([formats/mgp.md](formats/mgp.md)), the sprites
   ([formats/mgs.md](formats/mgs.md)), the fonts
   ([formats/mgfont.md](formats/mgfont.md)), the text
   ([formats/mgtext.md](formats/mgtext.md)), the sounds and music
   ([formats/mgsnd.md](formats/mgsnd.md)), the 3D models
   ([formats/npf.md](formats/npf.md)), the maps and their ground
   ([formats/gmb.md](formats/gmb.md), [formats/geo.md](formats/geo.md)),
   and the scripts ([formats/gle.md](formats/gle.md),
   [formats/slg.md](formats/slg.md)); and a data viewer with pages for
   those and for the movies and the files kept as text. The game-files
   test's `readers` step reads every such file. Two kinds the program
   seems never to read: the `.mgTile` terrain files, which aren't
   decoded ([formats/mgtile.md](formats/mgtile.md)), and the `.m2d`
   files, which are, small swatches of terrain colours
   ([formats/mgp.md](formats/mgp.md#the-m2d-files)). The hosted game
   reads its own files, so these are for checking and modding, not for
   running it.
4. **A hosted spike** (the gate passed, December 2026): `Battleship2.exe`
   and the game's own `binkw32.dll` run in the x86 interpreter, in the
   game's own software render mode, which needs DirectDraw but not
   Direct3D. The gate: the intro and the main menu, drawn and answering
   the mouse, at the game's own speed. Both are, and the program goes on
   to Classic Battleship's board, about 30 frames a second throughout,
   once DirectSound's position notifications were stood in for
   ([systems/running.md](systems/running.md)). The engine plays it in
   Reluva's window, with its sound and input.
5. **Classic Battleship** (played through, December 2026): setup,
   placing the ships, firing, the computer's turns, games won and lost,
   Hotseat, the results and the pause menu, once the mouse's buttons
   came through DirectInput. 1.0
   has no saving in Classic, whatever `classic.kef` says
   ([systems/running.md](systems/running.md#how-far-it-gets)); a game
   won against the computer and one in Hotseat are steps of the
   game-files test ([TESTING.md](TESTING.md#the-game-files-test)).
6. **DirectX 6's Direct3D** (shared code; done, December 2026):
   `IDirect3D3`, `IDirect3DDevice3`, `IDirect3DViewport3`,
   `IDirect3DMaterial3`, `IDirect3DVertexBuffer` and `IDirect3DTexture2`,
   written from Microsoft's DirectX 6 documentation, on the Direct3D 7
   device Reluva has ([directx.md](../../common/x86/directx.md)); and
   DirectDraw's surfaces on the program's memory, which its textures
   need. The game picks Direct3D, its default, and plays in it: a
   game against the computer played to its end
   ([systems/running.md](systems/running.md#how-far-it-gets)).
7. **Arcade Battleship** (its twenty missions played through, December
   2026): officers, mission select, the missions, the music, the
   keyboard and gamepad controls. Done: a new officer
   made and saved, mission select, and the first mission started in
   Direct3D 6 with its music, the ship sailed by the keys and by a
   gamepad, through DirectInput's joysticks
   ([directx.md](../../common/x86/directx.md)); the first mission
   played to its end, its results, the officer's file saved, and on
   into the second; the second, "All Ahead Full", played to its end
   with all its rafts; the third, "Splashdown", its three zeppelins
   downed with the air rockets; the fourth, "Be Mine", its destroyer
   and radar station destroyed; the fifth, "No Time to Spare", out
   through its exit in time; the sixth, "Dive, Dive, Dive", its oil
   rig torpedoed from a chain of submarines; the seventh, "Flying Buzz
   Saw", its gate towers destroyed and
   three carriers sunk; the eighth, "Guns-a-Blazing", its gates opened
   in turn and the shipyard by its exit sunk; the ninth, "Smokescreen",
   its chain of eight gates and the enemy base; the tenth, "Periscope
   Up", its four oil rigs torpedoed from a chain of submarines; the
   eleventh, "Big Rescue", 89 of its 96 life rafts rescued; the
   twelfth, "Nature Call", its nine dolphins let out and led to port;
   the thirteenth, "Mother Goose", 31 life rafts delivered at three
   ports; the fourteenth, "Full of Hot Air", its four power generators
   and its giant zeppelin; the fifteenth, "Nowhere to Run", its six
   transports; the sixteenth, "Hide and Seek", its cloaking base; the
   seventeenth, "Blackout", its six radar stations; the eighteenth,
   "Playing with Fire", its prison; the nineteenth, "Bombs Away", its
   gate tower and rocket; the twentieth and last, "THE MOTHER LODE",
   its eleven docks, five gate towers and, through five teleporters,
   its last two docks, two shipyards and sub pen.
   The ten maps past the twentieth are designers' tests that no mission
   order reaches, and a hidden double-click on mission select opens all
   twenty ([systems/running.md](systems/running.md#missions-past-the-twentieth)).
8. **Network play**: Classic over TCP/IP, its lobby and chat, through
   the DirectPlay stand-in ([dplay.md](../../common/x86/dplay.md))
   (done, December 2026). Two copies host and join, start a game and
   play it to a win, and chat, in the run command and in the launcher
   ([systems/running.md](systems/running.md#network-play)).
9. **The game-files test** and a playthrough checklist in
   [TESTING.md](TESTING.md) (started, December 2026): the release, the
   archives, the menus in both renderers, a game won against the
   computer, one in Hotseat, and Arcade's twenty missions to their
   ends, each run repeating to the frame; and a network game won
   between two copies, its outcome repeating.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for this one game, `surfacethunder` | Meyer/Glass's engine isn't known to have run another game; if one is found, the engine moves to the family layout ([DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)). `battleship` is avoided: Hasbro's 1996 *Battleship* is a different game |
| December 2026 | Run the game's own code in the x86 interpreter, with Windows and DirectX stood in for, as LEGO Island and NFS III are; a gate after the spike (phase 4) | `Battleship2.exe` is one small program (456 KB of code, a static C runtime, no MFC or other middleware but Bink) whose real-time 3D arcade mode, physics and compiled AI scripts would take years to rewrite from our own reverse engineering; hosting it plays as the original by construction. Most of what it calls is stood in for already |
| December 2026 | The spike runs the game's own software renderer first | It needs only DirectDraw 4, which Reluva has; DirectX 6's Direct3D, which it hasn't, can come once the rest runs |
| December 2026 | The CD's DirectX redistributable, `AUTOLOAD.EXE`, `EREG.EXE` and the setup program aren't run | Reluva stands in for DirectX itself, and imports the game's files without running setup |
| December 2026 | Direct3D 6 as Direct3D 5 is: the Direct3D 7 device under its interface, with only the methods that differ its own | Its methods are Direct3D 7's but for a few (Direct3D 5's descriptions, viewports and light states, textures by `IDirect3DTexture2`, the vertex buffer's indexed draw), so it draws as the other versions do and gains what they gain |
