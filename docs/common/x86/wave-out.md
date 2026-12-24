# Windows wave output

## What it is

`src/emulation/x86/wave_out.cpp` registers WinMM's `waveOut` functions for
an [x86 emulator](README.md) process that uses host threads.

## What Reluva supports

The device accepts mono and stereo PCM at 8 or 16 bits. It supports
format queries, buffer preparation and submission, pause and restart,
buffers played in a loop, the position (in milliseconds, samples or bytes),
reset, close, volume (of the [wave line](mixer-device.md)), and completion
notifications by function, window message, or event. A process with no
audio output reports that no wave driver is available. Changing the pitch
or the playback rate isn't supported, as `waveOutGetDevCaps` says.

There is no device to record with: `waveInGetNumDevs` finds none.
A device paused when it's reset plays on *(inferred)*.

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
- `common.unit.mci`'s "wave out" case pauses, loops, breaks the loop and
  follows the position; `common.unit.mixer` checks the queue's loops.
- **Confidence:** published WinMM interface and confirmed with the English
  Ultimate Yahtzee release.

## Used by

- [Ultimate Yahtzee](../../engines/yahtzee/systems/audio.md), through its
  bundled Miles and Smacker libraries.
