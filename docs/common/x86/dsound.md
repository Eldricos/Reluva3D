# DirectSound

## What it is

`src/emulation/x86/directx/dsound.cpp`: DirectSound, up to DirectX 5's
interfaces and DirectSound 8's, for programs run in the [x86 emulator](README.md), played
through Reluva's mixer. `directx/sound3d.cpp` is DirectSound 3D's model of
where a sound is heard, shared with Need for Speed III's own stand-in.

## What Reluva supports

- **The card:** one, mixing in software: 8 and 16 bits, mono and
  stereo (more with DirectSound 8, below), 100 to 100,000 Hz (`GetCaps`). It has no hardware buffers unless
  an engine offers some (`offerHardware`), for programs that use 3D sound
  only on a card that has them: the first buffers made take them, but those
  that ask for software, and one that insists on hardware fails
  (`DSERR_ALLOCATED`) when none is left. They sound the same. A player
  can choose another card ([below](#the-card)).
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
  end, sees it move whether or not anything is heard. The write cursor is
  15 ms ahead of it while it plays. A buffer played once stops at its end.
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
  count it (`silenceStale`), by blocks of 256 bytes.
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
    front and back to the card;
  - on headphones (`useHeadphones`, the `sound_3d` setting), no pan:
    each ear hears the sound through [a model of a head](../audio/binaural.md).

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
    hasn't.
  - **The card's GUIDs:** it has one of its own, Reluva's
    (`{2b81caeb-2038-45a2-8543-e2d9d9d5b7bc}`), as a real card has its
    driver's. `DirectSoundEnumerateA` and `W` list "Primary Sound Driver"
    with none, then the card, "Reluva Sound", with its own, as long as the
    callback answers TRUE; without a callback they answer
    `DSERR_INVALIDPARAM`. `GetDeviceID` (also 9 *(inferred)*: the number
    left between the others) gives the card's for `DSDEVID_DefaultPlayback`,
    `DSDEVID_DefaultVoicePlayback` and its own; `DSERR_NODRIVER` for the two
    capture defaults, as there's nothing to record with *(inferred)*; and
    `DSERR_INVALIDPARAM`, the one error documented, for any other GUID or
    a missing pointer. `DirectSoundCreate8` and `DirectSoundCreate`, and
    `Initialize` on an object made by its class, take none, the two playback
    defaults or the card's own, and answer any other `DSERR_NODRIVER`
    *(inferred)*: the documentation lists it among their errors but not
    which for what.
  - **Speakers:** `SetSpeakerConfig` keeps what it's given, for the system
    as Windows XP did, for every device of the process to read back;
    stereo until it's set. It takes a `DSSPEAKER_` configuration (0, direct
    out, to 9, 5.1 surround) in its low byte, and for stereo alone one of
    the four geometries (5, 10, 20 and 180 degrees) in its third
    (`DSSPEAKER_COMBINED`); anything else is `DSERR_INVALIDPARAM`
    *(inferred)*: the documentation lists that error but not what earns it.
    What's set changes nothing heard: the card has two speakers. On Windows
    Vista and later `SetSpeakerConfig` does nothing.
  - **Formats:** a buffer's, and the primary buffer's, can be a
    `WAVEFORMATEX` of PCM in 8 or 16 bits or of floating point
    (`WAVE_FORMAT_IEEE_FLOAT`) in 32, mono or stereo; or a
    `WAVEFORMATEXTENSIBLE` of PCM in 8, 16, 24 or 32 bits, or of floating
    point in 32, with up to 8 channels (Reluva's limit) and as many valid
    bits as its container or fewer. More channels or bits in a
    `WAVEFORMATEX` alone, another subtype, or more valid bits than the
    container are `DSERR_BADFORMAT`. That `WAVEFORMATEX` can't carry more
    than two channels or bits than 16 is the documentation's; that
    floating point in it is mono or stereo too is *(guessed)*. `GetFormat`
    gives an extensible format back whole, 40 bytes, and needs room for
    them (`DSERR_INVALIDPARAM`).
  - **More than two channels on two speakers** (Reluva's own, as a stereo
    card's mix of them isn't documented): front left and right as they are;
    the centres (front, back, top) at -3 dB in both; the others at -3 dB on
    their side; the low-frequency channel left out. Channels take the
    speakers of `dwChannelMask` in order, the lowest bit first; those past
    its bits aren't heard, as the documentation has a mixer do. A mask of
    0 takes the positions in their order, as many as there are channels
    (six are 5.1), where the documentation makes it "direct out", channel
    by channel to the device's outputs. One channel is heard in both
    speakers, whatever its mask. More bits are heard finer than 16 would
    (24 and 32 by their top bits, as 20 valid bits are in theirs), and
    floating point's -1 to 1 is the whole range, clipped beyond it.
  - Refused, as the documentation has it: `DSBCAPS_LOCHARDWARE`
    (`DSERR_CONTROLUNAVAIL`), `DSBCAPS_CTRLFX` under 150 ms
    (`DSERR_BUFFERTOOSMALL`) or duplicated (`DSERR_INVALIDCALL`), and
    `DSBCAPS_CTRL3D` in stereo or with `DSBCAPS_CTRLPAN`
    (`DSERR_INVALIDPARAM` *(inferred)*: which error isn't said).
  - A 3D algorithm by a head's response is answered with
    `DS_NO_VIRTUALIZATION`: the speakers are panned instead, or the
    ears placed by a model of a head where the player chose headphones.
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
  - A card's speakers beyond two: what's set is kept, and the card mixes
    to stereo all the same.

### The card

*Sound Card* (`sound_card`; `-sound-card` to the hosts' run tools), under
Advanced for the games a `HostedMachine` is given to, is what
`DirectSound::useCard` tells the program of: the rates `GetCaps` gives
for secondary buffers, how many buffers the card mixes itself and how
many of those may be 3D, and whether it has EAX's property sets and
Aureal's A3D. A game may choose its 3D sound or its effects by them;
each is mixed by Reluva all the same, and heard as before. Reluva's
Usual (`generic`) is the card above. How a game plays with another
hasn't been tried.

| Card (`sound_card`) | Rates (Hz) | Mixed by the card | Of them 3D | EAX | A3D |
|---|---|---|---|---|---|
| Creative Sound Blaster 16 (`sb16`) | 5,000 to 44,100 | 0 | 0 | no | no |
| Creative Sound Blaster Live! (`live`) | 4,000 to 48,000 | 64 | 32 | 1.0 and 2.0 | no |
| Aureal Vortex 2 (`vortex2`) | 4,000 to 48,000 | 92 | 76 | no | 1 |

- **The Sound Blaster 16:** an ISA card whose DSP plays one stream, so
  DirectSound mixes every buffer in software *(inferred)*. Its rates,
  up to CD audio's 44,100 Hz, are *(inferred)*: not checked against
  Creative's documents here.
- **The Live!:** its 32 3D streams are a 1998 review's
  ([combatsim.com][live-review]) *(published)*, from one source only;
  its 64 mixed are its chip's 64 voices, taken as buffers
  *(guessed)*. Its chip took EAX 1.0 and 2.0 in hardware
  ([Wikipedia][live]) *(published)*. Its rates are *(guessed)*: the chip
  ran at 48,000 Hz.
- **The Vortex 2:** 92 DirectSound streams, 76 of them 3D, are
  AnandTech's review of a Vortex 2 card ([AnandTech][vortex-review])
  *(published)*. That its drivers offered no EAX is *(guessed)*; A3D
  is Aureal's own, through DirectSound's class (`offerA3d`). Its rates
  are *(guessed)*.
- **Free buffers:** `GetCaps` gives those left, of each kind; a 3D buffer
  in hardware takes one of each, any other only a mixing one, and none
  is left for a 3D one once the 3D ones are taken, though mixing ones
  are.
- **EAX without it:** the 3D buffers' property sets answer
  `E_NOTIMPL` for EAX's sets, as for any set the card hasn't.

[live-review]: https://combatsim.com/memb123/archive/htm/htm_arc4/sblive.htm
[live]: https://en.wikipedia.org/wiki/Sound_Blaster_Live!
[vortex-review]: https://www.anandtech.com/show/321

## How it works

The card's output (`DirectSound::output`) is an `audio::OutputStream` the
engine plays with `Mixer::playOutput`. On the mixer's thread it reads each
playing buffer from the program's memory at its own steady pace, kept to
the play position: within a tenth of a second it keeps its pace, beyond
that it jumps to the position. Between a buffer's samples it takes the
one before, unless the player chose a line or a curve
([mixer.md](../audio/mixer.md): *Resampling*); a looping buffer's
neighbours go round it, another's ends are held. The buffers' state is shared with the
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
  functions' numbers from its x86 `dsound.lib`. Its pages on
  [GetDeviceID](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee417724(v=vs.85)),
  [DirectSoundCreate8](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416762(v=vs.85)),
  [DirectSoundEnumerate](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416763(v=vs.85)),
  [SetSpeakerConfig](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee418050(v=vs.85))
  and [GetSpeakerConfig](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee418045(v=vs.85))
  give the arguments, the names and the errors; the values of the
  `DSDEVID_` GUIDs, the `DSSPEAKER_` constants, `WAVE_FORMAT_IEEE_FLOAT`
  and `KSDATAFORMAT_SUBTYPE_IEEE_FLOAT` are from Microsoft's Win32
  metadata as [windows-rs](https://github.com/microsoft/windows-rs)
  publishes it. Where `DSSPEAKER_COMBINED` puts the geometry (the third
  byte) is from the SDK's `dsound.h` *(inferred)*: no page fetched gives
  the macro. The formats are from Microsoft's pages on
  [WAVEFORMATEX](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/ns-mmeapi-waveformatex),
  [WAVEFORMATEXTENSIBLE](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ksmedia/ns-ksmedia-waveformatextensible)
  (the speakers' bits and order, the valid bits at the top of their
  container, channels past the mask ignored, a mask of 0 as direct out)
  and [extensible formats](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/extensible-wave-format-descriptors)
  (`WAVEFORMATEX` adequate only for mono and stereo, of 8 or 16 bits). EAX 2.0's identifiers,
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
- `common.unit.directsound` checks notifications as the clock moves, and a
  program streaming by waiting on two of them in turn; the primary buffer
  written by the program; the maximum distance; hardware buffers and what
  they leave free; an environment; EAX 2.0's properties, and what's heard
  of them; stale blocks; and capture and the classes. With DirectSound 8:
  `GetDeviceID` for each GUID, the cards listed, which GUIDs make one; the
  speakers set, read back and refused; buffers of 24 and 32 bits, floating
  point and three and six channels made, their formats read back and their
  sound on each speaker; the formats refused, and without DirectSound 8
  all as before; and stale blocks of 24 bits.
- `nfs.unit.host` ("sound") makes the calls eacsnd.dll makes, and checks
  each frame of its stream, the silence when it stalls, and a 3D sound and
  its duplicate.
- **Confidence:** published, but what's marked inferred or guessed, and
  the rear's muffling, the card's GUID and name, and how more than two
  channels are heard, which are Reluva's own.

## Used by

- **`sith`**: Jedi Knight's sound, its cut scenes' through SMACKW32.DLL
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`nfs`**: Need for Speed III's and II SE's sound, through eacsnd.dll,
  on a card with 64 hardware buffers and with stale blocks silent
  ([PLAN.md](../../engines/nfs/games/nfs3/PLAN.md)).
