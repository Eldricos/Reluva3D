# PlaySound

## What it is

`src/emulation/x86/play_sound.cpp` (`x86::SoundPlayer`): WINMM's
`sndPlaySoundA` and `PlaySoundA`, the simplest way for a program to play a
sound, for the [x86 emulator](README.md). An engine makes one, before the
program is loaded, for a game that calls them.

## What Reluva supports

- **Where the sound is:** a [WAV file](../audio/wav.md) found through
  `mapPath` (`.wav` added to a name with no extension), one in the
  program's memory (`SND_MEMORY`), or one of its resources, of the type
  "WAVE" (`SND_RESOURCE`).
- **How it plays:** one at a time, a new one taking the place of the last
  unless `SND_NOSTOP` says not to; over and over with `SND_LOOP` and
  `SND_ASYNC`; stopped by a call with no name. Its volume is that of
  effects.
- **Without `SND_ASYNC`** the call returns at the sound's end, for a
  process with host threads. Without them it returns at once, and the sound
  plays on.
- **Not supported:** the system's own sounds: a call for one by its name
  (`SND_ALIAS`) fails, and a sound that isn't found leaves silence, not
  the default beep.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of
  [`PlaySound`](https://learn.microsoft.com/en-us/previous-versions/dd743680(v=vs.85)),
  and the flags' numbers from its `windows-sys` bindings.
  That `.wav` is added to a name isn't there *(inferred)*.
- `testPlaySound` (`common.unit.windows_more`) plays a sound of its own
  from a file, from memory and from a resource, checking what's heard: once,
  looped, refused, stopped and waited for; and one whose size is wrong.
- **Confidence:** published.

## Used by

- No engine yet.
