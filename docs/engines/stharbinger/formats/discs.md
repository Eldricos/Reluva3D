# Star Trek: Deep Space Nine - Harbinger: the discs

> **Status:** decoded · **Code:** `src/engines/stharbinger/detection.cpp`, `src/engines/stharbinger/formats/resources.cpp` · **Checked on:** the English (DOS) release, both CDs, found and run by STDS9H (October 2026); its entry in the release table checked against disc 1's `SSE.ALL` (November 2026); in Reluva only with the unit tests' made-up folders · **Confidence:** confirmed unless marked

## Overview

Where the game's files are on its two CDs.

## Layout

| Path | Contents |
|---|---|
| `SSE/SSE.ALL` (disc 1) | installed program files: `DEEP.EXE`, drivers, and the script/name-list archives (`CC`, `CA`…`CV`, `CCB`, `CCQ`…) |
| `DS9/ART/X/Y/NAME.CMP` | backgrounds, stored by the first two letters of the name |
| `DS9/ANIMS/XXXX/NAME.RLE` | animations, stored by the first four letters |
| `DS9/SPRITES/…`, `DS9/PANEL/`, `DS9/EXPLODE/`, `DS9/TORPEDOS/` | action-sequence graphics (`.RLE`) |
| `DS9/PALETTES/NAME.PAL` | palettes |
| `DS9/SOUND/NAME.RAW` | sound effects and music segments; `.MUS` playlists, `.VCE` voice cues |
| `DS9/DIALOGUE/NAME/NAME.ALL` + `.LST` | speech clips |
| `DS9/PHONEMES/NAME/NAME.ALL` + `.LST` | lip-sync data plus the words of each clip |
| `DS9/MOVIES`, `DS9/TRANS`, `DS9/INTRO` | Smacker videos (`.SMK`) |
| `DS9/MAPS/*.DAT` | deck maps for the map screen |
| `DS9/TORPEDOS/CD` | disc number as text (`0`, `1`) |

131 of the files in `DS9` are on both CDs. Four of those differ, besides
`TORPEDOS/CD`: `ANIMS/BR00/BR005Q3.RLE`, `ANIMS/OP03/OP032P2.RLE`,
`SOUND/OPSLOOP.RAW` and `SOUND/SHAKE.RAW`.

### The files that decide how the game plays

[Fair play](../../../achievements.md#fair-play) needs these to be a known
release's (`src/engines/stharbinger/play_files.cpp`):

| Files | Why |
|---|---|
| The scripts, their lists and the linker's tables (`CC.ALL`, `CA.ALL`, `DS9.LVM`…) | They are the game's rules |
| `SPRITES/`, `TORPEDOS/`, `SOUND/*.MUS`, `MOVIES/` | A target's strength is in its sprite; an action sequence lasts as long as its video, and Reluva passes over it if there is none |
| `ANIMS/` | Scripts wait for an animation to end |
| `DIALOGUE/`, `PHONEMES/` | A conversation without them is passed over |

Videos, animations and conversations are known by their size and first
5,000 bytes, which hold their length; the others whole. Pictures, sounds,
the other videos and `DEEP.EXE`, which Reluva doesn't run, aren't checked.
`reluva-tool stharbinger play-files <game folder>` prints each group's
digest, for another release's entry.

## In Reluva

`findGameParts` (`src/engines/stharbinger/detection.h`) finds the discs and an
install in a folder, and `Resources` (`formats/resources.h`) looks files up on
all of them at once, disc 1 first: there are no disc prompts, as
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md) says. `reluva-tool stharbinger
files <game folder>` lists the parts found and every file read from them.

## Sources and checks

*Star Trek: Deep Space Nine – Harbinger* (Viacom New Media, 1996), DOS, two CDs.
Worked out from the data and from `DEEP.EXE`. All values are little-endian.
Addresses like `0x1DD32` are virtual addresses in `DEEP.EXE`'s LE image (code
object at `0x10000`, data at `0x50000`); see
[REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md).

- **How it was checked:** the unit tests (`stharbinger.unit.formats`, [TESTING.md](../TESTING.md)) cover a disc's folders.
