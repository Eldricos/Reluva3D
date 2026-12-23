# MCI

## What it is

`src/emulation/x86/mci.cpp` and `mci_string.cpp`: Windows' Media Control
Interface, by which a program plays a file or a disc without knowing how:
it opens a device, and tells it to play, by a message (`mciSendCommandA`)
or in words (`mciSendStringA`, "play intro.avi wait"). For programs run in
the [x86 emulator](README.md).

## What Reluva supports

- **Devices:**
  - `cdaudio`: the CD's tracks, played by [cdaudio.md](cdaudio.md)'s
    drive.
  - `waveaudio`: a sound file of any kind `src/audio/decode.h`
    reads, through the host's wave mixer.
  - `sequencer`: Standard MIDI Files on the synthesizer of
    [general-midi.md](../audio/general-midi.md), through the host's MIDI
    mixer; its division type and its tempo there and then.
  - `avivideo` (also by the name of its kind, `digitalvideo`): the movies
    of [avi.md](../video/avi.md), with their sound, in a window it makes
    or one the program gives, whole or stretched to a place in it.
- **Opening:** by a kind's name or number, by a file (its extension
  chooses: `.wav`, `.mid`, `.rmi`, `.avi`), or both (`waveaudio!a.wav`),
  with an alias. The CD may be open more than once at the same time; a
  file, once.
- **Commands:** open, close, play (from, to, repeat for a movie), stop,
  pause, resume, seek, set (time format, sound on and off), status,
  capability, info, sysinfo, cue; and for a movie window, put, where,
  step, update, realize and setaudio (its volume). All devices at once can be
  closed, stopped, paused and resumed.
- **Time formats:** milliseconds for all, and samples and bytes (waves),
  frames (movies), song pointer and SMPTE (MIDI), MSF and TMSF (CD).
- **In words:** the same commands, with quoted names; a file or a kind
  that isn't open is opened for the one command (play, status, capability
  and info), for as long as it plays.
- **Being told:** `notify` posts `MM_MCINOTIFY` to the program's window
  when a play has ended by itself, was stopped or replaced, or had its
  place taken by another; for other commands, at once. `wait` returns
  when the play has ended.
- **Other functions:** `mciGetDeviceIDA`, `mciGetErrorStringA` (in
  Reluva's words) and `mciExecute`.
- **Not supported:** recording, and `waveaudio` without a file; playing
  backwards; part of a movie's picture (`put source`); a play waited for
  where the process has no host threads (it returns at once); one
  channel turned off alone (both stay as they are); other devices.

## How it works

Where a device is follows the process's clock, heard or not. A thread of
the process ([midi-out.md](midi-out.md)'s kind) draws a movie's frames
as they come due and ends plays on time, so the program needn't ask.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of MCI (the
  commands, their strings, `MM_MCINOTIFY` and its reasons), and the
  numbers in the Windows SDK's `mciapi.h` and `digitalv.h`.
- What the documentation leaves open, and is chosen here: that
  `waveaudio` starts in milliseconds *(inferred)*, a movie in frames
  *(inferred)*, that a movie that has ended plays again from its start
  *(inferred)*, and that its volume is out of 1000 *(inferred)*.
- `common.unit.mci` opens each kind of device and plays it on a clock of
  its own: what's heard, the frames drawn and when, each reason to
  notify, positions in every time format, and the errors.
  `common.unit.windows` drives the CD as Jedi Knight does.
- No game that uses more than the CD has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given
  [the media libraries](media-libraries.md); the sequencer only where
  the host has turned MIDI on, which none does yet.
