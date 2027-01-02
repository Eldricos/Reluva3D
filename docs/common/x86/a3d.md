# Aureal A3D

## What it is

Aureal's 3D sound API, for programs run in the [x86 emulator](README.md),
played through Reluva's mixer. No current machine has an A3D card. In
`src/emulation/x86/`: `a3d.cpp` (the objects), `a3d_interfaces.cpp` (their
methods), `a3d_geometry.cpp` (the polygons) and `a3d_echoes.cpp` (the
sound of reflections).

## What Reluva supports

- A3D 2 and 3, from the class `A3dApi`: `IA3d3` to `IA3d5`, each with the
  one before's methods first, `IA3dGeom` and `IA3dGeom2`, `IA3dSource` and
  `IA3dSource2` (which has eleven methods by new names in the same places),
  `IA3dListener`, `IA3dList` and `IA3dMaterial`. A source is made with the
  interface of its A3D object's version, and gives the other when asked.
- A3D 1, whose class makes a [DirectSound](dsound.md) object with `IA3d` and
  `IA3d2` too, there on a machine with both: its 3D buffers are heard as
  DirectSound's are. The resource manager's mode, the output's and the
  absorption of high frequencies are kept and not heard: Aureal's documents
  say how to change how much the air takes off, and not how much that is.
- Sources hold their wave data (PCM, 8 or 16 bits, mono or stereo) in
  the program's memory. The program fills it through `Lock` and
  `Unlock`.
- `LoadWaveFile` reads a WAVE file of PCM; a compressed one fails.
- A playing source's position follows the process's clock (`milliseconds`)
  at its rate and pitch. It wraps round when looped, and a source played
  once stops at its end. `GetWavePosition`, `GetWaveTime` and `GetStatus`
  report it, so programs that stream into a source or wait for it to
  finish see it move.
- What a source has played is handed to the mixer as a `SoundStream`
  (`audio::Mixer::playStream`). That happens on every call into A3D, the
  same calls a program makes to keep its streaming buffers filled.
- A positioned source (not native or mono, by its render mode) gets a
  gain from its distance to the listener and a pan from its side:
  beyond its minimum distance the gain is
  `min / (min + scale * (distance - min))`, the distance going no
  further than its maximum and the scale being its own
  `SetDistanceModelScale` times the A3D object's (1: inverse distance).
  On headphones (`A3d::headphones`, the `sound_3d` setting) it has no
  pan: its stream goes to the mixer in stereo, each ear through
  [a model of a head](../audio/binaural.md).
  In `SetMinMaxDistance`'s mode 1 (`A3D_MUTE`) it's silent past its
  maximum. Unless set, they're 1 m and 5000 m in the program's units. The
  side comes from the listener's front and top in the
  coordinate system `SetCoordinateSystem` chose (0 right-handed, 1
  left-handed).
- The listener is the A3D object's `{c398e563-…}` interface, the IID
  NiA3dSound asks for (its own constant). Offered under another IID, the
  listener was never found, never moved from the origin, and every
  positioned sound was heard from there.
- `GetWaveFormat` fails for a source that has neither a wave nor a
  format yet. NiA3dSound's `NiA3dSource::Load` asks it first and takes
  success to mean the wave is already loaded: answering success, every
  sound loaded from a file (the actors' skills, the interface) stayed
  empty and silent. Only the streamed ones (music, voices) were heard.
- A source's pitch (`SetPitch`) and its Doppler shift change how fast it
  goes through its wave, and what's heard is that much higher or lower.
  The shift is that of the speeds of the source and the listener along the
  line between them, sound going at 340 m/s, `SetUnitsPerMeter` units to a
  metre, slowed by both `SetDopplerScale`s (0 for no shift). It's kept to
  two octaves either way *(inferred)*. What moved is heard from the next
  `Flush`, or once the source is changed.
- A source's cone (`SetCone`): its full gain up to the inner angle from its
  front, the cone's gain past the outer, and in a straight line between.
- Orientations are given as front and top vectors, or as degrees of
  heading, pitch and roll about y, x and z, applied in that order. Positive
  ones turn each axis's next towards the one after (y to z, z to x)
  *(inferred)*.
- `SetEq`, the A3D object's and the source's, takes from a sound's high
  frequencies: 1 leaves them, 0 leaves none.
- Occlusion and reflections, where the host says its card has them
  (`A3d::geometry`; without, `IsFeatureAvailable` reports neither). A
  program asks for them in `Init` and turns each on with `Enable`; the
  polygons' render mode and the source's each have to have it too.
- Polygons (triangles and quadrilaterals) are sent between `Clear` and
  `Flush`, through a stack of 32 matrices, which are by columns as
  OpenGL's; those sent after `Flush` aren't in the frame. A list
  (`IA3dList`) records them as the matrix puts them then, and adds them to
  any frame. `BindSource` and `BindListener` have the matrix move a source
  or the listener.
- Occlusion: each polygon that the straight line from the source to the
  listener goes through takes its material's transmittance off the sound,
  its gain and its high frequencies. `GetOcclusionFactor` is how much is in
  the way, whatever it's made of.
- A subface lies on another polygon and opens it, as far as
  `SetOpeningFactor` says, where they're both crossed.
- Reflections: a polygon with a tag, which has the source and the listener
  on the same side, sends the sound back from its mirror image behind it:
  later by the extra way it goes (times both delay scales, and at most
  `SetMaxReflectionDelayTime`, 0.3 s unless set), quieter by its whole way
  and by the material's reflectance, and from that side. The source's cone
  doesn't count. The nearest 16 of a source's are heard *(inferred)*, and
  what's in their way is taken off where occlusion's on *(inferred)*.
- Not heard: reverb, and reflections a program places itself
  (`NewManualReflection`), which fail as features the card hasn't.
- A material can be copied, but not loaded, saved, put into bytes or taken
  from a preset, which Aureal's guide says aren't implemented.
- Wave events (`SetWaveEvent`) are set as play passes their offsets. They
  are the only events whose state the process keeps
  (`Win32Process::trackEvent`). Every other event reads as set to a
  wait, since threads take turns and none could set it while another
  waits. Programs stream by them: NiA3dSound's streaming manager puts
  one at the middle of a source's buffer and refills half the buffer
  each time it's set. Read as always set, it raced through the whole
  file in a few seconds and the line was cut short.

## Sources and checks

- **Where the facts come from:** names, identifiers, method orders and
  constants come from the header `ia3dapi.h` of Aureal's A3D 2.0 and 3.0
  SDKs, in a [public copy](https://github.com/sigmaco/a3d-sdk). Only those
  facts were taken from it. Aureal gave the SDK away, under a licence
  agreement its documents mention and the copy doesn't have. The 1.2 SDK's
  header, marked confidential, and the SDKs' sample and library source
  weren't used.
- Each method LEGO Alpha Team calls was checked against its call site: the
  vtable slot and the number of words pushed.
- What the methods do: Aureal's *A3D 3.0 API Reference Guide*
  (DO3010-030100) and *A3D 2.0 API Reference Guide*, read for their facts.
- Neither says where a sound's high frequencies start. Ours do at 2 kHz
  *(inferred)*.
- What A3D 1's class makes, and what its methods take: Aureal's manual to the
  A3D 1.2 SDK, from the same copy.
- No game has been tried with A3D 1 or 2, or with occlusion and reflections.

- `testA3d` creates A3D through `CoCreateInstance` and makes a source. It
  fills the source through a `Lock` that wraps round, plays it once and
  then looped as the clock moves, and checks its position, its status,
  the samples the mixer hears, and a wave event set as play passes it.
- `common.unit.a3d` listens to a source of known pitch and level: shifted
  by its movement, the listener's, the scales and the units, and quietened
  by its cone; and turns angles into vectors and back. Through A3D 3's
  interfaces and A3D 2's, it puts walls and a door in the way, and measures
  how much later, how loud and from which side a wall sends a click back.
- `common.unit.directsound` makes A3D 1's object, and hears a 3D buffer fall
  off with distance as `common.unit.a3d` hears a source do.
- `testA3dFiles` loads a WAVE file into a source, and copies a material.
- **Confidence:** published unless marked.

## Used by

- **`netimmerse`**: LEGO Alpha Team's sound, through NetImmerse's
  `NiA3dSound` ([sound.md](../../engines/netimmerse/games/legoalphateam/systems/sound.md)).
