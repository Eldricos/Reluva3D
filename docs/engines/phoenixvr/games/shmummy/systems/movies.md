# The Mystery of the Mummy: the movies played

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/movie.cpp`, `src/engines/phoenixvr/game/game.cpp`, `src/engines/phoenixvr/phoenixvr.cpp` · **Checked against:** game.exe's code; level 1's intro played and skipped in Reluva; the original's logos played, clicked and skipped under emulation · **Confidence:** confirmed unless marked

## Overview

The intro, the cut scenes and the deaths are movies
([4xm.md](../formats/4xm.md)) the scripts play: the game stops while
one plays, over the whole screen, and the script goes on from the next
line once it's over or the player has skipped it.

## How it works

### The commands

- **`SH_Play_Movie(file[, track])`** (0x4138c0), 37 times in the scripts:
  the level's file, `<game>\<level>\<file>` (`%s\%s\%s`, 0x47dc8c), or
  the game's, `<game>\<file>` (0x47ddcc), when no level is being played,
  as `Script.lst` plays `logos.4xm`. `track` (`atoi`, 0 when not given)
  is the sound's track; no script gives one.
- **`Play_Movie(file)`** (0x4473f0), the engine's own: the file as
  named, track 0. No script uses it.

Both call the renderer's +0xd8 (0x43c650) with the file, the track and 0.
The third is how many times more the movie plays: it goes into the
settings 4X's player is opened with (+8, kept at the player's +0x90,
0x460370), and when the frames run out the player counts it down and
opens the file again from its start instead of ending (0x461b8a,
0x460560). With 0, as every caller gives, a movie plays once; Reluva
has no such count.

### Playing one

0x43c650 opens the movie through 4X's player (0x460f00) and:

- **The screen.** With the renderer's +0x2c set, the display is put in
  the smallest of 320 x 240, 512 x 384, 640 x 480, 800 x 600, 1024 x 768,
  1280 x 1024 and 1600 x 1200 the movie fits in (0x43ca20); this is
  taken to be the full-screen setting *(inferred)*. The picture is drawn
  in its middle (0x43c755). Every movie of the release is 640 x 480, so
  it fills the game's window.
- **The sound.** The track asked for, if the movie has that many (at
  most 16, 0x43c791): else the movie plays silent. The sound tracks are
  counted in the header's order (0x461ab0); a `snd_` chunk goes to the
  track whose number, the first word of its `strk`, it starts with
  (0x460c2a, 0x461d00). The credits' button plays `credits.4xm` with
  track 0 (0x42b438).
- **The frames**, one at a time (0x43c818), each waited for on the
  system's millisecond clock (`timeGetTime`, 0x4608b0), not the sound:
  the player (its vtable 0x477834) takes the time of the first frame
  (+0x54, 0x461b50), and frame *n* is due *n* + 1 frames' time after it
  at the movie's rate (+0x8c; 0x461bb0, waited for in a loop at
  0x43c99f). More than 0.2 s late it marks the frame (+0x84, 0x4779e0),
  a mark not followed further. The sound is given to the mixer as it's
  read, so it keeps its own time.
- **The end:** the last frame, or Esc or the space bar pressed: the
  keys' flags at +0x9538 and +0x954c (keys 27 and 32 of the table at
  +0x94cc, 0x43c97c), cleared as they're seen. Clicks don't skip it. The
  window's messages are handled meanwhile (0x43fad0). Nothing is drawn
  after it: the last frame shown, or the one Esc or the space bar came
  in, stays until the next screen is drawn over it.

The scripts stop the level's music before a movie and start it again
after it (`sh_stop_music(level1.wav)`, `sh_play_movie(intro.4xm)`,
`sh_play_music(level1.wav,MUSIC,0)`); sounds playing go on.

## In Reluva

`src/engines/phoenixvr/game/movie.cpp`: `Movie` decodes a movie's
frames as the clock says they're due, queues its sound for the mixer as
it's decoded, and draws the frame in the middle of the screen on black.
`src/engines/phoenixvr/game/game.cpp` finds the file in any case and
calls the player the engine gives it, the script waiting;
`src/engines/phoenixvr/phoenixvr.cpp` plays it in the 640 x 480 window
until it's over, Esc or the space bar is pressed, or the window is
closed, with the sound's track the script gives. A movie that can't be
found is reported, and the script goes on. A movie with sound is over
once its sound is too; in this release every movie's sound ends before
its last frame, 0.04 to 1.07 seconds before, so none plays longer for it.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-movies));
  the scripts; the movies' headers (`reluva-tool phoenixvr 4xm-info`).
- **How it was checked:** in Reluva, level 1 started: the intro plays
  in the window, and ends by itself into the hall; the space bar skips
  it there, the hall's message shown after it. The unit tests
  (`phoenixvr.unit.movie`, `phoenixvr.unit.game`): the frames decoded by
  the clock, the end, the picture's place; the commands' folders, the
  script waiting, a movie not there. Against recordings of the original
  (another release): level 1's `safe.4xm`, its frames the same as
  Reluva's (correlation 0.998) and played at 24 a second, 190 frames in
  7.91 seconds, the safe shown as it ends; the logos at 25 a second. That
  release's logos and credits are other movies: Wanadoo's and 4X
  Technologies' logos where this one's end with The Adventure Company's,
  and its credits in another font. Against `game.exe` run in Reluva's
  x86 emulator: the logos, 326 frames, each shown once, by the clock;
  pressed and let go at a frame, they went on; the space bar there went
  straight to the general menu at the next frame drawn, and at their
  end the last frame was followed by the menu, nothing between
  ([research/running.md](../research/running.md#what-was-seen)).

## Open questions

None.
