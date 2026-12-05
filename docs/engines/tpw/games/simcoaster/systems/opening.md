# SimCoaster: the opening

> **Status:** partial · **Code:** `src/engines/tpw/ui/opening.cpp` · **Checked against:** a recording · **Confidence:** seen, not traced unless marked

## Overview

What the player sees from starting the game to its front end: the EA
GAMES logo, the Bullfrog logo, then the front end's 3D opening in the
game's boardroom.

## How it works

From a recording of the US release
([research/footage.md](../research/footage.md#the-opening-second-by-second)):

### The EA GAMES logo

From 3.73 s to 7.22 s: the EA GAMES movie (`Data/movies/bfSim.tgq`, or
`bf.tgq`, the same file; [tgq.md](../formats/tgq.md)), its ring turning
on light grey, with its sound, filling the 4:3 screen. Its pictures, 320
× 480, are shown at the screen's width *(inferred)*.

It plays at 25 frames a second, each frame as long as its block of
sound *(confirmed)*: set beside the movie's own frames, the recording
shows its 8th at 4.05 s and its 41st at 5.37 s, 33 frames in 1.32 s,
which puts its first at 3.73 s, when it appears. From its 43rd the ring
has stopped and the frames are all alike, so its end can't be seen, but
at 25 a second its 81 frames end at 6.97 s, with its sound. Its last
picture stays a quarter of a second more, till the splash at 7.22 s.

Its colours are darker than BT.601's: fitted over a still frame, the
recording's are about 0.81 × BT.601's + 11 in each of red, green and
blue (2 to 3 levels off, the recording's compression), its white 219
where BT.601's is 255. That is near the picture's luma shown as it is,
without BT.601's stretch, and a little darker *(guessed)*.

### The Bullfrog splash

From 7.22 s to 7.83 s: `Data/Init/<width>/Splash_<language>.png`
(`Splash_American.png` for the US release, a picture the screen's own
size, 640 × 480 in `Init/640/`) as it is: the Bullfrog logo, black on
white. Only 0.6 s: the player let the movie run to its end, so likely
didn't click this away either. It may stay as long as the front end
takes to load *(guessed)*.

### The front end

From 7.83 s, the hall and the boardroom drawn by the engine
([front-end.md](front-end.md)). After it, when a park loads, the
loading screen ([loading-screen.md](loading-screen.md)).

## In Reluva

`playOpening` (`src/engines/tpw/ui/opening.cpp`): the movie, through
the shared player (`video::playMovie`), on a 640 × 480 screen, stretched
to fill it, with its sound; then the splash for the language
(`languageOf`, `src/engines/tpw/game_files.cpp`) at 640 × 480. A key or a
click skips either, as the shared player and the splash let it. The
engine runs it first, then the front end's opening
([front-end.md](front-end.md)).

Done differently, for now (also in
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)):

- the movie's colours are BT.601's, so its white is brighter than the
  game's;
- the splash follows the movie straight away, and stays 0.6 seconds,
  the recording's, or until a key or a click;
- the screen is 640 × 480, the splash's `Init/640/` picture.

## Sources and checks

- **Where the facts come from:** the recording, frame by frame, and the
  game's files set beside its frames: the movie by its pictures, the
  splash by its picture, pixel for pixel in the recording (its white is
  255 there).
- **How it was checked:** `tpw.unit.ui` plays an opening built in the
  test headless: the movie, then the splash held 0.6 seconds. On the US
  release, `reluva-tool tpw opening-run` shows 83 screens (a black one,
  the movie's 81 frames, the splash) and ends at 3.8 s
  (`tpw.gamedata.opening`).

## Open questions

- **The movie's colours**: the game's formula. The fit above is near
  the luma shown as it is, but not close enough to say.
- **How long the splash stays**, left alone, and whether it's the front
  end's loading that ends it.
- **Which screen size the game picks**, and so which `Init/<width>/`
  picture it shows.
