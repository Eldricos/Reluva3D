# SimCoaster: choosing a world on the globe

> **Status:** partial · **Code:** `src/engines/tpw/ui/globe.cpp` · **Checked against:** two recordings · **Confidence:** seen, not traced unless marked

## Overview

At the end of the front end's camera path ([front-end.md](front-end.md))
a globe has risen out of the boardroom's table: the three worlds on one
ball, each a wedge with its rides and its gate. It turns behind the
Personnel File ([personnel-file.md](personnel-file.md)); after "Enter
Game" the player clicks a world, which turns to the camera, and the
camera flies down to its gate before the park loads. From 42 s to 1:25.7
in the recording
([research/footage.md](../research/footage.md#the-opening-second-by-second)).

## How it works

### The globe in the model

The globe is the part of the camera path's model
(`levels/wIntro/obstacles/Camera/camera.MD2`) under its helper
`baseobject`: a piece for each ride, named for its world in Theme Park
World's terms, `ns` (New Science) for Land of Invention, `iw` (Ice
World) for Polar Zone, `an` (Arabian) for Arabian Nights, with the ride
on it and its patch of ground: `ns01(victorianhut)`, `iw02(whalespout)`,
`an03(gate)`. Each world has a gate, `ns02(gate)`, `iw04(gate)` and
`an03(gate)`, lying 120° apart round the globe's upright axis: Land of
Invention's toward the hall, −z, Polar Zone's +x, Arabian Nights' −x.
The pieces of a world lie in the wedge about its gate.

`levels/<world>/features/atm/atm.MD2`, the parks' cash machine, has
the same globe in small.

### Turning

Measured on the recordings, the first's times unless marked:

- From the path's end (42 s), the camera comes down to the globe over
  about 4 seconds, to a close view from the hall's side, steeply above
  it, the globe filling most of the screen.
- The globe turns about its upright axis, Land of Invention facing the
  camera as the path ends, the face moving to the left: once round in
  8.95 seconds, 40° a second, the same picture coming back after 8.95
  seconds in both recordings *(confirmed)*.
- When the Personnel File closes after "Enter Game" (about 1:22.7) the
  globe turns on the way it was going, at first twice as fast, slowing
  evenly to a stop with Land of Invention facing the camera, in about
  0.7 seconds; holds it 0.7; then the camera flies down to its gate in
  about 1.3 seconds; "- PLEASE WAIT -" over the scene, dimmed to half
  its light, for 0.2 (1:25.4), then the loading screen
  ([loading-screen.md](loading-screen.md)).
- The second recording (`ch001`) is the same but for its end: the
  globe starts round at 1.5 times its speed, stopping in about 0.8
  seconds; the flight takes 0.7, the models darkening over it while the
  well's light floor stays bright; then the screen is black and
  "- PLEASE WAIT -" shows on it for 0.3. Its computer may have dropped
  frames there.

No world is clicked: in both recordings the globe turns the moment the
Personnel File closes, its pointer still at the button, Land of
Invention the only world open to a new player. With one world open,
"Enter Game" chooses it, it seems *(inferred)*. "- PLEASE WAIT -" is in
none of the game's files: its program draws it, in thin capitals like
`MENUBIG`'s, spaced out, 336 pixels across at 640 × 480.

## In Reluva

`Globe` (`src/engines/tpw/ui/globe.cpp`) finds the globe's pieces and
gates in the model, turns them about the axis through their middle, and
gives the cameras: the close view (from −z, 0.95 radians above level, 1.6
of the globe's radii away, aimed 0.3 radii below its middle, a lens of
0.7 screen heights), a blend from the path's last camera to it, and the
flight to a gate. A piece belongs to the world whose gate's direction
from the axis is nearest its own. `GlobeTurning` turns it by the clock
behind the Personnel File; `chooseWorld` takes the one open world at
once, or else a click on the world drawn under the pointer, if open; it
turns to the camera on the way the globe was going, slowing to a stop
in 0.75 seconds; then the flight and "- PLEASE WAIT -" (`MENUBIG`, 9
pixels between the letters) over the scene at half its light. The world chosen isn't used yet: the loading screen follows,
and the park isn't built.

`reluva-tool tpw globe-shot <game folder> <out.png> <degrees> [approach]
[world gate]` draws the globe turned, from the close view, on the way to
it, or on the way to a gate.

## Sources and checks

- **Where the facts come from:** the camera path model's node and mesh
  names and its pieces' places; the first recording, 42 s to 1:25.7,
  every half second; the second's `ch001`, 34 s to 1:18. The turning
  speed by how long the picture takes to come round again, both
  recordings; the turn to a world by how far the picture moves between
  frames 50 ms apart.
- **How it was checked:** `globe-shot` set beside the recording: at 0°,
  Land of Invention facing the camera as at 1:23.6, sand to its left
  and ice behind to its right; at 120°, Polar Zone facing as at 52 s.
  `front-end-run` presses "Enter Game" and gets Land of Invention, its
  flight ending on "- PLEASE WAIT -".

## Open questions

- The light in the well the globe stands in: Reluva draws the well
  ([md2-animation.md](../formats/md2-animation.md#vertices)), not its
  glow.
- What the game shows over a world under the pointer; what a click on a
  closed world does; how a world is chosen with more than one open; how
  it brings round a world that has just passed the camera. Neither
  recording has a second world open.
- Whether the scene darkens over the flight (the second recording) or
  only under "- PLEASE WAIT -" (the first).
- The close view and the timings, measured rather than read from the
  files.
