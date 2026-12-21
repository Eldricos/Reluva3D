# And Then There Were None: character lighting

> **Status:** done · **Code:** `src/engines/awe/render/lighting.cpp` (shared), `src/engines/awe/games.h` (`LightingRules`), `src/engines/awe/attwn/attwn.cpp` (this game's) · **Checked against:** the code (`ac.exe`) and the install's 328 `LITE` records · **Confidence:** from the code

## Overview

The characters are lit as Orient Express's
([../../motoe/systems/lighting.md](../../motoe/systems/lighting.md)):
Direct3D 8's fixed-function lights from the scene's `LITE` records, the
camera's ambient colour, each character's material. This page has what
differs: the light's fields and defaults, the camera's default ambient,
and which lights go off at night.

## How it works

### The same code

Compared with `motoe.exe`'s with the objects' field offsets set aside
(their layouts differ): the light's switches (`0x41d700`, `0x41d730`), the
re-apply after a change of time (`0x41d8a0`) and the flicker (`0x41dc30`)
are the same code; so is the night test (`0x402b30`: `NVNT`, time 2, time
1 outdoors), and the night ambient colours (`0x401150`, `0x4011b0`). The
character draw's setup (`0x420f80`) sets the material, the ambient (by
day the camera's, at night the blue, white with `spotlight.tga`),
lighting, specular and normalising as Orient Express's does.

### The light's record

28 fields (the reader, `0x41e320`), Orient Express's 29 less the last:
there's no "shadow only". The 25th, unnamed in Orient Express (`b6c`), is
at `+0x658` here, and the scene loader gives it a meaning: a light with
it set, in an act's version, changes the base's light whose index is its
26th field instead of being added (`0x42c9a4`, the light found by
`0x42d2e0`, copied by vtable +0x38). No light in the install has it set.

Its defaults (the constructor, `0x41d5a0`), for fields a record doesn't
give: diffuse 1 (Orient Express 0.3125), attenuation 0, 0.0001, 0 (0.1,
0.001, 0). The install's records give them all.

### The camera's ambient

Its constructor's is 0.5 grey (`0x408510`), Orient Express's 0.3125: for a
scene without a camera.

### Night

Orient Express switches every light off at night. Here a light goes off
(`0x41d760`) only if:

- it's the base scene's, or a scene's without a base (its `+0x654`,
  set by the loader for those and cleared for an act's version's own
  objects: `0x42c996`, `0x42cc67`),
- its 25th field isn't set,
- the scene isn't outdoors (`OUTD`),
- and no `spotlight.tga` is shown (as Orient Express).

So an act's own lights stay on at night, and outdoors every light does
(the night's blue ambient still applies there). Five of the install's
lights are an act's own.

### The scene's pictures at night

The scene's 2D pictures are Direct3D sprites, unlit (`D3DRS_LIGHTING`
off in the sprite's state block, `0x44837b`), each drawn in its own
colour: its diffuse by day (`0x42e90e`). At night that colour is
replaced by a third night colour, red 0.5078125, green 0.625, blue 0.78125
(`0x4010f0`), when (`0x42e89c`):

- time of day is 1 or more and the scene is outdoors (`OUTD`), or it's 2
  and the scene is marked `FAKE` (three close-ups: the gramophone, the
  drinks tray, the parlour radio); `NVNT` isn't asked;
- the picture was loaded with the scene (`+0x600`), not made later;
- and its file isn't under `elements\lights` (the `SPRT` reader marks
  those, `0x42f0d4`): the lamps' glows keep their own white, and stand
  out against the darkened scene.

The `lighting` field and the scene's `LITE`s play no part in pictures:
only characters are lit (`0x42116b`). Particles and `OLDS` take the same
night colour, but by the first rule alone, time 1 or more outdoors: a
particle's colour is the night's instead of its own, its alpha kept
(`0x425a28`), and an `OLDS`'s the night's instead of its diffuse
(`0x43017e`). Seen in
the footage of the front entrance at night in 1A: the picture's colours
are halved in red, about 0.6 in green, 0.8 in blue.

### The night's own pictures

Late at night the rooms are drawn from pictures of their own. As a
picture is loaded (`0x411b88`, through its class's `0x407ed0`), when time
of day is exactly 2, "x.jpg" is opened as "x_night.jpg" instead (six
characters put before the last four, `0x4080f9`) if the install has that
file (`0x403c20`). Setting the time of day (`0x402b80`) finds every
loaded scene's pictures again (`0x42d3b0`). The install has 194 such
files, for the bedrooms, the kitchen and other rooms: in 2A, by
gameplay footage, Armstrong's room is dark blue, its lamps out.

The same method first looks for a picture of the base scene in the act's
folder, when the scene shown is an act's version: "base" in its path
made the act's folder's name (`0x407ef8`). No picture of the install's
act folders has a base picture's name, so nothing changes by it.

### The install's lights

328: 198 directional, 129 point, 1 spot; one with a condition; none off,
none with the 25th field set.

## In Reluva

`LightingRules` (`games.h`): the camera's and the light's defaults, and
whether night spares the lights above; Orient Express's are the
defaults, this game's in `attwn/attwn.cpp`. The scene's merge marks
where an act's version's own records start (`Ac2Scene::actFrom`), which
the night rule asks. `LightingRules::nightPictures` is the
pictures' night colour, zeros for Orient Express; Reluva tints a picture
by it as it draws it (`nightPictureTint`, `render/lighting.cpp`).
`LightingRules::nightFiles` says to draw from the night's own pictures
(`nightPictureFile`); the scene page finds each picture's file once, and
again when the time of day changes.

`LightingRules::lightsReplace` has a light with its 25th field set change
the first of its index (`replaceLights`), though no light of the install
sets it. Particles and `OLDS` take the night colour by the outdoor rule
alone (`nightOutdoorTint`). The pictures' own diffuse by day isn't
applied: all 930 of the install's pictures, `OLDS` and movie loops have
1, which draws them as they are.

## Sources and checks

- **Where the facts come from:** `ac.exe`'s light class (its vtable at
  `0x47481c`), found by its Direct3D calls (`SetLight` +0xb0,
  `LightEnable` +0xb8), and compared with `motoe.exe`'s; the scene loader
  (`0x42c680`) and its base loader (`0x42ca40`).
- **How it's checked:** `awe.unit.attwn` lights a base scene and an act's
  version at night, indoors and out, and a scene without a camera, finds
  a picture's night file, tells the particles' night rule from the
  pictures', and has a light with its 25th field change another. The
  lights were counted with `awe ac2-dump` over the 537 scenes. The front
  entrance at night in 1A against a frame of gameplay footage: its
  pictures' colours within a few levels of the footage's. Armstrong's
  room in 2A against footage of chapter 2: dark blue in both.
- **A lit character:** a save of the game's in the parlour at night in
  1D, its lamps on, loaded in Reluva and drawn with `awe page-shot -3d`,
  against a lossless screenshot of the game at that moment. Narracott's
  mean colour (60.5, 44.4, 30.6 in the game's) within 0.3 of a level,
  Armstrong's within 0.7; the floor's 98.9% of pixels the same. What
  differs on them is a pixel's shift along their edges, from where
  their idles had got to.
