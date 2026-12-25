# MCI

## What it is

`src/emulation/x86/mci.cpp` (`x86::Mci`): Windows' Media Control
Interface, for programs in the [x86 emulator](README.md): devices opened
and played by commands, as numbers (`mciSendCommandA`) or as words
(`mciSendStringA`: "play intro.avi wait").

## What Reluva supports

| Device | Plays | Time formats |
|---|---|---|
| `waveaudio` | Sound files of any kind `src/audio/decode.h` reads (`.wav`) | Milliseconds, HMS, MSF, bytes, samples |
| `sequencer` | MIDI files (`.mid`, `.rmi`), on [General MIDI instruments](../audio/general-midi.md) the host gives, else on a [synthesizer](../audio/midi.md) it makes, else the [FM one](../audio/fm.md) | Song pointers (sixteenth notes, the first set), SMPTE time, milliseconds, HMS, MSF |
| `avivideo`, `digitalvideo` | [AVI files](../video/avi.md) (`.avi`) | Frames (the first set), milliseconds, HMS, MSF |
| `cdaudio` | The engine's [CD audio](cdaudio.md), if it gives one | As there |

- **Commands for all:** open, close, play (from, to), stop, pause,
  resume, seek, set, status, capability, info and sysinfo. A device is
  opened by its kind, or by the file's extension, and named by an alias.
  "all" closes, stops, pauses, resumes or plays every one.
- **`avivideo`'s own:** window (another window, how it's shown, its
  title), put and where (source and destination), step, setaudio's
  volume, update, a speed, and playing over and over. Its own window is a
  pop-up the movie's size unless a style is given, shown as it first
  plays.
- **`sequencer`'s own:** the tempo, set and asked. A file written twice
  over for the MIDI Mapper plays its part for extended synthesizers.
- **Playing without opening:** "play tone.wav" opens the file and closes
  it at its end; status, capability and info open one for as long as they
  take. Other commands need it open.
- **MP3:** a WAVE file of MP3 opens on `waveaudio`, and a film's sound in
  MP3 is heard, only on a machine with the MP3 decoder
  (`MediaLibraries::Machine::mp3Codec`); without, the file is refused as
  one it can't read, and the film plays silent. A 16-bit program's MCI
  never has it, as Windows 3.1 had no such codec.
- **Volume:** besides setaudio's, the wave, MIDI and CD lines' of the
  [mixer functions](mixer-device.md) hold.
- **Other functions:** `mciGetDeviceIDA`, `mciGetErrorStringA` and
  `mciExecute`, which shows a message box for an error.
- **Notify:** MM_MCINOTIFY is posted when a play ends (successful), is
  stopped, sought or closed (aborted), or gives way to another
  (superseded); at once for other commands. **Wait:** a play returns at
  its end.
- **Errors** have MCI's numbers. The texts of `mciGetErrorStringA` are
  Reluva's own words.
- **Not supported:** recording and saving; playing in full screen, which
  plays in the window; movies played backwards; palettes (realize does
  nothing); one channel turned off alone; `mciSetYieldProc`.

## How it works

Each device is at the place the process's clock has reached, as
[CD audio](cdaudio.md) is, and the mixer plays along: a program that waits
for an end sees it on time, heard or not. With host threads, a thread of
the process's own draws a movie's frames as they fall due and posts what's
to be told. Without, the engine calls `Mci::update` for that, each frame,
and "wait" doesn't wait. A movie's window is drawn again when it's
uncovered.

`mciSendStringA` turns its words into the numbers and parameters
`mciSendCommandA` takes, by a table of each command's words
(`src/emulation/x86/mci_command.cpp`), and the answer into words.

The core knows a program only through `mci::Host`
(`src/emulation/x86/mci_device.h`): its memory, clock, windows and files.
`src/emulation/x86/mci_win32.cpp` is that for 32-bit programs, and
[MMSYSTEM](win16-multimedia.md) for 16-bit ones.

## Sources and checks

- **Where the facts come from:** Microsoft's multimedia documentation: the
  command strings, structures and messages; the numbers from its
  `windows-sys` bindings.
- `testMci` (`common.unit.windows_more`) opens, plays, pauses, seeks and
  asks about a sound, a song, a CD and a movie by a clock it sets, checking
  what's heard, the pictures drawn and what a window is told; and what's
  wrong with bad commands. `testMciThreads` waits, and is told, by threads.
- That a play from the end ends at once, and a pause keeps what's to be
  told, is *(inferred)*; so is that a movie played again after its end
  starts over.
- `common.unit.mci` opens each kind of device and plays it on a clock of
  its own: each reason to notify, positions in every time format, and the
  errors; its "mp3" and "no mp3" cases open a WAVE file of MP3 and play a
  film with MP3 sound, heard with the decoder and not without.
  `common.unit.windows` drives the CD as Jedi Knight does.
- No 32-bit game that uses more than the CD has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md); the
  sequencer only where the host has turned MIDI on, which none does yet.
- [Sound for 16-bit programs](win16-multimedia.md).
- **`simant`**: SimAnt's music, through
  [MMSYSTEM](win16-multimedia.md).
