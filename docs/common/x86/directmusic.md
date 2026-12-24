# DirectMusic's objects

## What it is

`src/emulation/x86/directx/dmusic*.{h,cpp}`: the COM objects a program in
the [x86 emulator](README.md) asks DirectMusic for, up to DirectX 7. They
read its files, and Reluva's own performance and synthesizer
([directmusic.md](../audio/directmusic.md), [dls.md](../audio/dls.md))
play them.

## What Reluva supports

There's a DirectMusic only on a machine given one
(`MediaLibraries::Machine::directMusicMixer`). Its classes are made by
`CoCreateInstance`: `DirectMusic`, `Performance`, `Segment`,
`SegmentState`, `Graph`, `Style`, `ChordMap`, `Composer`, `Loader`,
`Band`, `Collection` and the tracks.

- **Loader**: objects by file, by the program's memory, by its own
  `IStream`, or by a name or identifier the loader has been told of
  (`SetObject`, `ScanDirectory`), in the manual's order. What a file names
  is loaded with it: a segment's style and chordmap, a band's
  collections. Classes are cached unless the program turns that off.
- **Segments**: DirectMusic's own (`.sgt`), MIDI files, and styles'
  motifs; their length, repeats, loop, start and default boundary; their
  tracks taken out, put in another, and copied in part; and every
  documented track parameter. A change to one that's playing is heard
  from its next measure.
- **Performance**: segments started, queued, played over others and
  stopped, at a time or on a boundary; its times; its channels on ports'
  channel groups; MIDI, note, patch, tempo, transpose, curve and stop
  messages; master tempo, volume and groove; and its notifications, with
  the program's event set as they come.
- **Port**: one, the software synthesizer, with up to 16 channel groups.
  It takes the program's instruments and its buffers of timed messages,
  with a performance or alone.
- **Composer**: segments from a shape or a template, and transitions.

Not supported:

- The program's own tools and tracks are kept and given back, but
  nothing goes through them.
- Chordmaps are read for their scale only: a segment composed with one
  has no chords from it, and plays over the chord of a segment without a
  chord track.
- Nothing is recorded: there's no port for input (`IDirectMusicThru`), and
  no saving (`IPersistStream::Save`). System exclusive messages aren't
  played.
- `IDirectMusicPortDownload`, by which a program puts together its own
  DLS instruments, isn't offered, nor are DirectX 8's interfaces
  (`IDirectMusicPerformance8` and the like). `AdvisePeriodic` fails.
- `dmusic.dll` exports nothing: programs make the objects through COM.
- No game has been tried with it.

## How it works

- The master clock is the process's (`milliseconds`), in 100 ns units. Music
  time is the performance player's, which moves with the sound; each is
  made the other by how far it is from now. Without its mixer running,
  music time stands still.
- What's composed is composed as it plays, so there's nothing to prepare
  ahead or to invalidate. The latency is said to be 20 ms. A primary or
  control segment starts no earlier than that and the bumper's 50 ms from
  now, a secondary one than the latency, and either than the prepare time
  if it's asked for.
- A performance's channels are silent until a port's are assigned to
  them, as they are for the default port's first 16. Each channel group
  has 16 of the player's channels.
- Every instrument is at hand from the start, so `Download` and `Unload`
  of a band do nothing. An instrument downloaded by itself stands for its
  patch. `GUID_DefaultGMCollection` and `gm.dls` are
  [General MIDI's instruments](../audio/general-midi.md) unless the
  program has a `gm.dls` of its own; its channels start on program 0
  *(inferred)*.
- The objects call the program's own (a stream, a loader, a tool's
  `AddRef`) as it would. What the player tells of a segment is taken when
  a wait looks at an event, or when the program asks.
- How the composer sets a shape's groove levels isn't documented. Reluva
  sets one every four measures: falling from 80 to 20, rising the other
  way, peaking at 80 halfway, 75 for loud, 25 for quiet, 50 for level
  *(inferred)*. A transition is one measure of the segment it leaves, or
  as long as the style's longest ending *(inferred)*.

## Sources and checks

- Methods, their order and arguments, identifiers, structures and results
  are from the headers of Microsoft's DirectX 8.0 SDK (`dmusicc.h`,
  `dmusici.h`, `dmusicf.h`, `dmplugin.h`, `dmerror.h`), and what they do from the
  DirectX 7 DirectMusic manual that comes with it. Only headers and
  documentation were read, no sample code. `IDirectMusic2`,
  `IDirectMusicPerformance2` and `IDirectMusicSegment2` have identifiers
  there but no description: they're taken for the first ones
  *(inferred)*.
- `GUID_SysClock`'s value isn't in those headers, so the clock goes by an
  identifier of Reluva's own.
- `common.unit.directmusic_objects`, on a clock the test moves: a segment
  loaded with its style and collection, heard on its beats, reported and
  stopped at a measure; a MIDI file on General MIDI's instruments and on
  a collection's; a program's notes by message and by buffer, heard at
  their times; and files found, streamed and composed from.
  `common.unit.media_libraries` calls every method.
- **Confidence:** published unless marked.

## Used by

- No engine yet: a host turns it on once its game has been tried with it.
