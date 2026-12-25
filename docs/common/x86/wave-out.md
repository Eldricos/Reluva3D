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

**The wave mapper** (`WAVE_MAPPER`, or a device with `WAVE_MAPPED`) takes
PCM alone too, unless the machine's mapper goes through the
[Audio Compression Manager](acm.md)'s codecs
(`MediaLibraries::Machine::waveMapper`), as Windows' does. It then takes,
and with `WAVE_FORMAT_QUERY` says it takes, Microsoft and IMA ADPCM, and
MP3 on a machine with its decoder (`Machine::mp3Codec`), and decodes each
buffer as it's written. `WAVE_FORMAT_DIRECT` asks it not to: PCM alone
again. The device itself, by its number, takes PCM alone, as a sound card's
driver does.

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

A buffer of ADPCM is decoded by itself, as its blocks are. MP3's frames
run across buffers, so the device keeps an [MP3 stream](../audio/mp3.md)
from one to the next: a buffer plays what its frames finish, and the part
of a frame it ends in plays with the next. A reset starts the stream
again. Of a decoded format, the position in milliseconds and samples is
the PCM's played; in bytes, it's the source's bytes a second's share of
that time, as a program counts the bytes it has written *(inferred)*.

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
  follows the position; `common.unit.mixer` checks the queue's loops. Its
  "mp3" case has the mapper play IMA ADPCM, and the test tone's MP3 in
  three buffers cut inside frames, every sample of it, with the position in
  the source's bytes; the device by number refuses it, and so does the
  mapper asked for the format direct. "no mp3" checks the mapper refuses
  both on a machine without.
- The flags' values (`WAVE_MAPPED` 4, `WAVE_FORMAT_DIRECT` 8) are the
  Windows SDK's `mmeapi.h`, as Microsoft's Win32 metadata gives them
  (microsoft/windows-rs, `Win32/Media/Audio`); what they do is Microsoft's `waveOutOpen`
  documentation, whose `WAVE_FORMAT_DIRECT` ("the ACM driver does not
  perform conversions") is where the mapper's conversion through the Audio
  Compression Manager comes from. That a device opened by number converts
  nothing is inferred from it *(inferred)*.
- **Confidence:** published WinMM interface and confirmed with the English
  Ultimate Yahtzee release.

## Used by

- [Ultimate Yahtzee](../../engines/yahtzee/systems/audio.md), through its
  bundled Miles and Smacker libraries.
