# Star Trek: New Worlds: sound

> **Status:** done · **Code:** `src/engines/newworlds/ui/mission_audio.cpp` · **Checked against:** the exe's code, and recordings of play with their sound (F1, K2, J6) · **Confidence:** from the code unless marked

## Overview

What the player hears in play: the planet's ambient sounds, positional
effects (shots, doors, vehicles setting off), the vehicles' spoken
responses, the officers' reports and the announcements, and the music.
The files are on [wav.md](../formats/wav.md) and [media.md](../formats/media.md).

## How it works

### Sounds

- **Two speech channels** (the stream player's channels, 0x84f0c4; 2 is
  the music): 0 the announcements (buildings finished, objective met, low
  power, won or lost), 1 the officers' reports and the messages' own clips.
  A channel plays one clip at a time: a clip offered while one plays is
  dropped (0x4dee00, 0x4dee90); only a message's clip (0x52eb2f) and won or
  lost (0x4df2xx) cut in. A message without a clip leaves both alone. The
  briefing-mode flag (0x8285e8) silences both during the briefing and after
  play.
- **The colony's voices:** an officer's report by number, in the player's
  race's recording (`FED002c`, `KLI002a`, …), each at most once in 600 ms,
  on channel 1, and none over a clip already playing there. "Attack" is the
  colony-in-danger alert (0x4df380): its sting on the music channel,
  started whatever plays there, and its voice (`fatckvoc`, …) on channel 0
  unless that's busy, at most once in 30 seconds. A finished building's
  clip (`B_fcycom`, a hub's `FED004b`) on channel 0, dropped if one is
  still playing there.
- **Finished buildings' clips** are a table by type id, each a clip in
  `Media/Misc`: upgrades and advanced versions have their base's; the
  Romulans' power, shield, security, defence and farm buildings the
  Federation's; ids 15, 17, 25 and 76 have no name in the game's tables.
- **Vehicles' voices:** group 0 on being selected, 1 on taking an order, 2
  refusing one; in its own voice (one of its type's two, picked at random
  the first time), over no other clip ([wav.md](../formats/wav.md#copies)).
- **Positional sounds:** a sound played from a spot on the map has the
  volume (65536 − distance / gain) × 127 / 65536 of 127, heard from the
  camera's spot on the ground, panned by how far to the side it lies; none
  if it would start below 1. A double-clicked finished building plays its
  own sound (its race's build archive, e.g. `fcomstn` in `fedbuild.cat`),
  full by the camera's spot, fading out 8 blocks off, only one at a time.
  A vehicle setting off on a path plays its start-up sound (`fpvstart` in
  `fedactor.cat`).
- **Ambient sounds** (the play screen's per-tick update, 0x52d803): each
  tick a 1-in-100 chance of picking one of the planet's four slots at
  random; a sound there that isn't still playing plays once, at full
  volume, up to 16000 across and along from the view. Desert `dgust1-3`,
  alien `mrwind1-3`, red `steam1-3`, volcanic `lavafl` and `lavasp`,
  alpine `crix1-3`, ice none (the planet records,
  [exe-tables.md](../formats/exe-tables.md#global-tables)).

- **Door sounds' range and the transports' doors (2026-12-04, traced: 0x5d87b7,
  0x5d87e5-0x5d8808, 0x619550, 0x619c10, 0x619cc0, 0x6196d0, 0x6199f0, 0x5d89b0,
  0x5d8a10, the factories 0x5884df, 0x588735, 0x58898b and their registrations
  0x5a7079, 0x5a85d7, the sound table 0x64f458):**
  - The emitter's 0.4 (its +4, 0x5d87f0) is a distance scale: the positional volume
    is (65536 - distance / (+4 x +8)) x 127 / 65536, clamped to 0-127 (0x6199f0:
    65536.0 at 0x6286e0, 127/65536 at 0x6286d8), its pan from the side; +8 is set
    as it plays (0x619d73: 127 / the mixer's +0x48 when that's over 127, else 1) and
    the 127 (+0x28, 0x619c10) isn't in that sum. So it is Reluva's `playAt` gain: a
    door is heard to 26214 off where other positional sounds reach 65536. Now so
    (`Mission::doorSound`, gain 0.4).
  - The emitter's place is the object's at its making (0x5d87fc copies +0x2c into
    its +0x1c; nothing moves it after: no setter in its vtable 0x6286b4, none in the
    door component). Reluva plays a door from where it was first seen (`DoorShown`'s
    place), the same for a building; for a transport, where it was made (or where
    a loaded game found it).
  - The transports: the door component is the unarmed transports' as the
    buildings' (class 0x80's three factories: type 55 0x5884df with fvdopn's handle
    0x857628, 88 0x588735 with khdopn's 0x857654, 89 0x58898b with rvdopn's
    0x857658; the table pairs 0x0c0000da and 0x0d0000c5 with those handles). Its
    plan's open and shut steps (0x5d89b0, 0x5d8a10) play it as a building's. Now
    `Mission::showProgress` passes every transport's door frame (`Unit::door`)
    to `doorSound`, its sample by its type's race.
  - Not followed: the listener (the emitter's distance is in three dimensions from
    the mixer's point; Reluva's from the camera's spot on the ground, as its other
    positional sounds).

## In Reluva

`src/engines/newworlds/ui/mission_audio.cpp` routes the sounds through the
shared mixer (`src/audio/mixer.cpp`); what the colony says comes from the
sim (`MissionSim`, `src/engines/newworlds/game/mission_sim.cpp`). The
ambient sounds draw from a generator seeded at each mission's start.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** each clip found in recordings of play by its
  waveform (F1, K2, J6 Federation, 2026-11-14).
