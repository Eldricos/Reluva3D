# Commander Keen: what episodes 4 and 5 write (`SAVEGAM?.CK4` and `.CK5`, `CONFIG.CK4` and `.CK5`)

> **Status:** decoded · **Code:** `src/engines/keen/galaxy/saves.cpp`, `scores.cpp` · **Checked on:** files written by both episodes and by Reluva, each read by the other · **Confidence:** confirmed unless marked

## Overview

Saved games, and a file with the high scores and the settings. Numbers are
words, low byte first, unless said otherwise. Episode 5's are the same but
where it's said.

## Layout

### Saved games

`SAVEGAM0` to `SAVEGAM5`: a start, the progress, the level's three layers and
its objects.

The start, 42 bytes:

| Bytes | What |
|---|---|
| 0–3 | "CK4" or "CK5", and a 0 |
| 4–5 | 0xA537, or 0x9B9F in episode 5 |
| 6–7 | 1, the place is used |
| 8–41 | the name, ended by a 0 |

The progress, 86 bytes, or 88 in episode 5:

| Bytes | What |
|---|---|
| 0–3 | where Keen is on the map, across and down, in 256ths of a tile |
| 4–53 | 25 levels, 1 for one that's done |
| 54–57 | the score, a double word |
| 58–61 | the score that gives the next life, the same |
| 62–63 | shots |
| 64–65 | drops of water |
| 66–67 | 1 with the wetsuit, or the keycard |
| 68–69 | council members rescued |
| | in episode 5, two bytes more here: the fuses left in the level |
| 70–77 | gems, by colour |
| 78–79 | the level he's in; 0 is the map |
| 80–81 | lives |
| 82–83 | 1 easy, 2 normal, 3 hard |
| 84–85 | 0 |

Each layer is a count of bytes, then as many: runs of words marked by 0xABCD,
as in [the levels](galaxy-levels.md), of four words alike or more, or of the
mark itself (`0x12f95`).

The objects are the 76 bytes that
[the program has of each](../systems/galaxy-steps.md#objects), in the list's
order, Keen first. Their last six are places in its memory; another one follows
as long as the next one's isn't 0.

### Settings

`CONFIG`, 557 bytes:

| Bytes | What |
|---|---|
| 0–3 | "CK4" or "CK5", and a 0 |
| 4–5 | 4, its version |
| 6–517 | eight high scores of 64 bytes: the name, at 58 the score (a double word), at 62 how many were rescued |
| 518–519 | sounds: 0 none, 1 the speaker, 2 AdLib |
| 520–521 | 1 with music |
| 522–523 | what Keen is steered with; 0 is the keyboard |
| 524–533 | keys, by their scan codes: jump, pogo, then up and left, up, up and right, left, right, down and left, down, down and right |
| 534–535 | 1 with the score box |
| 536–537 | 1 for SVGA |
| 538–539 | 1 for a quiet AdLib |
| 540–541 | 1 if there was an AdLib |
| 542–543 | 1 for smoother scrolling on slow machines |
| 544–545 | 1 for shooting with two buttons |
| 546 | the key to shoot with |
| 547–548 | 1 with a gamepad |
| 549–556 | its four buttons |

## Behaviour

- **A loaded game** starts paused, so that "PAUSED" is shown until a key
  (`0x1be01`).
- **A settings file** of another version or size isn't taken; the scores are
  then the program's own.

## In Reluva

- **Where they go:** Reluva's own folder for the game. Those beside the game
  are read, never changed, and one saved over goes in Reluva's folder.
- **A file that's cut short or has what a level can't** isn't loaded, and the
  menu says so.
- **Joysticks and gamepads** are written as none.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE` and `KEEN5E.EXE`, and files they
  wrote.
- **Checked** in DOSBox, for each episode: a game saved by Reluva was loaded by
  the original and played on, and one saved by the original by Reluva. The
  settings that episode 4 wrote, read by Reluva and written again, are the same
  to the byte.
- `keen.unit.episode4` saves a made-up game, reads it back, and cuts and
  changes it; `keen.unit.episode5` has what's its own.
