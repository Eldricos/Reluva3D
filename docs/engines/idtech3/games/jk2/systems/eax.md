# Jedi Outcast: EAX environmental sound

> **Status:** done · **Code:** `src/engines/idtech3/audio/eax.cpp`, `src/engines/idtech3/audio/sound_system.cpp`, `src/audio/reverb.cpp` · **Checked against:** `jk2sp.exe` 1.02a's code, `EaxMan.dll`'s, the `eagle/` files · **Confidence:** from the code unless marked

## Overview

With `s_UseOpenAL` set, the game plays its sound through OpenAL, and on
a card with EAX 3.0 gives each level reverb that changes from room to
room, and muffles sounds heard through walls or round obstacles. What
the rooms are, and what lies between them, comes from Creative's EAX
Manager and the level's `eagle/<map>.eal` ([eal.md](../../../formats/eal.md)).

Single player has it in 1.02a and 1.03, multiplayer from 1.03 (1.02a's
`jk2mp.exe` has no OpenAL). Elite Force has no EAX: its sound used
Aureal's A3D. Addresses below are `jk2sp.exe` 1.02a's; Jedi Outcast's
GPL release has the same code (`code/client/snd_dma.cpp`), which was
used as a guide.

## How it works

### The setting

`s_UseOpenAL`, default `"0"`, archived and latched: 1.02a's single
player at 0x42344b, 1.03's at 0x423b0b; multiplayer 1.03's at 0x45d555,
1.04's at 0x45d485. The setup menus have an `eax` item for it (Off/On,
`@MENUS3_EAX`), hidden, so it's set from the console. OpenAL opens
"DirectSound3D"; with no EAX there, the sound plays without it.

### A level's start

As a level's sound starts (0x423b70, from 0x423b00 with the map's name):
the last file is let go (0x428cd0), `eagle/<map>.eal` loaded (0x428c60),
and if it loaded, the default environment set. A level with no file has
its reverb turned off (the listener's room level, property 5, at
−10000).

### The listener's environment

Each frame, `S_Respatialize` (around 0x4252d8) asks for the
environment of the room the listener is in (0x428cf0), at the
listener's point with flag 1 (so sounds are measured from it):

- **The default** (at the level's start): environment −1 with its air
  absorption made 0, set at once; the environment's number −1.
- **Each frame**: a room whose environment differs from the one set is
  read, its air absorption made 0, and morphed to. An environment the
  file hasn't leaves the last one read.
- **The morph** (0x428fd0, each frame): in ten steps of 100 ms by the
  clock, each step setting the mix of where it began and where it's
  going (0x4290b0); at a second, the new one itself. Values the two
  share stay; sizes, decay times and ratios, echo and modulation times
  and the HF and LF references move geometrically (the delays with
  0.0001 added, so 0 can be logged); diffusion, echo and modulation
  depths, air absorption and room rolloff linearly; the levels linearly,
  made whole; the pans linearly after each is made at most 1 long. The
  mix's environment is 26 (none of the presets), its flags those both
  have, the delays at most 0.3 and 0.1 s.

### Each sound

How a sound is muffled is asked for (0x428e90) at the sound's point:

- its fixed spot, the listener's for the listener's own entity (and so
  local sounds), a looping sound's spot, or else its entity's;
- when it starts, when its entity is said to have moved (not entity 0,
  `S_UpdateEntityPosition` at 0x42516a), and each frame for looping
  sounds;
- and set as the source's obstruction (property 2) and occlusion
  (property 3, the direct ratio 1).

EAX applies them: obstruction takes from the direct path's highs, and its
LF ratio of that from the lows; occlusion takes from both the direct
path and the reverb, the latter scaled by the room ratio.

### Under water

`S_Respatialize`'s last argument says the listener is under water:

- **Going under**: the environment set to EAX's preset 22, Underwater,
  its number 999; every source occluded −3000, LF ratio 0, room ratio
  1.37. While under, sounds aren't asked about (0x428e90 returns), so
  new ones keep what their source had.
- **Coming up**: the room's environment set at once, and every source
  asked about again.
- A morph already under way goes on, and when it ends sets where it was
  going, over the preset.

### What gets reverb

Every mono sound placed in the world, and local sounds. Music goes to
OpenAL as stereo, which EAX plays as it is, with no reverb
*(inferred)*.

## In Reluva

`s_UseOpenAL` is created as the original's, for the releases that have
it. When a level loads with it set, `eagle/<map>.eal` is read into
`EaxRooms`, which answers as EAX Manager does
([eal.md](../../../formats/eal.md)); `SoundSystem` keeps the listener's
environment, morph and underwater state as above, and sets each sound's
filter when the original would.

The card's part is Reluva's own (`audio::Reverb`, `Mixer::setRoom` and `setRoomPaths`):

- **The reverb**: from EAX 3.0's documented parameters, a textbook
  design: the input's highs and lows set by the room HF and LF levels; a
  pre-delay; four early reflection taps spread by the room's size; two
  diffusing all-passes; and eight delay lines fed back through a
  Hadamard matrix, each line's highs and lows decaying in the times the
  decay ratios give. Echo, modulation, the pans, air absorption and room
  rolloff are left out.
- **A sound's paths**: each sound plays direct and into the reverb,
  each through two bands split at 5000 Hz. The direct path's highs are
  down by obstruction + occlusion × direct ratio, its lows by
  obstruction × its LF ratio + occlusion × direct ratio × its LF ratio;
  the reverb's highs by occlusion × room ratio, its lows by that × the
  occlusion's LF ratio *(inferred)*: Creative's documents say what each
  value means, not how a card applies them.
- **Distance**: a sound sent into the reverb is faded by distance as it
  is heard (Reluva's, as the original's own mixer), not by OpenAL's
  rolloff from 250 units.

## Sources and checks

- `jk2sp.exe` 1.02a's code at the addresses above; the cvars in each
  release's programs (1.03's `jk2sp.exe`, both patches' `jk2mp.exe`).
  Multiplayer's sound code is taken to be the same as single player's
  *(inferred)*: its strings and cvar are, its functions weren't
  followed.
- EAX Manager's part from `EaxMan.dll` ([eal.md](../../../formats/eal.md)).
- The Underwater preset's values (environment 22) as Creative published
  them in the EAX 3.0 SDK (published).
- The unit test `idtech3.unit.sound` (`eax`): a built file's rooms,
  materials and a diffraction, the morph's steps, under water and up
  again. `common.unit.reverb`: the reverb's levels and decay.
- Not heard against the original: no card with EAX 3.0 was at hand.
