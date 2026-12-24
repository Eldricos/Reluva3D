# Star Trek: Starfleet Academy: missions and story

> **Status:** partial · **Code:** `tests/engines/stacademy/data/mission.txt`, `src/engines/stacademy/game/saves.h` · **Checked against:** scripted runs of `sfa.exe` and `sfad3d.exe` (1.00) in the x86 emulator, and the scripts · **Confidence:** confirmed unless marked

## Overview

The game is a story told in films, with choices in them, and 22 missions
between. Its scripts keep where the player has got to in the saved game.

## How it works

### The story's nodes

`CONTROL.INT` takes the story from node to node. The node is `currentNode`,
which is in the [saved game](../formats/saves.md); each has a procedure of
its own (`node12`). It plays its scenes, then its mission. Some have scenes
only, and the next node follows at once: the first of each pair in the table.

| Node | Scenes | Mission | CD |
|---|---|---|---|
| 1 | G01 | M01 *Target Practice* | 1 |
| 2 | G02 | M02 *Routine Deployment* | 1 |
| 3 | G03 | M12 *Uninvited Guests* | 1 |
| 4 | G04 | M13 *Hide and Seek* | 1 |
| 66 | G05 | M05 *Nothing Ventured* | 2 |
| 5 | G06 | M06 *Into the Abyss* | 2 |
| 6 | G07 | M07 *The Barrier* | 2 |
| 7, 8 | G08, G09 | M09 *Divide and Conquer* | 2 |
| 9, 10 | G10, G11 | M08 *Cry from the Dark* | 2, 3 |
| 11 | G12 | M14 *Escalation* | 3 |
| 12, 13 | G13, G14 | M17 *Revenge* | 3 |
| 14, 15 | G15, G16 | M15 *Carry a Big Stick* | 3 |
| 16 | G17 | M16 *Diplomatic Immunity* | 3 |
| 17 | G18 | M18 *Kobayashi Maru* | 3, 4 |
| 18 | G19 | M19 *Balance of Terror* | 4 |
| 19 | G20 | M20 *The Best Laid Plans* | 4 |
| 69 | G21 | M21 *The Sun God* | 4 |
| 20, 22 | G22, G23 | M22 *End Game* | 4 |
| 23 | G24 | M23 *Smuggler's Den* | 4 |
| 25, 26 | G25, G26 | M26 *Common Ground* | 5 |
| 28, 30 | G27, G28 | M28 *The Ultimate Klingon* | 5 |
| 31 | G29 | M29 *A World of Their Own* | 5 |
| 32 | G31 | None: the story's end, the main menu | 5 |

G30 and G32 are scenes with a crew member, in the later nodes, that go by
the player's earlier choices: `Next_Study_Scene` from 71 and
`Next_Meclanti_Scene` from 81 say which.

A choice can end the story early. Breaking into the laboratory in G17 has the
whole crew dismissed, then the main menu; and some answers in G29 end it
there, without M29.

### The Missions page

It lists the missions whose bits are set in `avMissions`, in the saved game
in slot 99. Bit 0 is M01, then M02, M12, M13, M05, M06, M07, M09, M08, M14,
M17, M15, M16, M18, M19, M20, M21, M22, M23, M26, M28, M29 and, bit 22,
*Create Mission*, which the menu sets itself. It keeps its own number if
the save's is smaller (`myLoadExports` in `MAINMENU.INT`).

A mission begun there ends at the main menu; one begun in the story goes on
with it *(from the code)*.

### Answers

The boxes of answers in films and hails take the mouse only: a click on an
answer, or on their arrows (`0x407ecc`). Escape and Space end what's being
said.

### The captain's log

A mission opens with the ship passing the camera while Forester reads the
log. With *Subtitles* on (Settings, Audio; off at first) the text is in a box
and the scene lasts as long as the voice. With them off there's no box, and
the scene ends when the ship has passed its nearest point, some 5 seconds in:
the voice goes on over the bridge (0x42d84d) *(from the code)*.

### Messages for its makers

The program and its scripts write what they do with a function that passes
it on to another, if one is set (`0x53cba0`); none is. The scripts say
which objectives were met or failed (`PassObjective(A)`), which events came,
and what they set.

## In Reluva

The original's scripts run it all. `reluva-tool stacademy` has two aids:

- `save` lists a saved game's variables, or writes a copy with some
  changed, to start anywhere in the story:

  ```sh
  reluva-tool stacademy save saveg01.sav new.sav currentNode=26 afterGrndMove=0
  ```

  `afterGrndMove` is 1 in a game saved after the node's scenes; with 0 they
  play again. A node after 20 also needs `Next_Study_Scene=71` or
  `Next_Meclanti_Scene=81`, as the choices before it leave *(inferred)*, or
  the program stops with *Couldn't find string procedure doDialogV1*.
- `run … -messages` writes the program's messages as they come.

## Sources and checks

- `CONTROL.INT`, `MAINMENU.INT`, `G16X.INT` and `G23X.INT`, disassembled;
  `MISSIONS.TXT` for the names.
- **Every node** was started from a saved game with its number, up to its
  mission's bridge or, for 32, the main menu; 22 to 28 with both the
  study's and Meclanti's scenes. The films opened and CDs asked for give the
  table.
- **Every mission** was started from the Missions page, with both programs, to
  its bridge and through its first warp. `sfa.exe`'s pictures are the
  game-files test ([TESTING.md](../TESTING.md)); `sfad3d.exe`'s were looked
  at beside them.
- **Playing them:** a program outside the repository played each for some 3 to
  15 minutes of the game's time by its keys and mouse. It read the ships'
  places from the program's memory to aim, and changed nothing there. It
  fought mines, Klingons and Romulans and met each mission's own ships.
  Nothing crashed. Six runs came to an end (M02, M14, M17, M18, M21, M29),
  each followed by its debriefing and the main menu. By the scripts'
  messages the ship was lost in the first four, and no run was seen to win.
- *Create Mission*: a Klingon cruiser against a shuttle, by the same means,
  until they collided and the shuttle was gone.

### Beside a recording

24 recordings of version 1.20, a player's game through all 22 missions to the
story's end (videos on YouTube, compared December 2026; the first is
[*Starfleet Academy 01: Target Practice*](https://www.youtube.com/watch?v=AnhcnBy-2FE)),
beside 1.00 in Reluva:

- **Films:** 245 were found in them by their sound. A frame of each is the
  same but for the video's compression, and in step with the sound, except
  four whose sound the game has in a second film too: that was the one shown.
- **The first mission,** from the log to the first minefield, with the same
  ship and subtitles on: the same pictures, stars and ships' places included,
  and the lines as far apart: 21.5 seconds from the log to *Course laid in*
  against 21.2, 6.7 between the instructor's against 6.7.
- **All 22 missions' openings,** to 20 seconds or more after the first warp:
  the same lines, and after the warp nearly all at the same moments to a
  tenth of a second or so; the same bodies at the same places. The whole
  sound, music and effects too, agrees (correlation 0.9 to 0.99) where nothing
  goes by chance or by what the player does.
- **What differs:** 1.20 has a *Game Speed* in Settings, Controls (at its
  most in the recordings), and other pictures for some planets
  ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)). Nebulae differ too; the
  program draws numbers by chance for sixteen things as it starts (0x5233f0),
  perhaps these *(guessed)*.

In 16 of them the list of objectives is all green, met, by the end. M02's and
M15's have one that isn't, M18's one can't be met, and M06's, M17's and M29's
lists weren't seen; the story went on after each all the same. The recordings
say nothing of subtitles off, and little of fights, which go by the player.

## Open questions

- Whether each mission can be won in Reluva, and the story followed from its start to
  its end: a person has to play it.
