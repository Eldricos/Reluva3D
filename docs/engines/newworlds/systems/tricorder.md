# Star Trek: New Worlds: the Tricorder

> **Status:** done · **Code:** `src/engines/newworlds/ui/mission_hud.cpp`, `src/engines/newworlds/render/world_view.cpp` · **Checked against:** the exe's code, and recordings of play (F1, J1, F2) · **Confidence:** from the code unless marked

## Overview

The Tricorder is the map panel at the bottom right of the play screen (and
full screen with Tab): a small 3-D relief of the ground round the camera,
the side's units on it as blips, the deposits it has surveyed, and a line
naming what's under the pointer. The briefings use it too, full screen.

## How it works

### The Tricorder

- **Its panel:** the relief round the camera at its zoom, the side's units
  on it (with the full-screen one up, the main view instead); a line naming
  what's under the pointer (else the view and zoom); COMMS, ALLY, ZOOM under
  it.
- **The line:** with the pointer over it, what's there: one of the side's
  objects in sight (FRIENDLY, NEUTRAL or HOSTILE, by the player's stance
  towards its side, then DEFENSES, STRUCTURE or UNIT), ground no unit can
  cross (IMPASSABLE), a surveyed deposit (its ore AT `<a:b>`) or the ground
  (TERRAIN AT `<a:b>`); else the view and its zoom (RELIEF X2). Map
  positions are eighths of a block, row first
  ([gmf.md](../formats/gmf.md#map-positions-in-the-game)).
- **The relief:** blocks the side hasn't surveyed, its surveyed ground, and
  the deposits it has surveyed by ore, in the map's palette shifted for the
  race (each class's band shifted in hue, saturation and value); the main
  camera's place marked, white outlined in black. A block's deposit shows
  only while one of the side's objects covers it now (the fog's surveyed
  channel, [fog-of-war.md](fog-of-war.md)). The ground the player's side has
  surveyed as the mission starts is its starting objects' marks: a
  briefing's Tricorders show the deposits' classes there only.
- **Blips:** each side's own colour, whoever it is to the player: the
  Federation blue, the Klingons orange, the Romulans green, the Taubat and
  Metar yellow, the Hubrin magenta, the Orions red; an alerted object red.
  The selection's marks blink every 10 ticks.
- **ALLY:** the player's stance towards a race (every slot of it): 1
  friendly, 2 neutral, 3 hostile. Set neutral, it turns hostile at that
  race's first shot at the player.
- **The views:** 0 Starship, 1 Relief (play's), 2 Relief orbit, 3 Relief
  fixed. Only a briefing step sets another; play starts afresh in Relief.
  The ground is drawn meanwhile as the ring hatch, the dot, or grid lines.
- **A message's face** is the large portrait at the officer's number less
  one in the race's list ([crew.md](crew.md#messages-faces)).

It draws its own small scene (0x530786–0x5308f8): a scanner object and a camera of its own.
- **State:** the view is at +0x230 (0 Starship, 1 Relief, 2 Relief orbit, 3 Relief fixed), the zoom at +0x228 (x4, x2, x1) and the size at +0x234 (small, full screen).
- **The relief:** glblgame `geo/map/scanner.geo` (small) and `scanner2.geo` (full screen). Each is five flat square sheets, one texture slot each, 2.48756 apart (z −4.975 to +4.975). They are 200 across (bounds radius 141.509) or 409.6 (289.674).
- **The zoom:** 8, 4 or 2 pixels a tile on a 128- or 256-pixel bitmap (0x531560): 16/32/64 tiles across small, 32/64/128 full screen.
- **The camera** (0x5d1cb0, kinds 6–9), with h = 800/1600 (0x663104) and s = +0x154 × 0.00125:
  - **Starship** (s = 0.425/0.625): straight down from h·s.
  - **Relief** (s = 0.21875/0.35): back 1.6 r·s and up (0.4 r + h)·s, about 75° down. It's turned with the main camera's heading (0x52f930).
  - **Relief fixed:** the same, unturned.
  - **Relief orbit:** out 1.6 r·s at an angle θ (the eye at Rz(θ) of +x), its height s·V·(3 + cos θ) with V = (0.4 r + h)/4. θ starts at a quarter turn and rises 0x100/65536 of a turn per drawn Tricorder frame (0x5d4b89, from its draw 0x52f6a0), so its speed depends on the frame rate.
  - **Relief fixed:** the orbit's camera held at a quarter turn (height 3V·s), its eye on +y.
  - **Projection:** the 40° at 0x5019c5 isn't a field of view: it's the default of a culling cone the view constructor (0x501820) sets, which the camera update (0x5d5ad0 → 0x501c60) recomputes every frame from the projection's half-diagonal. A point projects at x · F / z with F = view +0x1c × the zoom (view +0x54 = camera +0x14c / 1000). The Tricorder's zoom stays 1000 (the player's zoom, 750–8000, is the main camera's), and it fills its viewport through the same display-driver call as the main view (0x4f1d50 → 0x501b50), so both share one projection.
- **Orientation:** the sheets lie as the map does. The bitmap's columns run world +x and its rows world +y (0x531a50, the neighbour table 0x65e388), and the sheets' UVs aren't flipped. (A recording of J1’s briefing shows Starship with world +x at the top and −y to the right, not the −x this reading gave; Relief fixed has world −y at the top; Relief turns with the main camera.)
- **The sheets' content:** sheet k shows the tile record's terrain-code layer k, each byte the code plus the fill's band offset (0x531c41).
- **The focal:** the display surfaces' descriptor (slot +0x10, 0x616480; 12 such vtables) sets it to 0.8 × the drawing region's width, × the zoom (camera +0x14c / 1000, 1000 at every camera's start; the player's 750–8000 the main view's only): at 640 × 480 the main view's 512 pixels, 64° across. No field-of-view constant, ini setting or tan(). Reluva projects so (`OrbitCamera`), the small Tricorder box by its own width.
- - **The camera as play starts** (0x4de9d0–0x4de9f7): mode 2 (Reluva's Close): the eye 15000 up in the world (not over the ground), looking 45° down towards +y, zoom 1000 (player range 750–8000). Six ticks in, the jump to the side's first hub (0x54dcf0 → 0x54dba0, as JUMP TO's): the eye straight to 12000 south of it at its own height (mode 1 and 5–6: 25000; 3–4: none), no glide. On level ground the middle of the screen is 3000 north of the hub, as the R8 recording shows. Reluva does so (`WorldView::jumpTo`), for the start and JUMP TO's class slots.
- **The main view's region** is the whole screen (0x4e5910, 0x5335e0): the panels are drawn over it. So its focal is 0.8 × the screen's width (819.2 at 1024 × 768), centred. A fit to the R8 recording had preferred 0.725; a recording of F1's colony in the F2 view (2026-11-13 19:39), matched to Reluva's same view by its edges over scales 0.85 to 1.15, fits best at 1.00, so the exe's 0.8 holds (the R8 fit was off).
**The Tricorder's focal:** 0.8 × the width of the Tricorder's own widget (Tricorder +0x5c, its rectangle widget +0xc, handed to 0x616480 by 0x4f1d50/0x4ee520), not the screen's; the recordings' 1.5 screen heights (full screen and the small box alike) mean a widget laid out about 1.875 times as wide as high, clipped to what shows. Its layout (the two Tricorders made at 0x5333b0 and 0x533780 from layout descriptors) isn't read. 0x4ee380's 1024 × 768 only moves a widget's other rectangle, which the projection doesn't read. Reluva uses the measured 1.5 full screen. The small box's map widget is 138 × 128 at (12, 17) (descriptors 0x6687a0, 0x668910, 0x668a80), so its focal is 0.8 × 138. That shows the whole sheet with its margins. Recordings agree with the exe's focal but not its camera distances. Full screen (an F1 recording, the sheet turned so all four edges show): the two vanishing points of the sheet's outline give a focal of 0.94–1.01 × 0.8 of the width over three frames, and with that focal its outline fits (within about 5 pixels, two frames of different turns) a camera looking at the sheet's middle from 145.5 back and 422.6 up in scanner units (about 71° down, 447 away), where the exe's numbers give 162 back and 601 up (622). The small box (R8's, Relief X2), fitted row by row at the exe's focal, wants the camera 0.82 of the way to a point 10/64 of the sheet beyond its middle (within 2 pixels; looking at the middle doesn't fit). What makes the difference isn't found. Reluva uses the exe's focal and these fitted cameras; the full screen's other views keep the pictures they were fitted to before (J1's Starship steps), the distance cut as the focal was.
- **What a sheet shows** (the bitmap 0x531560/0x531a50, its material 0x5114e0/0x514cc0): the bitmap holds N tiles (16, 32, 64 small at X4, X2, X1; 32, 64, 128 large), 128 or 256 pixels a side, so 8, 4 or 2 pixels a tile (the classes' patterns drawn at that resolution: at X2 the grid scheme's lines one pixel of four, as recordings show them, not Reluva's earlier three of eight), but the sheet shows N − 1 of them, centred on the eye and sliding with it as it moves within its tile (the window starts at the eye's place in its tile, 0x531f40, and spans (N − 1)/N of the bitmap; the sheet models geo/map/scanner.geo and scanner2.geo, ±100 and ±204.8, have their UVs inset half a texel, which 0x514cc0 takes out). Reluva maps N − 1 tiles across. The framing doesn't change with the zoom (a recording at X4 and X2 alike; at X1 that recording's sheet is cut by the map's edge). The small box's projection is exactly its 138 × 128 map widget (descriptor 0x6687a0, applied by Create 0x5335e0; focal 110.4, centre its middle), the camera aimed at the sheet's middle (Relief: about 75° down, the sheet 114 px across at every zoom, since X1/X2/X4 only change its tiles). So the exe gives neither the larger size nor the lower place. Reluva keeps the exe's focal and the recording's aim (10 of 64 tiles beyond the middle, as full screen), which matches the recording's place but not its size; unresolved. The full-screen one is a widget of the screen's size (0x533780, descriptor 0x4e5910), focal 0.8 W, where recordings measure 1.5 H: the same kind of gap.

Reluva follows this (`WorldView::tricorderRelief`), the orbit at 20 frames a second.

**What it takes from the main camera** (its draw, 0x52f6a0): only the heading (0x52f930, into the Tricorder camera's +0x164) and the ground under the eye (0x531f40 via 0x5318c0: the main camera's +0x2c, its eye; the sheet is filled round the eye's tile and shifted by its place in it). Its pitch, distance and zoom are the Tricorder camera's own: per view its mode (+0xb4: 6 Starship, 7 Relief, 8 orbit, 9 fixed; `setView` 0x531780) and its distances (+0x15c 800 small / 1600 large, 0x663104; +0x154 175 / 280, 0x66310c; Starship 340 / 500, 0x663114); the camera tick (0x5d2270, table 0x5d530c) places the eye per mode (0x5d4a05, 0x5d4a32, 0x5d4b89). After TAB any view but Relief takes the Starship distances (briefing-only). The "+" isn't drawn by the Tricorder. Reluva centres the sheets under the main camera's eye; a second recording, framed differently at the same zoom, is the map's edge cutting the sheet there, not another camera.
- **In play only Relief and the zoom change:** `setView`'s only callers are the Tricorder's start (Relief) and the briefing (0x4d7e02, 0x4d7e1a); the ZOOM button cycles X4 → X2 → X1 (0x531660 from 0x529d90, the panel's button 3); TAB swaps the sheets' sizes (0x5316a0). A recording confirms the orbit's 12.84 s a turn and the zoom cycle.

**In briefings** (recordings of J1's, F1's and F2's): a relief step is the full-screen Tricorder at the step's view and zoom, its view and zoom named at the top ("STARSHIP X2"), on the black grid-lined screen, the step's text and scene boxes over it; the sheet plain relief (no deposits' classes), round the step's target. The Starship view is straight down (64 tiles at X2; J1F020's sheet about 297 game pixels across, as a focal of 1.5 screen heights gives); J1F019's sheet is smaller and off centre only because its target is the Klingon hub near the map's corner (the exe's step names "~Kln Colony Hub", which Reluva's table had lost as the whole map), the map's edges clipping the sheet; that fixed the Starship view's turn too: world +x at the top, −y to the right (Reluva had it half a turn round). Reluva draws them so (`Mission::drawBriefingTricorder`); before, the main map in its colouring mode.

**The small box, from a recording** (play, X4, X2, X1): the same sheets (16, 32, 64 tiles) and framing as full screen, the far edge about 18% down the map, the near edge off its foot, the cross at its middle; the map near square (about 1.1 across to 1 down) under the readout line ("TERRAIN AT (x:y)", "IMPASSABLE"), COMMS, ALLY and ZOOM under it. Reluva's box is so (its panel wider than the game's), at the full screen's focal of 1.5 of its height. A briefing's sheet carries the colony's buildings as blips, and its top line the readout while the pointer is over it; its deposits' classes the game shows only round the colony (surveyed ground): Reluva marks the player's starting objects' fog in a world of their own and shows the classes there.

**From a recording** (F1, full-screen Relief at X2, the game at 640 × 480):
- The sheets are a square of the zoom's tiles (64 at X2 full screen), not the whole map; beyond them the full screen is black with dark-blue grid lines every 20 pixels (about 10, 30, 60), the small box plain black.
- The full-screen view takes the whole screen, its cross at the screen's middle, the panels over it.
- The cross lies about 10 of the 64 tiles beyond the sheet's middle, the eye where the exe puts it over the sheet's middle (about 69° down), with a focal of about 1.5 screen heights. Reluva draws the full-screen Relief so; the other views and the small box keep 1.2 (not measured).
- Relief turns with the main camera, in steps as it turns; zooming the main camera leaves the Tricorder's scale alone.
- Blips: each side's colour, outlined in black; a unit a 7-pixel square, a building a 9 × 13 box with a black square near its top.

## In Reluva

The panel and its line are drawn by `src/engines/newworlds/ui/mission_hud.cpp`;
the relief's scene by `src/engines/newworlds/render/world_view.cpp`
(`WorldView::tricorderRelief` in the data viewer's maps page). Tests:
`tests/engines/newworlds/unit/render.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** recordings of the full-screen and small Relief
  (F1 at X2, J1's, F1's and F2's briefings).
