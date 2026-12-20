# The Mystery of the Mummy: the panorama view

> **Status:** partial · **Code:** `src/engines/phoenixvr/render/panorama.cpp`, `src/engines/phoenixvr/game/look.cpp` · **Checked against:** game.exe's code; its software drawer run under emulation, pixel for pixel; recordings of the original's first views; level 1's hall drawn and its hot spots laid over it · **Confidence:** confirmed for the drawing and modes 1 and 2, run against the original under emulation; mode 3 read from the code

## Overview

A warp's panorama is drawn as the inside of a cube: 24
quads, a 256 x 256 tile of the picture's strip on each
([vr.md](../formats/vr.md)), seen from its middle. Where the camera
looks is three angles and a zoom; the same angles place the hot spots
([tst.md](../formats/tst.md)) and the pointer.

## How it works

### The cube

The game draws with its software drawer (type 0, 0x440a10;
[menus.md](menus.md#how-the-game-runs)); the OpenGL drawer (type 1,
0x443290) is in the program but never made.

- **Its corners** run from −255 to 255 on each axis, 26 points in a
  table (0x481d50): the corners, and the middles of the edges and faces.
- **Its quads** are four of those points each (0x481e88), 24 in all,
  their corners given the texture's (0.5, 0.5), (254.5, 0.5), (254.5,
  254.5) and (0.5, 254.5) texels, in 8.8 (0x440bb0). Quad *n* shows the
  strip's tile *n*, so a face's four tiles are its top left, top right,
  bottom right and bottom left.
- **The faces**, as the strip holds them: y = +255, x = +255, x = −255,
  y = −255, then z = +255 (the ceiling) and z = −255 (the floor). Turning
  right from the first face comes to the second, then the fourth, then
  the third.
- **The OpenGL drawer's** tables (0x482008, 0x482140) are the same, its
  quads read the other way, each tile filtered linearly with its edges
  clamped.

### The camera

`0x44b0b0` sets it from four floats: yaw, pitch, roll and zoom.

- **The zoom** is the angle across the view: x is scaled by 1 / tan(zoom
  / 2), y by the width over the height as much again, so the pixels are
  square. The screen is half the width over tan(zoom / 2) pixels away
  (+0x9c).
- **The turn** (0x457a50) is by the yaw less π/2, the pitch and the
  roll, kept as floats; its rows are times the scales for the drawing
  (+0x3c), and it is kept the other way for the pointer (+0x6c).
- **So:** yaw 0 at pitch π/2 faces the first face, level, upright and
  not mirrored; yaw grows turning right; pitch 0 looks straight down,
  π straight up.
- **At first** (0x43a94e): yaw 0, pitch π/2, zoom 85° (1.4835 rad).
  The zoom moves by 5° (0x476478), from 45° to 100° (0x43eb88).
- **The OpenGL drawer's** (0x443cf0) is `gluPerspective` with a vertical
  angle of 0.84 of the zoom (48.128 to degrees, 0x476638), 4% wider at
  85° than the software drawer's.

### The drawing

Each frame (0x4410b0), the 26 points are turned into the camera's space
(0x44ee20), each with a code of the sides it is inside: in front (z ≥
1), and within x = ±z and y = ±z. A quad (0x4413d0) is passed over if one
side has all its corners out. If all are in front, each corner is
projected: 1 / z, the screen's x as x / z times half the width plus half
the width, y as half the height less y / z times it, and u and v times 1
/ z. Else the quad is first clipped by z = 1, then projected. It is then
clipped by the screen's right, left, bottom and top edges, each only
where a corner is out of it. The clips are Sutherland–Hodgman, edge by
edge from the first corner to the second (0x44d920, 0x44dd90, 0x44e110,
0x44e490, 0x44e780); a polygon left with under three corners is dropped.

The polygon is filled a row at a time (0x44ea10): from its top corner,
the right ends follow the corners in order and the left ends go back;
each edge starts at its corner's x in 16.16 with no step to the row's
middle, a row being its y cut to a whole number. A row is drawn from its
left end to its right where the left is less (0x458ae0): u and v are
found exactly every 32 pixels, by 1 / z, and stepped in 8.8 between;
the step of the last 32 serves for what's left. The texel's place is
taken a pixel ahead, before the step, so each 32 after the first starts
with the pixel the last step reached; a row starting on an odd pixel has
that pixel first, on its own. Each pixel is its texel's, with no
filtering: the tile's (v >> 8, u >> 8).

The arithmetic is the x87's at 53 bits, as Windows sets it: what the
code keeps on the FPU's stack is a double, what it stores a float.

### The filter

With the filter on ([menus.md](menus.md#the-options-panel-4)), the
panorama is drawn twice as wide and high, the camera's turn and scale
the same (0x44b180), and halved (0x44d6a0). Each pixel of the half
is four of the big one's round its (2x + 1, 2y + 1): its corners where x
+ y is even, the middles of its sides where it's odd. Each 5-6-5 channel
is summed with what the last pixel's division by 4 left over, from 0 at
each row's start, and divided by 4. A row's last pixel takes the next
row's first, and the last row reads a row past the big picture. The big
picture is the game's own, `operator new(0x258000)` (0x44105e), after
the view's half (0x44104b); on Windows NT an allocation that big gets
fresh pages of its own, past whose end the row read is zeros, black
*(inferred)*. Run in Reluva's x86 emulator, whose allocations follow
each other, the row past it was the top two rows of the screen shown.

### The pointer and the hot spots

- **Where the pointer points** (0x44b320): its place in the window,
  −1 to 1 each way (right and down positive), in pixels from the middle
  at the screen's depth, through the camera turned back, to a ray; its
  yaw is π/2 less atan2(y, x), its pitch the acos of −z. The hot spots
  are tested in those terms. 0x44b3d0 goes the other way: the angles'
  point 1000 out, through the camera, is seen if it's 1 or more deep.
- **The mouse** (0x43f862): each `WM_MOUSEMOVE` gives the move since
  the last; with the pointer hidden, the game puts the cursor back in
  the window's middle (`SetCursorPos`), which makes a move of its own
  back. 0x43e1f0 *keeps* the last move rather than adding them up, and
  each step reads it and clears it. So a step sees the move back to the
  middle, the mouse's own move turned round, and each mode subtracts it:
  in effect, the mouse's move, right and down positive: so the original
  ran, under emulation.

### The pointer's modes

The mode is at +0x94c8. 0x43ee70 sets it, by a table of four (0x43eeec):
0 shows Windows' cursor (0x4402d0), the others hide it (0x4402f0); 3 also
puts the pointer in the middle, looking where the view does.

- **Which mode** (0x43e340, each step): on a still (the warp's entry
  at +8 is 1) mode 1, unless it's 0 or 1 already; on a panorama the
  default (+0x94c4). The default is 3 at first (0x4384aa, by 0x43ee50)
  and the scripts' `Cursor_Mode` sets it: every level calls
  `Cursor_Mode(_CURSOR_BOUND)`. The constants (0x480bc8) are
  `_CURSOR_STATIC` 1, `_CURSOR_BOUND` 2 and `_CURSOR_FOLLOW` 3.
- **1, static** (0x43e881): the pointer moves 0.005 a count (0x47644c),
  kept to −1..1, its angles found as above (the renderer's +0x38,
  0x44b320 in all three renderers' tables); the view stays. A still's
  hot spots are so tested as a panorama's: going to a still puts the
  view at yaw 0 and pitch π/2 and moves the pointer's angles with it
  (0x438d1f to 0x438d45), the zoom kept. Run under emulation, level 1's
  safe, a still, drawn with the pointer at 15 places over and beside its
  keys' hot spots, was the same as Reluva's at every pixel, the pointer's
  look over a hot spot or not included, once Reluva's pointer was put at
  the original's own place: the emulator's mouse moves it in steps of
  0.005, 1.6 pixels across and 1.2 down, so it lands up to a pixel from
  the place asked.
- **2, bound** (0x43e56f): the same, then the edges. Past −0.98 or 0.98
  (0x476444, 0x476438) the turning speed that way (+0x54 for the yaw,
  +0x58 for the pitch, in sixteenths of a degree, 0x476468) grows by 4
  (0x476440), and the pointer is drawn back 0.005. The view turns by the
  speeds, wrapped to 0..2π, and is clipped (below). The pointer is then
  put where its angles, found before the edges, are seen (0x44b3d0),
  through the camera the renderer drew the frame with (its +0x3c), not
  the view just turned: so it's where it was, on the nearest pixel
  (0x44b4a8), the drawing back undone. Last, the speeds keep nine tenths
  (0x476458), and stop once they'd turn the view less than 0.003
  (0x476450). So the pointer past an edge stays there, and the view
  turns faster, up to 2.5° a step, for as long as it's left there; moved
  in, the turning dies away. Run under emulation, the original turned
  so, right and down, the pointer at the edge throughout.
- **3, follow** (0x43e3ca): no pointer: the mouse's move, times the
  sensitivity (+0x9496, 128 at first; `Cursor_Set_Speed(n)` sets it,
  0x4480a0 to 0x43e1b0, and no script calls it) over 128
  (0x47646c), adds to a speed of its own (+0x94bc, +0x94c0), right
  turning right and down looking down. The view turns by it in
  sixteenths of a degree, wrapped; the speed dies away as mode 2's; the
  view is clipped, and the pointer looks where it does.
- **The clip** (0x43f0f0, after each turn): the yaw, taken to −π..π,
  is kept within +0x40 either side of 0; the pitch within +0x44 either
  side of level; both are then wrapped to 0..2π. `Set_View_Clip(yaw,
  pitch)` sets them in degrees (0x4470c0 to 0x43f0d0); 2π each at first
  (0x438a30), and the levels' `Set_View_Clip(360,80)` keeps the pitch
  from 10° to 170°. Since the turn is wrapped before the clip, one of
  more than 10° in a step would come round past it: it comes back at
  the other bound.
- **The speeds are a step's**, and a step is a frame: the main loop
  (0x43a9b5) draws, tests the hot spots and steps the look (0x43ecb0)
  as fast as it can, with no limit on the frame rate. How fast that
  was is [below](#how-fast-it-steps).

### The keys

0x43e9c0 reads the keys held (a flag a key, at +0x94cc + 4 × the
virtual key):

- **In state 0**, the one the game plays in (0x427419), only the filter's
  key is read (0x43ec36), and the code below. The rest are read only in
  states 1 and 2 (+0xc), the developer's mode.
- **The arrows** turn the view 1° a step (0x47647c), in state 2 only;
  the clip follows in the next step.
- **The numeric pad's + and −** zoom in and out 5° a press (0x476478),
  kept to 45° and 100° (0x476470, 0x476474).
- **M** cycles the default mode from 0 to 3 and logs "Cursor mode
  changed [%d]" (0x481aa8): likely a debugging key, as the filter's
  beside it ("Filter mode changed").

### The developer's mode

The engine keeps the last four keys pressed (+0x98cc, by each
`WM_KEYDOWN`'s key code, 0x43e290). In any state, when they're the
number pad's 4 (code 0x64), X, 4 and X, each step after the keys
(0x43ec7e) moves the state on, 0 to 1 to 2 and back to 0, and forgets
the last key so it moves once. In the developer's states, beside the
filter's key:

- **Esc** ends the script as `End` does, without letting go of what's
  loaded ([menus.md](menus.md#how-the-game-runs)).
- **V** cycles a readout drawn over the view each frame (+0x18, 0 to 2;
  0x43fd40): the engine's render times and frame rate, or its version
  ("1.8p") and credits; in state 2 **I** switches between them (+0x10).
- **M** cycles the default pointer mode, the pad's **+** and **−** zoom
  (above), and **Page Up** and **Page Down** step a number from 0 to 25
  (+0x98d0) whose use wasn't found.
- **E** opens an editor of the warp's hot spots, on a copy of them
  (+0x14, 0x44a200), drawn each frame (0x43fc70); **A**, **D**, **F**
  and **S** change them by the pointer's angles (0x449e90, 0x44a110,
  0x44a560), D and F the one under the pointer (0x44a690); **Esc**
  closes it (0x44a290). The editor was read only in outline, and none
  of its keys was seen to write a file *(inferred)*.

### How fast it steps

Since nothing in the game limits its steps, their rate was measured in
recordings of the original (a longplay, 640 x 480 at 29.71 frames a
second): in mode 2 the turning dies away by nine tenths a step, so the
rate is in how fast a turn slows once the pointer leaves the edge. The
picture's middle band was followed frame to frame by phase
correlation, and the frame-to-frame ratio of 602 slowing turns found:
its median is 0.8125, 0.9 to the power 1.97, so two steps a recorded
frame, 58.6 a second (the middle half 55.8 to 61.2). The turns
speeding up at an edge agree: two steps a frame give 4.4, 9.4, 13.4,
16.6 and 19.3 pixels in the first five frames, against 4.7, 9.8, 13.7,
17.0 and 19.7 seen; and the fastest, about 28 pixels a frame, is
2.5° a step at 60 steps a second (6.1 pixels a degree). So the game
stepped 60 times a second, once a refresh of a 60 Hz display it waited
on *(inferred)*: a machine able to draw faster still would have stepped
no faster than that, and one slower would have turned slower.

## In Reluva

`src/engines/phoenixvr/render/panorama.cpp` draws a strip as the
software drawer does (`drawPanorama`), its filter too: the same texel
at each pixel, in the same order of operations, from the strip's RGBA.
The halving sums 5-6-5's channels as the game's does, or 8-bit ones in
24-bit colour ([colour.md](colour.md)); under the last row, where the
game reads past its picture, Reluva takes black, as on Windows NT
*(inferred)*.
`Game` turns the filter on as the game's renderer does.
`viewDirection` gives the yaw and pitch under a point, as the game tests
hot spots, and `screenPoint` the other way. `reluva-tool phoenixvr
vr-view <file.vr> <out.png> [yaw pitch fov] [--spots] [--filter]` draws a
view, its hot spots tinted.

`src/engines/phoenixvr/game/look.cpp` (`Look`) is the pointer's modes,
the clip and the keys, a step at a time, as the game has them. It adds
up the mouse's moves between steps rather than keeping the last, which
is what the game's comes to. It steps 60 times a second, as the game
was recorded at, and by default draws as often as the display
refreshes, the steps still 60 a second (`Game::draw`): the view part of
the way between the last step's start and end, so a step behind, and
the pointer where the mouse has put it since the step, as the next step
will (`Look::pointerAhead`), so not waiting for it. The launcher's Frames setting draws once a step instead, as the
game. The
data viewer's Pictures tab looks round a panorama with it, 60 steps a
second, in mode 2 at first: a click
holds the mouse, M changes the mode, + and − zoom, and the details name
the hot spot under the pointer, the game's own pointer drawn there
([pointers.md](pointers.md)). Reluva has no developer's mode
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-panorama-view));
  the tables of points and quads are its data *(confirmed)*.
- **How it was checked:** the software drawer run under emulation
  (unicorn, the game's own code from 0x440bb0 to 0x4410b0, with
  `_ftol` and the allocator stood in for), on level 1's `warpab.vr` and
  on a strip whose every texel is its own place: at the first view and
  at random views, zooms and pitches, Reluva's picture takes the same
  texel at every pixel; with the filter, in 16-bit colour, the same
  colour at every pixel but for the last row, and the game's halving of
  its own big picture as described, to the pixel. Level 1's hall (`warpaf.vr`) drawn every 45°
  and looking up and down: the faces meet with no seam, the floor and
  ceiling join the walls, nothing is upside down or mirrored; its hot
  spots, drawn over it, lie on the sphinx, the cabinet, the doorway and
  the hall. The unit tests (`phoenixvr.unit.panorama`): each face where
  the angles say, and the direction under the middle of the view and
  back. The look (`phoenixvr.unit.look`): which mode a still and a
  panorama take, the static pointer, mode 2's turning at an edge and
  dying away, mode 3's coasting, the clip, the keys and the zoom. In the
  viewer, level 1's hall turned in modes 2 and 3, the pointer over the
  sphinx naming its hot spot. Against recordings of the original (a
  longplay, 640 x 480): the first view of each level's first warp
  (level 1's `warpaa.vr`, 2's `warpa.vr`, 3's `warp3wa.vr`, 4's
  `warpCCD.vr`, 5's `warpAj.vr`), its picture's middle matched to
  `vr-view`'s by correlation over the yaw, pitch and zoom: yaw 0, pitch
  90° and zoom 85° each time, as Reluva starts, the correlation 0.93 to
  0.996 with the filter on, as mode 1 has it with the view still (level
  1's hall 0.991, 0.960 without it). The OpenGL drawer's projection
  matches only at 82.5°: 4% too wide.
  Against `game.exe` run in Reluva's x86 emulator, in level 5's first
  room: the same moves of the mouse in mode 2, pushing right and then
  down past the edges and back, the view and the pointer the same at
  each of 100 steps, within 0.000002 radians
  ([research/running.md](../research/running.md#what-was-seen)).

## Open questions

- Whether every machine of its day stepped at 60: one on a display at
  another refresh rate, or with the wait for it off, would have turned
  at another speed.
- Mode 3 against the original: no warp takes it, only the developer's
  M key, which Reluva leaves out
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).
