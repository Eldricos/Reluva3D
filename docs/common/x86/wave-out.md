# Windows wave output

## What it is

`src/emulation/x86/wave_out.cpp` registers WinMM's `waveOut` functions for
an [x86 emulator](README.md) process that uses host threads.

## What Reluva supports

The device accepts mono and stereo PCM at 8 or 16 bits. It supports
format queries, buffer preparation and submission, reset, close, volume,
and completion notifications by function, window message, or event. A
process with no audio output reports that no wave driver is available.

An engine that asks for the rest (`provideAll`) also gets pause and
restart, the position (in bytes, samples or milliseconds), buffers played
over and over between `WHDR_BEGINLOOP` and `WHDR_ENDLOOP`,
`waveOutBreakLoop`, and the volume by the device's number, for every open
device and the next. Pitch and speed can't be changed, and say so.

## How it works

Each write copies the guest buffer to a `SoundQueue` for Reluva's mixer
(`src/emulation/x86/wave_playback.h`, which [16-bit
programs](win16-multimedia.md) use too).
The audio thread consumes the copy. A guest worker observes completed
buffers, clears `WHDR_INQUEUE`, sets `WHDR_DONE` and delivers `WOM_DONE`.
Reset empties the device and returns all pending buffers. The buffers of a
loop are joined into one sound once the last is written, and returned
together at its end.

Miles can suspend the submitting thread from its completion callback.
The callback runs on the guest worker so the submitting thread can
resume. The audio thread never calls into the emulated process.

## Sources and checks

- The WinMM structures and flags follow Microsoft's published `waveOut`
  interface. The Miles call sequence was checked against the English
  retail libraries. [Ultimate Yahtzee audio](../../engines/yahtzee/systems/audio.md)
- `common.unit.windows` checks 8-bit PCM samples, the buffer flags,
  playback and reset completion, and the separate guest callback thread;
  then a loop of two buffers, heard paused, played and left early, the
  position, and the volume.
- **Confidence:** published WinMM interface and confirmed with the English
  Ultimate Yahtzee release.

## Used by

- [Ultimate Yahtzee](../../engines/yahtzee/systems/audio.md), through its
  bundled Miles and Smacker libraries.
