# The Mystery of the Mummy: the panorama view

> **Status:** partial · **Code:** `src/engines/phoenixvr/render/panorama.cpp`, `src/engines/phoenixvr/game/look.cpp` · **Checked against:** game.exe's code; level 1's hall drawn and its hot spots laid over it · **Confidence:** confirmed for the drawing; the pointer's modes read from the code and run in the viewer, not yet against the original

## Overview

A warp's panorama is drawn as the inside of a cube: 24
quads, a 256 x 256 tile of the picture's strip on each
([vr.md](../formats/vr.md)), seen from its middle. Where the camera
looks is three angles and a zoom; the same angles place the hot spots
([tst.md](../formats/tst.md)) and the pointer.

## How it works

### The cube

- **Its corners** run from −255 to 255 on each axis, 26 points in a
  table (0x482008): the corners, and the middles of the edges and faces.
- **Its quads** are four of those points each (0x482140), 24 in all,
  read last to first (0x443417) and drawn with the texture's (0, 1),
  (1, 1), (1, 0) and (0, 0) (0x443f97). Quad *n* shows the strip's tile
  *n* (0x443bf9), so a face's four tiles are its top left, top right,
  bottom right and bottom left.
- **The faces**, as the strip holds them: y = +255, x = +255, x = −255,
  y = −255, then z = +255 (the ceiling) and z = −255 (the floor). Turning
  right from the first face comes to the second, then the fourth, then
  the third.
- **The tiles' textures** are 5-6-5, filtered linearly, their edges
  clamped (`GL_CLAMP`, 0x443c3e): each tile is filtered on its own, with
  nothing from the next one. This is the OpenGL drawer's; the game
  makes the software one ([menus.md](menus.md#the-options-panel-4)).

### The camera

`0x443cf0` sets it from four floats: yaw, pitch, roll and zoom.

- **The projection:** `gluPerspective` with a vertical angle of the
  zoom times 48.128 (0x476638), that is 0.84 of the zoom in degrees; the
  window's width over its height; near 0.1, far 512.
- **The turns** (`glRotatef`, in this order): the roll about z; 90° less
  the pitch about x; the yaw about y; −90° about x.
- **So:** yaw 0 at pitch π/2 faces the first face, level, upright and
  not mirrored; yaw grows turning right; pitch 0 looks straight down,
  π straight up.
- **At first** (0x43a94e): yaw 0, pitch π/2, zoom 85° (1.4835 rad).
  The zoom moves by 5° (0x476478), from 45° to 100° (0x43eb88).

### The pointer and the hot spots

- **Where the pointer points** (0x44b320): its place in the window,
  −1 to 1 each way (right and down positive), through the camera turned
  back, to a ray; its yaw is π/2 less atan2(y, x), its pitch the acos of
  −z. The hot spots are tested in those terms. 0x44b3d0 goes the other
  way, angles to a place in the window.
- **The mouse** (0x43f862): each `WM_MOUSEMOVE` gives the move since
  the last; with the pointer hidden, the game puts the cursor back in
  the window's middle (`SetCursorPos`), which makes a move of its own
  back. 0x43e1f0 *keeps* the last move rather than adding them up, and
  each step reads it and clears it. So a step sees the move back to the
  middle, the mouse's own move turned round, and each mode subtracts it:
  in effect, the mouse's move, right and down positive *(inferred: by
  the order of the messages, not run)*.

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
  kept to −1..1, its angles found as above; the view stays.
- **2, bound** (0x43e56f): the same, then the edges. Past −0.98 or 0.98
  (0x476444, 0x476438) the turning speed that way (+0x54 for the yaw,
  +0x58 for the pitch, in sixteenths of a degree, 0x476468) grows by 4
  (0x476440), and the pointer is drawn back 0.005. The view turns by the
  speeds, wrapped to 0..2π, and is clipped (below). The pointer is then
  put where its angles are now seen (0x44b3d0), so it stays on what it
  was over, the view turning under it; that undoes the drawing back.
  Last, the speeds keep nine tenths (0x476458), and stop once they'd
  turn the view less than 0.003 (0x476450). So the pointer held at an
  edge turns the view faster up to 2.5° a step, and as the view turns the
  pointer comes in from the edge, until it's inside and the turning dies
  away.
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
  as fast as it can, with no limit on the frame rate.

### The keys

0x43e9c0 reads the keys held (a flag a key, at +0x94cc + 4 × the
virtual key):

- **In state 0**, the one the game plays in (0x427419), only the filter's
  key is read (0x43ec36). The rest are read only in states 1 and 2
  (+0xc), which the game doesn't use ([menus.md](menus.md#how-the-game-runs)).
- **The arrows** turn the view 1° a step (0x47647c), in state 2 only;
  the clip follows in the next step.
- **The numeric pad's + and −** zoom in and out 5° a press (0x476478),
  kept to 45° and 100° (0x476470, 0x476474).
- **M** cycles the default mode from 0 to 3 and logs "Cursor mode
  changed [%d]" (0x481aa8): likely a debugging key, as the filter's
  beside it ("Filter mode changed").

## In Reluva

`src/engines/phoenixvr/render/panorama.cpp` draws a strip as the cube
(`drawPanorama`), a ray a pixel through the game's table of quads, each
tile filtered as OpenGL would, the same whatever the filter; the game's
own drawer draws in software and, with the filter on, draws a panorama
twice as big and halves it ([menus.md](menus.md#the-options-panel-4)).
`viewDirection` gives the yaw and pitch
under a point, as the game tests hot spots, and `screenPoint` the other
way. `reluva-tool phoenixvr vr-view <file.vr> <out.png> [yaw pitch fov]
[--spots]` draws a view, its hot spots tinted.

`src/engines/phoenixvr/game/look.cpp` (`Look`) is the pointer's modes,
the clip and the keys, a step at a time, as the game has them. It adds
up the mouse's moves between steps rather than keeping the last, which
is what the game's comes to. The data viewer's Pictures tab looks round
a panorama with it, 30 steps a second, in mode 2 at first: a click
holds the mouse, M changes the mode, + and − zoom, and the details name
the hot spot under the pointer, the game's own pointer drawn there
([pointers.md](pointers.md)).

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-panorama-view));
  the tables of points and quads are its data *(confirmed)*.
- **How it was checked:** level 1's hall (`warpaf.vr`) drawn every 45°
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
  `vr-view`'s by correlation over the yaw, pitch and zoom: yaw 0 and
  pitch 90° each time, as Reluva starts, but the zoom 82° to 82.5°, not
  85°. The frame and its buttons lie on Reluva's to the pixel, so the
  recording isn't cut or scaled; the panorama is 4% larger each way.

## Open questions

- Why the recordings' view is narrower than the code's: the zoom is
  85° at first (0x43a94e), only the keys change it (0x43eb88) and no
  script sets it (`Set_View_Clip` is the only view command they use);
  the viewport is the window's client, its width and height
  (0x443cdb). The recordings are of another release: its logos are
  Wanadoo's and 4X Technologies', its credits another movie, where this
  release's logos end with The Adventure Company's. So its `game.exe`
  may start at another zoom *(guessed)*. Reluva keeps this release's
  85°.

- How fast the game stepped: once a frame, unlimited, so its look ran
  faster on a faster machine. Reluva steps 30 times a second, a guess
  until the original is timed on the hardware of its day.
- The pointer's modes against the original: their feel, and the sign of
  the mouse's move, which comes from the order of Windows' messages.
- What the game's state 2 (+0xc), the only one with the arrow keys, is.
- How the software drawer (type 0, the one the game makes) draws the
  quads (0x4413d0, 0x44ea10): whether its picture is the OpenGL drawer's
  as this page has it *(inferred)*, and how it samples a tile.
- Whether `GL_CLAMP` showed a dark line at the tiles' edges on the
  cards of the time, as the OpenGL standard has it; Reluva clamps to the
  edge, as most drivers then did.
