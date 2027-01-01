# Game++: cut scenes

> **Status:** done · **Code:** `src/engines/gamepp/commands/movies.cpp` · **Checked against:** Force Commander 1.0 (US), its code · **Confidence:** from the code unless marked

How the scripts show a movie, and what goes on meanwhile.

## Overview

The 18 movies are [SANM](../../../common/video/sanm.md), 640 by 480 and 15
pictures a second, in `Resource/Movies`. The scripts play them through the
library Smush (`0x335`):

| Command | What it does |
| ------- | ------------ |
| `0xa` | Plays the movie of that name, to which `.znm` is added (0x5d5780) |
| `0x14` | Stops it (0x5d58b0) |
| `0x1e` | Whether one is playing (0x5d58c0) |
| `0x28` | How much of the picture is covered above and below (0x5d5920) |

## How it works

A thread of its own plays the movie over the whole screen (0x68cef0,
0x68d190). The scripts go on, and ask each frame whether it's still
playing; nothing of the scene is drawn until it's over. A movie that
isn't there is over at once, and the game goes on.

- **The bands:** the number given, times 0.005, of the picture's height is
  black above, and as much below (0x68c170). Most movies are given 40, a
  fifth each, which leaves 640 by 288.
- **The sound** is as loud as the loudest of the options' effects, speech
  and music, by the volume of all sound (0x68d190).
- **The opening** is four movies, one after the other: two makers' names
  without bands, then two with them. Space stops one, and Esc all four.
- **Between missions** one plays before the briefing of a campaign's first
  mission, and others where the campaigns' scripts ask. The main menu's
  *View Introduction* plays the opening's again.

## In Reluva

`MovieCommands` decodes the movie as the game's steps go by, and keeps its
picture to its sound while there's any left to play. The picture is shown
as a flat view that fills the screen. Only the game's own page shows
movies; for the tools and the tests each is over at once, unless
`reluva-tool gamepp run` is given `-movies`.

## Sources and checks

- **Where the facts come from:** the functions of `focom.exe` named above,
  and the scripts that call them.
- **How it was checked:** `gamepp.unit.movies`, on made-up movies; the
  opening, *View Introduction* and the first campaign's first movie in
  `reluva-tool gamepp run`, looked at in pictures; the opening's fourth
  movie in the game-files test's `menus` step. The movies' pixels and
  samples are the same as `Smush.dll`'s
  ([SANM](../../../common/video/sanm.md#sources-and-checks)).
- **Confidence:** from the code. Not listened to, and not seen in a window.
