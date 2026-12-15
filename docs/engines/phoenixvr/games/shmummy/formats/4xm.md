# The Mystery of the Mummy: movies (`.4xm`)

> **Status:** decoded · **Code:** `src/video/fourxm.cpp` · **Checked on:** the English release's 36 movies · **Confidence:** confirmed against game.exe's own decoders

## Overview

The logos, the intro, the cut scenes and the deaths are 4X Technologies'
own movies, 640x480 at 24, 25 or 30 frames a second. The format is shared
code, and this page has only what is particular to this game.

## Layout

A RIFF file of type `4XMV`, as
[docs/common/video/fourxm.md](../../../../../common/video/fourxm.md)
gives it whole. Every movie here has one video track and at most one
sound track, both numbered 0.

## Behaviour

- **Where they are:** `logos.4xm` and `credits.4xm` in the game's folder;
  the rest in `level1/` to `level5/`, the level that plays them.
- **What plays them:** the scripts' `sh_play_movie(<file>)` command, the
  file named relative to the script's folder, in any case
  (`stairs.4Xm` names `stairs.4xm`) ([script.md](script.md),
  [movies.md](../systems/movies.md)).
- **The sound:** 4X's ADPCM in every movie that has sound. Three are
  stereo (`level1/door1` and `level1/safe` at 44,100 Hz, `level2/bathroom`
  at 22,050); the rest are mono at 22,050 Hz, or 11,025 for
  `level2/escape` and `level2/key-fall`. `logos`, both `credits`,
  `level2/stairs` and `level3/cave_animation` have none.
- **Pieces:** 29 of the 36 send some predicted frames ahead in `cfrm`
  pieces, up to 255 frames early.

## In Reluva

`reluva::fourxm::Decoder` (`src/video/fourxm.cpp`) decodes them.
`reluva-tool phoenixvr 4xm-info`, `4xm-decode`, `4xm-sound` and
`4xm-check` show, write and check them ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-tools)).
Playing them in the game comes with the script interpreter
([PLAN.md](../PLAN.md)).

## Sources and checks

- **Where the facts come from:** `game.exe`'s 4xm library, by address in
  [research/game-exe.md](../research/game-exe.md#movies-4xm); the scripts
  for which plays where.
- **How it was checked:** every frame and sample of every movie, against
  `game.exe`'s own code run under an emulator
  ([TESTING.md](../TESTING.md)).

## Open questions

- How the game paces the frames against the sound, and whether a click
  skips a movie: seen when the scripts run.
