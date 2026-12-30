# Knights of the Old Republic: doors

> **Status:** partial · **Code:** `src/engines/odyssey/render/area.h` (`Area::doorAt`, `Area::openDoor`), `src/engines/odyssey/game/area_play.h` · **Checked against:** the 1.0 release's `genericdoors.2da`, door models and walkmeshes, and `end_m01aa`'s `m01aa.git` · **Confidence:** the files' facts confirmed; how a door is clicked and opened guessed

## Overview

A door of an area's GIT is a model of `genericdoors.2da` with three
walkmeshes and animations to open and close each way. The player clicks
it, runs to it and opens it, unless it's locked.

## How it works

### What a door is made of

A GIT's `Door List` gives each door's template (`TemplateResRef`, a
UTD), its `Tag`, its place (`X`, `Y`, `Z`) and its `Bearing` in
radians. The UTD's `GenericType` is a row of `genericdoors.2da`, whose
`modelname` is the model: the Endar Spire's bunk room door,
`sw_door_test001`, tag `end_door01`, is row 48, `Hammerhead1`,
`DOR_LHR01`. The UTD has `Locked`, `KeyRequired`, `Plot`, and the
scripts `OnOpen`, `OnClick` and `OnFailToOpen` among others; that door
is unlocked, runs `k_pend_door1xp` on opening and `k_pend_door01` on
failing to.

`DOR_LHR01`'s eight animations are `opening1`, `closing1`, `opening2`
and `closing2` of a second each, the poses `closed`, `opened1` and
`opened2` of no length, and `trans`. So, by their names, a door opens
either of two ways, and holds open after *(inferred)*.

### Its walkmeshes

The model's name with `0`, `1` and `2` names its three walkmeshes
([bwm.md](../formats/bwm.md)), upright walls of material 7, which can't
be walked on, 3.13 high in `dor_lhr01`. `dor_lhr010` is 5.57 across the
doorway; `dor_lhr011` and `dor_lhr012` are 0.84-wide walls that, moved
by their fifth point, (-2.79, 0.05, 0), stand at the doorway's side.
`dor_lda011` and `dor_lda012`, a hinged door's, stand where it swings to
each way. So `0` is the door closed and `1` and `2` the door opened each
way *(inferred)*.

The closed walkmesh's first and second points lie either side of the
door, 0.85 from it in `dor_lhr010`; the third and fourth are the same
moved by the fifth. They're where a creature stands to open it
*(guessed)*.

## In Reluva

- `Area` keeps each door's closed and first opened walkmeshes, moved by
  their fifth point and placed as the door is, with its `Locked` and
  `OpenState`. The closed one is in the way until it opens, then the
  opened one.
- A left click casts a ray from the camera through the pixel, by the
  camera style's view angle; the nearest closed door whose closed
  walkmesh it meets is the one clicked; the program may pick by the
  model *(guessed)*.
- The player runs to the use point on their side, giving up after twice
  as long as the run should take, then turns to the door and opens it,
  unless it's locked: `opening1` plays once and `opened1` holds
  *(guessed)*. The pointer shows while playing.
- Not yet: the doors' scripts, sounds, opening the second way, closing,
  locked doors' feedback, and doors leading to other areas or modules
  (`LinkedTo`, `LinkedToModule`).

## Sources and checks

- **Sources:** the game's files above.
- **How it was checked:** the game-files test's `enter` step runs to the
  bunk room's door, clicks it and runs through; drawn with
  `reluva-tool odyssey mainmenu ... key hold:d:400 click:520,260 ms:2500`
  and looked at, the door opened and Trask beyond it, then the player run
  on into the corridor. Not yet set beside the game.

## Open questions

- How the program picks what's clicked, and where a creature stands to
  open a door.
- Which way a door opens: by the side the opener stands on, by `opening1`
  or `opening2`.
- What `trans` is for.
