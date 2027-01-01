# Mini Golf Master 2: testing

## Automated checks

### Unit tests

`tests/engines/lithtech/unit/`, a file per topic, each a suite
`lithtech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `lithtech.unit.config_file` | A variable read from a settings file and changed in it; every course opened and closed again, for a new player, one with progress, and an install with its own |
| `lithtech.unit.controls` | Controls moved to keys, the mouse and a controller, two swapped, one turned off; the old inputs kept from the game; what's held let go as a hole starts or ends and as the window loses the focus |
| `lithtech.unit.detection` | The game found by an install's folder and by `Game` in it; an empty folder, and one without the archive, taken for no game |
| `lithtech.unit.formats` | A texture, a sprite, a font, a course, a model and a world, each read, refused when cut short at any byte or a byte too long, and damaged; a model's nodes and moved vertices halfway between two keys |
| `lithtech.unit.import` | The import from an install, the CD's installer, and images of bare and of raw sectors; a copy that lacks a file; a damaged installer; another game's |
| `lithtech.unit.player` | The host without the game's programs: what it says of a missing or a broken one, and leaving it before and as it starts |
| `lithtech.unit.rez_archive` | The archive's folders and files; one cut short at every byte, with every byte changed, or with a folder inside itself |
| `lithtech.unit.viewer` | A made-up hole made ready to draw: its order, lightmap, start and models; every page of the data viewer gone through, in 3D and without it |

### The basic engine test

`lithtech.engine` (`tests/engines/lithtech/engine.cpp`), without the
game's files: a made-up install recognised, imported and verified, whole
and with files missing and damaged, against its record
(`data/engine-record.txt`).

### The game-files test

With your own copy, an import or an install
(`tests/engines/lithtech/gamedata.cmake`, ctest
`lithtech.gamedata.<step>`, label `gamedata`): the game's folder from
`RELUVA_MGM2`, or the launcher's entry for it. What the game saves goes to
the build's output folder, not the game's.

```sh
RELUVA_MGM2=/path/to/MiniGolfMaster2 ctest --test-dir build -L gamedata
```

| Step | What it runs | Time |
|---|---|---|
| `release` | What the game is (`detect`) | |
| `files` | The archive's checksum and list, and every texture, picture, sprite, font, course, model and world in it read | 1 s |
| `holes_bronze`, `holes_silver`, `holes_gold`, `holes_bonus`, `holes_special` | `client.exe`, every course open: each hole of each course of the cup loaded in Practice, and its picture. Together they're all 162 holes, and the nine each of Random and Hardest | 1 to 2 minutes each |
| `players` | A game for two set up from the menu, a name typed; on the hole Help, the score card, two putts, the view, the tee and the menu; then Quit | 40 s |
| `course` | Wood Ridge A played for one to its last score card, then Quit; the game started again on the same saves, the course ticked and its score in the Hall of Fame | 4 minutes |

The game runs by `play -fixed-clock 20000`: its clock follows the
instructions run, its threads take turns by them, and the date is fixed,
so a run repeats to the pixel. The sound isn't part of it. The records, in
`tests/engines/lithtech/data/gamedata/english/`, hold only checksums,
counts and summary lines. If a change is meant, run again with
`RELUVA_GAMEDATA_UPDATE=1`, look at the pictures kept in
`gamedata/lithtech/<step>/shots/` in the build, and review the records'
diff.

A script gets through any course by hard putts alone: the game ends a
hole at eight strokes. Some courses need a faster clock for it, such as
`-fixed-clock 80000`, as on a slow one a
[ball can bounce for ever](systems/running.md#a-ball-that-bounces-for-ever).

### What the automated checks don't cover

- **The sound,** which is mixed by the host's clock.
- **How it feels to play,** and the pointer's speed beside the original's
  ([UNCONFIRMED.md](UNCONFIRMED.md)).
- **Opening a cup by playing,** rather than by *Unlock All Courses*.
- **The data viewer** on the game's own files.

## A playthrough by hand

`reluva-tool lithtech play` runs the game with no window, for scripted
checks: keys, clicks and pictures at given frames, or by the lines of a file
it follows as it plays (alone, it lists them).

1. **The menus.** New Game, two players, one of each skill, a character and
   a name each, with the mouse and with the keys. *Expect* the pointer to
   reach every corner, and the names typed to show.
2. **A course.** Bronze, Wood Ridge A, all nine holes. *Expect* the panels
   steady, the ball followed, each player's strokes counted, a score card
   after each hole, and the course ticked in the menu after the ninth, with
   sound throughout.
   Then every course of every cup, for one player, with *Unlock All
   Courses* off. *Expect* each cup and course to open as
   [cfg.md](formats/cfg.md#what-opens-a-cup-or-a-course) says; and the ball's
   bounces, the pointer and the sounds as in the original on Windows, played
   beside it.
3. **Leaving.** Quit from the menu, then play again and close the window on a
   hole. *Expect* the launcher back within a few seconds each time.
4. **Again,** with the same saves. *Expect* the settings and the courses
   finished as they were left, and the scores in the Hall of Fame.
5. **Settings.** Each size with each renderer, *Apply Video Settings*, the
   volumes, the music off. *Expect* each to take effect, and to be so at the
   next start.
6. **The launcher's options.** *Unlock All Courses* on, then off. *Expect* every
   cup open, then the courses as they were earned.
7. **A controller.** *Expect* its left stick to turn the aim and, pulled back,
   change the view, and to do nothing with *Game Controller* off.
8. **Game Controls.** Putt, Menu and the menus' Up, Down and Select each on a
   controller's button, Aim Freely on its right stick, Change View on another
   key. *Expect* a hole played by the controller alone, and the old inputs to do
   nothing.
9. **Pausing.** *Manual Pause* on, then Pause/Break with a putt's meter running
   and with a ball rolling; the window left and come back to. *Expect* the
   picture and the sound to stop, and to go on from the same place.
10. **The data viewer.** `reluva-viewer` on the game's folder: each page with
    Tab, and the files of each with the arrows. *Expect* every hole whole,
    from behind its tee. The page names the textures the archive lacks: some
    holes and most sprites have some.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English | Linux | The game's own program in the x86 emulator, by a throwaway host: the menus, the nine holes of Wood Ridge A loaded and drawn, a putt by keyboard and by mouse |
| 31 December 2026 | English | Linux | With `reluva-tool`: the CD's image and the install each found, imported and verified, every imported file the same as the install's; a changed byte and a missing file named. The game's own program, by the throwaway host, played the first two holes from the import |
| 31 December 2026 | English | Linux | Steps 2 to 4, in a scripted run of `reluva-tool lithtech play`: two games in a row for two players, all of Wood Ridge A, with the same saves. In `reluva` on a virtual display: the menu's pointer, a putt in Practice, the window closed on the hole. The sound's level was measured, not listened to |
| 31 December 2026 | English | Linux | Steps 4 to 7, in scripted runs of `reluva-tool lithtech play`: a game for two players added to an earlier one's scores; each size, the software renderer, the volumes and the music off, set in the menu and kept; every course opened and closed; the joystick and the keys V, C, R and Q |
| 31 December 2026 | English | Linux, Vulkan in software | The data viewer's holes, all 163 looked at, one beside the game's own picture; some of each other page. `reluva-tool lithtech` read every texture, picture, sprite, font, course, model and world |
| 1 January 2027 | English | Linux | Steps 8 and 9 in part: the controls in scripted runs of `reluva-tool lithtech play`, the controller a made-up one; the pause, the focus and the wheel in `reluva` on a virtual display. No real controller was used. In the launcher: the icon, the details, *Verify Game Files*, each page of Game Settings, a key and the wheel added in Game Controls and used in the game, and the time played counted |
| 1 January 2027 | English | Linux | The game-files test, made and passed again. By scripts of `reluva-tool lithtech play -fixed-clock`: each of the 18 courses, Random and Hardest played from the menu to the last score card, and Silver opened by finishing the last of Bronze's first four |
| 1 January 2027 | English | Linux | Beside a recording of the original on Windows: a putt's meter, ball and sounds measured, nine holes' pictures and the menus looked at, and the cups that are open ([running.md](systems/running.md#beside-the-original)). The sound was measured, not listened to |
