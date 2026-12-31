# Knights of the Old Republic: animations scripts play

> **Status:** partial · **Code:** `src/engines/odyssey/world/animations.h`, `src/engines/odyssey/world/world.h` (`World::AnimationPlay`), `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, the 1.0 release's `nwscript.nss`, `animations.2da` and the Endar Spire's scripts and models · **Confidence:** the numbers' names from the code; the humanoid's or other name by the model, inferred; how long each plays, and number 0's names, guessed

## Overview

`ActionPlayAnimation(nAnimation, fSpeed, fDurationSeconds)` has an
object play one of its model's animations. The scripts number them as
`nwscript.nss`'s `ANIMATION_` constants: loops below 100, such as the
Endar Spire's welding droids' `ANIMATION_LOOPING_WELD` (25), animations
played once from 100, and a placeable's from 200.

## How it works

- **The routines' handlers.** The program builds a table of 772
  pointers, one for each routine, by its number, at 0x54c714; routine 40,
  `ActionPlayAnimation`, is handled at 0x540230 *(from the code)*.
- **A creature's number.** Its switch at 0x5403da takes 0 to 120 to
  one of the program's own numbers, from 10000 up: 25 to 10152
  *(from the code)*. Number 0 and any above 120 take another way, not
  traced.
- **The row.** 0x69c370 takes the program's number to a row of
  `animations.2da`, by a byte of the creature's model at 0xc6: one row
  when it's 1, often another for any other model, the second often the
  first's name with a `c` before it, as `hturnl` and `chturnl` are
  *(from the code)*. Reluva takes 1 as a humanoid's model, since the
  first rows are for humans and the second for droids and beasts
  *(inferred)*. Another byte, at 0xc5, changes none of the rows for 0 to
  120 *(from the code)*.
- **A placeable's.** The switch at 0x54072b takes 200 to 213 to 10073,
  10074, 10075, 10076 and 10106 to 10116 but 10109: `on`, `off`, `open`,
  `close` and `animloop01` to `animloop10`, as the placeables' rests are
  ([placeables.md](placeables.md)) *(from the code)*.
- **How long.** `nwscript.nss` says the duration isn't used for an
  animation played once, and that a loop for -1 plays on until the next
  animation *(published)*. A loop for 0, as the welders' scripts ask
  before queuing themselves again, isn't explained.

| Number | Program's | Humanoid's row | Any other's row |
| --- | --- | --- | --- |
| 0 | — | `pause1` | `cpause1` |
| 1 | 10052 | `pause2` (7) | `cpause2` (257) |
| 2 | 10030 | `listen` (18) | `listen` (18) |
| 3 | 10032 | `meditate` (24) | none |
| 4 | 10033 | `meditate` (24) | none |
| 5 | 10038 | `tlknorm` (25) | `tlknorm` (261) |
| 6 | 10039 | `tlkplead` (27) | `tlknorm` (261) |
| 7 | 10040 | `tlkforce` (26) | `tlknorm` (261) |
| 8 | 10041 | `tlklaugh` (29) | `tlknorm` (261) |
| 9 | 10042 | `tlksad` (28) | `tlknorm` (261) |
| 10 | 10059 | `getfromgnd` (40) | none |
| 11 | 10060 | `getfromtbl` (41) | none |
| 12 | 10057 | `pausetrd` (14) | `cpause1` (256) |
| 13 | 10058 | `pausepsn` (15) | `cpause1` (256) |
| 14 | 10120 | `flirt` (32) | none |
| 15 | 10121 | `usecomplp` (44) | none |
| 16 | 10122 | `dance` (53) | none |
| 17 | 10123 | `dance1` (54) | none |
| 18 | 10124 | `horror` (74) | `horror` (74) |
| 19 | 10118 | `disabled` (270) | `disabled` (270) |
| 20 | 10118 | `disabled` (270) | `disabled` (270) |
| 21 | 10023 | `spasm` (77) | `cspasm` (268) |
| 22 | 10137 | `sleep` (76) | `sleep` (267) |
| 23 | 10139 | `prone` (79) | none |
| 24 | 10151 | `pause3` (359) | none |
| 25 | 10152 | `weld` (360) | `weld` (369) |
| 26 | 10006 | `dead` (81) | `cdead` (275) |
| 27 | 10154 | `talkinj` (370) | `talkinj` (372) |
| 28 | 10155 | `listeninj` (371) | `listen` (18) |
| 29 | 10160 | `treatinjlp` (35) | none |
| 30 | 10156 | `dead3` (375) | `cdead` (275) |
| 31 | 10163 | `kdtlkangry` (384) | none |
| 32 | 10164 | `kdtlksad` (385) | none |
| 100 | 10053 | `hturnl` (11) | `chturnl` (258) |
| 101 | 10054 | `hturnr` (10) | `chturnr` (259) |
| 102 | 10055 | `pausesh` (12) | `cpause1` (256) |
| 103 | 10056 | `pausebrd` (13) | `cpause1` (256) |
| 104 | 10034 | `salute` (16) | none |
| 105 | 10035 | `bow` (19) | none |
| 106 | 10029 | `greeting` (31) | none |
| 107 | 10028 | `taunt` (33) | `ctaunt` (263) |
| 108 | 10044 | `victory` (17) | `cvictory` (260) |
| 109 | 10044 | `victory` (17) | `cvictory` (260) |
| 110 | 10044 | `victory` (17) | `cvictory` (260) |
| 113 | 10125 | `usecomp` (43) | `usecomp` (43) |
| 114 | 10126 | `persuade` (68) | none |
| 115 | 10127 | `activate` (38) | none |
| 116 | 10150 | `choke` (72) | `choke` (264) |
| 117 | 10129 | `throwgren` (57) | none |
| 118 | 10130 | `throwgren1` (58) | none |
| 119 | 10142 | `usecomp` (346) | `usecomp` (346) |
| 120 | 10159 | `treatinj` (34) | none |

Number 19, `ANIMATION_LOOPING_READY`, comes to the same row as 20,
`ANIMATION_LOOPING_DEACTIVATE`: `disabled` *(from the code)*. Whether
the program reaches that switch for a ready creature isn't traced.

## In Reluva

- `scriptAnimation` gives the two names for a number, and
  `placeableAnimation` a placeable's. `programAnimation` finds them by
  the program's number, as a conversation's line names it
  ([dlg.md](../formats/dlg.md#animations)); where several numbers reach
  the same, the first is taken, all having the same names.
- When an object's `ActionPlayAnimation` comes up in its queue, the
  world gives the area the number, the speed and how long it plays
  (`World::takeAnimations`): an animation played once, for its length at
  its speed; a loop for 0 seconds, once round *(guessed)*; a loop for
  more, that long; a loop for -1, until another. The object is busy as
  long, but a tick for -1. An object whose model has neither name plays
  nothing and is busy a tick.
- The area plays the humanoid's name if the model has it, else the
  other's. One played once holds its last frame until its time is up;
  then the creature goes back to `pause1`. The same loop asked again
  goes on where it was, so the welders weld without a break.
  `ClearAllActions` stops the one playing.
- Only the area's own creatures play them, not the party's, which
  move by their own rules ([party.md](party.md)). A placeable goes to
  rest in the one named.
- The render tool prints `animation: <tag>, <name>` for each creature
  playing one.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  `nwscript.nss`; `animations.2da`; the Endar Spire's scripts, such as
  `k_pend_weld01`, and the welding droid's model.
- **How it was checked:** `odyssey.unit.scripts`' "world animations"
  case reads the names for 25, 100 and 3, and plays three animations on
  a creature whose last 2 seconds: one played once at twice its speed,
  busy a second; a loop for 3 seconds; a loop for -1. Drawn with
  `reluva-tool odyssey mainmenu ... key ms:500 open:end_door01
  open:end_door02 walk:29,22 ms:2500 click:398,376 ms:200 walk:30,21
  ms:3000` and again at `ms:3300`, at 800 by 600, the welding droid by
  the second room's door has its arm in another place, and the tool
  lists the three welders playing `weld`. Not yet set beside the game.

## Open questions

- What 0's way and any number above 120 come to for a creature.
- What the byte at 0xc6 is: which models are 1.
- How long a loop for 0 seconds plays, and whether an object is busy
  while a loop for -1 plays.
