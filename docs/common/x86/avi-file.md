# Video for Windows' files

## What it is

`AVIFIL32.dll`'s AVIFile functions, for programs that read a film's
streams themselves: a game that decodes its frames onto its own surfaces,
or plays its sound through DirectSound. `src/emulation/x86/avi_file.{h,cpp}`
(`reluva::x86::AviFile`) has the functions and interfaces, and
`src/emulation/x86/avi_streams.{h,cpp}` the files taken apart.

## What Reluva supports

- **Files:** AVI, with every stream, `rec ` lists, the further parts of
  long films (`AVIX`) and files cut short; and wave files, as one stream.
  `AVIFileOpen`, `AVIStreamOpenFromFile`, `AVIFileInfo`,
  `AVIFileGetStream`, `AVIFileReadData`, and `AVIMakeFileFromStreams` for
  streams of these.
- **Streams:** their information, format, header data and samples, key
  frames found, and samples turned into times and back. A sound stream's
  samples are given as stored: a program decodes ADPCM or MP3 through the
  [Audio Compression Manager](acm.md) itself, MP3 on a machine with the
  decoder.
- **Frames decoded** (`AVIStreamGetFrame`), by the
  [frame decoder](../video/frame-decoder.md), any one asked for: in the
  film's usual format, the best for the screen, or one given, stretched if
  its size is another.
- **`IAVIFile`, `IAVIStream`, `IAVIStreaming` and `IGetFrame`.** The
  functions that are an interface's method call it, so a stream a program
  makes itself works with those.
- **Not handled:** writing. A file opened to be written or created isn't,
  and saving, compressing, editing and the clipboard fail as unsupported,
  or as read only. Nor are handlers of a program's own for files or
  streams, its own codecs for `AVIStreamGetFrame`, and changes of palette
  within a film.
- No game has been tried on it.

## How it works

The file is read whole when it's opened, and each stream holds it, so one
outlives the file it came from. Sound is counted in its samples, and every
chunk of a film's pictures is one frame, an empty one being dropped.

The index is used only for which frames are key ones, its entries matched
to the chunks in their order. Without it, only the first is taken to be
one. A frame is got by decoding on from the last one shown, or from the
key frame before it.

A stream's rate left out of its header is taken from the file's header, or
from the sound's format.

## Sources and checks

- **Where the facts come from:** the structures, numbers, interfaces and
  their identifiers are the Windows SDK's header's, `vfw.h`; what the
  functions do is Microsoft's
  [AVIFile documentation](https://learn.microsoft.com/en-us/windows/win32/multimedia/avifile-functions-and-macros);
  the file's layout is its
  [AVI RIFF file reference](https://learn.microsoft.com/en-us/windows/win32/directshow/avi-riff-file-reference).
  - A time falls in the sample playing at it, and a sample's time is the
    first that gives it back *(inferred)*.
  - Reading past the end gives no samples and no error *(inferred)*: the
    documentation lists none for it.
  - A film without an index having one key frame is Reluva's caution.
- `common.unit.avi_file` reads a film made for it with sound, dropped
  frames and an index, gets its frames in and out of order and in formats
  asked for, and opens a wave file, a film cut short and what isn't one.
- **Confidence:** published unless marked.

## Used by

- Any program hosted with [all the libraries](media-libraries.md).
