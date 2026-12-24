# AVI files

## What it is

`src/video/avi.{h,cpp}` (`reluva::avi::Decoder`) reads Microsoft's AVI container
far enough to play a movie: the first video stream's frames and the first
audio stream's sound. `makeWindowsDecoder` (`src/video/frame_decoder.h`)
gives it the [decoder](frame-decoder.md) for the frames' codec; for a codec
there's none for it hands out each frame's bytes (`readFrame`) and their
format (`frameFormat`), which is how the Indeo 5 movie player
(`video/movie.h`) uses it, and every film in a program's own windows
(`src/emulation/x86/avi_movie.h`). The layout is Microsoft's published
RIFF/AVI format.

## What Reluva supports

- **AVI files:** the first video stream (its codec named by `videoCodec()`;
  frames decode when it's [Cinepak](cinepak.md),
  [Microsoft Video 1](msvideo1.md) in 8 or 16 bits, or
  [Microsoft RLE or uncompressed](dib-video.md); `readFrame()` hands over
  any codec's frames as stored) and the first audio stream, read whole
  (`audio()`), in any format a [WAV](../audio/wav.md) may have. Palette
  changes (`nnpc`) are made when their frame comes. Frames inside `rec ` lists are found; `nndc`, `nndb` and
  `nnid` chunks are video (Generations names its inter frames `00id`),
  `nnwb` sound. The frame time is the main header's.
- **Not handled:** the index (`idx1`; frames are found by walking the
  file), OpenDML (files over 1 GB), and MP3 or other
  compressed sound.

## The format

- The file is `RIFF` chunks: a four-character id, a 32-bit little-endian
  size, the data, and a pad byte if the size is odd. A `LIST` chunk's data
  is a four-character type and more chunks.
- `RIFF` of type `AVI ` holds a `LIST hdrl`, with a `LIST strl` per stream,
  and a `LIST movi` with the data. `JUNK` chunks are padding; an `idx1`
  index may follow `movi`, and isn't needed.
- `avih`, first in `hdrl`, starts with the microseconds a frame
  (`lmiintro.avi`: 66,667, 15 a second), which the decoder times frames by.
- In each `strl`:
  - `strh` gives the stream's type (`vids`, `auds`) and handler (the video
    codec's fourcc, `IV50`) at 0 and 4, then scale and rate at 20 and 24
    (some writers leave the handler 0, and name the codec in `strf`, which
    is asked first):
    rate ÷ scale is the frames a second (agreeing with `avih`'s);
  - `strf`: for video a `BITMAPINFOHEADER` (width at 4, height at 8, bits
    a pixel at 14, compression's fourcc at 16, colours used at 32, 0 for
    all), with an 8-bit picture's palette after its 40 bytes as blue,
    green, red and a byte unused; for
    audio a `WAVEFORMATEX` (format tag, channels, samples a second, bytes a
    second, block align, bits a sample).
- In `movi`, each chunk's id is the stream's number in two decimal digits
  and a type: `dc` or `db` a video frame, `wb` audio. Chunks may be grouped
  in `LIST rec ` lists. A video chunk of size 0 is a dropped frame: the
  picture stays.
- An `nnpc` chunk changes the palette from the next frame on: the first
  colour changed, how many (0 for 256), two bytes of flags, then red, green,
  blue and a byte unused for each.

## Sources and checks

- **Where the facts come from:** Microsoft's published RIFF/AVI format.
- **How it was checked:** what it reads of LEGO Alpha Team's
  `lmiintro.avi` was checked against what FFmpeg's `ffprobe` reports for
  it, and Star Trek: Generations' and Clue's AVIs decode as
  [cinepak.md](cinepak.md) says, and Jinx at the Sphinx's as
  [msvideo1.md](msvideo1.md) says.
- **Tools:** `reluva-tool avi-frames <file.avi> [folder] [frames... | all]`
  lists an AVI's streams, decodes every frame, timed, and writes those
  asked for as TGA files.
- **Confidence:** published unless marked.

## Used by

- **`stgenerations`** and **`clue`**: their movies, in Cinepak.
- **`scoobydoo`**: Jinx at the Sphinx's logos, in Microsoft Video 1 and
  Cinepak.
- **`netimmerse`**: LEGO Alpha Team's intro movie, in Indeo 5
  ([intro-movie.md](../../engines/netimmerse/games/legoalphateam/formats/intro-movie.md)).
- **`unreal`**: The Fallen's intro movie (`movies/intro.avi`)
  ([its README](../../engines/unreal/games/ds9fallen/README.md#where-it-stands)).
