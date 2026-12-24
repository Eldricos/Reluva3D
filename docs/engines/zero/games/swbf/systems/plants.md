# Star Wars Battlefront: plants

> **Status:** partial · **Code:** `src/engines/zero/render/plant_patch.cpp`, `src/engines/zero/render/map_scene.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

Grass, bushes, the crowns of trees and hanging vines: how the cards they're
made of are laid out, coloured and seen. Which grow where on the ground is
in [terrain.md](../formats/terrain.md#plants-folg-prp_).

## How it works

A plant is a model, or a **patch**: a [class](../formats/classes.md) of kind
`grasspatch` or `leafpatch`, which the game makes into cards turned to the
viewer. Patches come from three places:

- **The ground**, by the map's layers of plants.
- **The map itself**, placed like any other thing: `nab2`'s flowers and
  vines, `yav1`'s bushes, four of `nab1`'s tall grass.
- **Trees**, whose classes hang them on their bones by `AttachODF` and
  `AttachToHardPoint`. The tree's own model is only the trunk and branches.

Patches aren't turned with what they hang on *(inferred)*: `nab2_prop_vine1`
and `nab2_prop_vine2` spread along the world's two axes.

### Grass

Read at 0x443470, made at 0x4438c0 and drawn at 0x527230.

| Property | What | When not given |
|---|---|---|
| `NumParticles` | How many cards | 50 |
| `MinSize`, `MaxSize` | Their size, in metres | 10, 15 |
| `Alpha` | How solid they are | 0.5 |
| `MaxDistance` | How far it's seen, where it's placed | 100 |
| `NumParts` | The pictures in its texture: 4 are two by two, 6 are four that stand and two that lie | 4 |
| `FlatCount`, `FlatHeight`, `FlatSizeMultiplier`, `FlatFaceFactor` | The cards that lie: how many, how high, how much larger, how far they turn to the viewer | 6, 0.2 0.2, 2, 0.5 |
| `SkinnyFactor` | How much narrower some are | 0.3 |
| `Darkness` | The darkest and lightest | 1 1 |
| `BoxSize` | A box to fill, for a round patch when not given | none |

Cards are turned a little to either side, ten ways in turn. They swing by
0.08 of their width, at 0.8 radians a second and up to 0.8 times faster,
five ways in turn. `MaxSkew` is read and never used.

### Leaves

Read at 0x446a60, made at 0x447d30 and drawn at 0x528b10. They fill half a ball of `Radius` (5), stretched to `Height` (5) and
narrowed upwards by `ConeHeight`; or a box, by `BoxSize`; or a curtain, by
`Vine` (0x446f00). `HeightScale` stretches all of it. They're lighter on
the sun's side, and shake by `WiggleAmount` (0.11) at `WiggleSpeed` (1.2).

The program makes fewer cards of both kinds on a lower setting of the
detail option.

### How far they're seen

| Plant | Full to | Gone at |
|---|---|---|
| Grass (0x5266a0) | 20 metres before its end | Its end: the layer's distance, or its `MaxDistance` |
| Leaves (0x528090) | 0.6 of its end | Its end: the layer's distance; for those placed or hung, the [near scene's](../formats/sky.md#skyinfo) (0x4468b9), so that a tree keeps its crown until the far scene shows it |
| Models on the ground (0x563617) | The layer's distance | 1.45 times that |

None are seen past the near scene's end. Zooming in stretches the leaves'
distances as much.

### Where one stands, and its colour

- **How thick** (0x560aaa): from a `SpreadFactor` of 1, there's one plant on
  every so many cells, either way. Below 1, there are 1 / that many in each.
- **Where in its cell** (0x560c70): the middle, and up to 0.45 of the way to
  the next to each side.
- **Its colour** (0x563180): red, green and blue each less by up to
  `ColorVariation` at random, then times the ground's light there, by 0.7,
  and 0.6, at most 1. For models it's 0.5 more than the light instead. No
  other light falls on patches.
- **Its lean** (0x562b11): with the ground's slope, by three heights 3 to 4
  metres round it. `Stiffness` keeps it upright *(inferred)*.

## In Reluva

`PlantPatch` makes a class's cards and turns them to the viewer, and
`MapScene` places and draws them. The random numbers are Reluva's own, so
cards and plants aren't exactly where the original has them. All the cards
are made, as for the highest detail.

Plants and things are drawn in eight bands of distance, the furthest first,
and by kind within a band. That's Reluva's own way, to change textures
seldom.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the classes in the maps' files.
- **How it was checked:** the unit test `zero.unit.maps`, and every map
  looked at in the data viewer. Nothing has been compared with the
  original's picture yet.

## Open questions

- `MaxFallingLeaves` and `MaxScatterBirds`: leaves that fall and birds that
  fly up. Neither is drawn.
- The layer `#40b06ff7`, trees as flat pictures from 28 metres on.
