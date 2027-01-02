# DirectSound

## What it is

`src/emulation/x86/directx/dsound.cpp`: DirectSound, up to DirectX 5's
interfaces and DirectSound 8's, for programs run in the [x86 emulator](README.md), played
through Reluva's mixer. `directx/sound3d.cpp` is DirectSound 3D's model of
where a sound is heard, shared with Need for Speed III's own stand-in.

## What Reluva supports

- **The card:** one, mixing in software: 8 and 16 bits, mono and
  stereo, 100 to 100,000 Hz (`GetCaps`). It has no hardware buffers unless
  an engine offers some (`offerHardware`), for programs that use 3D sound
  only on a card that has them: the first buffers made take them, but those
  that ask for software, and one that insists on hardware fails
  (`DSERR_ALLOCATED`) when none is left. They sound the same.
  `DirectSoundCreate` makes it (also bound by its ordinal, 1), and so does
  `CoCreateInstance`; `DirectSoundEnumerateA` and `W` list it.
- **A3D 1:** on a card an engine says has it (`offerA3d`), Aureal's class
  makes this same object with [A3D's interfaces](a3d.md) added.
- **Buffers** (`IDirectSoundBuffer`): PCM, in the program's memory, which
  it writes between `Lock` and `Unlock` (in two pieces when it wraps round
  the end, from the write cursor or the whole buffer). `Play` once or
  looped, `Stop`, `SetCurrentPosition`; volume, pan and frequency where the
  buffer was made with their controls; `GetStatus`.
  `DuplicateSoundBuffer` shares the sound, which is freed with the last.
- **The play position** follows the process's clock at the buffer's
  frequency, so a program streaming into a buffer, or waiting for one to
  end, sees it move whether or not anything is heard. But while the mixer
  is behind it, by up to a tenth of a second, the program is told the
  mixer's place instead, and its notifications wait for it too: a card's
  play position is where it reads, and a program told the clock's would
  write over what the mixer has still to play, which it would then find
  stale the next time round: most likely why Nightfire's music underran
  on a machine whose draw threads kept the mixer's thread waiting
  *(inferred)*; a mixer held back so in a container underran it the
  same way, with either decoder. The write cursor is
  15 ms ahead of the position while it plays. A buffer played once stops
  at its end.
- **Notifications** (`IDirectSoundNotify`, from a buffer made with
  `DSBCAPS_CTRLPOSITIONNOTIFY`): events set as play reaches their offsets,
  each time round a looping buffer, and when it stops, by `Stop` or at its
  end (`DSBPN_OFFSETSTOP`). Play starting on an offset, or moved past it,
  doesn't set its event *(inferred)*. They are set when a program waits:
  every wait on an event first asks what sets events by the clock
  (`Win32Process::addEventSource`).
- **The primary buffer:** its format (`SetFormat`) and its volume, which
  is the card's. It can be locked, and its samples written, at the
  write-primary cooperative level alone (`DSERR_PRIOLEVELNEEDED`
  otherwise). At that level it is heard in place of the other buffers,
  which are lost until the program takes another level and restores them.
  It is 16384 bytes then, Reluva's choice, as a card makes its own.
- **Property sets:** a hardware 3D buffer has `IDirectSoundPropertySet`
  (DirectX 5's) and `IKsPropertySet` (DirectX 6's). The card's own sets are
  EAX 2.0's; any other is answered `E_NOTIMPL`, as the documentation has it
  for one that isn't supported, and logged once by its GUID.
- **Environments:** 3D buffers reverberate in the one an engine gives
  (`setEnvironment`, [environments.md](../audio/environments.md)), by their
  distance and cone; one with its 3D turned off does as if it were at the
  minimum distance.
- **EAX 2.0** (`eax.h`), by which programs choose the environment
  themselves: the listener's and the source's sets, every property, by
  itself or all at once, now or deferred, to be read and set. An
  environment sets all of the listener's others; its size changes those
  its flags name. A value out of its range is taken as the nearest in it
  *(inferred)*. Nothing reverberates until the program sets something,
  where a card would start in the generic environment *(inferred)*.
- **What's missing of EAX:** 1.0's two property sets, whose identifiers
  aren't known from a source that may be used; and the functions and
  classes of `EAX.DLL`, which gave EAX to cards without it.
- **A program that falls behind:** a card plays what a streamed buffer last
  held again, heard as a stutter. An engine can have it silent instead, and
  count it (`silenceStale`), by blocks of 256 bytes. Of the stale blocks
  with something in them, those of a buffer streamed into (written past
  its size) are the underruns (`Freshness::underruns`); a sound written
  once and played again is stale, but no underrun.
- **Capture:** none, as on a machine with nothing to record from.
  `DirectSoundCaptureEnumerateA` and `W` list no device;
  `DirectSoundCaptureCreate`, and `Initialize` on an object made by
  `CoCreateInstance`, give `DSERR_NODRIVER` *(inferred)*.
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
    were heard as loud far off as near with the other. A buffer made with
    `DSBCAPS_MUTE3DATMAXDISTANCE` is silent past the maximum distance, but
    goes on playing, where the documentation has it stop;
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
  - Notifications can't be set on a buffer while it plays, as the
    documentation has it (`DSERR_INVALIDPARAM` *(inferred)*); with the
    older versions they can.
- **Not stood in for** with DirectSound 8:
  - Effects: `SetFX` finds none (`DSERR_FXUNAVAILABLE`, each
    `DSFXR_UNKNOWN`), and the buffer plays without. Its
    buffers haven't the card's property sets (`IKsPropertySet`,
    `E_NOINTERFACE`), as none is the card's.
  - Recording: no device is listed, and `DirectSoundCaptureCreate`,
    `DirectSoundCaptureCreate8` and `DirectSoundFullDuplexCreate` answer
    `DSERR_NODRIVER`.
  - Sound in more than two channels, 24 bits or floating point
    (`DSERR_BADFORMAT`), and `GetDeviceID`, which ends the run by name.

## How it works

The card's output (`DirectSound::output`) is an `audio::OutputStream` the
engine plays with `Mixer::playOutput`. On the mixer's thread it reads each
playing buffer from the program's memory at its own steady pace, kept to
the play position by the clock: within a tenth of a second it keeps its
pace, beyond that it jumps to the position. What the program is told of
play (`GetCurrentPosition`, `DSBLOCK_FROMWRITECURSOR`, notifications)
goes no further than the mixer's place while it's behind within that
tenth, and has mixed in the last tenth. The buffers' state is shared with the
program's thread under a lock. Once the `DirectSound` object is gone the
output is silent.

Notifications are found wherever the play position is worked out, the
mixer's thread included, but their events are only set on the program's
threads, as one of them waits (`Win32Process::addEventSource`).

## Sources and checks

- **Where the facts come from:** the DirectX 5 documentation and SDK
  headers (`dsound.h`): the interfaces' methods in order, their
  arguments, flags, structures and errors. For DirectSound 8,
  Microsoft's published reference (`IDirectSound8`,
  `IDirectSoundBuffer8`, `DSBCAPS`) and the Windows SDK's `dsound.h`; the
  functions' numbers from its x86 `dsound.lib`. EAX 2.0's identifiers,
  structures, ranges and flags are from Creative's `eax.h` of 8 July 1999,
  as [EAXManagerEAL](https://github.com/senneschall/EAXManagerEAL) keeps
  it; the rules are [environments.md](../audio/environments.md)'s. That a buffer reaching its end
  counts as stopping is from Microsoft's page on
  [DSBPOSITIONNOTIFY](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416819(v=vs.85)).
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
- `common.unit.directsound` ("late mixer") checks the position and a
  notification waiting for a mixer behind the clock, and the clock's
  again once it's ahead or has stopped mixing.
- `common.unit.directsound` checks notifications as the clock moves, and a
  program streaming by waiting on two of them in turn; the primary buffer
  written by the program; the maximum distance; hardware buffers and what
  they leave free; an environment; EAX 2.0's properties, and what's heard
  of them; stale blocks; and capture and the classes.
- `nfs.unit.host` ("sound") makes the calls eacsnd.dll makes, and checks
  each frame of its stream, the silence when it stalls, and a 3D sound and
  its duplicate.
- **Confidence:** published, but what's marked inferred, and the rear's
  muffling, which is Reluva's own.

## Used by

- **`sith`**: Jedi Knight's sound, its cut scenes' through SMACKW32.DLL
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`nfs`**: Need for Speed III's and II SE's sound, through eacsnd.dll,
  on a card with 64 hardware buffers and with stale blocks silent
  ([PLAN.md](../../engines/nfs/games/nfs3/PLAN.md)).
