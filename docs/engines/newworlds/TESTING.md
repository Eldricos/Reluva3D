# Star Trek: New Worlds: testing

## Automated checks

### Unit tests

`tests/engines/newworlds/unit/`, a file per topic, each a suite
`newworlds.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `newworlds.unit.archives` | `.cat` archives and string tables, and Verify Game Files |
| `newworlds.unit.formats` | The file formats: textures, models, maps, model descriptions, fonts, the level list |
| `newworlds.unit.front_end` | The campaign, the front end, briefings and star systems |
| `newworlds.unit.economy` | The colony's economy: buildings, production, power, research and crew |
| `newworlds.unit.transport` | Bees, cargo pods and transports |
| `newworlds.unit.starts` | What a mission starts with: pods, stock, colony size, officers |
| `newworlds.unit.ai` | The computer's sides: their orders, field work, rivals and groups |
| `newworlds.unit.scripts` | The mission scripts and what they react to |
| `newworlds.unit.world` | The world: movement, paths, combat, placement, fog, repairs, orders, ticks and savestates |
| `newworlds.unit.render` | Drawing: the rasterizer, model poses, briefing models, what is drawn between ticks |
| `newworlds.unit.robustness` | Every reader of the game's files and of a savestate fed broken input: an error, never a crash or hang |
| `newworlds.unit.content` | Mods: a layer's files and archive members read in place of the game's, the release's files, the layout |
| `newworlds.unit.translation` | Translations: string tables written back, the adapter's tables, a pack's files as a layer, letters added to a font, lines held to their room |

### The basic engine test

`newworlds.engine` (`tests/engines/newworlds/engine.cpp`), without the
game's files: a made-up install (the 24 archives, one with the tutorial's
map and one with the cursors; `level.dat`; a stand-in `STNW.exe` with the
front end's four dialogs and their art) played through the engine on a
headless system: Game Options' Accept Settings, Single Player Campaign,
the tutorial's briefing to play, a few of play's keys and buttons, Ctrl+X
and Exit. It checks that `game.ini` is written in the saves folder and the
install is left as it was, and records the screens and cursors in
`tests/engines/newworlds/data/engine-record.txt`. The same run with the
briefing's Next moved to another key in Game Controls goes the same way;
with the old key, held back, it doesn't. Its other cases: Verify Game
Files on the made-up install (`STNW.exe` gone and an archive damaged are
each named, and an empty `level.dat` is), and Game Controls' translation
of moved actions to the game's own keys and buttons.

### The game-files test

`tests/engines/newworlds/gamedata.cmake`, run when `RELUVA_NEWWORLDS`
names the install folder (the one with STNW.exe, level.dat and the 24
`.cat` archives) or the launcher has an entry for the game; skipped
otherwise. Its records go under `tests/engines/newworlds/data/`, in
gamedata/english/, one per step:

- `release`: what detection finds, and `reluva-tool newworlds verify`;
- `files`: `cat-list` for each archive and `level-info` on level.dat;
- `formats`: `geo-survey` and `tex-survey` over every archive, and
  `mdl-info`, `fif-info` and `wav-info` for each;
- `exe`: `exe-check`, Reluva's generated tables against STNW.exe;
- `play_federation`, `play_klingon`, `play_romulan`: `play-check -r` for
  600 s of every mission on that side, its stuck units, and whether a
  savestate loaded halfway carries on exactly
  ([saves.md](systems/saves.md#savestates));
- `game`: `reluva-tool newworlds game-run`, which plays F1, K2, R8, J1 and
  C4 through the game's `Mission` with a fixed clock and seeded input,
  hashing screen, sound and state at named points. Its hashes hold for
  one compiler and build type, since drawing uses floating point;
  `--shots` and `--log` help find where two builds part;
- `content`: `reluva-tool newworlds content-check`, the game started
  through a profile's layers as the launcher does
  ([content.md](systems/content.md#sources-and-checks));
- `translation`: the export of every line, made again and checked, and
  the English checked as its own translation;
- `translation-play`: `game-run` over C4 and F1 with the English and a
  made-up translation, against the game's
  ([translation.md](systems/translation.md#sources-and-checks)).

The records were made with the English retail install. After a change
that alters them on purpose, make them again and review the diff:

```sh
RELUVA_NEWWORLDS=/path/to/game RELUVA_GAMEDATA_UPDATE=1 ctest --test-dir build -R newworlds.gamedata --output-on-failure
```

Otherwise, `ctest --test-dir build -L gamedata
-R newworlds` checks against them. Nothing is written into the install.

### What the automated checks don't cover

- The launcher's pause (Pause/Break, and on losing the focus) and frame
  limits (30 to 60 a second), in play with the game's files.
- How play looks and sounds against the original: the recordings
  ([research/play.md](research/play.md)).

## A playthrough by hand

1. Add the install in the launcher; Verify Game Files passes, and names
   the CD's movies if `MOVIES` isn't in the game folder.
2. Start it: the logos and intro (if the movies are there), then the main
   menu with its fanfare.
3. Game Options: change a volume and the screen size, Accept Settings.
4. Single Player Campaign: each race and Tutorial fill the list by
   `game.ini`'s progress; Cadet Mode; Play.
5. The briefing: each step's page, view and clip; NEXT skips; MISSION
   starts play.
6. Play: the cameras (F1, F2, F3, Q), selecting and ordering units, the
   build and vehicle menus, a building going up with its bees, the
   Tricorder, the panels; Pause and the launcher's pause.
7. Game Controls: move a key and check it works in play and the menus.
8. Win or lose: the debriefing, then the next level or the same again;
   the campaign's progress in `game.ini`.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-31 | English retail (STNW.exe of 17 Aug 2000), the CD's movies | Linux, headless | All 11 game-files steps, `content`, `translation` and `translation-play` new among them |
| 2026-12-24 | English retail (STNW.exe of 17 Aug 2000) | Linux, headless | The game-files test made and run against its records: detection and Verify Game Files, all 24 archives, 969 models, the exe tables (224, no differences), `play-check -r` for 600 s of every mission and side (all 59 savestates the same at the end; one unit held up in F1, F3 and J4 each, as before the move), and `game-run` over F1, K2, R8, J1 and C4 |
| 2026-12-04 | English retail (STNW.exe of 17 Aug 2000) | Linux, headless | `play-check -r` over every mission and side, 600 s and 900 s ([research/traces-2026-11-29-to-12-04.md](research/traces-2026-11-29-to-12-04.md)) |
