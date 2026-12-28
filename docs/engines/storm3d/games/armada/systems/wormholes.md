# Star Trek: Armada: wormholes

> **Status:** partial · **Code:** `src/engines/storm3d/play/wormholes.cpp` · **Checked against:** Federation 1's Premonition and Borg brought through its temporal gates in Reluva · **Confidence:** from the code unless marked

## Overview

A wormhole (`classLabel = "wormhole_obj"`: the maps' `mwrmhole`,
Federation 1's temporal gates `mprmgate`) carries ships sent into it out
of its partner, anywhere on the map. Wormholes pair as they're made,
open for a ship in their queue, and close when no ship is left.

## How it works

### The definition

The class reads its keys at 0x44aaf0; the defaults, for one that gives
none: `AnimationTime` 2, `ClosedScale` 10, `OpenScale` 50,
`SpeedEffectRange` 50, `MaxSpeedFactor` 4, `ScaleEffectRange` 50,
`MaxScaleFactor` 2.5, and `openSound` and `closeSound`. Its scale grows
or shrinks by (OpenScale − ClosedScale) / AnimationTime a second
(0x44ac14). `AnimationRadius`, `TransportRadius`, `DisableTimer` and
`Rotation` are read and kept, but nothing was found that uses them
*(inferred)*, no code reading them being found: the disable timer starts at 0 and is
only counted down, so it never holds one shut. Both definitions in the
install open from 0.7 to 2.5 in 2 seconds.

### Pairing

- **As they're made** (0x4511f0): one global holds the wormhole waiting
  for a partner. A new one pairs with it, each pointing at the other,
  and the slot empties; with none waiting, the new one waits. So the
  first pairs with the second, the third with the fourth. Federation 1
  builds its two gates one after the other and they pair so.
- **The maps** keep each wormhole's partner too; on the 22 maps checked
  it's the wormhole next to it in the file, as making them in order
  pairs them *(inferred)*.
- **`LinkWormHoles(a, b)`** (0x4516a0) makes each the other's partner;
  their old partners keep their links one way.
- **One destroyed** (0x4516f0): its partner has none, and waits for the
  next made if none is waiting already.

### Going through

- **The order:** a move order to a wormhole, or to a point within 5 of
  the nearest (0x451830), is an order through it (0x425b7e); a path the
  planner routes through a wormhole's link (cost 500) is too. Only
  ships go; a ship passing near without such an order isn't taken
  *(inferred)*. As every move to an object does, it sets the ship's
  `GotoObject` (+0x7c) to the wormhole first (0x425c05), so the ships
  sent to it neither steer round each other nor round it on their way
  ([movement](movement.md)) *(from the code)*. A Line in the Sand's late
  Borg wave, four sent together through `borg_gate1`, flew in a line
  and went in heading west in the program's memory; Reluva's steered
  round each other and the wormhole, and three went in heading
  north-east, until it set the wormhole as theirs, when all four went
  in heading west (−1.1 to −1.9 against the program's −0.8 to −1.9)
  and came out within 50 of where the program's stand *(confirmed)*.
- **Joining its queue:** the queue's point is 100 from the wormhole's
  middle towards the ship, or where the ship is if it's within 100
  (0x54dae0). Each frame of the order, the point is found again from
  where the ship is, and once the ship is within its `tooCloseToTurn`
  of it, across the plane, it joins the queue, its order becoming
  command 8; until then it heads on for the point (0x426bc0, called each
  frame by way of 0x401d26 and 0x425480) *(from the code)*. It doesn't
  wait for its move to end: A Line in the Sand's four Borg ships went
  into the queue at 37 to 50 from their points, the destroyers at under
  their 40 and the battleship and cruiser at under their 50, with their
  speeds dropping to nothing, and in it slid on to their points at
  about 19 a second *(confirmed)*. In the queue, the ship is "in queue"
  to the scripts' `InQueue` (0x434e90).
- **Opening:** a closed wormhole with a partner and a ship in its queue
  plays `openSound` and opens, with its partner (0x451960); its scale
  grows to `OpenScale`. Ships don't wait for it.
- **In:** along a cubic from the ship to the middle, at first along
  its heading (tangent its heading × 0.3 d), d the ship's distance from
  the middle in three dimensions (0x54d2f0). Its height ends coming
  down at 0.42 d a unit of t, as a Hermite curve's would; across the
  plane it ends unbent instead (P″(1) = 0, no end slope given), so
  there its terms are 1.5 and −0.5 times the way left past the start's
  slope, P1 − P0 − T0 (0x54ca50) *(from the code)*. The curves in A Line
  in the Sand's memory bear it out: the destroyer's x terms 140.4,
  38.4, 106.7, −35.6 and the battleship's, ending at slopes (145, −61,
  −82) and (171, −67, 91) *(confirmed)*. It starts the moment the ship joins the
  queue (0x426ca0, 0x54cba0). Its speed is the ship's own
  +0x4a8 (0x54df48) times MaxSpeedFactor + d² (1 − MaxSpeedFactor) / R²
  within `SpeedEffectRange` R of the middle, so 4 times as fast at the
  middle (0x54df84), along the curve where the ship is: each frame t
  goes on by that over the curve's slope there, |P′(t)| (0x54de11),
  but by no more than its `yawRotationRate` turns it round the bend,
  that times the frame over the curvature times |P′(t)|, the
  curvature |P′ × P″| / |P′|³ (0x54e680, 0x54e720, 0x54df27, 0x54dfb6),
  and it's through at t = 1 (0x54e02a) *(from the code)*. In
  Assimilation's memory +0x4a8 was 20 on the
  Romulan cruisers, destroyers and battleship and the Klingon Bird of
  Prey, their `impulseSpeed` *(confirmed)*: the original's first
  Romulan wave, at the near mouth from about 194 seconds, was out of the
  far one by 204.2, its destroyers first; Reluva's, at its top speed,
  was through in a second, and at the impulse speed by about 198. In A
  Line in the Sand's memory the Borg destroyer sent at the transwarp
  gate at (250, 740) came to its queue at 398 and crept in at about 14
  a second, through at 403.5, and the battleship at 402.9; at their top
  speeds Reluva's were through at 398.9 and 396.9, so their raid on the
  player's west start shot its cannons 8 to 12 seconds early, killed
  the one at (1015, 5174) the program's leaves at 238, and went on to
  two more it never touches *(confirmed)*. Reluva goes in and out at
  the impulse speed: its destroyer is through at 402.9 and the
  battleship at 400.9, and A Line in the Sand's saves come 115 units
  off the program's, against 151 at the top speed; Call to Power's stay
  27 off, and of the other 18 only A Good Day to Die and Assimilation
  play differently ([saved games](saved-games.md)) *(confirmed)*. The
  program's battleship joined at (125, 65, 691) at 396.33, crept 5 in
  its first second, went on at 20 a second and was through at 402.75;
  its destroyer, curving from (140, 56, 802) at about 398, was through
  by 403.25 *(confirmed)*. With the turn held to 0.72 radians a second
  Reluva's battleship is through between 401.9 and 402.9 and its
  destroyer between 403.9 and 404.9, against 400.9 and 402.9 without;
  A Line in the Sand's saves come 113 off, Call to Power's 27 and
  Assimilation's 64, against 115, 27 and 63 *(confirmed)*. The step,
  run on the program's own two curves from 398.53, gives their t a
  second and a half, three and four and a half on within 0.01 of
  its, and both through by 403.3 *(confirmed)*. With the curve's
  unbent end, and the raiders let fly on across the map's edge
  ([movement](movement.md)), Reluva's battleship and destroyer are
  through by 402.9 and its cruiser by 403.9, and A Line in the Sand's
  saves come 96 off, Call to Power's 27 and Assimilation's 65
  *(confirmed)*. With
  the hunt that goes on to its way's end ([computer
  player](computer-player.md)), the impulse speed put the 20 missions
  487 units off the program's saves against 432, Assimilation's 63
  against 46, and A Line in the Sand's 148 against 139 *(confirmed)*.
  Against Assimilation's saves made again, each 44.3 seconds from 213
  to 966, Reluva's run comes 63 units off at either speed, the same
  ships a save apart *(confirmed)*. Within
  `ScaleEffectRange` it's stretched along its length
  by `MaxScaleFactor` at the middle the same way (0x54dfd2). An order
  given meanwhile is held until it's out.
- **Through:** at the curve's end the ship is put at the partner's
  middle, facing as it was, with no wait (0x54dc10).
- **Out:** along a curve 100 ahead of it across the plane, tangents its
  heading × 45 at each end, at the same speeds (0x54d3f0). At its end the
  ship carries out the order it held, or stops; it's out of the queue
  (0x54dcf0). Read in the program's memory in A Line in the Sand, the
  Borg's ships out of the transwarp gate at (3829, 3581) were 116 and
  122 from its middle at 406.6, sliding on past the curve's end;
  Reluva's stop at its end, 100 out *(confirmed)*. Their curves are
  Reluva's: the coefficients held by the ship's +0x684 put the
  battleship's end at (3740, 3626) and a destroyer's at (3737, 3601),
  95 out, where Reluva's stop at (3741, 3628) and (3732, 3603). The end
  is 100 along the ship's direction in three dimensions, so a ship
  climbing out ends nearer than 100 across the plane (0x54d3f0) *(from
  the code)*. What moves it on is the ships behind: a ship on its curve
  gives no way to one off it, which takes the whole push
  ([movement](movement.md)). The destroyer, off its
  curve at 405.3, was put 17 and 8 further on in that frame by the
  battleship and cruiser still coming out across it, their spheres
  of 44.5 and 31.4 at 46.5 and 37.2 from its own of 16.3, and pushed
  on and up
  by the battleship each frame after, 151 from the gate's middle by
  405.5 and 167 by 406.4, rising from 38 to 76, its speeds nothing
  till it moved off at 405.6 *(confirmed)*. Reluva's ships don't push
  each other, and so stop at their curves' ends.
- **Closing:** an open wormhole whose queues and its partner's are all
  empty plays `closeSound` and closes, with its partner (0x451a80).

## In Reluva

`MissionView` keeps the wormholes (`play/wormholes.cpp`), each a unit
(Federation 1's gates, built by its script) or a map object, paired as
above. A script's `Goto` to one, or the player's right click on one,
sends the ships through: on a map object's, within its model's half
width across on the screen, as on a unit (Vendetta's, which the
original's pointer named "Wormhole") *(inferred: its own test isn't
read)*; `InQueue` is whether a ship is going in or
coming out; `LinkWormHoles` re-pairs. A gate's model is drawn at its
scale as it opens and closes. Wormholes aren't fought: no unit takes
one as its target, and the computer players don't count them
*(inferred)*, as the program's wormhole is neither a craft nor a building.

`EnableWormholeTravel` gives a player leave to go through wormholes
(0x434c30); no player has it at the start (0x430e6f, 0x4312f8). With
it, the planner (`Movement::plan`) may take a linked pair's link, from
one's middle to its partner's at 500, as the program's graph links its
wormhole parts (0x40a27d) *(from the code)*. A move whose way takes one,
a computer player's, a script's or the player's own, goes along the way
to the wormhole's mouth, through, and on from the far side by a new way
to where it was sent *(inferred: when the program plans the rest isn't
read)*. Without leave there's no way through: a computer player's ships
walled in with only a wormhole out, as Assimilation's Romulans are,
find no way and stop ([movement](movement.md#the-path-planner)).

Assimilation's script gives that leave to the Romulans (player 4) as
its sixth wave, which builds no ships: `EnableWormholeTravel(4, true)`
is the only step of `WORLD_send_attack_wave_6` (Borg3S.dsl, 0x1000cfb0),
run by the rule `send_attack_wave_6_through_wormhole` when the timer
`attack_wave_6` goes off. The end of the opening cut scene, or its
cancelling, starts `attack_wave_1` at 120 seconds, and each wave starts
the next's at 320 (0x1000bc60 to 0x1000ccb0), so the leave comes 1720
seconds after the opening ends *(from the code)*. Played on with
Locutus kept away from the waves, the Romulan home ships go through it
once it comes, in the program and in Reluva alike
([saved games](saved-games.md)) *(confirmed)*.

A ship chasing a target, with its player's leave, goes through a linked
pair when that's the shorter way: to its mouth, the link's 500, and on
from its partner, against straight there; it chases on from the far
side, its order kept over the hop (0x42c803). The straight lines stand
for the planner's ways *(inferred)*. A script's `Goto` to a wormhole,
or the player's click on one, needs no leave: it's an order into it,
not a way.

Not yet: a ship's stretch (`MaxScaleFactor`; Federation 1's gates have
none).

## Sources and checks

- Armada.exe's code at the addresses given, read in the disassembly.
- The definitions `mwrmhole.odf` and `mprmgate.odf`, and Federation 1's
  scripts' imports and calls.
- Federation 1 run in Reluva: the Premonition built by the entry gate,
  sent through, comes out by the exit gate, and the script's next rule
  (the Premonition within 400 of the exit and not in the queue) fires.

## Open questions

- What a ship sent into a wormhole without a partner does; Reluva's
  stops at its middle, a choice of Reluva's own.
- What `Rotation` and `AnimationRadius` do, if anything; the model's own
  looping animation turns it.
