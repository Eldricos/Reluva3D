# Star Trek: Legacy: the camera and the cinematics

> **Status:** partial · **Code:** `src/engines/stlegacy/game/camera.h`, `src/engines/stlegacy/game/game.cpp` (the slots, `Game::camera`), `src/engines/stlegacy/missions/interface_trace.h` (`TracedCamera`, `TraceComparison::Camera`) · **Checked against:** `Legacy.exe` 1.0's code, the director's and the render camera's fields probed in the hosted program through STL12's opening on 1.0, and the hosted trace's camera on 1.0, 1.1 and 1.2 · **Confidence:** from the code unless marked

## Overview

Phase 8's seventh slice ([PLAN.md](../PLAN.md#phase-8-in-slices)): the
missions' cinematics, in which the game takes the camera from the
player, moves it along the map's paths or between objects while a
script waits, and gives it back; and the fade of the screen they start
with. Between them the camera is the game's chase camera behind the
player's ship, which slice 7b follows: its pivot, its look and its
smoothing frame by frame, but not its shaking on hits
([In Reluva](#in-reluva)).

## How it works

Addresses are 1.0's. 1.1's and 1.2's code is the same: the director's
0x1f00 and 0x1dc0 lower (its update at 0x61e820 and 0x61e960), the
statics below at [0x7ccac0] and [0x7ccac8] for the director, [0x743fac]
for the render camera and 0x796b80 for the fade on both; the game
camera's frame (0x52c8d0) at 0x52ca60 and 0x52cfe0, its smoothing
(0x52b9a0) at 0x52bb10 and 0x52c090, and its statics 0x2000 lower on
both.

### A cinematic

`+0x4dc` (script, hold; 0x40e820) starts one. It clears each team's
+0x12a (the teams at 0x766ca8 to 0x766cc8), calls 0x4ae040 with 0 on
the crafts that have +0x41c (0x40e7c0), keeps the interface's list of
chosen objects and empties it (the interface [0x791244], `OverViewImp`:
its vtable +0x218, 0x4dc790, copies +0x330 to +0x2270; +0x1d4,
0x4dcff0, lets each go, 0x48c520), sets [0x7a413c]+5, which the crafts'
code and the interface's read (0x4a4d7b, 0x4a7c48, 0x4e6266,
0x507828) to hold back *(inferred)*, turns the pad's rumble off
(0x4c9cc0) and makes the **cineractive director** if there's none (0x620630: 0x94
bytes, 0x620170, at [0x7cf754]), with the script if `hold` is set.
`+0x52c` (0x40e8b0) ends it: the director deleted (0x621ac0, its
destructor 0x6207f0, which doesn't let its script on), the interface's
kept objects chosen again where they're made and live (vtable +0x21c,
0x4df2a0), the teams' +0x12a set,
[0x7a413c]+5 cleared and the flight interface given back
(`ToggleStratMapOff`, [native-game.md](native-game.md#the-players-commands)).
Making the director pushes a camera of its own on the render camera's
stack (0x5a60b0) and deleting it pops it (0x5a60f0).

### The director

The director's fields:

| Field | What |
|---|---|
| +0, +4 | whether it holds its script, and the script |
| +8 | `+0x524`'s flag: the eye's path gone along at one pace |
| +9 | the camera looks along the eye's way, not at a target: 1 as it's made, 0 once a shot has a target (0x620a90) |
| +0xa, +0xb, +0xc | look along the offset's way; the eye's offset turned by the eye's way; the target's by the target's |
| +0x18 to +0x20 | a list of floats: each of the eye's path's legs' pace (0x621ba0) |
| +0x24 to +0x30 | four tracks (`CameraTrack`, 0x5c bytes, vtable 0x6e8af0): the eye, the target, the eye's offset and the target's |
| +0x34 to +0x63 | the camera it made: right, up, forward and place |
| +0x64 to +0x70 | the tracks' speeds |
| +0x80 | its clock, the seconds since it was made |

A track's: its progress (+4), where it is (+8) and its way (+0x14,
`(0, 0, 1)` as it's made), what it follows (+0x38: 0 nothing, 1 a point
at +0x3c, 2 an object by id at +0x48, 3 a path at +0x4c, 4 an object led
by its velocity, which no slot made here asks), whether a path's place
is less the point before its start (+0x50) and that start (+0x54), the
offsets' tracks having both at 1; and whether it's done (+0x59). The
director holds its script (0x61f130) by suspending it (0x41ae00), and
lets it go (0x61f1b0) by letting it on (0x41ae10).

A track is placed (0x61feb0) by what it follows: a point, there, its way
`(0, 0, 1)`; an object made (0x485eb0, +0x18 bit 4) at its place (+0xe8),
its way its node's forward (0x485cf0, +0x18); one not there leaves the
track as it was; a path, along it (below). Each is done unless a path
has it short of its last point.

### The shots

- `+0x4f4` (script, path, speed, target; 0x40a1c0): the director takes
  the camera for the script (0x61f230): another script's let go without
  being let on, and the script held unless it was. Then (0x6218d0)
  `isCineractiveDone` is set 0, and, with the path by name (0x4060c0)
  and the object made, the eye follows the path from its start at
  `speed` legs a second and the target follows the object; the offsets
  are set to nothing, +0xb, +0xc and +8 cleared (0x620b60), and the
  camera made at once. It answers 1; with the path or the object not
  there, what it last looked up, and the last shot stays.
- `+0x504` (script, eye, target; 0x40a0f0, 0x621510): the same, the eye
  following one object and the target another.
- `+0x4e4` (x, y, z, turned; 0x409f70, 0x620c80): the eye's offset,
  turned by the frame along the eye's way when `turned` is set; 0.
- `+0x524` (flag; 0x40a270, 0x621d00): +8, and the eye's path measured
  (0x621ba0): for a path of `n` points, at least two, the pace of leg 0
  is 1 and of leg `i` the first leg's length over its own, the last leg
  closing the path back to its first point; the list only grows, so a
  longer path's last legs' paces are kept past a shorter one's. An eye
  on no path clears +8. It answers a pointer, the director or its eye's
  track (0x621cca, 0x621ba6), so the trace reads it as an object.

### Along a path

A path's place at `progress` legs past its start (0x61fc00): `t` the
start and the progress, the leg `i` its whole part and `f` the rest
(0x67e6ca). Short of the start, the start's point; an open path at or
past its last point (`i` ≥ n − 1), the last point, the track done and
its way kept; otherwise, not done, the Hermite curve (0x61f480) between
points P1 = p[i] and P2 = p[i + 1]:

- the points either side, P0 = p[i − 1] and P3 = p[i + 2], taken round
  a closed path (type 2, its +0); an open path's first leg has P0 = 2P1
  − P2 and its last P3 = 2P2 − P1;
- the tangents T1 = L · unit(P2 − P0) and T2 = L · unit(P3 − P1), L the
  leg's length;
- the place h00 P1 + h01 P2 + h10 T1 + h11 T2, with h00 = 2f³ − 3f² + 1,
  h01 = −2f³ + 3f², h10 = f³ − 2f² + f and h11 = f³ − f²; its way, the
  same of their derivatives.

Worked from the path's points the probe read, this is the program's eye
to within 0.014 over STL12's opening on 1.0, and its way to 0.003
*(confirmed)*.

### Each pass

After the world's part of each pass (0x474b69, unless the game is held),
the director's update (0x620720): its clock moves on; each track's
progress by its speed times the pass's seconds (0x620460) — the eye's,
with +8 set, leg by leg at each leg's pace (the leg's of its whole
part; past an open path's end, its last leg's), the rest of the step
carried over to the next leg at the next's; each track placed; and the
camera made (0x61f950):

- the eye: the eye's track's place and the offset's, turned when +0xb
  by the frame along the eye's way;
- the way it looks: with +9, the eye's way (the offset's with +0xa);
  else from the eye to the target's place and its offset (turned by the
  target's way with +0xc);
- the frame (0x59ec10): forward that way made a unit ((1, 0, 0) for one
  of squares under 1e-7, 0x447440), right the unit of the world's up
  across it, or the world's x when it's all but straight up or down (its
  level parts' squares under 0.02), up forward across right. A way of
  parts summing under 1e-4 gives the world's axes at the eye.

It is given the render camera ([0x745fac], `Armada_Camera`; its vtable
+0x1c, 0x555190, copies it to its +0x28). Then `isCineractiveDone` is
set to whether all four tracks are done ([0x7cf790]'s +0x1c) and
`isCineractiveCancel` to whether a skip was asked (the keys' table
[0x7cf750]+4, cleared as read) with the clock past 2 seconds; either
lets the script go. The two are 0 before a director first sets them.

So `+0x524(1)` is what makes `yayapath`'s shot done at a sum of 2.62
rather than 3 on 1.0: its four points' legs of other lengths are gone
along at the first's pace (the probe's eye reached the path's end at
progress 3.0012 as `isCineractiveDone` was set, at pass 2373)
*(confirmed)*.

### The render camera

The render camera keeps its matrix at +0x28 (right, up, forward at
+0x28, +0x34, +0x40; its place at +0x4c) and its field of view at
+0x238 (cfg_CameraFOV, 0.9, the same through STL12's opening), the near
plane at +0x230 (10) and the far at +0x234, which changes as the scene
does. While the director is there the camera is its own, exactly, at
each pass's start, over the 2,806 passes of the probe on 1.0
*(confirmed)*.

### The chase camera

Between the cinematics the render camera is set each frame by the game
camera's mode (`CameraMode`, its vtable 0x6d105c): its frame (0x52c8d0)
runs after the frame's passes (0x474ba0's 0x52cfa0), and again from
0x52cf50 on some frames, only while the mode is active (+0x240). It
keeps its points in statics: the pivot (0x79b59c), the point it looks at
(0x79b5a8), each smoothed (0x79b5b4, 0x79b5c0), the eye's distance as
placed and as smoothed (0x79b56c, 0x79b570), the angles (0x79b5cc
pitch, down from level, 0x79b5d0 yaw, 0x79b5d4 roll, radians), the
player's ship's matrix as read (0x79b5e4, 0x485cf0) and the frame's
seconds (0x79b678).

Its settings are ui/controls.xml's `CameraMode` `GameCamera`: its
Properties, then the Setup event each mode is set up by
(MODE_SET_PROPERTIES, read by 0x529b40): `pivotRadius` at +0x340,
`Position` at +0x334, `positionSmoothing` at +0x350, the
`Min`/`MaxRotation` bounds at +0x288 to +0x298, in degrees times
0.0174532924 (0x6c9220). The free mode is SetupFreeCam's (MODE_SET_LOOK_AT
`force`), the one at the ship's target SetupCombatCam's (`target`), the
context menu's SetupTargetCam's. `rotationSmoothing` (+0x34c) is read
but no frame of these modes uses it *(inferred)*.

Each frame, by the mode (+0x268, its table at 0x52cb28):

- **Placed** (free 0x52b070; at an object 0x52b1b0). The eye's distance
  is `pivotRadius` times the ship's definition's `cameraRadiusScale`
  times its node's sphere; the pivot's offset `Position` times the
  sphere times `pivotRadiusScale` (both 1 unless given, read at
  0x4c8f3a; the NX-01's cameraRadiusScale is 1.1, so 1.5 times 1.1
  times its 64.8, 106.9). Free, the offset's x and z are in the ship's
  axes and its height the world's, and the point looked at is 500 along
  the angles' forward (0x59e130). At an object (mode 2, the context
  menu's, +0x2d8; mode 3, the ship's target, 0x4da440's id put there
  each frame) the whole offset is in the ship's axes, and the way to the
  object's place (+0xe8, kept at +0x2dc) gives the pitch and yaw, the
  angles added as offsets (0x52ada0 puts them where the pointer's input
  is between their bounds: the middle, still) and the pitch held to its
  bounds (0x52b2c2). With no such object it sends `NoTarget`, placing
  nothing.
- **Turned** (free, 0x52c5a0): the pointer's move since the last frame
  (0x4dab50, nothing if shorter than 2 pixels, [0x7406a4]) times
  0.008 times the options' mouse sensitivity ([0x7a3c00]+0x48; 0.49 in
  the hosted runs) plus 0.0005 ([0x7432f0], [0x7432f4]), radians a pixel
  (0x52ad10), added to the pitch and yaw with the keys' and pad's
  speeds (+0x2b0, +0x2b4, 0 in STL12's runs); the pitch held to the free
  mode's bounds (70 degrees), the yaw never.
- **Smoothed** (0x52b9a0, its second argument the free mode's speed's
  smoothing, 0x52ca06, else `positionSmoothing`). The first frame takes
  the points as placed. The pivot's own smoothing (0x52bc7b, by a
  timer's fifth power) is the pause's and strategic map's, or the free
  mode's with the flag 0x79b57c, which only the modes at an object set
  (through 0x79b584, set by the setter 0x52c130 going from free to one
  of them) and clear in their own frames (0x52bde7); so in these three
  modes the smoothed pivot is the pivot. At an object the smoothed
  point looked at goes towards the placed one by the frame's seconds
  times `positionSmoothing` (0x52a670, held to the two); free, it is
  the placed one and so is the eye's distance. The smoothed distance
  goes towards the placed by the seconds times `positionSmoothing`.
- **The camera**: the way from the smoothed pivot to the smoothed point
  (its z nothing under 0.001) gives the pitch and yaw, the roll none;
  the eye is the smoothed pivot less the forward times the smoothed
  distance (0x41cf90), with the shaking of 0x52a4c0 added: the HUD's
  MODE_CAMERA_SHAKE on hits (ui/hud/hud.xml, 0x52a7f0), random
  amplitudes drawn by 0x529fc0 from the generator at [0x751c00] (not the
  AI's), sines while their times last. The render camera takes the
  matrix by its vtable's +0x1c.

The modes change by the setter 0x52c130 (when [0x7432e4] is set): back
to free (FreeCamera, MODE_SET_LOOK_AT `force`) the angles are the look's
from the placed points (0x52a890); to the ship's target the offsets are
nothing (0x52c204). In STL12 on 1.0 the first chase pass (2,465) takes
the snap mode's 382 frames of the loading, then the free mode at angles
nothing; the context menu's object from the frame after pass 3,368 to
3,383; free again; the ambusher as the ship's target (`NewEnemyTarget`'s
CombatCamera) from the frame after 4,147, to its death at 7,253
(`NoTarget`); free again *(seen, not traced)*. Free again after the
menu, the first two frames after its key is let go are still at the
object, the free angles taken from the last (the pass 3,384's two on
1.0, 3,113's one and 3,114's first on 1.2); NoTarget's FreeCamera
activation is `delayed` in ui/controls.xml, which is likely why
*(inferred)*. A cinematic leaves the
mode's statics as they were: after one the free angles are those before
it.

### The fade

The screen's fade (`ScreenFade`, a static at 0x798b80, 0x50ce00) is
drawn over the screen (0x563080): `+0x484` (script, seconds, delay, white, wait;
0x409ce0, 0x50cf30) darkens it, `+0x488` (the same; 0x409d20,
0x50cf60) clears it from dark, the script waiting for it when `wait`
is set; `+0x48c` (0x409d60, 0x50cfa0) takes it off. Its update
(vtable +0x168, 0x50cea0) counts the delay down, then sets the frame's
change, the frame's seconds over `seconds` (less, clearing); its
drawing (+0x14, 0x50cfc0) adds it while it's at most 1, and past clear
is over, or past dark stays at 1, either letting the script on;
black, or white with `white`. Both run as frames are drawn, by the
host's frame time: the probe's change each pass varied from 0.01 to
0.1 while clearing over 3 seconds *(seen, not traced)*, so it isn't in
step with the passes.

### No letterbox

The program draws no bars in STL12's cinematics: the draws of a frame
20 and 60 seconds into the opening on 1.0 (`stlegacy run -draws`) have
no primitive across the top or bottom of the screen, only the scene,
its post-processing's quads over the whole and the panel of the ship in
view *(seen, not traced)*. `CinematicView` (`CinematicDisplay`,
0x511bb0) is that panel (misc/gui_interface.cfg), not bars.

### What else the slots do

`+0x4d8` (n; 0x409f40) is the sound's, not the camera's: it stops the
audio overlay `n` (the map at 0x76450c, AudioOverlay.cpp) and sets the
audio manager's ([0x763d8c], 0x44fd20) +0x30 to 1 and +0x20 to 1.0,
which `+0x52c` sets too; slice 8's.

## In Reluva

`Cineractive` (`game/camera.h`) is the director: its four tracks, the
curve (`samplePath`), the one pace (`evenPace`, `pacedStep`), the frame
(`lookAlong`) and the camera made as the program makes it, holding and
letting go its script; `ScreenFade` the fade. The game (`game/game.cpp`)
answers `+0x4dc`, `+0x4f4`, `+0x504`, `+0x4e4`, `+0x524`, `+0x52c`,
`+0x484`, `+0x488` and `+0x48c` with them, steps the director after the
world's part of each cycle and the fade once a cycle, and `Game::camera`
gives the director's camera, or the game camera's between.

`ChaseCamera` is the game camera: placed (`place`, as 0x52b070 and
0x52b1b0), turned by the pointer (`turn`), its modes set (`setMode`, as
0x52c130 and 0x52a890) and its frame made (`step`, as 0x52b9a0 in the
three modes), from `ChaseSettings` (`readChaseSettings`: the
GameCamera's Properties and SetupFreeCam, SetupCombatCam and
SetupTargetCam over them) and the ship's definition's
`cameraRadiusScale` and `pivotRadiusScale` (`GameObject`). The game
runs its frames as the next cycle begins, after the pointer's moves
given since the last pass (which the hosted program's frame, taken
after a pass, has used by the next pass's start) and before the
trace's line: at the context menu's object while the menu is open, at
the player's ship's target while that is a live enemy craft, free
otherwise; a frame a cycle of the cycle's seconds, or in a comparison
the hosted run's frames and their seconds between the passes
(`giveCameraFrames`). Free again, it stays at its object for the first
two frames after the menu's key is let go, counting the last cycle's. The crosshair's pick is at the middle of its
view, as the program's is. `stlegacy play` draws the director's
camera, and the game camera's between.

Not made: what `+0x4dc` and `+0x52c` do to the teams, the crafts, the
interface's chosen objects, the pad and the sound; a skip (Escape), so
`isCineractiveCancel` stays 0; the following track (mode 4) and the
director's other slots (`+0x4e0`, `+0x4e8` to `+0x4f0`, `+0x4f8` to
`+0x500`, `+0x508` and on: offsets along paths, 0x620ce0 to 0x620d90,
and other shots), which STL12 doesn't call; the fade drawn; the game
camera's shaking on hits, its snap, pause and strategic modes and the
keys' and pad's turning. The fade moves on once a cycle, by the
cycle's seconds, not the frames', and the context menu's camera turns
to its object two passes before the program's
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

The trace's `camera` line
([native-game.md](native-game.md#the-interfaces-trace)) has each pass's
camera, in the hosted program from the render camera and
the director's tracks, natively from `Game::camera`, and the game
camera's mode, frames, seconds, angles, object and the ship's matrix it
read (the hosted program's from the mode its frame last ran for, by a
breakpoint at 0x52c8d0, 0x52ca60 and 0x52cfe0, and the statics);
`play -compare` compares them in its `compare camera:` line, and the
chase camera's rule run on the hosted program's own inputs
(`Game::chaseOnHosted`) against its cameras.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's code at the
  addresses above, read with `reluva-tool pe-disasm`; the director's,
  its tracks', the path's, the render camera's, the chase camera's
  statics and the fade's fields read each pass from the hosted program
  through STL12's opening on 1.0; the game camera's mode, frames, their
  seconds ([statics+0x10c] at each frame's start), angles, object and
  ship read at 0x52c8d0 (0x52ca60, 0x52cfe0) through all of STL12 on
  each release; the options' sensitivity by a probe of [0x7a3c00]+0x48;
  `-draws` for the letterbox; 1.1's and 1.2's addresses by the same
  code.
- **How it was checked:** the unit tests (`stlegacy.unit.game`, the
  cinematics' camera) work the curve, the pace, the frame, a shot
  between objects with a turned offset, the fade and the trace's
  comparison from made-up figures by hand; the gamedata `trace` step
  records `compare camera:` over STL12's hosted run on each release
  ([TESTING.md](../TESTING.md)), alone and with the hosted hits; the
  unit tests also work the game camera's settings, placing, turning and
  smoothing at a target.

| Release | Cinematics | Shots started, ended | Passes held | Eye, furthest | Aim, furthest |
|---|---|---|---|---|---|
| 1.0 | 3 | 9, 7 | 2,869 | 0.016; 0.300 in the last | 0.77 (the opening's first shot) |
| 1.1 | 3 | 9, 7 | 2,435 | 0.017; 0.579 in the last | 0.89 (the same) |
| 1.2 | 3 | 9, 6 | 2,646 | 0.023; 0.949 in the last | 0.82 (the same) |

  Each cinematic and shot starts and ends at the program's pass on
  each release, the last cinematic (the ambusher's death) only with the
  hits given; without them the ambusher isn't killed when the program's
  is, and the last doesn't come. The eye is within 0.023 of the
  program's through the opening and the ambush's start. In the last it
  follows the player's ship with an offset turned by the ship's way,
  which the native flight has some 0.005 apart, so 0.3 to 0.95; and the
  first shot's target is the shuttle, which the native flight moves
  elsewhere. Elsewhere the aim is within 0.02.

  Between the cinematics the game camera is compared at each pass the
  hosted program and the native game both chase, as the `compare
  camera:` line's "chasing" figures say: natively, with the hosted
  run's frames and seconds given; and its rule on the hosted program's
  own inputs (its mode, frames, seconds, angles, object and its ship's
  matrix), which sets the native flight aside. Within means the eye
  within 0.5 and the forward within 0.001.

| Release | Chasing | Natively within | On the program's inputs within | Their furthest: eye, aim |
|---|---|---|---|---|
| 1.0 | 6,857 | 1,322 | 6,848 | 1.330, 0.0036 |
| 1.1 | 6,882 | 1,176 | 6,861 | 8.274, 0.0078 |
| 1.2 | 6,543 | 1,221 | 6,537 | 7.367, 0.0059 |

  On the program's own inputs the rule misses 9, 21 and 6 passes, each
  within 5 passes of a hit on the player's ship: its shaking, not made.
  Natively all but 19, 58 and 28 of the passes before the ambusher is
  made the target are within; the misses there are the context menu's
  turn two passes early (1.0) and the native ship flying up to 1.2
  from the program's before the ambush. From the ambusher's target on,
  the native flight of the Enterprise parts from the program's (from
  4,152 on 1.0, slice 6e's), and the camera with it, some 1,000 to
  1,900 apart.

## Open questions

- The game camera's shaking: what starts it, its settings and the
  generator's state (0x52a4c0, 0x52a7f0, 0x529fc0, 0x7d270c).
- Why the context menu's camera turns two passes after the native menu
  opens, and where the options' sensitivity (0.49) is set.
- What the teams' +0x12a and [0x7a413c]+5 hold back, and the crafts'
  0x4ae040.
- The following track (mode 4, 0x61ff4c) and the director's other slots.
