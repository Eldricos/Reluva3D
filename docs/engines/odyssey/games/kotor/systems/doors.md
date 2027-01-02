# Knights of the Old Republic: doors

> **Status:** partial · **Code:** `src/engines/odyssey/render/area.h` (`Area::doorAt`, `Area::openDoor`), `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `genericdoors.2da`, `placeableobjsnds.2da`, door models and walkmeshes, and `end_m01aa`'s `m01aa.git` · **Confidence:** the files' facts confirmed; the sound's columns from the code; how a door is clicked and opened guessed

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

### Its sounds

To open a door, the program reads its type's `SoundAppType` from
`genericdoors.2da` (the string at 0x7413e0), a row of
`placeableobjsnds.2da`, and that row's `Opened` (0x7413d8), the sound
it opens with (0x57e9bf to 0x57ea4f). Another routine takes `Closed`,
`Destroyed` or `Used` for an object's animations 0x139, 0x132, 0x13a and
0x13b, and plays it at the object's place (0x67fd83 to 0x67ff0a)
*(from the code)*. The bunk room door's type, 48, has `soundapptype`
4, `DOOR_LHR01`, whose `opened` is `dr_LHR01_open` and `closed`
`dr_LHR01_close`; `locked` is `dr_metal_lock`. The rows' `armortype`
is `metal`, `wood` or `stone`.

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

### Where it leads

A door of the GIT has `LinkedToModule`, `LinkedTo` and
`LinkedToFlags`, read at 0x50a27d, 0x50a301 and 0x50a36b, the flags kept
at +0x240 of the door *(from the code)*. `end_m01aa`'s `end_door10`
leads to `end_m01ab`, `LinkedTo` `from_01a`, flags 2, with a
`TransitionDestin` of string 41920: `from_01a` is a waypoint of
`end_m01ab`'s `WaypointList` at (49.88, 120.26) facing east, in the
doorway at the same place as `M01aa_08d`, `end_m01aa`'s own room with a
walkmesh and no model. The program finds the link's target one way when
the flags are 2 and another when they aren't (0x53e121), each by the tag
kept at +0x230 *(from the code)*; Taris's doors' links of flags 1 name
waypoints too, so what the two ways are isn't known *(seen, not traced)*.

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
- As it opens, the door's `opened` sound plays, full within 3 metres of
  the camera and silent past 30, panned by how far it lies across the
  view *(guessed)*; then the door's `OnOpen` runs as the door, the
  one played the one entering ([routines.md](routines.md#in-reluva))
  and `GetLastOpenedBy`'s. A door `ActionOpenDoor` opens is last
  opened by whoever did it *(guessed)*. The
  bunk room door's `k_pend_door1xp` gives plot experience
  (`GivePlotXP`, not written yet).
- `AreaPlay::openDoor` opens every door of a tag, locked or not, with
  its sound and `OnOpen`, as a plot's conversation or fight would; the
  render tool's `open:<tag>` step calls it, and the world's door is
  marked open. `AreaPlay::tryDoor`, the `try:<tag>` step, tries one as
  a click would: an unlocked door opens, and a locked one runs its
  `OnFailToOpen` with the one played its opener, as the Endar Spire's
  bridge door lets the party in only so
  ([conversations.md](conversations.md#fights-in-a-conversation)).
- The world keeps each door's `Locked`, and starts it open by its
  `OpenState`, as the area does. `SetLocked` locks or unlocks it, and
  `GetLocked` gives it; `ActionOpenDoor` and `ActionCloseDoor`, queued
  on whoever, open or close it when their turn comes, at once rather
  than walking to it first *(guessed)*. The area takes each change as
  it's made: a locked door won't open to a click, and a closing one
  plays `closing1`, then holds `closed`, as their names say
  *(inferred)*.
  A door's lock is kept with its module as it's left.
- A door to another module, once open, ends the area: the game shows
  that module's loading screen, then plays it with the player at the
  waypoint tagged `LinkedTo`, else the door, on the ground there, facing
  as the waypoint does *(guessed)*; the render tool prints
  `module: <module>, arriving at <tag>`. The module left is kept as
  `modulesave.2da` says ([modules.md](modules.md)), and the party and
  the globals go on ([party.md](party.md#in-reluva)).
- A locked door run to runs its `OnFailToOpen` as the door, the one
  played its opener *(guessed)*: what the program passes isn't traced.
  On the Endar Spire, `k_pend_door01` unlocks and opens the bunk room's
  door and starts Trask's line when he leads, and its own conversation,
  `end_door01`, when not ([party.md](party.md#in-reluva)); so a
  recording of the game has it.
- Not yet: opening the second way, closing, locked doors' sound and
  feedback, `OnClick`, and `TransitionDestin`'s name
  shown over a door to another module.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x57e9bf, 0x67fd83); the
  game's files above.
- **How it was checked:** `odyssey.unit.scripts`' "world doors" case
  unlocks a door locked and open by `SetLocked` and closes it by its
  queued `ActionCloseDoor`, each change given once. The game-files
  test's `enter` step ran to the
  bunk room's door, clicked it and ran through, before it had to go
  through Trask's conversation, which locks that door
  ([conversations.md](conversations.md#in-reluva)); drawn with
  `reluva-tool odyssey mainmenu ... key hold:d:400 click:520,260 ms:2500`
  and looked at, the door opened and Trask beyond it, then the player run
  on into the corridor, the tool listing the sound named and
  `k_pend_door1xp` run. `... key ms:500 open:end_door01 open:end_door02`
  opens both, the second one locked, running `k_pend_door1xp` and
  `k_pend_door18`. The sound wasn't listened to. `... key ms:500
  open:end_door10 ms:100 key hold:w:1200` takes the player to
  `end_m01ab` at (49.88, 120.26), runs `k_pend_carth_t02` there, and
  draws the corridor; the game-files test's `reach` step follows each
  door to another module to its target, there on the ground. Not yet
  set beside the game.

## Open questions

- What `LinkedToFlags` says: which of the two lookups at 0x53e121 finds
  a link's target.
- How the program moves the player to another module through a door:
  whether it opens first, and what's said over it.

- How the program picks what's clicked, and where a creature stands to
  open a door.
- Which way a door opens: by the side the opener stands on, by `opening1`
  or `opening2`.
- What `trans` is for.
