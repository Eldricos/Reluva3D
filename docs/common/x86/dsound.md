# DirectSound

## What it is

`src/emulation/x86/directx/dsound.cpp`: DirectSound, up to DirectX 5's
interfaces, for programs run in the [x86 emulator](README.md), played
through Reluva's mixer. `directx/sound3d.cpp` is DirectSound 3D's model of
where a sound is heard, shared with Need for Speed III's own stand-in.

## What Reluva supports

- **The card:** one, mixing in software: 8 and 16 bits, mono and
  stereo, 100 to 100,000 Hz (`GetCaps`), no hardware buffers.
  `DirectSoundCreate` makes it, imported by name or as DSOUND.DLL's
  ordinal 1 (Battleship: Surface Thunder's); `DirectSoundEnumerateA`
  lists it.
- **Buffers** (`IDirectSoundBuffer`): PCM, in the program's memory, which
  it writes between `Lock` and `Unlock` (in two pieces when it wraps round
  the end, from the write cursor or the whole buffer). `Play` once or
  looped, `Stop`, `SetCurrentPosition`; volume, pan and frequency where the
  buffer was made with their controls; `GetStatus`.
  `DuplicateSoundBuffer` shares the sound, which is freed with the last.
- **The play position** follows the process's clock at the buffer's
  frequency, so a program streaming into a buffer, or waiting for one to
  end, sees it move whether or not anything is heard. The write cursor is
  15 ms ahead of it while it plays. A buffer played once stops at its end.
- **Position notifications** (`IDirectSoundNotify`, from a buffer made
  with `DSBCAPS_CTRLPOSITIONNOTIFY`), set while it's stopped: an event is
  set each time the play position passes its offset, on every time round
  a looping buffer, and a `DSBPN_OFFSETSTOP` one each time the buffer
  stops, by `Stop` or at its end. With host threads (`signalEventEach`):
  a wait asks whether it's due by the clock, so a thread waiting on them
  wakes as the sound plays on. Passed more than once between two waits,
  an event is set once, as an event set twice is. A jump of the position
  (`SetCurrentPosition`) sets none of those it jumps over *(inferred)*:
  the documentation doesn't say.
- **The primary buffer:** its format (`SetFormat`) and its volume, which
  is the card's; it can't be locked (`DSERR_PRIOLEVELNEEDED`), its mix
  isn't the program's to write.
- **3D** (`IDirectSound3DBuffer` from a buffer made with
  `DSBCAPS_CTRL3D`, `IDirectSound3DListener` from the primary buffer):
  positions, velocities, cones, distances, modes, the listener's
  orientation and factors, each now or deferred (`DS3D_DEFERRED`) until
  `CommitDeferredSettings`. How a source is heard is `sound3d.h`'s model,
  from DirectSound's documentation:
  - distance: full volume up to the minimum distance; past it,
    min / (min + rolloff * (d - min)), no quieter than at the maximum
    distance. An engine can choose (min / d) to the power of the rolloff
    instead (`setRolloff`, `Rolloff::kPower`): each doubling of the
    distance 6 dB times the rolloff. The documentation says only that a
    rolloff of 2 is twice the real world's fall, and the two agree at 1.
    LEGO Island uses the steeper one: its bricks' chirps, at rolloff 3,
    were heard as loud far off as near with the other;
  - the cone's outside volume, in decibels linearly between its angles;
  - pan: the nearer speaker gets it all, the farther one turned down by
    up to 20 dB for a sound straight to one side;
  - Doppler from the velocities along the line, within half to twice the
    frequency;
  - behind the listener, 3 dB down and muffled (a low-pass from 20 kHz
    beside to 4 kHz straight behind): Reluva's own, as DirectSound leaves
    front and back to the card.

## How it works

The card's output (`DirectSound::output`) is an `audio::OutputStream` the
engine plays with `Mixer::playOutput`. On the mixer's thread it reads each
playing buffer from the program's memory at its own steady pace, kept to
the play position: within a tenth of a second it keeps its pace, beyond
that it jumps to the position. The buffers' state is shared with the
program's thread under a lock. Once the `DirectSound` object is gone the
output is silent.

## Sources and checks

- **Where the facts come from:** the DirectX 5 documentation and SDK
  headers (`dsound.h`): the interfaces' methods in order, their
  arguments, flags, structures and errors.
- `testDirectSound` (`common.unit.windows`) streams into a looping buffer
  for two seconds as SMACKW32 does, a quarter at a time behind the play
  position, and checks every frame comes out once and in order; then
  places a 3D buffer to the listener's right and, by a deferred
  setting committed, to its left, and checks each speaker's level.
  `testSound3d` checks the model: distance, pan, cone, the listener's
  turn, head-relative and disabled modes, Doppler and the rear.
  `testDirectSoundNotify` checks the notifications: an offset's event set
  once a lap and taken by a wait, the stop's at `Stop` and at a buffer's
  end, and the interface only on a buffer made for it.
- **Notifications:** the DirectX 6 documentation of `IDirectSoundNotify`
  and `DSBPOSITIONNOTIFY`; Battleship: Surface Thunder's music thread,
  which waits on eight offsets and the stop, plays through them.
- **Confidence:** published, but the rear's muffling, which is Reluva's
  own.

## Used by

- **`sith`**: Jedi Knight's sound, its cut scenes' through SMACKW32.DLL
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`nfs`**: Need for Speed III uses the 3D model in its own DirectSound
  stand-in ([PLAN.md](../../engines/nfs/games/nfs3/PLAN.md)).
- **`surfacethunder`**: Battleship: Surface Thunder's sound and its
  movies' ([running.md](../../engines/surfacethunder/systems/running.md)).
