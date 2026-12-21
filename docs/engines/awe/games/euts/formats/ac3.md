# Evil Under the Sun: scene files (`.ac3`)

> **Status:** decoded · **Code:** `src/engines/awe/formats/ac2.cpp` (`parseAc3`) · **Checked on:** the English release: all 355 scenes (`awe files-check -ac2`), each read to the end of its `DONE` · **Confidence:** from the code unless marked

## Overview

The game's scenes: 355 in `Locations/<Area>.<Place>/`, the menus among
them (`Menu.Main`, `Menu.InGame`, `Menu.Load`, `Menu.Save`,
`Menu.Options`). Each is Orient Express's `.ac2`
([../../motoe/formats/ac2.md](../../motoe/formats/ac2.md)): the same
records, tags and counted fields, UTF-16 text in the same buffers, read
by the same code grown on. This page has what differs.

## Layout

### What differs from `.ac2`

- **Scripts are 512 characters long**, where every other text stays 256:
  an object's own `script` (`euts.exe` `0x41299f`), and the script half
  of each pair whose first half is a condition: the object's `listA`
  and `listB` (`0x412a06`, `0x412ace`), its conditional cursors
  (`0x412d4c`), a model's attached models (`MODL`'s list, `0x428884`), a
  character's idles (`0x42cd0e`) and the scene's events (`EVNT`,
  `0x436beb`). The music list (`MUSC`) keeps two 256s (`0x436cd9`).
- **A light (`LITE`) has a 30th field**, a u32 the loader puts at
  `+0x1024` (`0x422ceb`), after Orient Express's 29: a night light. A
  light is skipped (`0x421ce0`, asked by `0x421d30`, `0x421e30` and the
  shadows' `0x42a6ff`) when the field is set, except in the dark: the
  scene `OUTD` and not `NVNT`, and the game's `texture` value 1
  (`0x402790`; `[0x499c7c]`, set from the scene at `0x424330`). In the
  dark it turns round: a light without the field is skipped, and every
  light when the scene shows `spotlight.tga` (`0x4373e1`). Set in 53 of
  the 554 lights. Orient Express's test (`motoe.exe` `0x420eb0`) has the
  dark alone, all lights off in it unless the spotlight shows; and its
  dark is time 2 anywhere as well as time 1 outdoors (`0x4027b0`).
  The `texture` value is the act row's time of day (`0x424330`), saved
  as `GLBT`: Reluva's `time`. Reluva lights so (`LightingRules::lateNight`
  and `nightLights`); the spotlight, which no scene shows, isn't
  followed.
- **A movie object's `BNKX` has a sixth field**, `every`, a u16 to
  `+0xff0` (`0x406c53`), after Orient Express's five; 0 if absent (the
  constructor, `0x405dbc`), and set in only 5 objects (2 to 30). Seconds
  between showings: while the object is shown, the movie's update
  (`0x4065b0`) counts them up; at that many it starts again, and if the
  object's condition holds (or it has none) shows the movie from its
  first frame (`0x4064a0`) with its sound. Once the movie gets to its
  last frame it hides it and stops the sound, and counts again. That
  test (`0x40664d`) comes before the frame's step (`0x4064e0`), so the
  last frame is never shown, and `loop` (the fifth field, +0xfdc),
  which the step reads only at the last frame, changes nothing: each
  showing plays once. Hidden in between, as
  it is before the first showing: it's drawn only while both shown and
  showing. Reluva's `ScenePage::advanceLoops` follows it; with 0 the
  movie plays as in Orient Express.
- **`LOAD`** is in every scene, a u16 as in `.ac2`, its value 1 in all.
  The place's loader peeks at it before loading a scene (`0x4369e0`:
  `SCEN`, its name, then `LOAD`'s value, 1 if there's none), and counts
  the scenes it's set in.

Everything else reads as `.ac2`'s: the common object fields in the same
order and sizes (`0x412590`, Orient Express's `0x40fa20`), the pictures'
`SPRT` (`0x439b00`), `MODL` but its list, `ANIM` and `WALK` (`0x4287c0`,
`0x4055e0`, `0x441340`), the camera.

### Act variants

A scene's version for an act is beside it, named with the act's number
after a second underscore: `Hotel.Lobby_Frontdesk01_05.ac3` is
`Hotel.Lobby_Frontdesk01.ac3` in act 5. 143 of the 355 are such
variants, `_01` to `_08`. Loading a place, scene by scene (`0x4247a0`), the game:

- takes a scene's suffix as what follows its name's last underscore when
  it has two (`0x43f7d0`);
- loads a variant only when its suffix's first two characters, read as a
  number, are the act's (`0x43f880`, `0x43f4d0`), so `_01` serves acts
  01A, 01B and 01C alike; or when the suffix is `night` and it's night;
- loads a scene with no suffix only when it has no variant for the act
  (`<name>_<act>.ac3`, `0x43f910`, `0x43f520`), nor at night a
  `<name>_night.ac3`;
- for a variant, loads its base first and the variant over it (the scene
  loader `0x436a80` in its modes 1 and 2), as Orient Express merges its
  `_06a` scenes.

No scene of the install is a `_night` one.

### The walk grid and the path-finder

The camera's walk grid is Orient Express's, and so is the path-finder
planning walks on it: `euts.exe`'s functions are found by their first
bytes, as And Then There Were None's were (the constructor `0x430260`,
the tables `0x430320`, the search `0x430960`; the object made 0x4d4600
bytes, `0x402577`). Run in Reluva's x86 interpreter beside Reluva's port
(`reluva-tool awe path-check <game folder> -all`): 84,800 searches in 212
scenes, 0 mismatches.

## In Reluva

`parseAc3` is `.ac2`'s reader with its scripts 512 characters long and
the two fields above; `parseScene` picks the reader by the file's
extension. The data viewer's Scenes page lists the `.ac3` scenes, merges
a variant over its base as it does Orient Express's, takes the act from
the variant's number, and draws them at 1024×768 with their characters.
In a game, going to a scene or loading a place takes the act's variant
by the act's number (`_01` in acts 01A to 01C), as above; a scene with
no variant is read as `.ac3`.

## Sources and checks

- **Where the facts come from:** `euts.exe`'s scene loader (`0x436a80`)
  and its peek (`0x4369e0`), the object factory (`0x42ce60`), the common
  object loader (`0x412590`) and each class's (reached through the
  classes' tables at `+0x44`: the light's `0x422920`, the movie's
  `0x406b70`, the characters' `0x42cc20` and `0x441340`), and the place's
  loading with its helpers (`0x4247a0`, `0x43f7d0`, `0x43f880`,
  `0x43f910`).
- **How it's checked:** `reluva-tool awe files-check <game folder> -ac2`:
  all 355 scenes read, none with bytes after `DONE`; all 212 cameras the
  same as the game's `granny2.dll` builds them (in the x86 interpreter).
  `awe.unit.formats` reads an `.ac3` made in the test. The Scenes page
  draws the scenes, their variants over their bases, with the
  characters from the scenes' own places and turns.
- **Confidence:** from the code unless marked.

## Open questions

None.
