# Star Trek: New Worlds: the play screen's interface, keys and cursors

> **Status:** done · **Code:** `src/engines/newworlds/ui/mission_hud.cpp`, `src/engines/newworlds/ui/mission_input.cpp`, `src/engines/newworlds/ui/cursors.cpp` · **Checked against:** the exe's code, the retail `Readme.txt`, and recordings of each race's play · **Confidence:** from the code unless marked

## Overview

Over the main 3-D view the play screen has its panels: New Worlds (the
stock and COLONY SIZE), Communications, the Tricorder
([tricorder.md](tricorder.md)), Operations (the selection, the build and
vehicle menus, Staff, Research), and the Playbook of orders a double click
opens. The keys and mouse are as the retail `Readme.txt` lists them, and
the game draws its own cursors.

## How it works

### The in-game interface

**The theme.** Each race has a 0x190-byte interface theme: the Federation's at 0x659a28, the Klingon's at 0x659bb8, the Romulan's at 0x659d40 (picked at 0x4df9b5). Its fields are resource ids:
- **Pictures:** +0x40 logo32, +0x44 wallpapr, +0x48 corner, +0x4c border.
- **The window frame (the `sqre/` set):** +0x50–0x58 asycnr01–03, +0x5c/+0x60 asytop01/02, +0x64 asybleft, +0x68/+0x6c asybot01/02.
- **Buttons:** +0x70 opacbutt, +0x74 closebut, +0x78 basebut1, +0x7c basebut, +0x80 vcr, +0x84 mnmxbut, +0x88 stogbut, +0x8c okbutt.
- **Fonts:** +0xac on, seven containers, the same Federation ones for every race (fepnttle, fe8pt, fe5pt...): so every side's HUD is in the Federation fonts.

The interface manager loads them at 0x526170 into globals (0x84aa08 on).

**Frames** (built at 0x526480, drawn by 0x525100):
- **Corners:** each corner picture holds a top corner (x 0–11, y 0–16) and a bottom one (x 13–24, y 0–21); the right-hand ones are mirrored.
- **Edges:** the top bar is 17 high, the foot 22 and the sides 12. They repeat at 1:1 from the inside's edge.
- **Inside:** filled with the window's colour (black on the HUD) at its alpha.
- **The HUD style:** every corner from asycnr01 but the top right, from asycnr03.
- **Title:** centred, in fepnttle: white for the Federation and the Romulans, orange for the Klingons (recordings of each; the Klingon one's (240, 150, 40), the video's own colour washed out by its compression).
- **Opacity button:** 12 × 12, 19 in from the right; its light is the sheet's (16, 16) cell. When off, the panel fades while the pointer is away.

**Button sheets** (cell tables 0x523f60–0x524260): three states each, in rows 0, 12 and 24 (dark, lit, pressed).
- **basebut:** short pill 34 × 12 at x 0, long pill 45 × 12 at x 34. Labels are centred, in fe5pt.
- **vcr:** 19 × 12 cells at x 0 (<), 19 (>), 38 (|<), 57 (>|), 76 and 95 (square < and >).
- **closebut and stogbut:** 12 × 12 cells at (0, 0), (16, 0) and (0, 16).

**Panels** (HUD builder 0x5283d0; descriptors in .data, anchored by 0x548a70: per axis 0, W/2 − w, (W − w)/2, W/2 or W − w, plus an offset; each slides from a shut to an open place). At W × H:

| Panel | Rect | At the start | Inside |
|---|---|---|---|
| New Worlds | (W − 162, 0, 162, 315) | shown | pills along y 297 |
| Tricorder | (W − 162, H − 167, 162, 167) | shown | size toggle (4, 3); map (12, 17, 138, 128); COMMS (10, 151, 45, long), ALLY (58, 151, 45, long), ZOOM (108, 151, 41, short) |
| Communications | ((W − 320)/2, H − 103, 320, 103) | slides up with a message | portrait (12, 17, 64, 64); text (78, 17, 232, 46); DELETE (11, 86, 52); VCR \|<, <, >, >\| at x 65, 84, 103, 122 (y 86); MISSION (150, 84, 70); close (295, 86) |

**The panels move.** A panel slides from its shut place to its open one in a straight line at 0.4 px a millisecond (0x549170):
- At the start, New Worlds comes in from x = W, and the Tricorder up from y = H − 16.
- Communications is hidden until the first message (or COMMS). It slides up to H − 104 that first time and later just appears (0x529a10). Two recordings (a Federation and a Klingon mission at 1024 × 768, 30 frames a second) show that first slide at 375–390 pixels a second, the exe's 0.4 a millisecond. In the first-person camera it opens at y 0. X hides it, and no timer does.
- The opacity button's fading is off at the start (0x534390), with the button lit. A click toggles it (0x534400); turned off, the panel is straight back to opaque. When it's on, a panel fades to alpha 64 while the pointer is away, out at 0.764 per ms and in at 1.91 per ms (0x548bf0; limits and rates set at 0x548ed0). The window passes its alpha to each of its parts, so the frame, text and buttons fade together. Reluva keeps each panel's state by its title; ALLY, which takes New Worlds' place, shares New Worlds'.

**Heights by side** (the title's y and the opacity button's y): (Recordings of a Federation and a Klingon mission at 1024 × 768 agree with the New Worlds row to within a pixel.)

| Panel | Federation | Klingon | Romulan |
|---|---|---|---|
| New Worlds, Communications | 4 and 4 | 4 and 4 | 3 and 2 |
| Tricorder | 6 and 5 | 4 and 4 | 3 and 2 |

The Tricorder's size toggle sits at (6, 5) for the Federation, (4, 4) for the Klingons and (4, 3) for the Romulans. Its readout is at (18, 18).

**New Worlds by what's picked** (0x54f400). Its pills are 14 high along y 297: INFO or RAZE at 45 (40 wide), BUILD at 85 (35), STAFF at 120 (40), RSRCH at 112 (45). The page arrows are the vcr sheet's < and > at 6 and 25.
- **Nothing picked:** the summary (0x550618: colony size, a blank line, the six materials, a blank line, JUMP TO), then the JUMP TO slots (32 × 32 at x 35 and 99, y 110 on, 35 apart). Pills: BUILD and the arrows.
- **The hub:** STAFF, INFO and BUILD.
- **The yards and the resource processor:** RAZE and BUILD.
- **The labs:** RSRCH and RAZE.
- **Storage and the transporter pad:** BUILD.
- **Other buildings:** RAZE and BUILD.
- **A unit:** the arrows only.
- **A multiselection:** no buttons. Cells are 46 × 48 from (12, 33), filled a column of five at a time, three columns, 15 to a page; the portrait at (7, 3) in its cell, the health bar 32 × 3 at (7, 37).

CREW is never shown. mnmxbut is loaded and never drawn.

**What New Worlds shows at the start.** Nothing is selected in the world; the HUD builder (0x5292f4) instead pushes the player's named selection sets (the level setup's name table, 0x5a6a7e; each starting object names its set, 0x5a652b) into New Worlds and the groups' history.
- It goes through them in the level's order, skipping empty ones and those named with a leading "~".
- Each is pushed in turn, so the panel shows the last one with a member. R8's is "Photon artillery" (its two type-87 units), as a recording shows.
- Reluva keeps the sets per side in `selection_sets.cpp`. The starting vehicles take their sets from the level's named records of their type and spot; the two tables round the spot to within an eighth.

**The groups' history and JUMP TO.** They are separate things.
- **The history** is the hidden Selections panel's (0x84aacc, built at 0x559640): nine rows, each a copy of a selection with its label (the set's name, the one member's type, or "<type> Group"), a 12 × 12 icon and a pin. Every selection of objects is pushed (0x559f70), single or several, group recalls too; a deselection isn't. A set already there (the same members, any order) moves to the front; otherwise the oldest unpinned row is reused; with all nine pinned nothing is. Dead members leave every row (0x559df0). The last set pushed is kept apart (+0x40c). Its pills, "Detailes" and "Detach", and the rows' clicks need the panel, which nothing in play opens; Reluva keeps only the last set pushed.
- **JUMP TO's left slots** (0x6d–0x71): the side's class portraits; a click moves the camera to the next object of the class, round again after the last, without selecting (0x54dcf0, 0x54dba0).
- **Its right slots** (0x72–0x76) are battle groups 1–5 (0x84aacc + 0x3f4). Ctrl+N stores the last set pushed, not the world's selection as it is (0x55a160): at the start, the level's starting set. The slot's picture is the first member's portrait at that moment and isn't refreshed. A click, like Shift+N, selects the group and moves the camera to its first member (0x55a190); N selects it where the camera is (0x55a2f0).
- Unresolved: the picture before the first store (type 0's portrait; Reluva shows the group's number), whether stored groups lose their dead, and whether recalling an empty group deselects (Reluva leaves the selection).

**Multiselection clicks** (0x551d70): a left click selects only that unit; a double click selects it and centres on it; a right click toggles its mark. The panel's "Delete", "Invert" and colour labels are referenced by no widget: nothing sends their events (0x1f4, 0x1f6). The page arrows are hidden while several units are selected.

**One object's pages** (0x54f400). New Worlds with one object picked is a pager. The pages fill the area from (12, 33), 138 × 260; each page's title is shown over it.
- **Titles:** recordings (a Federation colony hub and science station, a Klingon construction yard, an armed transport) show each page titled with the object's name ("COLONY HUB", "ARMED TRANSPORT"), not "Building Selection" or "Selection".
- **The player's own building:** its figures, with the sections of its class (0x54f681); then "<NAME> UPGRADE" pages listing the upgrades on offer, five to a page in rows 42 apart: each its picture, name and up to three costs ("POLYCOMP = 10T"), a click ordering it (a recording: a science station's tracking systems, phaser coil lab and away team lab).
- **Anything else:** the header alone.
- **The header** (0x552a10, 0x552860, 0x554480): the portrait 32 × 32 at (2, 0); the health bar 32 × 3 at (2, 34), green over red; lines 8 apart at (36, 0), in cyan (about 72, 232, 232 in the recordings): the race ("FEDERATION", "KLINGON"), the status, "SHIELD COVER" and, on a building's own page, "EFFICIENCY". The sections' lines are white. Each value is 70 right of its label. The status reads EN ROUTE or READY for a unit; for a building, OPERATIONAL or INCOMPLETE, or CAPTURED, EVACUATING or DESTROYED. Shield cover is High, Basic or NONE.
- **Sections** (0x5542e0, 0x5548a0) from y 44: each an icon 32 × 32 at (2, 1) and its label lines at (36, 0), the values 70 right; the text 39 high (55 for six lines), the next section max(h, 32) + 1 below.
  - The hub: Generator (Low), Officers / Crew / Pool, the bees and transports.
  - Generators: Generator only (Med., or High for the advanced one).
  - Storage: Consumer, Officers / Crew, its refined materials.
  - The construction yard: Consumer, Officers / Crew, the bees, Colony Size %, the refined materials.
  - The vehicle yard: Consumer, Officers / Crew, the refined materials, and "Manufacturing <vehicle>" with the vehicle's portrait, a 32 × 3 bar at (2, 222) and "Suspended" when stopped.
  - The shield generator: Consumer, Coverage (High, Med., Low). The transporter pad and accommodation: Consumer, Officers / Crew / Pool. The processor and mining stations: Consumer, Officers / Crew, the raw materials. Defensive weapons: Consumer. The farm: Consumer, Officers / Crew, Producer. The sickbay: Consumer, Officers / Crew, Healthy / Sick / Dead / Avg. Health. The rest: Consumer, Officers / Crew.
  - The icons are the theme's pwricon, popnicon, crfticon, pcmdicon, rcmdicon, shldicon, farmicon, medcicon and bildicon.
- **The hub's INFO** swaps to a second pager with its own page (0x551760): "Colony Details" (power; Ready, Active, Avg. Health; food; raw; refined; rows 40, 40, 40, 60, 60 high), then "Building: i of n" and "Engineering: i of n" pages for the work queued; a click on an entry asks to cancel it. The exe's queue pages list a group's items each; Reluva gives each site its own page.
- **The page arrows** (0x54df30): < and > step one page, clamped. Each works only while there's a page that way (0x5399e0, 0x539a10), shown lit (the sheet's second row, as recordings show); otherwise dark, ignoring clicks. They're shown for every single object. A new pick starts at the first page; the rebuild keeps the page.
- Unresolved: why a refresh flag (0x84d15c) rebuilds at page 1. The title strip sits where MULTISELECTION's header is, as recordings show.

**Multiselection entries** are buttons. A recording shows each portrait inside a 2-pixel bevel within its 32 × 32: light (198, 198, 200) over and left, dark (64, 66, 67) under and right; the portrait at half the brightness of the same one on its own page (an armed transport's, both in one recording).

**Command (MISSION).** MISSION (0x529c70) opens the Command panel. It is 320 × 292 in the screen's middle, 7 lower (descriptors 0x667788, 0x6678a8, 0x6679c8).
- The side's emblem at (12, 17).
- The level's name and title in white at (55, 28).
- The side's objectives in rows of 42 from (18, 72), four to a page. Each reads "Mission objective: ... - incomplete", or "- complete" once met; its text is 38 in, in the body font's light blue (0xBBE6FF).
- Page arrows at (10, 272) and the close box at (296, 272).
- The Operations panel's Command button opens it too.

**The panels over New Worlds.** The build, Engineering, research, Training and ALLY panels take one slot (0x529ae0 to 0x529c20): each opens over New Worlds at its rectangle, without a slide, and hides the one before. Their titles sit at y 7, 5 and 6 (Federation, Klingon, Romulan). Along their foot are the page arrows at x 10 and the close box at x 138, at y 295, 296 and 297.
- **Build and Engineering:** the emblem at (12, 17). Three entries a page, in a column from (50, 25), 65 apart; each is the side's 90 × 60 cell (ptrt/f-s, k_s, r_s) with the 64 × 60 large portrait. A text box at (20, 218), 127 × 75: the entry's name and description, then up to four costs ("Dilithium = N g"); "Supplied Prefabricated / No materials required." for none; "insufficient resources" for a vehicle. The build panel's "Per" and "Demo" pills (52 and 96) do nothing.
- **Research:** the emblem at (12, 17) (the Federation's at (7, 17)), its words at (51, 20). Topics in rows 50 high, 54 apart, from (15, 80): an icon at (2, 2) and the text at (38, 0), e.g. "Study Of Disease :\nResearch in progress.".
- **Staff** (0x5459b0): officer cards 48 high, across the inside. Each has the face (32 × 32 at (2, 0)) and four lines at (36, 0): rank and name, speciality, skill (Untrained to Expert), and the building or "Off planet". Pills along the foot: the page arrows (8, 299), "Training" (58, 296, 55 wide) and the close box (137, 299).
- **Training** (0x5577a0): the emblem, its words at (45, 18), and rows 42 high from (16, 72). The game's grid has two columns of 138 that can't both show in the panel; Reluva shows one.
- **ALLY** (standing orders, 0x55bac0): the emblem, its words at (55, 28), then rows from (16, 84), 34 apart. Each has a race's emblem (lbp/gui/fedaln, klnaln, romaln, tbalmt, hbalmt, mtalmt, orionaln, rromaln, rtaualn) and its text at (34, 0). A click opens the "Posture" box in the screen's middle (0x52f350): a three-way control, stances 1–3. The exe has no Friendly/Neutral/Hostile strings; Reluva's labels.

**Status, Operations, Selections** are built at the start, shut at H − 16. A recording of R8 shows nothing along the screen's foot, so Reluva doesn't show them; nothing but their own toggles opens them.

**The Tricorder's row and line.**
- The bottom row is relative to (10, 151): COMMS (0, 45), ALLY (48, 45) and ZOOM (98, 41). The Federation's row is at y 149 with ZOOM 35 wide (0x6687c0, 0x668930, 0x668aa0).
- Its readout is one string (0x530020): a space, the view's name padded to 13 ("Relief       "), then the zoom (x4, x2 or x1). An object's name or "Terrain at <x:y>" replaces it under the pointer.

The builder also makes Staff, Status, Operations and Selections panels, hidden at the start. No panel is titled "Command". In a recording of R8 at 1024 × 768 the rectangles match to a pixel or two; the Tricorder's readout ("RELIEF" at x 20, its zoom at 81, y 21) is from that recording.

### The selection panel

The won and lost screens: won, the race's emblem (the game never shows its
`f_win` tiles); lost, the lose tiles ([gui.md](../formats/gui.md#emblem-screens)).

### The colony overview

JUMP TO's left column shows, per race, the portrait of the type each slot
jumps to: the hub, the mining stations, the defensive weapons, the
defensive artillery, the fighting vehicles.

### Orders

The playbook a double click opens, as a column of icons beside the
Tricorder: for another side's object, the attack orders (and capture, for
armed APCs on a building), or the scans when the selection is all scouts
and science vehicles; for one of the colony's buildings with mobile shield
generators selected, protect area; otherwise, on the ground, the move
orders. Each entry is an icon, its name and the order: follow and attack,
assault, capture, the three scans, attack en route, protect from
location, move without attacking, back to the rally point, protect area.

What a unit was last told decides how it fights: a move fires on the way
(but a cloaking unit doesn't); attack en route too, cloaking units
included; an assault fires from where the unit stands; protecting holds a
spot and goes after whoever attacks the side (or, protecting an area, the
buildings named), then comes back; parked at the rally point it holds
there. None: it fights from where it stands (as after any order once
it's done). An object's live attacker is the one it recorded, while
that's alive, built, uncloaked and hostile to it; no timer, no distance.

- **Order kinds, traced (the object factory 0x5e5ed0; the ground orders 0x5e5c30):** 1 attack (Follow and attack: approaches, follows), 2 assault (Assault enemy/location: each weapon given the target, the unit stopped, never approaching), 3 fire at will, 4 capture (wear down to 80%, close in within 1000, a team of 10 for 336 ticks, then the building changes hands), 5 protect area (the threat nearest among the protected objects' attackers, attacked with a full attack, else back to its post), 6/7/8 engineering/medical/science scans, 9 the AI groups' target set. The ground orders: 1 move (Move without attacking; fire at will on arrival, but for types 35, 149, 200, 229, 230, which cease fire. Traced since, 0x5e5c30 and the cease-fire task 0x5fe1d0: the move and its partner run side by side and end together, and for every other type the partner is fire at will, so their move fires on the way as attack en route's does; the cease-fire task only brings the turrets home, never looks for a target and never fires back, so a cloaker on a move fires at nothing, staying cloaked, until it's there (35 the Romulans' cloaked tank, 229 the Klingons' cloaked disruptor tank, 230 the Romulans' cloaked APC). Reluva's already so: a move clears the target, and a moving cloaker on one neither looks nor fires back. What the group does after its report on arrival (0x5e65f0) isn't traced), 2 attack en route, 3 put there (the ground mover's place step, 0x5fa990: the point if free, else the first free one on rings 10 degrees apart from 2000 out, 1.25 times further each ring within 50000, in the one tick; fliers not moved, 0x5fad20), 4 protect from location (the whole side's objects, its post the point; corrected: the docs had it as kind 5's), 5 protect the side's objects within 30000 of the unit (round the unit, not the point), 6 protect itself; the UI gives only 1, 2 and 4 (Return to rally point is no order: the unit goes back to its parking group). The AI's groups give 3: a patrol's, sweep's or assault's in mode 3, 5 or 6 (0x5e0510, 0x5e0a40) and a mode 3 guard (0x5e0f30) put each unit at the first waypoint as it joins, where Reluva had driven them there (`World::placeNear`; F1's opening Klingon assault, mode 3, so appears at its waypoint), and at the last a mode 5 or 6 group protects so. The object byte +0x1d is written (1 for a building with a level dock, 0 while a capture's pending, 1 once it's done) but never read: no behaviour. Reluva's orders do as these. Since: a capture pending on a building (+0x1e, set with the order, cleared when it's taken or dropped) keeps it out of everyone's own pick of a target (0x5d18c0), so only the capturing unit's attack wears it down (`Unit::capturePending`; state version 32).

### Keys

The retail `Readme.txt`:

- **Hot keys:** Tab full-screen Tricorder; Space jump to the last reported
  event; Home the colony hub; V vehicle menu (with a vehicle yard), B
  building menu, C construction queue; Shift+V / Shift+B cycle units /
  structures; F1 full 3D camera, F2 isometric, F3 close-up isometric, Q
  cycle cameras; Z / X record / recall a camera position; A, T, S, P select
  all APCs, tanks, science vehicles, photon artillery; Ctrl+1-5 set a
  group, 1-5 select it, Shift+1-5 jump to it; Esc quit to the menu; Pause.
- **Isometric camera:** left click selects, right click cancels, double
  left click (with units selected) opens the Playbook; the pointer at the
  screen edges or the arrow keys scroll; Ctrl+left / right click and
  numpad 8 / 2 zoom; numpad 4 / 6 rotate.
- **Full 3D camera:** associated with a unit or structure after a double
  left click (orbits and follows it) or free (right click); double right
  click on the terrain or the Tricorder jumps there; arrows move and
  strafe; numpad 4 / 6 rotate, 5 reverse, 8 / 2 zoom, 7 / 1 raise / lower,
  9 / 3 or PageUp / PageDown pitch.

As the exe has them: Shift or Ctrl + B / V take the camera to the next of
the colony's buildings / fighting vehicles; A, G, S, T, P select the
colony's vehicles of a kind; battle groups 1-5 are stored and recalled as
in [The in-game interface](#the-in-game-interface). The window losing the
focus freezes the mission: no time passes and nothing on the map can be
touched, and nothing says so. The Pause key is the system's pause.

### Mouse cursors

- The game hides the system cursor (WM_ACTIVATEAPP, 0x55fd5b: SetCursor(NULL), ShowCursor(FALSE)) and draws its own in software, colour-keyed at the pointer less the picture's hotspot, over everything, on the front and back buffers (0x56b4f0, 0x56ae90). No picture is animated.
- The pictures: glblgui.cat lbp/gui/*.lbp (paletted, key index 255), in the races' theme order (0x659a28 / 0x659bb8 / 0x659d40, the same for all three): point (16 x 16), attack, move, build, protect, dem, pers, select, nopoint (16 x 16), noattack, nomove, nobuild, scan2, nodem, nopers (32 x 32); hotspots (0x849dc0, filled at 0x524390) (0, 0) but select (15, 15), nopoint (4, 7), noattack (15, 15). The loader (0x526170) appends them after the front end's own point.lbp (0x525f3a), so a list index is the slot + 1.
- Which (0x5411d0, from the world view 0x549ed0 / 0x54a890, given what's under the pointer and the order state): placing a building, build or nobuild by the placement test; demolish, dem or nodem; personnel transfer, pers or nopers; otherwise the order rules' action under the pointer (0x84bd60): attack for an attack order, move to a ground point, build for construction or repair, protect for orders 4-5, scan2 for the scans. No edge-scroll, busy, capture or repair cursors exist.

## In Reluva

The panels are drawn by `src/engines/newworlds/ui/mission_hud.cpp` with
the side's pieces (`GameUi`, `src/engines/newworlds/ui/game_ui.cpp`); the
keys and mouse are `src/engines/newworlds/ui/mission_input.cpp`, and the
game's controls are the launcher's Game Controls, rebindable there
(`src/engines/newworlds/ui/controls.cpp`); the cursors
`GameCursors` (`src/engines/newworlds/ui/cursors.cpp`). The launcher's
manual pause stops the mission as the system's pause does. Tests:
`tests/engines/newworlds/unit/front_end.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given; the
  retail `Readme.txt` (Windows-1252 text); recordings of each race's play
  for the colours.
- **How it was checked:** the panels against recordings of the Federation,
  Klingon and Romulan play screens (November 2026,
  [research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md)).
