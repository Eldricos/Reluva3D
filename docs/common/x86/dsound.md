# DirectSound

## What it is

`src/emulation/x86/directx/dsound.cpp`: DirectSound, up to DirectX 5's
interfaces and DirectSound 8's, for programs run in the [x86 emulator](README.md), played
through Reluva's mixer. `directx/sound3d.cpp` is DirectSound 3D's model of
where a sound is heard, shared with Need for Speed III's own stand-in.

## What Reluva supports

- **The card:** one, mixing in software: 8 and 16 bits, mono and
  stereo, 100 to 100,000 Hz (`GetCaps`), no hardware buffers.
  `DirectSoundCreate` makes it (also bound by its ordinal, 1); `DirectSoundEnumerateA` lists it.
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

- **DirectSound 8**, for an engine that asks for it
  (`DirectSound::provideVersion8`): it isn't always there, as its
  interfaces take room in the program's memory, which would move what the
  programs hosted without it have in their tests' records.
  - `DirectSoundCreate8`, or its class through `CoCreateInstance` (then
    to be initialized, `DSERR_UNINITIALIZED` until it is), gives an
    `IDirectSound8`; the older class is there too. DSOUND's functions are
    provided by number as well as by name, as the SDK's import library
    binds them (`DirectSoundCreate8` is 11). `VerifyCertification` says
    the driver isn't certified, Reluva's choice.
  - A secondary buffer of its has `IDirectSoundBuffer8`, the primary one
    hasn't. Its format can be a `WAVEFORMATEXTENSIBLE` of PCM.
  - Refused, as the documentation has it: `DSBCAPS_LOCHARDWARE`
    (`DSERR_CONTROLUNAVAIL`), `DSBCAPS_CTRLFX` under 150 ms
    (`DSERR_BUFFERTOOSMALL`) or duplicated (`DSERR_INVALIDCALL`), and
    `DSBCAPS_CTRL3D` in stereo or with `DSBCAPS_CTRLPAN`
    (`DSERR_INVALIDPARAM` *(inferred)*: which error isn't said).
  - A 3D algorithm by a head's response is answered with
    `DS_NO_VIRTUALIZATION`: the speakers are panned instead.
  - `DSBCAPS_LOCDEFER` buffers get a software voice as they play or by
    `AcquireResources`; others can't be given `Play`'s voice flags or a
    priority. A hardware voice asked of `Play` answers
    `DSERR_INVALIDCALL` *(inferred)*.
  - `DSBCAPS_MUTE3DATMAXDISTANCE`: nothing is heard past the maximum
    distance.
- **Position notifications** (`IDirectSoundNotify`, from a buffer made
  with `DSBCAPS_CTRLPOSITIONNOTIFY`), with DirectSound 8 there, for the
  older buffers too: an event is set as the play position reaches its
  offset, each time round, or for `DSBPN_OFFSETSTOP` when the buffer stops
  or ends. An offset where playing starts is reached only when it's come
  to again *(inferred)*. Setting them while the buffer plays, which isn't
  allowed, answers `DSERR_INVALIDPARAM` *(inferred)*.
- **Not stood in for:**
  - Effects: `SetFX` finds none (`DSERR_FXUNAVAILABLE`, each
    `DSFXR_UNKNOWN`), and the buffer plays without. EAX
    (`IKsPropertySet`) isn't there either (`E_NOINTERFACE`).
  - Recording: no device is listed, and `DirectSoundCaptureCreate`,
    `DirectSoundCaptureCreate8` and `DirectSoundFullDuplexCreate` answer
    `DSERR_NODRIVER`.
  - Sound in more than two channels, 24 bits or floating point
    (`DSERR_BADFORMAT`), and `GetDeviceID`, which ends the run by name.

## How it works

The card's output (`DirectSound::output`) is an `audio::OutputStream` the
engine plays with `Mixer::playOutput`. On the mixer's thread it reads each
playing buffer from the program's memory at its own steady pace, kept to
the play position: within a tenth of a second it keeps its pace, beyond
that it jumps to the position. The buffers' state is shared with the
program's thread under a lock. Once the `DirectSound` object is gone the
output is silent.

Notifications are found wherever the play position is worked out, the
mixer's thread included, but their events are only set on the program's
threads: a wait that finds its event not set has them set first
(`Win32Process::eventSources`).

## Sources and checks

- **Where the facts come from:** the DirectX 5 documentation and SDK
  headers (`dsound.h`): the interfaces' methods in order, their
  arguments, flags, structures and errors. For DirectSound 8 and
  notifications, Microsoft's published reference (`IDirectSound8`,
  `IDirectSoundBuffer8`, `IDirectSoundNotify8`, `DSBCAPS`) and the Windows
  SDK's `dsound.h`; the functions' numbers from its x86 `dsound.lib`.
- `testDirectSound` (`common.unit.windows`) streams into a looping buffer
  for two seconds as SMACKW32 does, a quarter at a time behind the play
  position, and checks every frame comes out once and in order; then
  places a 3D buffer to the listener's right and, by a deferred
  setting committed, to its left, and checks each speaker's level.
  `testSound3d` checks the model: distance, pan, cone, the listener's
  turn, head-relative and disabled modes, Doppler and the rear.
  `testDirectSound8` checks DirectSound 8's: every way to make it, what
  it refuses, effects not found, deferred voices, notifications (passed,
  round the loop, stopped, ended, replaced) and the mute past the maximum
  distance; `testDirectSoundNotifyWait` that they wake a waiting thread at
  the right moment. No game has run on it yet.
- **Confidence:** published, but the rear's muffling, which is Reluva's
  own.

## Used by

- **`sith`**: Jedi Knight's sound, its cut scenes' through SMACKW32.DLL
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`nfs`**: Need for Speed III uses the 3D model in its own DirectSound
  stand-in ([PLAN.md](../../engines/nfs/games/nfs3/PLAN.md)).
