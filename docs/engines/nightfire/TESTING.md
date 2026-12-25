# James Bond 007: Nightfire: testing

## Automated checks

### Unit tests

`tests/engines/nightfire/unit/`, a file per topic, each a suite
`nightfire.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `nightfire.unit.detection` | Recognising the game's releases: the engine registered; nothing in an empty folder; the four key files with made-up contents found as an unknown release, not as 1.0; nothing found with any one of the four left out, `Bond.exe` there; nothing found a folder down, or with `bond/`'s files laid out at the top; names in any letter case, folders' too; its icon candidates, `Bond.exe` then `engine.dll`, and none for another game |
| `nightfire.unit.import` | Import Game from an install (the files kept and left out, the readme kept, the copy recognised again); with a copy of CD 2's files; with an image of CD 2 built in the test, with 8.3 names in its primary tree and the long ones in its Joliet tree, as the disc has (its movies taken by their long names, its bytes read off it, an install's own spelling of its movies folder kept, the image given as the file); an install named `Nightfire` beside CD 2's image; CD 2 alone incomplete, then completed by the install; the notes claiming no more than the plan holds (a plan with `engine.dll` but nothing of `bond/` saying the game's `bond` folder couldn't be read); unrelated folders and a part added twice refused; an `.mds` and `.mdf` pair not taken; Missing Content with none, one (said in the singular, as in the plan's note) and all of the mission movies missing; a path that isn't there, beside an install or inside it, planned as nothing, and refused when added to CD 2's plan; the readme in an added and an imported install; the files the import leaves out |

### The basic engine test

`nightfire.engine` (`tests/engines/nightfire/engine.cpp`), without the
game's files, on a small install of its own, the four key files with
made-up contents:

- **play through:** the install recognised as an unknown release, against
  its record (`data/engine-record.txt`);
- **verify game files:** Verify Game Files passes on that install, and
  fails without `engine.dll`.

### The launcher's shared tests

`gui.unit.library_maintenance` lists Nightfire with every other game, so
it checks, without the game's files: its details record and its
known-differences page, its name with no files, its icon candidates, as
relative paths, the readme under Manual and Documents, its own controls
as *Not reviewed*, and a reason given for each of Continue Game, pausing
by hand and the frame cap.

### The game-files test

Not yet.

### What the automated checks don't cover

- The game itself: Reluva doesn't run it yet.
- The launcher's panels as a player sees them, with a real install:
  Missing Content's line, Manual and Documents, the icon.
- Importing from disc 2's own image, rather than one built in the test,
  and from a real install: checked by hand ([Last checked](#last-checked)).

## A playthrough by hand

With a retail install, and CD 2 or its image:

1. Add the folder the game was installed to: it's listed as James Bond
   007: Nightfire, version 1.0, English, with `Bond.exe`'s icon.
2. Its details: compatibility *Detection only*, no Missing Content for a
   full install; Manual and Documents offers Readme, which opens.
3. Verify Game Files passes. With `bond/dlls/game.dll` moved away, it
   fails and names it; put it back.
4. Import Game from the install's folder: the plan leaves out SafeDisc's
   files, `UNWISE.EXE`, `INSTALL.LOG` and `EA Support/` but its readme.
   The imported copy is listed as the 1.0 release.
5. A copy of the install with its mission movies taken out: Missing
   Content says all 35 are missing. Import it with CD 2 added (*Add CD 2
   or Installed Game...*, its files or an `.iso` of it): the imported
   copy has them, and no Missing Content.
6. Run: an empty screen; Escape returns to the launcher.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English 1.0 | Linux | Detection on a retail 1.0 install: `reluva --hash` gave the four files' signatures in detection, and `reluva --detect` found the 1.0 release, opening only those four files; nothing was found in disc 2's files or in the folder the install is in |
| 2026-12-25 | English 1.0 | Linux | The library's details on a retail 1.0 install, through Reluva's own code: the name with version 1.0 and English; Verify Game Files passing on it, and failing on disc 2's files and an empty folder, naming the four files; the icon read from `Bond.exe` (32×32) and from `engine.dll` (48×48) |
| 2026-12-25 | English 1.0 | Linux | Import planned from a retail 1.0 install, alone and with its mission movies taken out, then with disc 2's files and with its image read as an `.iso`: SafeDisc's, Wise's and EA's files left out but the readme, the 35 movies added, byte for byte from the image; Missing Content and the readme on both installs |
