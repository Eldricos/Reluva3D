# Star Trek: Legacy: the program

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, from the code of `Legacy.exe` and `NetworkManager.dll` 1.0:
headers, tables, resources, RTTI, strings, and a linear disassembly of each
whole `.text`. A second reader, written apart, derived the load-bearing facts
again. Nothing was run for the first look. The probes since ran the program in
Reluva's x86 interpreter ([running.md](../systems/running.md)); what they saw
is added here as "seen in the interpreter", and what they measured replaces
the counts of [What the x86 emulator covers](#what-the-x86-emulator-covers).

## Files and build

| File | Bytes | SHA-256 | What |
|---|---|---|---|
| `Legacy.exe` | 3,592,192 | f3186747d1cf5fb4cbdaed917cb92fd06e8eb23c52146c39f03d81afa659c128 | The game, linked 2006-11-30 23:28:43 UTC |
| `NetworkManager.dll` | 335,872 | eee4b2eac4729d48dbff11876d817e4c5852e564a5c5c5d51d5ba01ac967fb70 | Mad Doc's network layer, linked 21:03:20 the same day |

Beside them, stock by their version resources: `binkw32.dll` (Bink 1.8k),
`d3dx9_27.dll` (9.08.299.0000), `msvcp71.dll`, `msvcr71.dll`, `xinput9_1_0.dll`
*(confirmed)*. Every release's hashes: [disc-and-install.md](disc-and-install.md#releases).

- **`Legacy.exe`**: i386, relocations stripped, not large-address-aware,
  linker 7.10, base 0x400000, SizeOfImage 0x441000, GUI. Entry 0x67e6e2 is the
  stock `WinMainCRTStartup`, calling `WinMain` 0x467890 at 0x67e862. /GS and
  SafeSEH; no TLS, exports, debug directory or overlay. `.text` 0x401000
  (0x2a85fa bytes, entropy 6.53), `.rdata` 0x6aa000, `.data` 0x72e000 (0x1086a8
  bytes, 0x35000 in the file, the rest zeros), `.rsrc` 0x837000 *(confirmed)*.
- **`NetworkManager.dll`**: linker 7.10, base 0x10000000 with relocations,
  entry 0x1003f6c8, 210 exports, `.text` 0x402a1 bytes *(confirmed)*.
- **Visual C++ .NET 2003 (13.10.3077)** by the Rich header: 845 C++ and 49 C
  objects of build 3077, 6 of 4035; `NetworkManager.dll` 11 C++ and 71 C (the
  GameSpy SDK's). Names from public Rich-header tables *(inferred)*.
- **Not packed or protected**: four standard sections, normal entropy, the
  entry at the plain runtime stub, no SecuROM, SafeDisc, StarForce or TAGES.
- **The version resource is never bumped**: FileVersion "1.0", fixed
  43.0.0.0, in 1.0, 1.1 and 1.2, whose programs are both 3,584,000 bytes;
  releases are told by hash. `NetworkManager.dll` has none.
- 76 dialogs: a built-in map editor, a 3D card check, assert boxes, an
  Armada warning *(seen, not traced)*.
- **Lineage**: Armada II's code, reworked (its welcome text 0x6de5ac, map
  filter 0x6e3d14, `Armada_Camera`, WON login names, the `Storm3D_SW` magic,
  [gamespy.cfg](#gamespycfg)'s Activision hosts), shared with the Xbox 360
  version (`XboxAchievements.cpp` 0x6b8139, a byte-swapped `dbx.pak`
  0x6e9b6c); 250 source paths under one Perforce tree *(seen, not traced)*.

## Imports and libraries

`Legacy.exe`: 504 functions from 18 DLLs *(confirmed)*.

| DLL | Functions | For |
|---|---|---|
| KERNEL32, USER32, GDI32 | 56, 89, 25 | Files, threads, `LoadLibraryA` and `W`; windows, dialogs, a keyboard hook, `SetSystemCursor` |
| ADVAPI32, SHELL32, ole32, comdlg32 | 5, 4, 1, 3 | Registry; `ShellExecuteA`/`ExA`, `ExtractIconW`, `SHGetFolderPathA`; `CoCreateGuid`; the editor's file boxes |
| WINMM, DINPUT8, DSOUND | 9, 1, 1 | `mmio` only; `DirectInput8Create`; ordinal 1, `DirectSoundCreate` |
| binkw32, d3dx9_27 | 10, 23 | Bink; `D3DXCreateEffect`, 2D, cube and volume textures, 7 matrix helpers and `D3DXVec3Project` ([running.md](../systems/running.md#d3dx9s-23), each with where it's called) |
| WS2_32, NetworkManager | 5, 20 | The machine's own address; [Networking](#networking) |
| MSVCP71, MSVCR71 | 130, 120 | Strings, streams, locales; the C runtime, x87 helpers, `_putenv` |
| COMCTL32, imagehlp | 1, 1 | Ordinal 17, `InitCommonControls`; `UnDecorateSymbolName` |

- **Two names are left over**: `AVIFIL32.dll` and `IMM32.dll` are among the
  import names (0x729db8) but no import descriptor is theirs, so the program
  imports from 18 DLLs and doesn't use Video for Windows *(confirmed)*; left
  by the linker *(inferred)*.
- **Direct3D 9 is loaded, not imported**: 0x66c250 loads the system folder's
  `d3d9.dll` and gets `Direct3DCreate9` (kept at 0x831270) and seven
  `D3DPERF_` functions, as DXUT does *(inferred)*.
- **What it reads of the card's caps** *(from the code)*: DXUT's
  enumeration takes each device type's caps (`GetDeviceCaps` at
  0x66d5f5) and hands them to the program's acceptance callback (called
  at 0x66d1ec; its reads not traced); `CreateDevice` (0x659596) is
  followed by the device's caps, kept at 0x659624. The program's own
  code then reads only `Caps2`'s `D3DCAPS2_DYNAMICTEXTURES` (0x45b60c to
  0x45b65b: the movie texture dynamic in the default pool, or managed),
  and `RasterCaps`' `D3DPRASTERCAPS_ANISOTROPY`, `MaxSimultaneousTextures`
  (capped at 5) and `MaxAnisotropy`, set as each such sampler's
  `D3DSAMP_MAXANISOTROPY` (0x566097 to 0x5660c4). It holds no shader
  version numbers: an effect's techniques are kept or dropped by
  `ValidateTechnique` (0x568b9d). Run on Reluva's recording device, it
  asks `CreateDevice` for the hardware device with flags 0x46 (hardware
  vertex processing, multithreaded, FPU preserved) *(confirmed)*.
- **XInput is never used**: no import, no "xinput" in ASCII or UTF-16 in the
  program, `NetworkManager.dll`, D3DX or Bink *(confirmed)*; pads come through
  DirectInput 8.
- `NetworkManager.dll`: 167 from 7 DLLs: KERNEL32 18, ADVAPI32 5, ole32 3,
  MSVCR71 72, MSVCP71 40, WINMM 1, WS2_32 28 *(confirmed)*.

| Linked in | Evidence | Confidence |
|---|---|---|
| DXUT | UTF-16 `Direct3DWindowClass` 0x6ed69c; its errors 0x6ecd80..0x6ed140, flags 0x6ed514..0x6ed664 | seen, not traced |
| zlib 1.2.1, minizip 1.01 | Strings 0x6f37f8, 0x6f4e30, 0x6f0c48, 0x6f2ca0; inflate about 0x67a970, reached from `LFileSystem::LoadFile` 0x650900 | from the code |
| An Ogg Vorbis decoder, unnamed | `OggS` 0x6f59f8 used at 0x680ac7, `vorbis` 0x6ec19c at 0x63ff1a | seen, not traced |
| Mad Doc's library, `lib\` | 35 source paths: `parser` (`LHandParser*`) 10, `core` (`LAllocator`, `Log`) 9, `dstruct` (`LConfig`) 4, `filesys` (`LFileSystem`) 4, `input` 3, `database` (`LDatabase`) 2, `LDb`, `System`, `profile`; "EE2 Unhandled Exception" (0x6edf74) ties it to Empire Earth II | seen, not traced |

No Lua or other script language, Havok, Granny, Miles, FMOD, expat, TinyXML,
libpng or STLport, by their strings; the XML reader is `LXMLDocument`.

## Start-up and settings

1. The runtime sets 53-bit x87 precision (0x67eb80).
2. `WinMain` 0x467890 allows one copy: `FindWindowA` for `LegacySplash`
   (0x4678ee) and "Star Trek: Legacy" (0x467903); one found is restored and
   the program ends. Else the splash (0x467790), 300 ms, the check again.
3. Six subsystems; `config.cfg` (0x4679c0), then `myconfig.cfg` (0x4679cb),
   by `LConfig` 0x660c10 ([data-files.md](data-files.md)).
4. `db.pak` (0x62d540): written anew, with `dbx.pak`, when
   `g_bGeneratePackFile` (0x7d26b8, 0) is set, else loaded (0x62dd40).
5. `SHGetFolderPathA(CSIDL_PERSONAL)` (0x4679ea) and `STLSave` (0x467a2d):
   `My Documents\STLSave` *(inferred)*. Then `log.cfg` (0x467ab8).

- **`Program_win32.cpp`**'s 0x479610 (order not traced): the registry, the
  command line, and `_putenv` (0x479764) adding `<cwd>\AI` and
  `<cwd>\Missions` after the old `PATH` (0x6b5c14), so rules DLLs find
  script DLLs *(inferred)*.
- **Registry**: 0x478a40 reads `ProductLanguage` from HKLM
  `Software\Bethesda Softworks\Legacy\Settings`, default "en", by
  `RegCreateKeyExA`, so the key is made if missing: en 1, ja 2, de 3, fr 4,
  es 5, it 6, else 0, case ignored (0x478aaf..0x478b95). The installer writes
  `EN`. No install path, serial or CD key is read.
- **No disc check**: 0x61efe0 (from 0x47711f) marks a byte per CD-ROM drive
  at 0x7cf6e8; its only references are those writes (0x61f019, 0x61f039):
  Armada II's check, left *(inferred)*. No `GetVolumeInformation`,
  `DeviceIoControl`, CD audio or disc prompt in any of the game's binaries.
- **Seen in the interpreter**, on Reluva's runtimes and on the game's own
  `msvcr71.dll` and `msvcp71.dll`, which open the same files in the same
  order ([running.md](../systems/running.md#loading-and-starting-the-program)):
  before `config.cfg` it reads `DbHdrs\DbSoundDefs.h`, `DbMusicDefs.h` and
  `DbSoundGroupDefs.h`; then `db.pak`, the three string tables, `RTS_CFG.h`,
  `ART_CFG.h`, `ADLOG_CFG.h`, `game_cfg.h` and `input.map`. It looks, by
  `_access` in the current folder, for files named
  `unsupportedextension_mapedit`, `unsupportedextension_voicechat` and
  `hardcore` (0x6b5330, 0x6b5310, 0x6b5304), whose use isn't traced; for
  `Legacy.map` beside itself, `shell.set` in `STLSave` and `user.map`;
  and, in 1.1 and 1.2, for `dev_input.map`, which no release installs.
  `config.cfg` is opened from the current folder; `myconfig.cfg`, absent,
  isn't opened. `ProductLanguage` is read eight times (0x623ab8, 0x623ad2).
- **Command line**: `_stricmp` by a chain 0x622370..0x622bd0, names at
  0x6e8be0..0x6e8d08; each one's effect is read from its name *(guessed)*.

| Kind | Switches |
|---|---|
| Network play | `netshell`, `gid`, `spass`, `pass`, `join`, `create`, `connect`, `host`, `synchost` |
| Display | `bpp`, `resolution`/`res`, `multimon`/`multi`, `fullscreen`/`full`, `window`/`win`, `wire`, `nodeepspace` |
| Game | `allowai`, `noai`, `noMusic`, `nods`, `nointro`, `settingsFile`, `gamebalance` |
| Tools | `edit` (the map editor), `shelltest`, `loadsavetext`, `loadsavetest`, `resave`, `audioasserts` |
| DXUT's | `adapter`, `windowed`, `forceref`, `width`, `height`, `constantframetime`, `quitafterframe` and more *(seen, not traced)* |

## Files and folders

- **A flat namespace** ([data-files.md](data-files.md#itemcache)). 0x628a90
  fills ItemCache's list (0x7d1128): first the 20 folders of the table at
  0x751a48 (`.`, `addon`, 11 under `odf\`, `misc`, `sol`, `animations`,
  `sounds\effects`, `sounds\music`, `objectives`, `timelines`); then the table
  from 0x751a20 under `sounds\voiceover\` (`voiceover_de` for German):
  `cineractive`, `ingame`, `captains` and seven below it. That loop runs to the
  first null (0x628c29) and none parts the tables, so the 20 are added under
  `sounds\voiceover\` too, where none is. Files open by bare name (0x650d70).
- 27 of the 30 exist (not `addon`, `timelines`, `voiceover\ingame`), with
  9,690 files; one bare name is in two, `psbeamsparks.odf` (`odf\explosions`,
  `odf\other`) *(confirmed)*. Which wins is to test. Nothing installed is in
  a zip; `zips\` (0x761898) has no reference found.
- Seen in the interpreter: the table's folders are searched from 0x6289f2,
  and the 20 again under `sounds\voiceover\`, as the code reads. Before that,
  0x66ab50 lists the whole folder and every folder under it, `DirectX\`
  included, opening none of their files.

## Arithmetic and random numbers

- **x87 only**: 65,312 x87 instructions (`fsin` 57, `fcos` 32, `fsqrt` 357).
  Four SSE or MMX decodes (0x54f944, 0x5d2798, 0x630f99, 0x66bb8a) are data
  read as code *(inferred)*; no `cpuid`. Whether the Direct3D 9 device keeps
  the precision (`D3DCREATE_FPU_PRESERVE`; else 24 bits) isn't known yet.
- Numbers in text are read under the "English" locale (0x62be70).
- **The sync generator** (`Utilities\SRandom.cpp`), an object with its state
  at +4. Draw (0x62eaf0, n): 0 when n is 0, the state unchanged; else
  `state = (state * 2273 + 31) mod 2^32 mod 429397397` (0x8e1, 0x1f,
  0x19981595), returning `state mod n`; with the flag at +9, each draw is
  logged with a running count (0x6e9fcc). Seed (0x62ebb0, seed, flag): the
  state is the seed, or 1 for 0; +0 the seed's signed remainder by 256; +8
  and +9 the flag.
- Wrappers draw 100,001 (r), by x87: 0x62ebf0 (r - 50,000) x 0.00002;
  0x62ec20 (s) r x s x 0.00001; 0x62ec50 a unit vector, z by the first, x and
  y by `fcos` and `fsin` of r x 2pi x 0.00001 times sqrt(1 - z^2).
- **218 call sites**: 60 calls and a jump to the draw from outside the
  wrappers, 39 to 0x62ebf0, 97 and a jump to 0x62ec20, 20 to 0x62ec50
  *(confirmed)*; seeded from 4; `rand` and `srand` apart, 4 and 2 times.

## Lockstep, replays and threads

- Strings and classes: "Executing Network Round %d" (0x6dc444),
  `SyncManager`, a CRC per node, `SYNC_LOG_` files, `SYNC_FIXED_GAMECYCLE`;
  `NetOrder` and 20 orders (`Move`, `FireWeapon`, four `DirectEntity` ones
  carrying positions...); `RoundStore`, `VoteStore`, `DataStore<RoundBuffer>`;
  `TransportLocal`, `TransportNetwork` (`GameSpy`, `Internet`, `Lan`) *(seen,
  not traced)*.
- 0x5c15b0 sums `db.pak`, the ODFs and more for the check between players
  *(seen, not traced)*; the key `stl_crc` likely carries it *(guessed)*.
- Replays: `Action`, `ActionGameCycle`, `ActionRound`, `ActionTime` and more
  (in `Replay`), `SaveDetailsReplay` *(seen, not traced)*.
- `CreateThread` at five places (0x45b9d1, 0x4cc9a2, 0x60e384, 0x61ece5,
  0x63d4f5): Bink, input, the campaign list, the `AsynchScheduler`, streamed
  sound, by their source files *(seen, not traced)*.

The rest of this section was read in the linear disassembly for phase 3, to
say what a recording on the original can give
([to-record.md](to-record.md)); *(from the code)* unless marked.

### The sync log

- **The switch can't be turned off by setting it.** `cfg_sync_log`, an int at
  0x73621c, default 1, is registered at 0x69b170 (`Program.cpp`) and isn't in
  `config.cfg`. It is read once, by the `Program` object's static constructor
  (0x69b190 → 0x473580, read at 0x4735b2), into `Program`+0x22 (0x765d2e),
  before `config.cfg` and `myconfig.cfg` are read, so setting it there does
  nothing *(inferred)*. 1.2: 0x73421c, registered at 0x699530, read at
  0x473e52. The same constructor sets `Program`+0x20, +0x21 and +0x23 by
  whether `unsupportedextension_mapedit`, `unsupportedextension_voicechat`
  and `hardcore` exist in the current folder (`_access`, 0x47358c-0x4735cf);
  what they turn on isn't traced.
- **The command line.** The tokenizer (0x622bd0) takes words starting `/` or
  `-` as switches, compared with `_stricmp`. 0x622370 also matches 20 named
  flags (the table at 0x5aa140; the flags at [0x7cf7dc]+0xec+i):
  `SHOW_NET_STATS`, `VIRTUAL_MODEM`, `SYNC`, `SYNC_FIXED_GAMECYCLE`,
  `SYNC_AI`, `SYNC_CRAFT`, `SYNC_CRAFT_COLLISION`, `SYNC_WEAPON`,
  `SYNC_GAMEOBJECT`, `SYNC_MOTION`, `SYNC_FILE_30MB`, `SYNC_FILE_90MB`,
  `SYNC_LOG_TO_FILE` (0x6db4a4), and `SPARE_7` to `SPARE_1`. `-synchost`
  (0x6e8c20, at 0x622326) sets `SYNC`, `SYNC_GAMEOBJECT`, `SYNC_MOTION` and
  `SYNC_FILE_30MB`.
- **Game setup** (0x5ae200-0x5ae292) copies the flags, and turns `SYNC` on if
  the command line set it, if `Program`+0x22 is set (0x5ae221), which is the
  default, or if any of flags 3 to 12 is. `cfg_HARDCORE_SYNC` (int 0x7a3dfc,
  default 0, registered at 0x6a15d0) copies `SYNC` into flags 4 to 9
  (0x5ae266); the flags' getter is 0x5a9310.
- **What `SYNC` does: a ring in memory, kept in every game** *(inferred)*.
  `SyncManager`'s start (0x5baaf0) makes a ring of 0x8000 records of 0x8c
  bytes; `SYNC_FILE_30MB` makes it 0x3c000 records, `SYNC_FILE_90MB`
  0xb4000 (0x5babe2-0x5bac09). The categories' flags are cached from
  0x7a411d.
- **It is written only on an out-of-sync.** 0x5bb070 compares up to eight
  nodes' CRCs a round. The first time one differs ([0x7a4138]) it logs "CRC
  For node %d is %08x", then writes the ring to
  `Logs\SYNC_LOG_%d_%s_(%02d_%02d)_(%02d_%02d)%02d.txt` (0x5bac80, the
  format at 0x6dc784: a number, the Windows user name by `GetUserNameA`,
  month, day, hour, minute, second), its lines `[%8d::%8s::%4d]%s`
  (0x6dc770); writes `Logs\SYNC_DUMP_….txt` (0x473660, 0x6b538c), the sync
  generator's state and three objects' dumps; and shows
  `MULTIPLAYER_SYNC_ERROR`, "This network game is out of sync. You are
  advised to exit the game.", at most every 45 seconds (0xafc8 ms,
  0x5bb20b). So it takes a network game of two PCs, and an out-of-sync
  *(inferred)*: one PC can't run two copies (`FindWindowA` at 0x4678ee).
- **The folder.** The paths are relative to the current folder, normally the
  install *(inferred)*, which has no `Logs` *(confirmed)*. No `_mkdir` of
  `Logs` was found; those seen make `STLSave` (0x610557 and others) or are a
  helper's (0x651ffb). A file that can't be opened shows "Unable to open file
  %s", titled "OOS Log Output" in 1.0 (0x6b5350; at 0x47381d and 0x5baeca),
  untitled in 1.1 and 1.2.
- **`-SYNC_LOG_TO_FILE`** opens `logs\syncresults.txt` "wt" at the start
  (0x5bab6d-0x5bab80, the stream at 0x7a4114). The only other uses of the
  stream close it (0x5baf46-0x5baf65), so 1.0 leaves it empty, unless the
  stream is reached some other way.
- **`log.cfg`** (0x6b40b0, read after `STLSave` is made, at 0x467ab8) isn't
  shipped, and its syntax isn't traced; there are 78 log channels. A balance
  log goes to `.\Logs\Actual_Balance_%s_….txt` (0x6b425c), on a path not
  traced.

For checking a native engine against the hosted one, the ring is better read
from the hosted program's memory than from logs the retail build writes only
on an out-of-sync.

### Replays

- A saved file's type is at +4, compared in the save list (0x610031): `RPLY`
  is `game_type_replay` (0x6e7070), labelled "Replay of - "
  (`save_gamegame_type_replay`); `INST` (instant action), `MLTY`
  (multiplayer) and `NONE`; anything else is "No Known Description" or
  can't be loaded.
- `Input.map` 1.0:143 binds `chapter_save` to Ctrl+R, "mark replay recording
  chapter"; it shows `REPLAY_CHAPTER_CREATED`, "Replay Chapter Created."
  (0x6dbe70, at 0x5b2432, for nodes 0 to 7). The chapter marks are globals
  at 0x7a409c and 0x7a40b8.
- `GUI_MPS_REPLAY_ON` and `GUI_MPS_REPLAY_OFF` ("Replay", "No Replay") are
  only in `Dynamic_Localized_Strings_EN.xml`: no `ui/*.xml` and no string of
  `Legacy.exe` uses them *(confirmed, by searching)*. "Replay Mission" in
  `ui/AdmiralsLog.xml` plays a campaign mission again; it isn't a recording.
- So recorded replays have no way in from the interface *(inferred)*. How one
  is recorded and played isn't traced; Ctrl+R in a network game is the only
  lead.

### Screenshots

- 0x4d1b50 takes the first free `Snapshot%.3d.bmp` (0x6c3d44) in the current
  folder, saves it (0x562cd0) and says "Took screen shot %s" (0x6c3d30).
- Its key does nothing in this build: the handle at [0x790aa4] is bound to
  "INVALID" (0x6c4038) at 0x4d377a. `Input.map`'s `snapshot`, Alt+P (lines
  451-457, "Disabled in Code in Release mode"), does nothing.
- The save path (0x4dc320) calls it with "bmp" (0x6c5168), for each save's
  picture *(inferred)*.
- 0x548a70 is the UI modes' slot +0x174, dispatched for `UI_TAKE_SCREENSHOT`
  (registered at 0x69e680). `ui/controls.xml`:1946 binds it in PauseMode to
  `<APress>`, and `ControllerConfig.xml` maps A to a pad's button 1; so on a
  PC, pause and press a game pad's first button *(inferred)*.
- `toggleHideInterface`, Alt+A, is bound (0x6c4010 → [0x790b04]); it is
  `Input.map` 1.0:1293 (1.1 and 1.2: 464-469), and gives the effects' shots
  without the interface. Pause is the Pause key (1.0:1351; 1.1 and 1.2: 515)
  and shows a pop-up; `cheat_:Pause`, without one (1.0:1402-1407), is
  compiled out.

### Console, cheats and developer settings

- Four console commands are registered with 0x664780: `WriteMessage`
  (0x4d8c50), `ShowCircleGrid` (0x4dabc0), `FileSystemRescan` (0x652540) and
  `TranslateAddress` (0x66df70). No way to open a console was found.
- `cfg_cheats` (0x79b774, default 0, `GameHud.cpp`) gates keys of the HUD
  (0x53f545 and on). `Input.map`'s 25 `cheat_` bindings are "#defined out in
  release" ([data-files.md](data-files.md)).
- `cfg_FullSave` (0x7cf1e8, default 0, not in `config.cfg`) shows the
  SaveGame and FreeCam buttons ([missions.md](missions.md)). A free camera
  would make the effects' shots repeatable, but changes the original, so the
  list leaves it out.
- `config.cfg` has `cfg_DEBUG_TARGET = 1`, `cfg_NOINTRO = 0` and
  `g_checkingCRC = 0`.

### Files the program writes

- Saves, `*.sav` and `Autosave.sav` (0x6e6b6c), in `My Documents\STLSave`
  (0x4679ea, 0x467a2d).
- `Admiral.PRF` and `VOICE.PRF` are opened by bare name with MSVCP71's
  `ifstream` and `ofstream` (0x5a5e10, 0x5a5f9c, 0x5a5ec2), so in the current
  folder *(inferred)*.
- It also names `Settings.prf` (0x6e535c), `user.map` (0x6c2bb8),
  `myconfig.cfg` and `log.cfg`; and looks for `shell.set` in `STLSave`
  (seen in the interpreter).
- `Legacy.exe` 1.0 and 1.2 have no manifest (resource types 3, 5, 14, 16 and
  240; subsystem 4.0) *(confirmed)*, so on Windows Vista and later, under
  `Program Files`, what it writes beside itself goes to
  `%LOCALAPPDATA%\VirtualStore` *(inferred, by Windows' rule for programs
  without one)*.

## Classes and size

890 type names, 1,002 vtables with 21,424 slots *(confirmed)*; `Mad3D_*` 66,
`*Class` (an ODF type's run-time class) 107, shell screens 30. Telling:
`ScriptInterfaceImp` (0x6ab314, 420 slots), `EmptyMission`
([missions.md](missions.md)), `CaptureTheFlag`, `EnergyDistributionMode`,
`AIFleet`, `BeeColony`, `Mad3D_WEMesh`, `PatchUpdateLoop`, `MissionDialog`.

| Measure | Value | Confidence |
|---|---|---|
| `.text` | 2,786,810 bytes, 957,532 instructions | confirmed |
| Game and library code | 0x401000..0x681499, 2,622,617 bytes; then unwind code 98,567, static constructors 65,626 | from the code |
| Calls; functions | 50,143 direct calls to 8,721 places; about 13,650 functions | from the code; inferred |
| Settings registered | 484 variables (314 floats, 165 integers, 5 strings), 78 log channels, 38 chunk and glow settings; 214 more names (0x63bf40), 4 console commands ([data-files.md](data-files.md#configcfg)) | from the code |
| By source folder, link order | `Interface` 523,152, `Mad3D` 296,304, `Network` 184,160, `Utilities` 139,817, `Craft` 134,580, `Game Logic` 117,504, `Ordnance` 108,537, AI 185,381 | inferred |
| Third-party code | Perhaps 0.15 to 0.25 MB | guessed |
| `NetworkManager.dll` | `.text` 262,817 bytes, about 1,039 call targets, mostly the GameSpy SDK | from the code |

## Networking

- **`NetworkManager.dll`** is Mad Doc's `Network::Lobby`: abstract, 40 slots
  (0x1004236c), with `DirectPlay` (0x10042414) and `GameSpy` (0x100426c4)
  behind it *(confirmed)*. Its 210 exports: the three, nine events (chat,
  data, player, voice...), lists of games, players and rooms, voice settings,
  `Parameters` per back end. `Legacy.exe` imports 20 (`Lobby::Create`,
  `GetEvent`, `GameSpy::StartListingGames`...), the rest through the vtable.
- **GameSpy**, its C SDK linked in: presence (`gpcm.gamespy.com`,
  `gpsp.gamespy.com`), chat (`peerchat.gamespy.com`), reporting
  (`%s.master.gamespy.com` 0x10042c8c), server lists (`%s.ms%d.gamespy.com`),
  NAT negotiation, `%s.available.gamespy.com`, a version check
  (`motd.gamespy.com`) that runs `patch_%s.exe` by `_execv` *(seen, not
  traced)*, SOAP for ranked stats *(guessed)*. Reporting keys add 13:
  `stl_observers`, `stl_saved_game`, `stl_locked`, `stl_launched`, `stl_crc`,
  `stl_hostplayer`, `stl_voicehost`, `stl_era`, `stl_commandpoints`,
  `stl_fleetsize`, `stl_maxteams`, `stl_maxrespawns`, `stl_respawndelay`
  *(confirmed)*. The game name `stlegacy` is at `Legacy.exe` 0x6de23c; its
  secret key follows and isn't given here.
- **DirectPlay 8**: `CoCreateInstance` of `DirectPlay8Peer` at 0x10002724 and
  four more places, of DirectPlay Voice's client (0x10012c4b, 0x100138f7) and
  server (0x10012fb5); IDs as in the SDK's `dplay8.h` and `dvoice.h`
  (<https://goma.googlesource.com/wine/+/master/include/>) *(published)*.
  GameSpy finds games, DirectPlay 8 carries them *(inferred)*.
- GameSpy closed on 31 May 2014
  (<https://www.tomshardware.com/news/gamespy-software-pc-gaming-multiplayer-closing,26458.html>)
  *(published)*. Patch 1.2 replaces `NetworkManager.dll` (278,528 bytes)
  ([public-sources.md](public-sources.md#the-patches)).

### gamespy.cfg

852 bytes, 27 lines. 0x100102a0 opens it (0x10010314), or keeps the built-in
names (0x10010342), and reads the first four lines by `getline` into the SDK's
host names (0x1004d8a8, 0x10050d60 and on): master, gpcm, gpsp and peerchat,
by its comments. GameSpy's four again and four Activision hosts named for
Armada II follow, never read. Which pattern-built hosts change isn't traced.

### What Reluva has

| Piece | Where | For this game |
|---|---|---|
| Winsock 1.1 and 2.2 | [winsock.md](../../../common/x86/winsock.md) | All 33 functions by name; no engine uses it yet |
| DirectPlay 3 | [dplay.md](../../../common/x86/dplay.md) | Copies of Reluva over UDP; DirectPlay 8 is another interface, with no stand-in, nor Voice |
| Sockets, meeting server, port mapping | `src/common/net.h`, `src/common/meeting.h`, `src/common/portmap.h`, [meeting-server.md](../../../common/meeting-server.md) | Sessions by game id, introductions, relaying |

For [phase 10](../PLAN.md#phases), a stand-in for `NetworkManager.dll` itself
(20 functions and `Lobby`'s 40 slots, thiscall), or for DirectPlay 8 Peer under
the DLL as it is, its GameSpy side left to fail *(inferred)*.
Unsupported, to document and test: voice chat, GameSpy's lists, logins and
stats, the version check's patch, and play against the original.

## What the patches change

The programs of 1.1 and 1.2 *(from the code)*, compared with 1.0's by
functions matched between the builds: by hash with addresses masked, by
RTTI class and slot, by the strings each names, then by neighbours. The
splitter for this also counts functions reached only through pointers,
and the runtime's: 17,594 in 1.0, not the about 13,650 above. 17,568 of
them have a partner in 1.2. Counts are an upper
bound: a few may differ only in how the compiler scheduled them.

| | 1.0 to 1.1 | 1.1 to 1.2 | 1.0 to 1.2 |
|---|---|---|---|
| Functions changed, gone or new | 67 | 44 | 91 |
| Changed only in an assert's line number | 26 | 23 | 44 |

- **All three are one source tree**, built by the same compiler (the same
  Rich header), 1.2 from another folder. The 420 `ScriptInterfaceImp`
  slots and the 47 of the small classes the missions call are equal byte
  for byte (1.2's vtable 0x6a930c), and the version asked for is 84 in
  all three, so a mission sees a release only through the few changed
  functions it reaches *(inferred)*.
- **1.1** removes the WON log-in screens and the out-of-sync log dialog;
  changes the pad's buttons, the mouse, the cameras, the scroll and pitch
  keys and the energy and weapons panels; adds a `dev_input.map`; changes
  the sync log's writer and a check of `RTS_CFG.h` and `db.pak` in network
  games. It also changes the list damaged parts are hidden by (1.0
  0x5725a0, 1.2 0x572b90): the new one adds a part only if it is in the
  list already, so the list stays empty and damaged parts stay shown
  *(inferred)*, which modders describe as nacelles no longer breaking off
  in either patch
  ([UU's install notes](https://www.moddb.com/features/instructions-to-properly-install-the-ultimate-universe-v22-for-star-trek-legacy),
  as search results quote them) *(published)*.
- **1.2** changes the shadows (a new depth-stencil function), particles,
  the graphics settings, the movie and text widgets, the main loop's two
  steps, network monitoring and a repair flag.
- Every address moves between builds: an address in these notes is 1.0's
  unless a release is named.

## What the x86 emulator covers

For hosting it all ([way B](../PLAN.md#two-ways-to-play-it)): imports checked
by name against `src/emulation/x86/`, with [`provideXpCalls`](../../../common/x86/windows.md#windows-xps-calls-providexpcalls)'s
UTF-16 forms. A name there doesn't say it does what this game needs. The
probes measured it since, by loading (`reluva-tool media-needs -unbound`,
`reluva-tool stlegacy start -imports`): 220 imports unbound in 1.0, 195
different (MSVCP71 145, D3DX9 23, Bink 10, Windows and the C runtime 17);
219 and 194 in 1.1 and 1.2, which don't import `ShellExecuteA`
([running.md](../systems/running.md#what-the-program-calls)). With
Reluva's MSVCP71 those were 50 in 1.0 and 49 in 1.1 and 1.2; with the
Windows and C runtime calls stood in for too, 33 in each, D3DX9's and
Bink's; with those too, none. The table agrees, with these corrections.

| Need | Reluva has | Missing |
|---|---|---|
| Processor | Interpreter, cache, JIT; x87 in doubles, 24-bit precision followed; no SSE, none needed | |
| Loading | An EXE at 0x400000 without relocations; DLLs bound to those loaded first (scripts before rules, 0x410312, 0x41032f); seen loading, `NetworkManager.dll` at 0x10000000; in the mission probe, which loads no `Legacy.exe`, a rules DLL moved (to 0x420000 there), as its script holds 0x10000000 | `_putenv` doesn't reach `LoadLibraryA`; the host has no `PATH`, so the program sets it to `(null);C:\\AI;C:\\Missions;` (seen) |
| KERNEL32, WINMM, ADVAPI32, WS2_32; threads | All, the file and folder calls once drives are added (`addDrive`: `SetFileAttributesA`, `GetSystemDirectoryW`; the DLL's `GetTempPathA`, `GetDiskFreeSpaceExA`), a search listing the game's folder and the save folder's together; [host threads](../../../common/x86/windows.md#host-threads-usehostthreads), two of which the start makes (seen) | |
| USER32, GDI32 | All 89 and 25 (6 of GDI32's, `CreateBitmap` and `Polyline` among them, and `DrawTextExA`, `EnumFontsA` and `DPtoLP` only with `useEraGdi`); `SetSystemCursor` changes nothing on the host, and `GetIconInfo` fails, a cursor being only a number ([windows.md](../../../common/x86/windows.md#windows-xps-calls-providexpcalls)) | |
| SHELL32, ole32, COMCTL32, comdlg32, imagehlp | All: `SHGetFolderPathA` (with drives); `InitCommonControls` by name and ordinal 17 (`src/emulation/x86/win32_user.cpp`); `ShellExecuteA` and `ExA` run nothing; the file boxes are cancelled; `CoCreateGuid` from a fixed seed; `UnDecorateSymbolName` fails, as only the map file's names, which the release lacks, are given it (0x66e160) | |
| MSVCR71 | [All 120](../../../common/x86/windows.md#visual-c-nets-runtimes-msvcr70-and-msvcr71), `system` and the DLL's `_execv` running nothing | |
| MSVCP71 | [All 145](../../../common/x86/msvcp71.md), as Reluva's own DLL with the layouts measured from the game's code, on Reluva's MSVCR71; the start runs on it to the main menu | Nothing the program calls. The game's own `msvcp71.dll` needs 17 of MSVCR71's that Reluva's lacks, so Reluva's is loaded in its place |
| Direct3D 9, D3DX9 | [Direct3D 9](../../../common/x86/direct3d9.md) as a recording device, drawing nothing; [D3DX9](../../../common/x86/d3dx9.md)'s 23, textures on that device and effects read from their text, not compiled; the start makes its device, 146 textures and 36 effects, and presents frames (seen) | Drawing: shader models 1 to 3 and the effects written as Reluva's shaders (phase 7); the game's `d3dx9_27.dll`, if it ran, has 31 of its 166 imports unbound (GDI32 11, msvcrt 19, KERNEL32 1) |
| DirectInput 8, DirectSound 3D | Both, by name and ordinal; DirectSound plays Jedi Knight's and Need for Speed III's sound; DirectInput 8 only when the host asks for it (`provideVersion8`) | No game has run on DirectInput 8 yet; `DirectInput8Create` is called, seen |
| binkw32 | `src/video/bink.cpp`, revisions f to i (these are i), decoding all 37 movies; [a stand-in](../../../common/x86/bink.md) for its 10, not yet reached in the start | Sound in the hosted program, which has no mixer yet |

Odd cases to document and test: `setlocale` knows only "C", so "English" gets
NULL (numbers read the same; its use isn't traced); My Documents is
`C:\My Documents` under drives, to map to the save folder, and is asked for
without `CSIDL_FLAG_CREATE`, so it must exist; `ProductLanguage` to be
seeded as `EN` (the probe's `GameProcess` does both); `fsin` and `fcos` use
[maths](../../../common/maths.md), the same on every host, a last bit maybe
not a Pentium's *(inferred)*; the map editor is unsupported.
