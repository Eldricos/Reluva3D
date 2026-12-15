# The Mystery of the Mummy: the panorama view

> **Status:** partial · **Code:** `src/engines/phoenixvr/render/panorama.cpp` · **Checked against:** game.exe's code; level 1's hall drawn and its hot spots laid over it · **Confidence:** confirmed for the drawing; the pointer's modes read from the code, not yet run

## Overview

A warp's panorama is drawn as the inside of a cube, through OpenGL: 24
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
  nothing from the next one.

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
  −1 to 1 each way, through the camera turned back, to a ray; its yaw is
  π/2 less atan2(y, x), its pitch the acos of −z. The hot spots are
  tested in those terms.
- **The pointer's modes** (0x43e340, by the kind of the hot spot it's
  over, 0x43ee70):
  - *1:* the pointer moves, 0.005 a count of the mouse's movement each
    way, kept to −1..1; the view stays.
  - *2:* the same, and the view turns when the pointer is near an edge
    (past ±0.98).
  - *3:* dragging turns the view: the mouse's movement adds to a speed
    (1/128 a count, 0x47646c), the view turns by the speed times 1/16°
    (0x476468) each step, the yaw kept to 0..2π, and the speed carries
    on and dies away, nine tenths left each step (0x476458), stopped
    once it would turn the view less than 0.003 (0x476450).
- **The keys** (0x43e9c0): the arrows turn the view 1° a step
  (0x47647c).

## In Reluva

`src/engines/phoenixvr/render/panorama.cpp` draws a strip as the cube
(`drawPanorama`), a ray a pixel through the game's table of quads, each
tile filtered as OpenGL would; `viewDirection` gives the yaw and pitch
under a point, as the game tests hot spots. `reluva-tool phoenixvr
vr-view <file.vr> <out.png> [yaw pitch fov] [--spots]` draws a view, its
hot spots tinted.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-panorama-view));
  the tables of points and quads are its data *(confirmed)*.
- **How it was checked:** level 1's hall (`warpaf.vr`) drawn every 45°
  and looking up and down: the faces meet with no seam, the floor and
  ceiling join the walls, nothing is upside down or mirrored; its hot
  spots, drawn over it, lie on the sphinx, the cabinet, the doorway and
  the hall. The unit tests (`phoenixvr.unit.panorama`): each face where
  the angles say, and the direction under the middle of the view.

## Open questions

- The pointer's modes, its speed in the drag mode and the edges' turning
  in mode 2, are read but not yet run: settled once the view is in the
  game, against the original.
- Which hot spots' kinds choose which mode, and what +0x54 and +0x58
  (moved by 4 at the edges in mode 2) are.
- Whether, and where, the game stops the pitch: no bound is in the
  look's code read so far (0x43e340).
- Whether `GL_CLAMP` showed a dark line at the tiles' edges on the
  cards of the time, as the OpenGL standard has it; Reluva clamps to the
  edge, as most drivers then did.
