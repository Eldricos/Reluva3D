# Evil Under the Sun: the drop-down

> **Status:** partial · **Code:** `src/engines/awe/game/scene_interface.cpp` (shared, `GameInfo::dropDown`), `src/engines/awe/euts/script.cpp` (the stopwatch) · **Checked against:** the code (`euts.exe` against `motoe.exe`); Poirot's flat drawn with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

Orient Express's bar is the train, its cars along the top of the screen
([../../motoe/systems/interface.md](../../motoe/systems/interface.md)).
Evil Under the Sun keeps its timing but replaces it with
`interface\dropdownmenu.tga`, 448 by 64 pixels across the middle of the top,
which slides down from above the screen. It has five slots: the in-game
menu, Hastings or Poirot, the inventory, the notebook and the stopwatch.
The interface object is `[0x499dac]`, built at `0x416ec0`. The install
still has Orient Express's `topmenubar01.png` and `topmenubar02.png`, but
nothing in the game names them.

## How it works

- **When.** The drop-down is updated (`0x41a040`) and drawn (`0x41a340`)
  only while the interface shows (`0x417160`): there is no movie, the
  scene's `SHOW` is on, and `interface off` hasn't hidden it.
- **Down and up.** It moves only when the player can act (`0x418de0`)
  and no script runs.
  - The mouse comes down when it is in the strip x 288 to 736 with y
    under 5. Once it has started, the mouse anywhere above y 60 in that
    strip keeps it coming.
  - Out of the strip, it goes back up.
  - It moves 1000 a second on a 0 to 255 scale, about a quarter of a
    second each way. At *a*, it is drawn *a* × 64 / 255 − 64 pixels from
    the top.
  - No timer puts it away, and no key brings it down.
- **The window.** The inventory window fully open puts the drop-down up
  at once. While the window fades in, the drop-down stays where it is,
  drawn no further down than the window's fade allows.
- **Slots.** Their centres are 70, 146, 224, 300 and 378 pixels into it
  (`0x48ee2c`). Each 64-pixel icon is centred 32 pixels down. A click
  counts in a 50-pixel square about the centre (`0x41a7c0`), and only
  with the drop-down fully down and on the picture's opaque pixels: the
  picture's own hit test (`0x4394f0`, called at `0x41a804`) reads the
  alpha of a 32-bit picture. A tab's bottom corners are clear, about 21
  pixels a slot; a click there, or anywhere right of x 288 above y 60
  off a slot, does nothing (`0x41a730`).
- **Which slots can be used** (`0x41a890`). In act 8, all but Hastings'.
  In act 1, the menu, and the others once the flat's scripts have set
  `interface_hastings`, `interface_inventory`, `interface_notebook` and
  `interface_stopwatch`. Otherwise all of them.
  - A slot that can't be used isn't drawn, and a click on it does nothing.
  - The cursor is `cursor02` over a slot that can be used (`0x418436`).
  - `select1.wav` plays on a click.
- **The clicks** (`0x41a910`):
  - **Menu:** the in-game menu, as P (`0x419f60`), running
    `fade out, topmenu hide, menu ingame, fade in`.
  - **Hastings, in Poirot's flat** (the location's name has
    `poirot.flat`): runs one of these.
    - With the text tag `returnscene`: back to the scene it holds.
    - Else, in act 5: `movie discovery`, then `hotel.hercule_02`.
    - Else: the act's `act%02dopen` movie, `hotel.hercule_02` and
      `talk com_flat 1`.
  - **Poirot, anywhere else:** `poirot.flat_01`. `returnscene` is set to
    this scene's name with ` -1 0`, which means its kept position.
  - **A new act** forgets `returnscene` and `savedscene`: the script
    command `act` calls `0x4233b0`, which removes both before the act
    starts (`0x40ab49`). So from the flat at an act's start, Hastings'
    portrait plays the act's opening on the island, wherever Poirot was
    when the last act ended. Orient Express's `act` keeps `savedscene`.
  - **In act 1:** before he has the other three, `talk 0ahpf c`
    (Poirot won't go yet).
  - **The icon:** while the scene changes, Hastings' and Poirot's icons
    crossfade at 250 a second (`0x41a16a`), and the player can't act.
  - **Inventory and notebook:** open their windows, or close the one
    open ([inventory.md](inventory.md)).
  - **Stopwatch** (`0x41ac30`): picks the place by the scene's name.
    - Ledges, beach, hotel, tennis, sanctuary, ruins and the ruins'
      tunnel are timed to the island's summit. The ruins' tunnel from its
      door and the pub's tunnel are timed to the cutters' cave.
    - `tag <place>_timing 1` (set by the story): the walk is timed.
      `total_timing` and the place's tag go up by one, the scene is kept,
      Poirot is taken there, says that place's `gen_timing` line, and
      comes back. The seventh timing adds `gen_timing 10`.
    - `tag <place>_timing 2`: the line alone.
    - Anywhere else: `talk gen_poirotadd 8`.
- **`topmenu`** (`0x40c64d`):
  - `topmenu hide` puts the drop-down up at once.
  - `topmenu <slot>` brings it down at 750 a second, fades the slot's
    icon in at 250 a second (shown even though its tag isn't set yet),
    then takes it up. That is 1.7 s, and the script waits for it
    (`0x41a13e`). The flat's scripts use it as Poirot picks each thing up.
- **Under the drop-down** (`0x41a730`), scene hotspots don't get the
  mouse right of x 288: in the top 5 pixels while it's up, otherwise in
  the top 60. The test's right end compares 736 with the mouse's y, not
  its x, so there is no right end.

## In Reluva

- `GameInfo::dropDown` gives a game the drop-down in place of Orient
  Express's bar, and `GameInfo::stopwatch` gives the stopwatch's script.
  Both are set for `euts`.
- `GameFlow::actForgetsReturn` has `Story::startAct` forget both scenes.
- As the original, the right-end bug included. It differs where
  [../KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md) says.
- The inventory and notebook slots open the windows of
  [inventory.md](inventory.md).
- For `awe game-run`'s route search, the portrait and the stopwatch are
  its `travel` actions (`travel|<scene>|1` and `|4`), clicked as a player
  would: the mouse to the top, then the slot once the drop-down is down.
  The stopwatch is offered only where it would time a walk.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above. The numbers come from
  its data (`0x4837ec` to `0x483808`, `0x48ee2c`, `0x41ac14`).
- **Scripts:** the flat's `topmenu` scripts and `menu.ingame_01`'s
  hotspots, read with `awe ac2-dump`.
- **Pictures:** Poirot's flat in acts 1 and 5, with the mouse at the top
  and with `topmenu 3`, drawn with `awe page-shot`. The script went on
  after the reveal.
- **Test:** `awe.unit.euts` "stopwatch".
- **The hit test:** `dropdownmenu.tga`'s alpha read; its clear pixels in
  each slot's square counted.
