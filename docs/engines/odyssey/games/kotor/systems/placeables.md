# Knights of the Old Republic: placeables' animations

> **Status:** partial · **Code:** `src/engines/odyssey/render/area.h` (`placeableRestAnimation`, `placeableChangeAnimation`, `Area::playPlaceable`), `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `animations.2da`, `placeables.2da`, `footlker001.utp` and `plc_footlker.mdl` · **Confidence:** the rests, the changes and what opens and closes from the code; the changes' playing at once, and the area going on behind the container screen, guessed

## Overview

A placeable, such as a footlocker, rests in one of its model's
animations: shut, open, on, off or wrecked. Going from one to another
plays a change between them first, such as the footlocker's lid lifting
when it's used.

## How it works

### The names

The program names a placeable's animations by number, 10000 and up, and
turns each into a row of `animations.2da` at 0x6dfcb0 by a table, the
row's `name` naming the model's animation *(from the code)*:

| Number | Row | Name |
| --- | --- | --- |
| 10000 | 304 | `default` |
| 10014, 10077 | 305 | `damage` |
| 10072 | 307 | `dead` |
| 10073 | 308 | `on` |
| 10074 | 309 | `off` |
| 10075 | 310 | `open` |
| 10076 | 311 | `close` |
| 10106 to 10116 | 316 to 325 | `animloop01` to `animloop10` |

Rows 304 to 330 are the placeables'. The names aren't strings of the
program's own; they come from the table *(from the code)*.

### Its rest

A placeable's template has a byte `AnimationState`, which the program
turns into its rest at 0x585f03 by a jump table at 0x586118: 0
`default`, 1 `open`, 2 `close`, 3 `dead`, 4 `on`, 5 `off`, and any other
`default`. A byte `Open` set, read first at 0x585ec7, rests it in
`open` without it *(from the code)*. The first room's footlockers have
`AnimationState` 2, so they rest shut *(confirmed)*.

### The changes

Going from one rest to another, the program picks the change at
0x63790f by the new rest and the old one. It weighs the old first and
the new last, so the new wins *(from the code)*:

| From or to | Row | Change |
| --- | --- | --- |
| to `open` | 312 | `close2open` |
| from `open` | 313 | `open2close` |
| to `off`, or from `on` | 314 | `on2off` |
| to `on`, or from `off` | 315 | `off2on` |
| to `dead` | 306 | `die` |

A loop, `animloop01` to `animloop10`, has no change *(from the code)*.
`plc_footlker.mdl` has `close2open` and `open2close` of 0.6667 seconds
each, and `open` and `close` poses of one frame *(confirmed)*.

### Opening and closing

A placeable's open, at 0x5871b0, rests it in `open` and sets its open
flag; its close, at 0x587308, rests it in `close` and clears the flag.
Shutting the container screen closes a container that rests open, at
0x4face0 *(from the code)*.

## In Reluva

- Each placeable rests as its template's `Open` and `AnimationState`
  say. A rest its model lacks falls back to `default`, then to its
  rest pose.
- Using a container rests it in `open`, playing `close2open` first;
  shutting its screen rests it in `close`, playing `open2close` first.
  Each change is played at once, in full, then its rest is held
  *(guessed)*.
- The doors and placeables go on behind the container screen, the
  menus and the party selection, though the creatures stand still, so
  the lid is seen lifting behind the screen *(guessed)*.
- Scripts' `PlayAnimation` with the `ANIMATION_PLACEABLE_` numbers isn't
  run yet; no script of the game calls it on a placeable.
- The render tool prints `placeable: <tag>, open` for each placeable
  resting open.

## Sources and checks

- **Where the facts came from:** `swkotor.exe` read as a file (0x6dfcb0,
  0x585ec7 to 0x586118, 0x63790f, 0x5871b0, 0x587308, 0x4face0); the
  1.0 release's `animations.2da`, `placeables.2da`, `footlker001.utp`
  and `plc_footlker.mdl`, read with `reluva-tool odyssey 2da`, `gff` and
  `model`.
- **How it was checked:** `odyssey.unit.areas`' "placeable animations"
  case checks each rest and change; the render tool's
  `use:end_locker01 ms:3000` prints `placeable: end_locker01, open`,
  and drawn 30 ms after the screen shuts, the lid stands open, and 2
  seconds after, shut.

## Open questions

- Does the original show the container screen at once, or after the
  lid has lifted?
- What does a placeable's `damage`, at 10014 and 10077, play on: being
  hit, or bashed?
