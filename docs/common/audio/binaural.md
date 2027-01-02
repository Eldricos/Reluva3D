# 3D sound on headphones

## What it is

Sounds a game places in 3D, heard on headphones as a head would bring
them to each ear: `audio::Binaural`, in `src/audio/binaural.cpp`. On
speakers, a sound to the right is panned: the left speaker is turned
down. On headphones that puts the sound inside the head, at one ear.
With this, each ear hears the sound later and duller the farther round
the head it must go, as it would from a source in the room.

It is a model of a head, C. Phillip Brown and Richard O. Duda's
spherical head, not a set of responses measured on a listener or a
dummy head: no such set's licence has been confirmed for Reluva.

## What Reluva supports

- **`sound_3d` = `headphones`** (the launcher's *3D Sound For*,
  *Headphones*; `-sound-3d` in the engines' tools), for every game hosted
  on Reluva's Windows: the `windows`, `legoisland`, `netimmerse`,
  `scoobydoo` and `sith` engines. Unset or `speakers`, the sounds are
  panned as before.
- **DirectSound 3D:** every 3D buffer ([dsound.md](../x86/dsound.md)),
  A3D 1's among them. Its distance, cone, Doppler, environment and the
  rear's muffling are as on speakers; only the pan is replaced.
- **A3D 2 and 3:** every placed source ([a3d.md](../x86/a3d.md)); its
  stream goes to the mixer in stereo, the two ears. Sources in A3D's
  mono or native modes are heard as they are, and reflections keep their
  pan.
- **A sound that moves:** each ear's delay follows it at most 2% of a
  sample each sample, so that a sound swung across the head is carried
  round in about 30 ms, without a click.

Not done:

- **Ahead and behind, above and below:** the spherical head sounds the
  same from ahead and from behind, and from above. The paper's pinna
  and shoulder echoes, which give those, aren't modelled. DirectSound's
  rear muffling, Reluva's own, still marks a sound behind; nothing marks
  one above.
- **A game asking for a head's response:** DirectSound 8's 3D
  algorithms are still answered `DS_NO_VIRTUALIZATION`, as on
  speakers; the headphones are the player's choice, not the game's.
- **With Surround:** a Pro Logic decoder takes the ears' difference for
  the rear, so *Surround* is to be left off with it. Nothing stops
  both being chosen.
- **Tried in a game:** only by the tests so far.

## How it works

Each ear is on the axis through the head. For a source at an angle θ
from an ear's axis, 0 facing it to π behind the head:

- **The delay,** Woodworth's formula as the paper gives it (its
  equation 2): −(a/c) cos θ up to π/2, and (a/c)(θ − π/2) past it, with
  a the head's radius, 8.75 cm, and c the speed of sound, 343 m/s. Each
  ear is then a/c later, so that no delay is below 0: from 0 facing the
  ear to 0.66 ms behind the head. It's read from a line of the input
  between its samples.
- **The head's shadow,** the paper's one-pole, one-zero filter
  (equation 3): (1 + jαω/2ω₀) / (1 + jω/2ω₀), with ω₀ = c/a (equation
  4), about 3,900 rad/s. Its pole is fixed; α moves its zero with the
  angle (equation 5): α(θ) = (1 + α_min/2) + (1 − α_min/2)
  cos(θ/θ_min · 180°), with α_min 0.1 and θ_min 150°. So facing the ear
  the highs are 6 dB louder, at 150° most shadowed, and behind the head
  a little less, as the "bright spot" of a sphere has it. Low sounds
  are the same at both ears. It's made digital by the bilinear
  transform, without prewarping, which would move its pole at 1.2 kHz
  by under 0.1% at 44.1 kHz.

Where a source is across the head, −1 straight to the left to 1 to the
right, is the sine of its angle off ahead, from DirectSound 3D's model
(`Ds3dResult::side`) or A3D's listener. Its gain before the pan
(`Ds3dResult::both`) goes to both ears. A stereo buffer or source is
heard as one channel, as it would be placed.

The source is placed again each time its mix is read (DirectSound) or
its samples are handed over (A3D); the filter's zero then changes at
once, and its delay follows.

## Sources and checks

- **The model:** C. P. Brown and R. O. Duda, "A Structural Model for
  Binaural Sound Synthesis", *IEEE Transactions on Speech and Audio
  Processing* 6(5), 1998, pages 476 to 478: equations 1 to 5, the head's
  radius and the speed of sound, and α_min and θ_min, read from the
  paper's copy at UC Davis' eScholarship *(published)*.
- **Which ear and angle:** each ear on the axis through the head,
  90° from ahead, is the sphere's simplest reading *(inferred)*; the
  paper's measurements put a real ear a little behind that.
- **The slew of the delay and the stereo in one channel:** Reluva's own.
- **Confidence:** published for the head model, and Reluva's own for
  how it's applied.
- `common.unit.binaural`: each ear's delay and zero at 0, 90, 150 and
  180 degrees; a click from the right at the left ear about 29 samples
  later at 44.1 kHz; a 12 kHz sine at the right ear twice as loud and at
  the left as α says, a 50 Hz one the same at both, one ahead the same
  at both, one from the left the mirror of one from the right; a low
  sine swung across the head without a step; DirectSound 3D's `side`
  and `both`.
- `common.unit.directsound`'s `headphones`: a steady sound to the right,
  the left 20 dB down on speakers, and on headphones as loud at both
  ears, the left ear later.
- `common.unit.a3d`'s `headphones`: a click to the right, at both sides
  at once on speakers, the left at a fifth; on headphones the left ear
  about 14 samples later at 22,050 Hz.
- `common.unit.hosted_machine`: the setting, its row and `-sound-3d`.

## Used by

- [DirectSound](../x86/dsound.md)'s 3D buffers, and [A3D](../x86/a3d.md)'s
  placed sources, in the games hosted on Reluva's Windows.
