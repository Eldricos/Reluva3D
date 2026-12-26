# Knights of the Old Republic: sounds (`.wav`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 14,890 `.wav` files and the 2,303 WAV resources in the archives: every RIFF's chunks, and every MP3 frame header walked from first to last; none decoded · **Confidence:** confirmed unless marked

## Overview

Every sound is named `.wav`, but only the archives' are plain WAV files.
The stream folders wrap theirs in two ways: an empty WAV header before
MP3, or MP3 frames before a WAV.

| Where | Files | Bytes | Form |
|---|---|---|---|
| `streamwaves/` | 13,799 | 548,135,774 | [An empty header, then MP3](#an-empty-header-then-mp3): the voices, about 25.3 hours |
| `streammusic/` | 68 | | The same: music, numbered and named `mus_`, and `credits` and `evil_ending`, about 98 minutes |
| `streammusic/` | 51 | | [MP3 frames, then a WAV](#mp3-frames-then-a-wav): 50 named `al_` and `mus_loadscreen`, about 34 minutes; the 50 are ambient loops, by their names *(inferred)* |
| `streamsounds/` | 970 | 117,658,824 | The same, about 42 minutes: 856 named `P_`, `N_` or `C_`, in either case, and 114 others (69 `al_`, 18 `mus_sbat_`). The 856 are party members', other characters' and creatures' cries as they attack, are hit, die and are chosen, by their names *(inferred)* |
| `launcher/` | 2 | 1,194,360 | The same: the launcher's music and click |
| `data/sounds.bif`, `rims/global.rim`, `rims/miniglobal.rim` | 2,303 | 211,312,746 | [Plain WAV](#plain-wavs-in-the-archives), resources of type 4 |

The 119 in `streammusic/` are 199,468,577 bytes in all.

## Layout

### An empty header, then MP3

The first 58 bytes are the same in all 13,867 files, a RIFF WAVE header
that claims no sound:

| Offset | Size | Field | Value |
|---|---|---|---|
| 0 | 4 | `RIFF` | |
| 4 | 4 | The RIFF's size | 50: the header's own |
| 8 | 4 | `WAVE` | |
| 12 | 8 | `fmt ` and its size | 18 |
| 20 | 18 | The format | PCM (1), mono, 22,050 Hz, 22,050 bytes a second, blocks of 1 byte, 8 bits, no more bytes (0) |
| 38 | 12 | `fact`, its size (4) and its value | 0 |
| 50 | 8 | `data` and its size | 0 |
| 58 | | MP3 | To the end of the file |

The MP3 is layer III, every frame of a file the same kind:

| Folder | Frames | Each | Tags |
|---|---|---|---|
| `streamwaves/` | 2,533,955 | MPEG-1, 32,000 Hz, 48 kbit/s, mono | 3 files have an ID3v2 tag at 58 and an ID3v1 tag at the end; the rest neither |
| `streammusic/` | 225,949 | MPEG-1, 44,100 Hz, 128 kbit/s, joint stereo | 51 have both tags, 17 neither |

The frames run with no gap from 58, or from the end of the ID3v2 tag, to
the end of the file or to the 128-byte ID3v1 tag.

### MP3 frames, then a WAV

The first 470 bytes are the same in all 1,023 files: three MPEG-2 layer
III frames (22,050 Hz, 48 kbit/s, mono) of 156, 157 and 157 bytes, which
hold `LAME3.93` three times and are otherwise mostly 0x55 (407 of the
bytes). Then comes a whole RIFF WAVE file, whose
RIFF size is the rest of the file's, less 8, in every one:

| Folder | Format | Files |
|---|---|---|
| `streamsounds/` | PCM, 16 bits, mono, 22,050 Hz | 948 |
| | PCM, 16 bits, stereo, 22,050 Hz | 18 (`mus_sbat_*`) |
| | PCM, 16 bits, mono, 44,100 Hz | 4 (`N_DARKJEDIM_*`) |
| `streammusic/` | IMA ADPCM (0x11), stereo, 44,100 Hz, blocks of 2,048 bytes | 47 |
| | PCM, 16 bits, stereo, 44,100 Hz | 3 (`al_en_rmmtar*`) |
| | PCM, 16 bits, stereo, 22,050 Hz | 1 (`mus_loadscreen`) |
| `launcher/` | PCM, 16 bits, 22,050 Hz, stereo (`background.wav`) and mono (`click.wav`) | 2 |

- The WAV's header is 44 bytes in most. The IMA ADPCM ones have a format
  of 20 bytes (2,041 samples a block) and a `fact` chunk, 60 bytes in all;
  10 of `streamsounds/` have a PCM format of 18 bytes and a `fact` chunk,
  58 bytes.
- 34 have chunks after the data: `LIST`, `smpl` or `cue `.
- None holds MP3 under a PCM tag: no data chunk has 8 MP3 frames in a row
  anywhere in it.

### Plain WAVs in the archives

All 2,303 resources of type 4 are RIFF WAVE files whose RIFF size is the
resource's, less 8:

| Format | `sounds.bif` | `global.rim` | `miniglobal.rim` |
|---|---|---|---|
| PCM, 16 bits, mono, 22,050 Hz | 1,839 | 233 | 120 |
| PCM, 16 bits, mono, 44,100 Hz | 72 | 6 | 6 |
| PCM, 16 bits, stereo, 44,100 Hz | 8 | | |
| PCM, 16 bits, mono, 11,025 Hz | 3 | 3 | 3 |
| PCM, 16 bits, stereo, 22,050 Hz | 1 | | |
| PCM, 8 bits, mono, 11,025 Hz | 1 | | |
| IMA ADPCM, mono, 44,100 Hz, blocks of 1,024 bytes, with `fact` | 4 | 4 | |

112 have chunks after the data (`LIST`, `smpl`, `cue `, `acid`).

### The voices' names

The 13,310 voices two folders deep lie in `streamwaves/<5>/<6>/`, the
folders' names of 5 and 6 characters, in lower case. Each one's name is
`n`, those 11 characters, and 4 more: 16 characters, a resource name's
most. The 4 are 3 digits and `_` in 13,297; 3 digits and `a` or `b` in
12; `0xx_` in one. 13,159 of the names are in upper case.

The 489 at the top of `streamwaves/` have other names: 480 start `N_`
or `n_` (`N_GDUROS_COMM1`), and 9 don't.

The program holds `HD0:STREAMWAVES\%s\%s\%s` (0x7427e0) and
`HD0:STREAMWAVES\%s` (0x7427cc) *(from the code)*. It finds a voice by its
name, in the folders the name gives
([resources](resources.md#opened-by-path)) *(from the code)*.

32,853 of `dialog.tlk`'s 49,138 strings name a sound ([tlk.md](tlk.md)):
19,621 of them a voice in `streamwaves/` (13,179 two deep, each in the
folders its name gives; 6,442 at the top), and 699 a file in
`streamsounds/`.

## In Reluva

- `decodeGameSound` (`src/engines/odyssey/formats/sound.h`) passes over
  the two wrappings this page describes and hands what follows to the
  shared `decodeSound` (`src/audio/decode.cpp`): the WAV decoder
  ([wav.md](../../../../../common/audio/wav.md)) or the MP3 decoder
  (`src/audio/mp3.h`). `soundWrapping()` says which form a file is in
  and where its sound starts: a RIFF size of 50 is the empty header, the
  sound at 58; MP3 frames followed by `RIFF` and `WAVE` at 470, the
  sound at 470.
- `reluva-tool odyssey media <game folder> -sounds [-hash]` decodes every
  sound of an install, in the archives and the stream folders: 2,303
  plain WAV, 13,867 MP3 after an empty header and 1,023 WAV after MP3
  frames, 29.5 hours, none failing. `-hash` adds an MD5 of every sound's
  samples, which the game-files test records.
- The data viewer's sound page plays each.
- `odyssey.unit.sounds` (`tests/engines/odyssey/unit/sounds.cpp`) builds
  each form, round an MP3 tone or a short WAV, and decodes it; the empty
  header alone, and MPEG frames with no WAV after them, aren't taken
  for wrappings.

## Sources and checks

- **Where the facts come from:** the files. RIFF WAVE's chunks are read
  as Microsoft's *Multimedia Programming Interface and Data
  Specifications 1.0* (1991) gives them, and the format tags as
  [wav.md](../../../../../common/audio/wav.md) gives them, from
  Microsoft's *New Multimedia Data Types and Data Techniques* (1994);
  MP3's frame headers as ISO/IEC 11172-3 and 13818-3; the ID3 tags as
  id3.org's specifications. Type 4 is
  "WAV sound file" in BioWare's *Key and BIF* document, and a string's
  sound is the SoundResRef of its *Talk Table* document.
- **How it was checked:** every `.wav` in the install and every resource of
  type 4 in the archives: the RIFF's chunks walked to the data and the
  data's end; the MP3 frame headers walked from the first to the last,
  each frame's length from its header, and the frames counted; every
  data chunk scanned for MP3 frames; each voice's path against its name;
  `dialog.tlk`'s sounds looked for in the folders. The running times are
  the frames' samples, or the data's size over its bytes a second. No
  sample has been decoded.

## Open questions

- How the program reads the two wrapped forms: whether it skips the
  58-byte header or the 470 bytes, or reads the header and finds no
  sound.
- What names the 75 voices at the top of `streamwaves/` that no string in
  `dialog.tlk` names.
- What reads the 13 voices whose names don't end in 3 digits and `_`.
