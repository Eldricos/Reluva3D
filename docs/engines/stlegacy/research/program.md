# Star Trek: Legacy: the program

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, from the code of `Legacy.exe` and `NetworkManager.dll` 1.0:
headers, tables, resources, RTTI, strings, and a linear disassembly of each
whole `.text`. A second reader, written apart, derived the load-bearing facts
again. Nothing was run.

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
| binkw32, d3dx9_27 | 10, 23 | Bink; `D3DXCreateEffect`, 2D, cube and volume textures, 8 matrix helpers |
| WS2_32, NetworkManager | 5, 20 | The machine's own address; [Networking](#networking) |
| MSVCP71, MSVCR71 | 130, 120 | Strings, streams, locales; the C runtime, x87 helpers, `_putenv` |
| COMCTL32, imagehlp | 1, 1 | Ordinal 17, `InitCommonControls`; `UnDecorateSymbolName` |

- **Direct3D 9 is loaded, not imported**: 0x66c250 loads the system folder's
  `d3d9.dll` and gets `Direct3DCreate9` (kept at 0x831270) and seven
  `D3DPERF_` functions, as DXUT does *(inferred)*.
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
UTF-16 forms. A name there doesn't say it does what this game needs.

| Need | Reluva has | Missing |
|---|---|---|
| Processor | Interpreter, cache, JIT; x87 in doubles, 24-bit precision followed; no SSE, none needed | |
| Loading | An EXE at 0x400000 without relocations; DLLs bound to those loaded first (scripts before rules, 0x410312, 0x41032f) | `_putenv` doesn't reach `LoadLibraryA` |
| KERNEL32, WINMM, ADVAPI32, WS2_32; threads | All, the file and folder calls once drives are added (`addDrive`: `SetFileAttributesA`, `GetSystemDirectoryW`; the DLL's `GetTempPathA`, `GetDiskFreeSpaceExA`); [host threads](../../../common/x86/windows.md#host-threads-usehostthreads) | |
| USER32, GDI32 | 86 of 89, 22 of 25 (6 of them, `CreateBitmap` and `Polyline` among them, only with `useEraGdi`) | `GetIconInfo`, `DrawTextExA`, `SetSystemCursor`; `GetObjectW`, `EnumFontsA`, `DPtoLP` |
| SHELL32, ole32, COMCTL32, comdlg32, imagehlp | `SHGetFolderPathA` (with drives); `InitCommonControls` by name and ordinal 17 (`src/emulation/x86/win32_user.cpp`) | `ShellExecuteA`/`ExA`, `ExtractIconW`, `CoCreateGuid`, the file boxes, `UnDecorateSymbolName` |
| MSVCR71 | [119 of 120](../../../common/x86/windows.md#visual-c-nets-runtimes-msvcr70-and-msvcr71) | `system`; the DLL's `_execv`, `swscanf` |
| MSVCP71 | None; [MSVCP60](../../../common/x86/msvcp60.md), rebuilt with its layouts, is the model | 145 over both files |
| Direct3D 9, D3DX9 | [Direct3D 8](../../../common/x86/directx.md#direct3d-8), shaders 1.1 to 1.4, no game run on it | The device, shader models 2 and 3, D3DX's 23 |
| DirectInput 8, DirectSound 3D | Both, by name and ordinal; DirectSound plays Jedi Knight's and Need for Speed III's sound | No game has run on DirectInput 8 yet |
| binkw32 | `src/video/bink.cpp`, revisions f to i (these are i) | A stand-in for its 10 |

Odd cases to document and test: `setlocale` knows only "C", so "English" gets
NULL (numbers read the same; its use isn't traced); My Documents is
`C:\My Documents` under drives, to map to the save folder; `ProductLanguage`
to be seeded as `EN`; `fsin` and `fcos` use [maths](../../../common/maths.md),
the same on every host, a last bit maybe not a Pentium's *(inferred)*; the
map editor is unsupported.
