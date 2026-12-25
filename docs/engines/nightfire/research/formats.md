# James Bond 007: Nightfire: the other formats

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Every format but the maps ([bsp.md](bsp.md)) and the archive
([archive.md](archive.md)), from surveys of every file of each kind in the
extracted archive and the install, and from the modules' loaders and
strings. *Confirmed* means checked on every file of the kind. Addresses
are at each module's preferred base.

Which module reads a format decides whether Reluva needs a reader of its
own: if the original DLLs are hosted, most of these are read by their own
code.

| Format | Files | Read by |
|---|---:|---|
| `.mdl` models | 678 | `engine.dll`, with `client.dll` drawing |
| `.png` images | 5,290 | `RenderD3D.dll` (it links libpng 1.0.5, 0x44083629) |
| `.spz` sprites | 87 | `engine.dll` |
| `.rmt`, `.rma` materials | 52, 133 | `engine.dll` and `RenderD3D.dll` |
| `.rvs`, `.rps` shaders | 35, 8 | `RenderD3D.dll` |
| `.tex` map texture sets | 10 | `engine.dll` |
| `.wav`, `.lwv` sounds | 1,677, 205 | `engine.dll`, `AudioFilterWav.dll` |
| `.ogg` music, loose | 49 | `Audio.dll`, `AudioFilterOgg.dll` |
| `.tit`, `titles.txt` | 35, 1 | `engine.dll` |
| menu scripts | 22 | `GUI.dll`, with `engine.dll`'s actions |
| font `.dat` and `.png` | 15 each | `GUI.dll`, `engine.dll` |
| `.cfg` | 13 | `engine.dll`, `game.dll` |
| `.nod` node graphs | 34 | `game.dll` |
| `.wpt` bot waypoints | 18 | `game.dll` |
| `.atr`, `.plr` | 1, 11 | `game.dll` |
| `.avi` movies, loose | 41 | `GUI.dll`, `RenderD3D.dll` |

All the text and speech is English; the lip-sync marks are tagged 0x409
(US English).

## Models

All 678 start `MDLZ` and the version 14 *(confirmed)*. The loader
(0x43061ae0) reads 0x1e4 header bytes (0x43061b11) and checks the magic
0x5a4c444d (0x43061b42) and the version 0x0e (0x43061b5a), each with its
message (0x430ece60, 0x430ece2c). It takes the u32 at +0x48 as the
model's whole size: it allocates that much (0x43061b70, `Platform.dll`'s
`mallocxAlign` at 0x43061b8f), copies the 0x1e4 header bytes into it
(0x43061be0) and reads that size less 0x1e4 more after them
(0x43061bea). It looks the textures up as `models/textures/%s.png`
(0x430ece14) *(from the code)*. In every model the u32 at +0x48 equals
the file's size *(confirmed)*. Names and floats are in the clear, so the
Z doesn't mean compressed.

The rest of the header is still to be worked out, from that loader and the
code that reads the model, not from any other game's model header.

Published: the Valve Developer Community's
["MDL (GoldSrc)"](https://developer.valvesoftware.com/wiki/MDL_(GoldSrc))
page, seen in December 2026 only in a search engine's extract of it, says
Nightfire's models are version 14 with the `MDLZ` identifier, which agrees
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#sources)).

## Images

**PNG** (`png_survey.py --odd`): 5,290 files, 310,369,627 bytes, 481 of
them named `.PNG`, in `textures` (3,458), `models` (1,197), `gui` (356) and
`sprites` (279). Of the 5,289 that are PNGs *(confirmed)*:

- 3,878 are 8-bit RGB, 1,408 8-bit RGBA and 3 8-bit grey;
- none is interlaced, and the largest side is 1024;
- 10 have a side that isn't a power of two;
- 5,269 carry an `sBIT` chunk, which always says 8 bits a channel.

Three files are odd, and none is named by any map:

1. `textures/romania/build_yel_indoor_1w2.png` is a Paint Shop Pro image,
   not a PNG.
2. `textures/caviar/window_caviar_01.PNG` has its image data but no `IEND`.
3. `textures/island/isle_console2_2.png` has a bad CRC on its image data,
   which doesn't inflate.

Reluva's own decoder (stb_image, with the repo's build flags) read 5,287 of
the 5,290 in a one-off test and failed on those three.

The engine's texture paths, each a format string: world textures
(0x430ea550), model textures (0x430ece14), sprite frames (0x430ea7c8),
decals (0x430e9718) and the GUI's images (0x430ea4ec).

**Sprites, `.spz`** *(confirmed on all 87)*: `SPZ2`, a type byte at 4, two
zero bytes, a frame count byte at 7 (1 to 14), then 68 bytes a frame: a
64-byte PNG name and 4 bytes that are 0 on disk. Every frame's PNG is in
`sprites/textures/`. The type is 0 in 73 files, 2 in 13 and 3 in one; that
it means how the sprite faces is *guessed*. The loader (0x4304cf60) reads
byte 7, loads each frame as `sprites/textures/%s` and writes the texture's
handle into the frame's last 4 bytes (0x4304d018); a missing sprite is
replaced by `sprites/missing.spz` (0x430ea818), which exists *(from the
code)*.

## Materials and shaders

- **`.rmt`**: 52 files, all empty, one for each material name. The engine's
  material loader uses the name only as a key (0x430204d5) *(from the
  code)*.
- **`.rma`**: 133 compiled techniques, `<material>_m<N>.rma` with N from 0
  to 6. All start with the u32s 25, 0, 52 (the header's size) and 1, then
  offsets into the file, named parameters and their defaults *(confirmed
  for the header)*. The engine (0x430204b0) tries `_m0`, `_m1` and so on
  (0x43020589), hands each to the renderer and keeps the first the hardware
  takes (0x430205e9) *(from the code, read in part)*. Each technique's
  description names the cards it is for.
- **`.rvs`, `.rps`**: Direct3D 8 vertex and pixel shader tokens, version 1.1
  each. Every one is named by the upper-case MD5 of its own bytes
  *(confirmed, 43 of 43)*, and the techniques refer to them by that MD5.
- **`.tex`** (10 maps): text rows binding a map's textures to
  multi-texture materials: material, base texture, kind (`secondary` or
  `cube`) and the second texture; a `cube` row names six faces in
  `textures/envmap/` *(confirmed)*. `engine.dll` has the names it needs
  (0x430e4ca4–0x430e4cc0) *(from the code, by its strings)*.

## Sounds and music

**WAVE** (`wav_survey.py`): 1,677 files, 94,148,684 bytes, about 3,980
seconds, all PCM and mono *(confirmed)*:

| Rate and depth | Files |
|---|---:|
| 22,050 Hz, 8 bits | 1,559 |
| 11,025 Hz, 16 bits | 40 |
| 48,000 Hz, 16 bits | 30 |
| 22,050 Hz, 16 bits | 27 |
| 11,025 Hz, 8 bits | 13 |
| 19,000 Hz, 8 bits | 3 |
| 44,100 Hz, 16 bits | 3 |
| 19,000 Hz, 16 bits | 2 |

- 153 have a `cue ` chunk with one point, and 114 a `smpl` chunk, 5 of
  them with a loop; 137 have the cue point and no `smpl`. A cue point marks
  a loop's start *(inferred: those files are loops by their names)*.
  `engine.dll`'s reader (0x4307fc80) knows the `cue ` chunk (strings
  0x430efc24–0x430efc54) *(from the code, read in part)*. A reader that
  takes loops only from `smpl` would lose the loops of 149 files: those
  with a cue point and no `smpl` loop.
- Three files end in a 28-byte chunk whose id is four zero bytes; two have
  a 40-byte `fmt ` and a `scot` chunk.

**`.lwv`** (`wav_survey.py --ext .lwv`, `lwv_survey.py`): 205 RIFF WAVEs,
all PCM 22,050 Hz 8-bit mono, with a 50-byte `fmt ` (202) or a 16-byte one.
The RIFF size covers only the sound. After it, in 196 files, comes a
`LIST` of type `WPMK` holding three lists: `LCID` (0x409 in all), `WMRK`
(813 word marks) and `PMRK` (3,094 phoneme marks). A mark is u32 start, u32
0, u32 end, u32 0, u32 text length and the text padded to 4; every mark
lies inside its sound, so the positions are *inferred* to be samples. 9
files have no marks *(confirmed)*. This is the layout of Microsoft Agent's
Linguistic Information Sound Editing Tool, whose `.lwv` files carry its
word and phoneme marks in a modified sound file (published: Microsoft's
["Saving a Sound File"](https://learn.microsoft.com/en-us/windows/win32/lwef/saving-a-sound-file),
read in December 2026). `engine.dll` swaps a sound's extension for `.lwv`
(0x430efc7c, 0x4308038a–0x430803cd) and reads it with the same WAVE reader;
no code reading the marks was found.

**Music:** 49 loose Ogg Vorbis files under `bond/sound/music/mission/`,
34,792,860 bytes, all from one encoder version. In a one-off test all 49
decoded with the repo's stb_vorbis. Each area's folder in the archive has
a small text file of music states and tracks, read by `game.dll`
(0x42104558).

## Text files

Their contents aren't recorded here; only their shape and who reads them.

- **Titles:** `titles.txt` and the 35 `.tit` files share one syntax of
  named text blocks and display settings, read by `engine.dll` (0x430f288c,
  0x430f2898).
- **Menu scripts:** 22 files in `gui/Scripts/`, 1,671,176 bytes, a
  language of keyword blocks closed by `END`. `GUI.dll` holds the
  keywords (from 0x4502641c); the game-side actions are the nine classes
  `engine.dll` adds (see [modules.md](modules.md)). `engine.dll` names some
  scripts itself (0x430eac70, 0x430eac8c), `client.dll` others. One script
  names another with different letter case, so lookup must ignore case.
- **Fonts:** 15 `.dat` files beside their PNG atlases: a first line giving
  the cell's size, then 256 lines of five integers (a code, then
  *inferred*: width, height and the cell's x and y), and a last line of
  one character *(confirmed)*. `GUI.dll` builds their names at 0x45027374
  and 0x4502737c.
- **Configs:** 13 `.cfg` files in the console's script language. Entry 15
  runs `config.cfg` and `autoexec.cfg` (0x430e7928, 0x430e7938), and
  `game.dll` runs `skill.cfg` (0x4211494c).
- **Engine tables:** the game-info file (0x430f2718), the network delta
  description (0x430f159c) and the master-server list, all read by
  `engine.dll`.

## AI and bots

- **`.nod`**, in `maps/graphs/`: the first u32 is 16 in all 34, and
  `game.dll` checks it (0x42087788), with its message at 0x42121ce0 *(from
  the code)*. Its node count at +28 matches the map (see [bsp.md](bsp.md));
  the rest wasn't laid out.
- **`.wpt`** *(confirmed on all 18)*: `Bondbot` and a NUL, u32 1, u32 0,
  u32 count, a 32-byte map name (52 bytes in all); then count × 16-byte
  points (u32 flags, 3 f32); then a list of links for each point, a u16
  count and u16 point numbers, each below the count. The file ends there.
  `game.dll` reads it (0x4210d0f8).
- **`character.atr`**: one text file of comma-separated rows, read by
  `game.dll` (0x4212d2e4).
- **`.plr`**: 11 one-byte files holding a digit (`1` in 6, `0` in 4, `2` in
  1). `game.dll` reads `<map>.plr` (0x42126dd4, at 0x420a28ff), turns it to
  a number and passes it to a method *(from the code)*; what it picks is
  *guessed* (a player outfit).
- Weapons and AI have no data files: they are code in `game.dll` and
  `client.dll`, tuned by the skill config *(inferred)*.

## Movies

41 AVIs in the install (667,680,002 bytes): six for the front end and 35
mission movies, which disc 2 holds too. All are Indeo 5 video at 30
frames a second; the sound is PCM in 37, IMA ADPCM in one, and absent in
three *(confirmed, from their stream headers)*. Reluva has AVI and Indeo
5 readers. `GUI.dll` (0x45026c6c) and `RenderD3D.dll`'s video textures
play them.

## Cases a reader has to survive

1. The Paint Shop Pro file named `.png`, the PNG with no `IEND`, and the
   corrupt one.
2. WAVE loops held only in a `cue ` chunk, and the zero-id chunks.
3. `.lwv` files without marks.
4. A sprite name with spaces.
5. A map with no node graph.
6. Files the code asks for that aren't shipped: the player's own config, a
   game config and a generic font file (`GUI.dll` 0x450268d8).

All of them can be made as tiny made-up files for tests.
