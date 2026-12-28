# Star Trek: Deep Space Nine - Harbinger: testing

## Automated checks

### Unit tests

`reluva-tests stharbinger` (and `ctest -L stharbinger`) runs, on data built
in code, never the game's own:

| Suite | What it checks |
|---|---|
| `stharbinger.unit.formats` | Archives, scripts and name lists, RLE frames, raw sound detection, a disc's folders, dialogue records, fonts and lip-sync |
| `stharbinger.unit.game` | The script interpreter, conversations, videos and cursors, the action sequences, the game menu with saving and loading and starting from a save (Continue Game), the credits and deck map, playing as the original, special functions, animations |
| `stharbinger.unit.content` | Mod profiles: a mod's files over the game's and its script archives, choices, the layout, the settings a profile starts with, scripts, the release's files |
| `stharbinger.unit.translation` | A translation pack: the fonts' letters built of their own and drawn raised, other shapes left out; the labels, menu lines and credits found, filled and measured; `CCR.ALL`, `CCR.LST` and the text files written and read over the game's, the English as its own writing nothing; the game showing a pack's lines |
| `stharbinger.unit.detection` | Finding the game on a CD, both CDs, an install; CD names with `;1`; importing both CDs; Verify Game Files checking each archive's `.LST` against its `.ALL` on both discs |

The Smacker decoder, DCL and the mixer's streams are tested with the shared
code (`common.unit.video`, `.archives`, `.audio`).

### The basic engine test

Run by the same `reluva-tests stharbinger`, on data built in code:

| Suite | What it checks |
|---|---|
| `stharbinger.engine` | The whole engine, from two CDs in miniature: found and imported as the launcher does, then played (the opening video with its sound, a scene, a click to another), and with the viewer's `start_mode=video` set, which the game ignores; then opened in `reluva-viewer`'s scene viewer and stepped through with its keys, and in its one-video mode with a video and with one that isn't there; recorded in `tests/engines/stharbinger/data/engine-record.txt` |

### The game-files test

`RELUVA_STHARBINGER=/path/to/the/game ctest --test-dir build -L gamedata`
runs the game-files test (`tests/engines/stharbinger/gamedata.cmake`): the
game's parts and files, what its data holds, every conversation played
through three times, and the game under mod profiles as the launcher starts
it (the `content` step, `stharbinger content-check`), and translation
packs (the `translation` and `translation-play` steps: a pack made from
the game's text and held up to it; a made-up one held up to it, every
conversation played with it, and shots of the reply menu, the game
menu's question and the credits with it and with the English as its
own). The path is anything the launcher takes: a CD, both CDs
side by side, an install, or Reluva's import of them.

The records are in `tests/engines/stharbinger/data/gamedata/<release>/`, one
file per step: `both-discs/`, made from the English release with both CDs, on
Linux. That run played 210 conversations (70 in each of three runs) through
903 reply menus with none stuck, read the 269 lines of credits from
`DEEP.EXE`, and listed every scene and dialogue script (5,941 lines of
dialogue). There are none yet for disc 1 alone (`disc-1/`) or another
release: make them with `RELUVA_GAMEDATA_UPDATE=1`
(see [DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests)).

The `release` and `info` records were made from Reluva's import of the
CDs (`disc1`, `disc2`) and the `content` record from the CDs' `D1` and
`D2` folders, which name the parts differently in what they print: the
other steps give the same record from either. The `translation` and
`translation-play` records were made on 2026-12-24: 1,900 lines, the
made-up pack's 955 labels shown in one run all the pack's, its shots
differing from the game's, the English pack's the same.

The `content` record was made again on 2026-12-22, when main's launcher
work was merged: the game's loop now stops as soon as it's told to quit,
before drawing a last frame, so each of the step's three 15-second runs
(no profile, an empty one, the test mod) draws 750 frames, not 751, all
three still the same. The same check from the commit before the merge
still matches the old record.

The `conversations` step's record is out of date: it was made with replies
picked by Linux's `rand()`, and they are now picked the same way on every
system ([random.md](../../common/random.md)). Until it's made again, on any
system, the step differs with nothing broken.

**A baseline of your own in `reluva-viewer`'s Tests window**
([DEVELOPMENT.md](../../DEVELOPMENT.md#the-tests-window)) is kept in a folder
per engine, this engine's in `<the window's folder>/stharbinger/`
(`RELUVA_GAMEDATA_RECORDS_ROOT`). One made from the command line with
`RELUVA_GAMEDATA_RECORDS` isn't found there: make it again in the window,
with **Make my baseline**, before making the changes it's to check.

### What the automated checks don't cover

Everything under *Still to check* below.

## A playthrough by hand

### Still to check

#### A full playthrough

* Every scene and conversation in order on both discs, with the variables as
  the game sets them (not with the developer start scene, which starts with all
  variables 0).
* Every action sequence, including losing each one and its death static.
* Every death in the scenes, and the menu that follows (Save and Resume do
  nothing while dead).
* The ending and the credits that follow it.

#### Discs

* Moving on to disc 2 mid-game with both discs in the game's folder.
* Starting with only disc 1 and reaching disc 2 content (files are
  missing instead of being asked for; see [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)).

#### Saved games

* Loading saves made at different points: in a scene, in a conversation,
  inside a subroutine call, and the autosaves made before action sequences.
* Saves made by the original game loading here, and saves made here loading in
  the original.

#### Rendering

* Scenes with moving or shape-changing animations, compared with the original
  for the leftovers they leave.
* A scene change that does not load a new background (the old picture should
  stay until the next `BACKGRND`).
* Long conversations with several talking heads: no mouths piling up.
* Phaser and enemy beams: each shot a single bolt (not a smear of several),
  shown for about three frames and leaving no marks, including when a shot is
  followed straight away by `BACKGRND`.
* `ANIMDUMP` on a visible animation: its last frame stays until something draws
  over it, as in the original.

#### Unconfirmed details

* The items in [UNCONFIRMED.md](UNCONFIRMED.md) that can be seen in the game, and Quark's
  lip-sync in QUARK010, QUARK011 and XOQ010.

#### Conveniences

* Everything listed in [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) with and
  without *Play Exactly as the Original*.
* Reluva's display settings: full screen, Alt+Enter, each window size,
  whole-multiple scaling and smoothing, and the mouse over the borders in
  full screen.

#### In Reluva

* Adding the game from a CD, from both CDs side by side and from an install,
  and importing it from one CD with the other added.
* Saved games in `games/<entry>/savegame/`, and saves from the original
  copied there.
* The settings at each level (every game, all Harbinger games, the game).
* `reluva-viewer` on the discs: every scene's backgrounds, animations, sounds
  and hotspots in the scene viewer, and a video in its one-video mode; and
  that `reluva` has neither.

#### In the launcher

The checks by hand in
[launcher-integration.md](../../launcher-integration.md#checking-by-hand):

* Missing and restored game files (Verify Game Files names each), Locate
  Game, and *Discs Needed* for disc 1 alone, then **Add Disc...**.
* The generated icon, the details panel, and the window title's options.
* *Manual and Documents* showing the readme, from a CD added as it is and
  from an import.
* Leaving the window and coming back: in a scene, a conversation (the
  voice and the lip-sync), an action sequence (fire held) and a video.
* Pause/Break in each of those, and quitting while paused.
* The frame cap at 50 and 60, with vertical sync on and off: the
  animations' and the countdown's timing stay the same.
* Game Controls: each action with the keyboard, the mouse and a
  controller, the pointer moved from a controller's stick, and the
  controller monitor's Live Action Preview.
* Continue Game: each save the list shows starts where it was made.
* Full screen, resizing, screenshots (F12), and back to the launcher.
* Play statistics after a session.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 20 October 2026 | English (DOS), both CDs | Linux, STDS9H's extractor | Every archive unpacked and every animation, sound, background and deck map converted (each format page's **Checked on**) |
| 20–21 October 2026 | The same copy, both CDs | Linux, STDS9H | Played: the list [below](#checked-on-the-real-discs-with-stds9h-before-the-port) |
| 28 October 2026 | The same copy | Linux, STDS9H | The display options (now Reluva's own settings) |
| 12 November 2026 | English (DOS), disc 1's `SSE/SSE.ALL` | Linux, Reluva's detection | The release table's entry: `SSE.ALL`'s size and hash match, and so do `SSE.LST`'s and `SSE.CAT`'s, rebuilt from `SSE.ALL`'s 76 entries; the matcher finds the release with them and none with one byte changed ([README.md](README.md#releases)) |
| 23 December 2026 | English (DOS), both CDs (a copy) | Linux | The release table's entry, on the CD's own `SSE.ALL`, `SSE.LST` and `SSE.CAT`; the CDs' files for the launcher: no icon file, no Windows program, disc 1's two readmes ([README.md](README.md#in-the-launcher)) |
| 12 November 2026 | The same copy's scripts (disc 1's `SSE` folder) and `DEEP.EXE` | Linux, `reluva-tool stharbinger` | Every scene and dialogue script read and its arguments named; the executable's objects, fixups and strings read |
| 28 December 2026 | English (DOS), both CDs (a copy) | Linux | After the second merge of main: `translation-play`'s conversations show 951 labels, not 955, all the pack's: `stharbinger conversations` now picks replies with main's random numbers, the same on every system (`common/random.h`), in place of `std::rand`, so it plays other paths. Its record made again; `content` and `translation` as recorded |

### Checked on the real discs (with STDS9H, before the port)

The engine was ported from STDS9H with its game logic unchanged, and STDS9H's
tests pass on it. What follows was checked on the real discs with STDS9H;
the port itself has not been played on the discs yet, so all of it needs
checking again in Reluva, together with what's under *Still to check*.

* Disc detection, the opening and the intro videos.
* Scene scripts, hotspots and cursors.
* Conversations: speech, lip-sync and reply menus.
* Action sequences, the drone fights and the countdown.
* The game menu: new game, save, load, delete, difficulty, autosave.
* The credits and the deck map.
* `ANIMCOMPOSIT` and the death static.
* Animation leftovers after the persistent work buffer change, and the
  lip-sync redraw fix (the conversation where the player passes out in
  QUARK010 / QUARK011).
* The menu keeping its own colours, and the volume options.
