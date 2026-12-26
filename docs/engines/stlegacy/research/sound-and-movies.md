# Star Trek: Legacy: sound and movies

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, read from the files of release 1.0 by readers written for
this look, each run over every file of its kind: confirmed in the sense of
[README.md](README.md). What `Legacy.exe` (MD5
`14395a155509f6be878146da9852225a`) does is marked: *(from the code)*
where its imports or a linear disassembly show it, *(seen, not traced)*
where only a string in it names the thing. What Reluva has is read from
its sources, named by path. The tables' SHA-1s: `Db/dbsound.csv`
`a3e7c3cba9c76eb4a7dc0283be4ab973219d55f9`, `Db/dbsoundgroups.csv`
`c63d758cb09532f7bf5507a80dd02a2cf820b64b`, `Db/dbmusic.csv`
`ed6d70e9cd71cf8c3c71fb7b74efb6cc9239bb53`.

## WAV

7,794 files in `sounds/`, 862,836,384 bytes, 5.05 hours. Every one is
`RIFF`/`WAVE`, its RIFF size plus 8 equal to its length, PCM (tag 1), 16
bits: no ADPCM, no `WAVE_FORMAT_EXTENSIBLE`, no `fact`. 7,355 are mono at
22,050 Hz and 437 mono at 44,100; two are stereo,
`voiceover/cineractive/ST_15_10a.wav` (22,050 Hz, named by STL33S) and
`effects/ST_AMB_FED_CrowdScream_1.wav` (44,100 Hz, named by nothing).

| Folder under `sounds/` | Files | Total | Notes |
|---|---|---|---|
| `effects` | 439 | 17.5 min | 44,100 Hz but `ST_blankfile.wav`; 0.01 to 20.27 s |
| `voiceover/cineractive` | 753 | 100.5 min | the missions' scenes; 0.58 to 60.02 s |
| `voiceover/captains/Federation` and its `ENT`, `TOS`, `TNG` | 779, 1,734, 1,848, 1,538 | 22.9, 47.1, 51.9, 40.0 min | captains `f01`-`f05`, `f06`-`f09`, `f10`-`f13`, `f14`-`f17` |
| `voiceover/captains/Klingon`, `Romulan`, `Borg` | 276, 275, 152 | 9.3, 8.7, 4.9 min | `k01`, `r01`, `b01` |

Files holding each chunk: `fmt ` and `data` 7,794; `ovwf`, `minf`,
`regn` 7,599; `bext` 6,998; `umid` 6,743; `elm1` 6,413; `LIST` about 640;
`elmo` 330; `smpl` 9; `PEAK` 8; `cue ` 4; `JUNK` 2: Broadcast WAV's and
the editing tools'. 175 files start with `bext`, not `fmt `; 13 have an
18-byte `fmt `. The 9 `smpl` chunks (`effects/ST_ENG_*_Energy_*`) hold no
loops: looping is `dbsound.csv`'s. Nothing suggests the game reads the 4
labelled `cue ` chunks *(inferred)*.

## Ogg Vorbis

40 files in `sounds/music`, 62,720,834 bytes, 65.0 minutes (13.2 to
146.8 s each); about 690 MB as 16-bit PCM, the longest 25.9 MB. All are
Vorbis I, stereo, nominally 128 kbit/s, one stream each, by libvorbis 1.0
(`20020717`), with no loop comments; 36 at 44,100 Hz, 4 at 48,000
(`ST_1_3_Combat04`, `ST_2_1_Combat01`, `ST_2_5_BossBattle01`,
`ST_RevelationsBattle`). Their setup headers, walked by the Vorbis I
specification, have 42 codebooks, floor type 1 and residue type 2 only:
stb_vorbis, without floor 0, decodes them *(inferred)*. Two pairs
(`ST_FederationTheme` and `ST_MainTheme`, `ST_2_5_BossBattle` and
`ST_2_5_BossBattle02`) hold the same pages but for their serial and CRCs.

- `Db/dbmusic.csv` (`NAME,FILENAME,VOLUME,LOOP,ACTION_LEVEL,VALID_EPOCH,EVENT_TYPE`):
  53 rows. The first, `zero_do_not_use`, names `blankfile.wav`, not
  installed; 52 name 32 tracks: action level Low 21, High 17, Event 14;
  event None 38, Victory 6, ShipLost 4, Defeat 4; looped 38; epoch `All`.
- `Legacy.exe` pushes `ST_LegacyMainMenu.ogg` (0x6e3f30) at 0x5f71f7 and
  0x5f74fd *(from the code)*; its strings name `Jukebox.cpp` and
  `musicLow` to `musicShipLost` (0x6b5cac) *(seen, not traced)*. The
  missions name 33 tracks ([the mission DLLs](#the-mission-dlls)).
- Named nowhere as `.ogg`: `ST_PicardIntro`, `ST_Trailer`, and
  `ST_KlingonTheme`, which STL25FulgS names `ST_KlingonTheme.wav`.

The decoder is the game's own, linked into `Legacy.exe` (`vorbis` compared
at 0x63ff1a, `OggS` at 0x680ac7) *(from the code)*; no string names it, so
that it is libvorbis and libogg is *(inferred)*. 0x456a90 loads a name
holding `.ogg` (by `strstr`, so case matters) as Ogg, others as WAV; on
the music path, 0x44fa10 swaps the last four characters of a name without
`.ogg` for `.ogg` *(from the code)*.

## Bink

37 files in `animations`, 939,805,520 bytes, 16.6 minutes. All are
`BIKi`, 1,280 by 720, flags 0 (no alpha), with one key frame, frame 0: a
loop rewinds, a seek decodes from the start. 35 run at 2997/100 frames a
second, `MadDocSoftware.bik` at 10000000/333333 (30.000), `intro.bik` at
10000000/333667. 11 have one DCT audio track, whose packets' declared
sizes add up to the movie's length within 0.01 s; 26 are silent.

| File | Frames | Sound | Video data | Use |
|---|---|---|---|---|
| `stl legal pc.bik`, `Zenimax.bik`, `Paramount.bik`, `gamespy.bik` | 180, 300, 180, 90 | 48 kHz stereo; 44.1 kHz; 48; 48 | 0.5 to 3.1 MB | intros 1 to 4 |
| `MadDocSoftware.bik` | 1,235 | 22.05 kHz mono | 35.5 MB | intro 5 |
| `intro.bik` | 1,821 | none | 72.2 MB | behind the main menu (looped) and multiplayer screens |
| `attractmode.bik` | 1,461 | 48 kHz stereo | 57.3 MB | the default of `cfg_AttractModeBinkName` (0x6e3e18, 0x6e3e28) |
| `STL_interstitial1` to `4.bik` | 1,923 to 5,309 | 44.1 kHz stereo | 76.2 to 210.4 MB | the main menu's era movies (`ui/mainmenu.xml`) |
| `BlackBink.bik` | 450 | 44.1 kHz stereo | 0.07 MB | named by no file or program |
| `ENTERPRISES.bik`; `ENT_LOAD_1`-`6`, `TOS_LOAD_1`-`10`, `TNG_LOAD_1`-`8` | 750; 450 each | none | 8.7 to 18.2 MB | load screens by mission (`ui/LoadLoop.xml`) |

Track flags are 0x7000 (stereo) and 0x5000 (mono): 0x1000 (DCT) and
0x4000, which Reluva's reader ignores and public descriptions call 16-bit
*(published)*. The largest, `STL_interstitial3.bik`, is 216,221,380
bytes, 177.1 s at about 9.5 Mbit/s; the load loops run at about 5.5.

### Which movies, and their names

- `IntroMovies.xml`, pushed at 0x5f319c *(from the code)*, holds two
  lists of five (`movie`, `noSkipTime`, `hasSound`, `show`): `<NA>`,
  intros 1 to 5 in order, the first unskippable, and `<Euro>`, which
  begins with `stl legal eu pc.bik` and `ubilogo.bik`. The program holds
  no `Euro`; how it picks a list isn't traced. `config.cfg`'s
  `cfg_NOINTRO` (0) skips them *(inferred)*.
- Named but neither installed nor in the disc's cabinets: `Shatner.bik`,
  `Mulgrew.bik`, `Stewart.bik`, `Bakula.bik`, `Brooks.bik`
  (`ui/mainmenu.xml`, `hasSound="true"`), `Bink Test.bik`
  (`ui/AdmiralsLog.xml`), and the two European intros.
- Of 44 distinct `.bik` names in the XML, `.cfg` and `.h` files, 14 match
  a file exactly, 22 only ignoring case (`ENT_load_4.bik`, `RTS_CFG.h`'s
  `Intro.bik`), 8 are missing. Sounds are alike
  ([dbsound.csv](#dbsoundcsv)): every lookup has to ignore case.

### How the PC build shows them

- `binkw32.dll` (MD5 `3326ec37f845496cfb841602d93fcefc`, version 1.8k, 66
  exports) gives the program 10 functions: `BinkOpen`, `BinkClose`,
  `BinkDoFrame`, `BinkNextFrame`, `BinkWait`, `BinkCopyToBuffer`,
  `BinkDX9SurfaceType`, `BinkSetVolume`, `BinkSetSoundSystem` and
  `BinkOpenDirectSound` *(from the code)*.
- `BinkOpen(name, 0x2000)` at 0x45bda9 *(from the code)*; 0x2000 is RAD's
  load-it-all flag *(guessed)*.
- Each frame, 0x45b850 locks level 0 of the texture at `[0x76470c]` and
  at 0x45b8da calls `BinkCopyToBuffer(bink, bits, pitch, height, 0, 0,
  BinkDX9SurfaceType(surface) | 0x80000000)`: binkw32 writes RGB in the
  texture's own format *(from the code)*. What it does with the rest of
  the calls is in
  [running.md](../systems/running.md#binks-10).
- Movies' sound is binkw32's, through DirectSound:
  `BinkSetSoundSystem(BinkOpenDirectSound, ...)` at 0x4508ea (0) and
  0x451ab2 (the game's DirectSound), `BinkSetVolume` at 0x45be67
  *(from the code)*. The interface draws movies as sprites (`bink Sprite`).
- `Shaders/BinkConversion.fx` (ps_2_0, and a fallback) turns three planes
  (`Mad3D_BinkLuminance`, `...ChrominanceR`, `...ChrominanceB`) to RGB.
  The program lists these names among its effect parameters (0x566b5d to
  0x566b99), and no code addresses the BT.601 matrix at 0x733e64 directly
  *(from the code)*. On PC it is probably unused, the Xbox 360 build's
  way *(seen, not traced)*: in the hosted start the logo movies' frames
  begin only `ScreenGeometry.fx`'s `RenderDiffuseTex` pass and the
  post-process effects', never `BinkConversion`'s, the movie copied in
  RGB to its texture *(confirmed, on Reluva's recording device)*.

## The cabinets

The install's 37 `.cab` files are all in `DirectX/`, Microsoft's DirectX
redistributable of August 2006 (`dxnt.cab` and 3 more, 3 BDA, 2 MDX1, 14
D3DX9, 8 XACT, 6 XInput). Seven were opened, all Microsoft's DLLs; the
rest by their names *(inferred)*. No game data; the game imports neither
XACT nor X3DAudio *(from the code)*. The disc's `Data1.cab` and
`Data11.cab` hold the game ([disc-and-install.md](disc-and-install.md#the-cabinets)).

## How sounds are named and found

### dbsound.csv

`NAME,FILENAME,VOLUME,LOOP,MAX_INSTANCES,PITCH_VARIATION,DRY,WET,MIN_DIS,MAX_DIS,VOLUME_TYPE,FADE_DURATION`,
typed by `DbHdrs/DbSoundDefs.h`; `//` and blank lines are comments.

| Column | 8,266 rows, no name twice |
|---|---|
| `FILENAME` | all `.wav`: 8,132 found exactly, 57 only ignoring case, 77 missing (76 voices and `ST_SPC_Hologram_Generator_Off.wav`) |
| `VOLUME`, `LOOP` | 0.8 in 7,756; looped in 108 (beam loops, engines, ambience) |
| `MAX_INSTANCES` | 3 in 8,169; 5 in 67; 2 in 21; 1 in 8; 0 in 1 |
| `PITCH_VARIATION`, `DRY`, `WET` | 0, 1, 0 in every row: no pitch variation, no reverb |
| `MIN_DIS`, `MAX_DIS` | 350 in 7,979, others up to 4,000; 3,000 in 8,025, others up to 10,000 |
| `VOLUME_TYPE` | 2 in 7,715 (voices), 3 in 484 (effects), 4 in 67 (interface): three of `ui/soundSettings.xml`'s four sliders *(inferred)* |
| `FADE_DURATION` | 1 in 8,236; 0.5 in 30 |

### Groups, ODF keys and voices

- `Db/dbsoundgroups.csv`: 2,955 groups, each a space-separated list of
  `dbsound` names, one picked as it plays *(inferred)*. 1,580 have one
  member, the largest 20; 9 members name no row.
- ODFs and `.cfg` files name sounds 459 times in 289 files: rows by
  `engineSound` (92), `ambientSound` (79) and others, groups by
  `fireSoundGroup` (34) and others. All resolve but 7 uses of
  `openSound`, `closeSound`, `explSound` and `shotSound` in 5 ODFs, file
  names that don't exist. The program logs a missing sound (0x6b2808,
  0x6b8308) and goes on *(seen, not traced)*.
- The 6,602 captains' files are `<race>_cap<NN>_<Capt|Crew|Fleet>_<topic>...`
  (Fleet 3,815, Crew 1,896, Capt 891); 2,570 have more parts than a topic
  and an optional `_<n>` (`f_cap02_Fleet_fire_1S.wav`).
- `dbsound` names are slots (`<race>_<cap|cre|fle><NN>_<event>_<NN>`), not
  file names: 2,548 rows (3,220 by a looser reading) take another
  captain's recording (`f_cre01_ackn_01` is `f_cap06_Crew_ack_1.wav`).
  2,774 rows call out ships' names from their ODFs' name lists, names the
  program builds as it plays *(inferred)*. 2,066 files have no row: the
  753 scene files, 1,289 captains' alternates, 24 effects.
- For German (language 3) the file list puts the voice folders under
  `sounds\voiceover_de\` instead (0x628b60;
  [program.md](program.md#files-and-folders)), which this English install
  lacks *(from the code)*; `\sounds\voiceover_de` is also at 0x6b5bd0.

### The mission DLLs

The 19 script DLLs (`missions/*S.dsl`) hold 608 distinct sound file
names, ignoring case (574 `.wav`, 34 `.ogg`), among them 545 of the 753
scene files and 33 tracks. They pass them to `ScriptInterface` (vtable
0x6ab314, slot = offset / 4; [missions.md](missions.md))
*(from the code)*:

| Slot | Target | Pushes of names |
|---|---|---|
| 298 | 0x409dd0 | 597 of voice and effect names |
| 299 | 0x409e60, then 0x458400 | 64 of tracks |
| 302 | 0x409e90, then 0x458ea0 (keeps a name and a kind) | 35 of tracks, 10 of music names spelled `.wav` |
| 305 | 0x409ee0, then 0x458670 and 0x458400 | 19 of tracks |

- Not found: `ST_24_33.wav` (STL24S), `ST_32_9.wav` (STL32S), and six
  music names spelled `.wav` in STL25FulgS and STL31S (`ST_FED_Victory`,
  `ST_Borg` and others). 0x458400 leads to 0x44fa10's renaming, and
  0x458bf0, which picks a track by action level and event, plays through
  0x458400 *(from the code)*: slot 302's names likely play *(inferred)*.
- STL12S's literal `zEST_1_0_ArcherLight.ogg` is pushed only from its
  third byte on, as the track that exists *(from the code)*.
- `config.cfg` mixes the scenes at `cfg_Cineractive_Volume_Music` 12,
  `_Voice` 19, `_Effects` 8, of 20.

## The audio API

- `DSOUND.dll` by ordinal 1 alone, which is `DirectSoundCreate` in the
  redistributable's `dsound.dll` (`dxnt.cab`); no `DirectSoundCreate8`
  *(from the code)*.
- `IID_IDirectSound3DListener` (0x6ec0d8) is asked of the primary buffer
  at 0x45131e, `IID_IDirectSound3DBuffer` (0x6ec0c8) of each 3D buffer at
  0x45386f *(from the code)*.
- No EAX, `IKsPropertySet`, DirectSound effects, head-related algorithm,
  Miles, FMOD or OpenAL *(from the code)*. WAVs are read through WinMM's
  nine `mmio` functions *(from the code)*; strings name
  `AudioDiskStreaming_win32.cpp` and `g_iDisableSoundASynchStreaming`
  *(seen, not traced)*.
- `odf/other/audio.odf`: `sampleRate` 44100, `bitsPerSample` 16,
  `distanceFactor` 1.0, `dopplerFactor` 0.0, `rolloffFactor` 1.0,
  `minimumDistance3D` and `maximumDistance3D` 1.0, `streamBufferLength`
  2.0, `streamBufferSections` 2. So no Doppler, the real world's rolloff,
  and each sound's distances from `dbsound` *(inferred)*.

## Against Reluva

| Need | Reluva has | Lacks |
|---|---|---|
| WAV, chunks in any order | `audio::decodeWav` (`src/audio/wav.cpp`, [wav.md](../../../common/audio/wav.md)) walks every chunk | nothing |
| Ogg Vorbis | `audio::decodeVorbis` (`src/audio/compressed.cpp`): stb_vorbis on the whole file | a stream (`audio::Stream`, `src/audio/stream.h`) over stb_vorbis's pull functions for A and the viewer, else 690 MB decoded; a page in `docs/common/audio/` |
| Bink `i` at 720p | `bink::Movie` (`src/video/bink.cpp`, [bink.md](../../../common/video/bink.md)): `f` to `i`, DCT, `rewind()`, binkw32's conversion | its speed at 1,280 by 720, unmeasured; `open()` takes the whole file (`src/video/bink.h`), 216 MB at most; whether 1.8k converts as the DLL `reluva-tool awe bink-check` checked |
| `binkw32.dll` (B) | [a stand-in](../../../common/x86/bink.md) for its 10 functions, writing the texture's format, its sound on the mixer when a host gives one | the hosted program's mixer (`GameProcess` has none yet); not yet reached in the start |
| DirectSound 3D (B) | the emulator's DirectSound (`src/emulation/x86/directx/dsound.cpp`, [dsound.md](../../../common/x86/dsound.md)): ordinal 1, 3D buffers, the listener, deferred settings, duplicates, notifications | none known before hosting |
| DirectSound 3D's model (A) | `x86::spatialize` (`src/emulation/x86/directx/sound3d.h`), a public header | wiring: `audio::Mixer` has no 3D ([mixer.md](../../../common/audio/mixer.md)), and three `SoundType`s for the game's four sliders |
| `mmio` (B) | all nine (`src/emulation/x86/win32_mmio.cpp`, [windows.md](../../../common/x86/windows.md)) | nothing |
| Vorbis (B) | the game's own libvorbis, in the interpreter | its cost, for [the gate](../PLAN.md#the-gate) |

## Cases to document and test

- WAVs with `bext` first, an 18-byte `fmt `, stereo, `smpl` without
  loops, labelled `cue `; 48 kHz tracks mixed at 44.1 kHz.
- Names in another case (22 movies, 57 `dbsound` files); missing files
  (77 `dbsound`, 9 group members, 7 ODF sounds, `blankfile.wav`, 2
  mission voices, 8 movies), each silent or skipped, and counted.
- Music named `.wav`, renamed on the music path only; `.OGG` taken as WAV.
- A one-key-frame movie looped; a 216 MB movie; `intro.bik` silent and
  looped; `MadDocSoftware.bik` at 30.000 frames a second; the European list.

## Sources

Vorbis I, <https://xiph.org/vorbis/doc/Vorbis_I_spec.html>; Ogg, RFC 3533,
<https://www.rfc-editor.org/rfc/rfc3533>; Broadcast WAV, EBU Tech 3285,
<https://tech.ebu.ch/docs/tech/tech3285.pdf>; Bink's audio flags,
<https://wiki.multimedia.cx/index.php/Bink_Container> and FFmpeg's
`libavformat/bink.c`, read for facts; DirectSound 3D, as
[dsound.md](../../../common/x86/dsound.md) gives Microsoft's documentation.
