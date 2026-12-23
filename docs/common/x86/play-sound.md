# PlaySound

## What it is

`src/emulation/x86/play_sound.cpp`: WINMM's `PlaySoundA` and
`sndPlaySoundA`, the simplest way for a program to play a sound, for
programs run in the [x86 emulator](README.md).

## What Reluva supports

- A sound from a file (its `.wav` may be left out), from a `WAVE`
  resource, or from memory, in any kind of file
  `src/audio/decode.h` reads, through the host's wave mixer.
- One at a time: another stops it, unless `SND_NOSTOP` asks not to; no
  name stops it.
- Waited for, or with `SND_ASYNC` not, and with `SND_LOOP` over and over.
- **Not supported:** the system's sounds (`SND_ALIAS`), and the default
  one Windows plays for a sound that isn't there: nothing plays and the
  function says it failed, as Windows does where it has no default sound.
  Where the process has no host threads, nothing is waited for.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of `PlaySound`
  and `sndPlaySound`; the flags' values are the Windows SDK's
  `playsoundapi.h`.
- `common.unit.mci`'s "play sound" case plays a file to its end, leaves
  one playing, is refused another, loops one from memory and stops it. A
  resource isn't tested, and no game that uses it has been tried.
- **Confidence:** published.

## Used by

- Every program given [the media libraries](media-libraries.md).
