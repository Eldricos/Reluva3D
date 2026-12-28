# Star Trek: New Worlds: the play cameras

> **Status:** done · **Code:** `src/engines/newworlds/render/world_camera.cpp`, `src/engines/newworlds/ui/mission_input.cpp` · **Checked against:** the exe's code, the retail `Readme.txt`, and recordings of play · **Confidence:** from the code unless marked

## Overview

The player looks at the planet through three cameras: F1 low over the
ground (free, or following an object), F2 isometric and F3 close-up
isometric; Q cycles them. The briefings' cameras are on
[briefings.md](briefings.md).

## How it works

### Cameras

- **F2 and F3:** 28000 and 15000 units up, both looking 45° down (so that
  far from their target times the square root of two).
- **F1:** 2000 units up, looking level; it tilts only a little (512 of
  65536 a turn each way). Free, the side edges of the screen turn it, the
  top and bottom raise and lower it. Following an object (a double click
  on one of the player's objects): behind it, turning with it, at 1000 (Up
  and Down: 800 to 2000); numpad 4/6 orbit it, 7/9 raise and 1/3 lower the
  camera. F1, F2, F3 or Q (or panning) end it. In F2 and F3 a double click
  leaves the camera where it is.
- **Bounds:** the camera is held within 440000 of the map's middle each
  way, whatever the player has seen; every mode lifts the eye over the
  ground under it at the end of its tick (0x5d56f0).
- **Jumps:** a double right click takes the camera to the ground there, on
  the map or the Tricorder; Space to the player's objects with an alert (hit,
  or a report: everyone beamed down, a mine exhausted), an alert lasting 41
  ticks.

- **The play camera** (traced: the tick 0x5d2270, mode 5, its keys 0x55f690, the ground clamp 0x5d56f0, the objects 0x5d5580): a free eye, not an orbit. Reluva's had dollied in to zoom, never kept out of the ground or objects, and stepped a fixed amount a key press; a recording of K2 (Reluva's) shows it under a hill, the sky seen through the ground. Now as the game's, the keys polled each tick (20 a second) while held:
  - Arrows: forward and sideways, 80 a tick faster up to 6400 a tick, stopping when let go; the pointer on the screen's outermost row or column the same (0x517c90).
  - Numpad 4/6: turn, 64 of 65536 a turn a tick faster up to 512, easing off 64 a tick when let go.
  - Numpad 8/2: zoom, the focal length's factor 0.75 to 8 (camera +0x14c / 1000, 40 a tick faster up to 320); the eye doesn't move. Traced since (0x5d46f6, 0x517c50, 0x514eb0): the first ask (numpad 8 or 2, or Ctrl + the left or right button held, 0x55da90) keeps the pointer's ray and does nothing more that tick; after, zooming in turns the look towards that ray, the eye kept, as the pitch is eased (within 64 of 65536 a turn snapped, else a spin aimed at sqrt(256 x the angle), changed by at most 256 a tick, the look turned by it less 64), no roll; zooming out doesn't turn; unasked, or at the cap, the rate eases 40 a tick to 0 (so a zoom coasts on after the key is let go), and at 0 the aim is let go. Reluva's had moved the view's middle 15% of the way to the point a tick and stopped the zoom at once on letting go; now as the game's, Ctrl + click too. Not followed: the game also puts the pointer in the middle each turning tick (0x517d00), which Reluva's platform can't do.
  - Numpad 7/1 (height, 16 to 128 a tick) and 9/3 or PgUp/PgDn (tilt) in F1's view only; F2 and F3 hold their eye at 28000 and 15000 up in the world (0x5d53b0), not over the ground they look at.
  - The eye kept at least 800 over the ground under it and 800 ahead of it (0x625850), and R + 500 from each unit's and building's origin (R its model's radius x scale), the camera moved bodily as far as it must.
  - Numpad 5: a smooth about-face, half a turn at the turn's top rate (64 ticks). In F1's view the side edges turn and the top and bottom raise and lower the eye, as numpad 4/6 and 7/1.
- **The camera kept over the ground in every mode (0x5d56f0):** the camera tick's last step, whatever its mode, lifts the eye to 800 over the ground under it and keeps the point 800 ahead along the view 800 over the ground under that point, then turns it to look at its object again. Reluva's briefing cameras (the orbits, the over-the-shoulder view, the lagged eye) now do; its play clamp compared the ground ahead with the eye's height rather than the ahead point's, now as the exe.

## In Reluva

`src/engines/newworlds/render/world_camera.cpp` holds the game's cameras
and the data viewer's free one; `src/engines/newworlds/ui/mission_input.cpp`
their keys and clicks. The camera moves in the game's 50 ms ticks whatever
the frame rate.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given; the
  retail `Readme.txt` for the keys.
- **How it was checked:** against recordings of play (F1's opening view,
  [research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md)).
