# DirectShow

## What it is

`src/emulation/x86/directx/dshow*.{h,cpp}`: DirectShow's filter graph
manager (at first ActiveMovie), by which a program in the
[x86 emulator](README.md) plays a film or a sound file: it has the graph
render the file, then runs it.

## What Reluva supports

There's a DirectShow only on a machine given one
(`MediaLibraries::Machine::directShowMixer`). Its class, `FilterGraph`, is
made by `CoCreateInstance`.

- **Files:** the AVI films of [avi.md](../video/avi.md) that
  [MCI](mci.md) plays, [MPEG-1 films](../video/mpeg1.md), with their sound,
  and the sound files
  `src/audio/decode.h` reads (WAV, MP3, Ogg Vorbis, FLAC). More than one in
  a graph play together; the first film is the one shown. An MPEG film is
  known by what it holds, whatever its name.
- **Files changed on the way:** the host can change what was read before
  it's looked at (`DirectShow::onFileRead`), as for a game that scrambles
  its films.
- **Playing** (`IMediaControl`, `IMediaFilter`): run, pause and stop, which
  leave it where it is.
- **Where it is** (`IMediaSeeking`, `IMediaPosition`): moved in whatever
  state it's in, with a stop of the program's, and played slower or faster
  (up to 16 times), its sound's pitch with it. In 100 ns units, a film's
  frames, or a sound's samples.
- **Being told** (`IMediaEvent`, `IMediaEventEx`): `EC_COMPLETE` at the
  end, and `EC_USERABORT` when the player closes the window, by waiting, by
  an event or by a message to a window.
- **Volume and balance** (`IBasicAudio`), under the wave line's of the
  [mixer](mixer-device.md).
- **The window** (`IVideoWindow`): one of its own, shown once it's paused
  or run; or a child of the program's; the whole screen; its styles,
  caption, place and border; and its mouse and keyboard messages passed on.
- **The picture** (`IBasicVideo`, `IBasicVideo2`): its size, a part of it
  shown in a part of the window, and the frame as a 24-bit bitmap while
  it's paused.
- **Filters:** each file in the graph is one filter with one pin, `Output`,
  for the program to find, render, and take out.
- **`quartz.dll`:** `AMGetErrorTextA` and `AMGetErrorTextW`, in Reluva's
  words.

Not supported:

- MPEG-2, and sound in an AVI that isn't PCM.
- Building a graph: a filter of the program's own isn't taken
  (`AddFilter` fails), so it can't be given the frames or the sound, and
  pins can't be connected.
- MIDI files; `amstream.dll`'s multimedia streams; capture; DVDs.
- Another clock (`SetSyncSource`): one given is ignored.
- Calls by name (`IDispatch`), and the collections meant for scripts.

## How it works

Where it is follows the process's clock, heard or not. A thread of the
process ([midi-out.md](midi-out.md)'s kind) draws frames as they come due
and says when the end has come, whether the program asks or not.

The end is reached once the longest file has played, or at the program's
stop. The graph is still running then, as the documentation says, until it's
stopped; run again from there, it's at its end at once.

A window can't be given another parent once it's made, so `put_Owner`
makes it again: the film's window has another handle after that.

## Sources and checks

- **Where the facts come from:** the interfaces' methods, structures,
  identifiers and results are from the headers of Microsoft's DirectX 8.0
  SDK (`strmif.h`, `control.h`, `evcode.h`, `vfwmsgs.h`, `uuids.h`,
  `errors.h`); what they do, from Microsoft's published reference pages
  for `IMediaControl`, `IMediaEvent`, `IMediaEventEx`, `IMediaSeeking`,
  `IMediaPosition`, `IVideoWindow`, `IBasicVideo`, `IBasicAudio` and
  `IGraphBuilder`. None of the SDK's sample code was read.
- What they leave open, and is chosen here: the window's first style
  (`WS_OVERLAPPEDWINDOW`), size and place (the film's, at the top left)
  *(inferred)*; that the player's closing it sends `EC_USERABORT` and the
  film plays on *(inferred)*; that full screen fills the screen, whatever
  the film's shape *(inferred)*; that a file's name is its filter's
  *(inferred)*; and that a file DirectShow doesn't know is
  `VFW_E_UNKNOWN_FILE_TYPE`, and one that isn't there `VFW_E_NOT_FOUND`
  *(inferred)*.
- `common.unit.directshow` plays an AVI, an MPEG film and a sound on a clock of its own:
  what's drawn and heard, and when; the end by each way of being told;
  moving, stops, rates and formats; the window's place, parent, border,
  messages and full screen; and files as filters.
- Galaxy Angel plays its films with it: a window of the game's for parent,
  places in frames, and a message and an event at the end. Paused in
  Reluva's window, its picture and sound both waited as long, to within a
  twentieth of a second (January 2027).
- **Confidence:** published unless marked.

## Used by

- [The media libraries](media-libraries.md), where a host gives them a
  mixer for it:
  - **`ikusa`**: Galaxy Angel's
    [movies](../../engines/ikusa/games/galaxyangel/formats/movies.md).
