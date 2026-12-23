# Windows wave output

## What it is

`src/emulation/x86/wave_out.cpp` registers WinMM's `waveOut` functions for
an [x86 emulator](README.md) process that uses host threads.

## What Reluva supports

The device accepts mono and stereo PCM at 8 or 16 bits. It supports
format queries, buffer preparation and submission, pause and restart,
reset, close, volume, and completion notifications by function, window
message, or event. A process with no audio output reports that no wave
driver is available.

## How it works

Each write copies the guest buffer to a `SoundQueue` for Reluva's mixer.
The audio thread consumes the copy. A guest worker observes completed
buffers, clears `WHDR_INQUEUE`, sets `WHDR_DONE` and delivers `WOM_DONE`.
Reset empties the device and returns all pending buffers. Pause holds
the device's sound in the mixer where it is, its buffers still queued,
until restart lets it go.

Miles can suspend the submitting thread from its completion callback.
The callback runs on the guest worker so the submitting thread can
resume. The audio thread never calls into the emulated process.

## Sources and checks

- The WinMM structures and flags follow Microsoft's published `waveOut`
  interface. The Miles call sequence was checked against the English
  retail libraries. [Ultimate Yahtzee audio](../../engines/yahtzee/systems/audio.md)
- `common.unit.windows` checks 8-bit PCM samples, the buffer flags, a
  pause and restart, playback and reset completion, and the separate
  guest callback thread.
- **Confidence:** published WinMM interface and confirmed with the English
  Ultimate Yahtzee release.

## Used by

- [Ultimate Yahtzee](../../engines/yahtzee/systems/audio.md), through its
  bundled Miles and Smacker libraries.
- [Phantom of the Knight](../../engines/terraglyph/systems/running.md),
  through its Bink library.
