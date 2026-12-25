# PlaySound

## What it is

`src/emulation/x86/play_sound.cpp`: WINMM's `PlaySoundA` and
`sndPlaySoundA`, the simplest way for a program to play a sound, for
programs run in the [x86 emulator](README.md).

## What Reluva supports

- A sound from a file (its `.wav` may be left out), from a `WAVE`
  resource, or from memory, in any kind of file
  `src/audio/decode.h` reads, through the host's wave mixer. A WAVE file
  of MP3 plays only on a machine with the MP3 decoder
  (`MediaLibraries::Machine::mp3Codec`), as Windows plays one through the
  [Audio Compression Manager](acm.md)'s codec; without, it fails.
- One at a time: another stops it, unless `SND_NOSTOP` asks not to; no
  name stops it.
- Waited for, or with `SND_ASYNC` not, and with `SND_LOOP` over and over.
- **Not supported:** the system's sounds (`SND_ALIAS`), and the default
  one Windows plays for a sound that isn't there: nothing plays and the
  function says it failed, as Windows does where it has no default sound.
  Where the process has no host threads, nothing is waited for. Without a
  mixer, sounds are played in silence, as long as they'd take.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of `PlaySound`
  and `sndPlaySound`; the flags' values are the Windows SDK's
  `playsoundapi.h`.
- `common.unit.mci`'s "play sound" case plays a file to its end, leaves
  one playing, is refused another, loops one from memory and stops it. `testPlaySound` and `testPlaySoundWaits`
  (`common.unit.windows_more`) add a resource, a sound whose size is wrong,
  and one waited for in silence. `common.unit.mci`'s "mp3" and "no mp3"
  cases play a WAVE file of MP3 with the decoder, and are refused it
  without. No game that uses it has been tried.
  That `.wav` is added to a name isn't in the documentation *(inferred)*.
- **Confidence:** published.

## Used by

- Every program given [the media libraries](media-libraries.md).
