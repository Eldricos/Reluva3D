# The first survey

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From an install of the English (US) 1.0 release and an image of its CD,
December 2026. "Trial" is the run in the emulator
([PLAN.md](../PLAN.md#the-gate)).

## The CD

- One track, MODE2/2352, volume `SFTR_CD1`, dated 2002-01-13. Reluva's CD
  image reader takes this kind of sector.
- InstallShield 6: `data1.hdr`, version `0x0100600c`, 3,662 files. It reads
  with the layout [installshield.md](../../../common/installshield.md) gives
  for version 7. Its MD5s match the installed files compared (the engine's
  DLLs, the packfiles, Bink, Miles).
- `/GAMEDATA/GAME/EUROPA.EXE` is outside the cabinet, the same as the
  installed one.

## The programs

- `Europa.exe` was linked 2002-01-10, by Visual C++ 6. The DLLs all want
  address `0x10000000`. They export by full C++ names: LECGame 5,156,
  LECMissionMgr 2,475, Europa.exe itself 2,266.
- Its window title has "Star Wars Jedi Starfighter (Ver:" in it.
- `LECDirect3D.dll` uses Direct3D 8, `LECDXInput.dll` DirectInput 8,
  `LECMiles.dll` the Miles Sound System. `LECOpenGL.dll` is a second
  renderer, `LECNullRend.dll` one that draws nothing.
- LECMiles, LECDXInput and LECOpenGL are imported by nothing: they are
  loaded by the names in the registry.
- The menus are a Flash 5 film (`sfui_pc.swf`, 82 frames), played by a
  Macromedia player for games built into the program.
- In the trial the menus made and deleted one pixel shader each frame, with about
  2,400 draws in it. Flight's calls weren't listed.
- A mutex, `LucasArtsStarfighterPC`, keeps a second copy from starting.

## The registry

Under `HKLM\SOFTWARE\LucasArts Entertainment Company LLC\Star Wars
Starfighter\1.0`, from the installer's script. The trial ran with these:

| Key | What it says |
|---|---|
| (root) | `GameDir`, `ClassLibs`, `Packages` (the language's `.pak` and `resource.pak`), `GameArc` |
| `Renderers` | Which to use, `direct3d`; under each, its DLL and class ids, size, colour depth, windowed or not |
| `Sound`, `Streaming`, `Music`, `Video`, `UI` | A DLL or none, and a class id; where the streams are; the menu's film |
| `InputDevices` | LECDXInput's class ids, one set each for Windows 9x and NT 5; the keys, as DirectInput's codes; mouse sensitivity |
| `Resources` | The cache's size, 8 MB |

The renderer's key sizes the display: `DefaultWidth` 1024 and `DefaultHeight` 768
drew the menus and the mission at that size, and the title before them at
640 by 480. A size the emulator doesn't list stops the game with a message.

## Saves

`Save Games\default\SFSave1` to `SFSave8` in the game's folder, 4,102 bytes
once made, 4 while empty, with a `_BU` copy of the one saved to. Beside
them the game writes `icon.sys` and `icon.icon`, as on a console's memory
card. A save has the player's settings in it by name (`musicvolume`,
`joyflipyaxis`, `levelofdifficulty`).

## What's in `resource.pak`

| Kind | Count | What it is |
|---|---|---|
| `.tga` | 1,344 | Pictures |
| `.pmdl` | 921 | Models ([pak.md](../formats/pak.md)) |
| `.con` | 352 | Scripts, in a text command language |
| `.wav` | 200 | Effects |
| `.flt` | 158 | Flight models, text; one can extend another |
| `.ai` | 83 | Computer pilots, text |
| `.page` | 81 | The instruments' and screens' layout, text |
| `.catalog` | 75 | Sounds and speech by id, comma-separated |
| `.wrl` | 56 | Missions, text: a scene, then each object, its class and place |
| `.scene` | 37 | Places |
| `.font` | 36 | Fonts |

- The start is `AutoExec.con`, which calls the others.
- The campaign, by its scripts' names: r01, r03, r10, r17, r19, r23, v04,
  v06, v13, n07, n08, n09, n12, n21. Bonus missions are b30 and up.
- Scripts and pages for multiplayer, demos and tests are there too.

## Streams

- Music: WAV, 22,050 Hz, stereo, 16 bits. Cut scenes: WAV, mono.
- Dialogue: 3,471 MP3s. A missing one is replaced by `DEFAULT.MP3` (trial).
- Movies: 19 Bink files, 640 by 448 at 30 frames a second in those opened.
