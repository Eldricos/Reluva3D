# Star Wars Battlefront: water's look (`fx__`)

> **Status:** partial · **Code:** `src/engines/zero/formats/water.cpp` · **Checked on:** English 1.0, the five maps with water and their variants · **Confidence:** confirmed unless marked

## Overview

How a map's water looks. Where it lies is in
[terrain.md](terrain.md#water-watr), and how it's drawn in
[drawing.md](../systems/drawing.md#water).

## Layout

An `fx__` chunk holds [settings](worlds.md#settings-sky_-prp_-bnd_). Those
of its `Effect` named `Water` are read at 0x6231f0 and 0x635330. A name in
the form `#32741c32` isn't known, only its hash. **A unit** is a
part of a cell's side: the last number of the water's
[`INFO`](terrain.md#water-watr) says how many go in one (0x62342d).

| Setting | What |
|---|---|
| `MainTexture` | The water's picture |
| `Tile` | How many times it goes in a unit, along u and v |
| `#32741c32` | How far it moves in a second, in units |
| `#5aa5a3bd` | The water's colour, and how solid it is; white when not given (0x635171) |
| `SpecularMaskTextures` | The pictures of where it glints: their name less its number, how many, and how many a second |
| `SpecularMaskTile`, `SpecularMaskScrollSpeed` | How many times they go in a unit, and how they move |
| `OceanEnable`, `WindDirection`, `WindSpeed`, `PhillipsConstant`, `FoamTexture`, `FoamTile` | Real waves with foam, on `kam1` only; not used yet |
| `ReflectionColor`, `UnderwaterColor`, `FresnelMinMax`, `NormalMapTextures`, `BumpMapTextures` | For the better kinds of water; not used |
| `#009036eb`, `LODDecimation`, `FarSceneRange`, `DisableLowRes` | How finely it's cut up, and how far it's seen; not used |

## In Reluva

`readWaterLook` reads what's marked as used, and `MapScene` draws it. All
of the water is flat.

## Sources and checks

- **Where the facts come from:** the program's parsers, at the addresses
  given; most settings' names were found by hashing likely words.
- **How it was checked:** the unit test `zero.unit.maps`, and each map with
  water looked at in the data viewer.

## Open questions

- What the settings that aren't used do exactly.
