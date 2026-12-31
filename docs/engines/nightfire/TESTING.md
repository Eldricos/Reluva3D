# James Bond 007: Nightfire: testing

## Automated checks

### Unit tests

`tests/engines/nightfire/unit/`, a file per topic, each a suite
`nightfire.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `nightfire.unit.archive` | The game's archive, on archives built in the test: a two-level tree with a stored file, a compressed one (a zlib stream of two stored deflate blocks) and an empty folder, every file read back, with its offset, the folders, the depth and the directory's digest; names in any case, with `/` or `\` between folders, folders not taken for files; refused with the reason given: a bad header, a file too short for one, a byte of a name changed (the digest), a trailer not giving 16, cut short in the data and in the directory, a name running past the end of the file and into the trailer, a name over 255 characters, a stored file's sizes differing, stored sizes not filling the data, a wrong name pool, a compressed flag of 2, an unpacked size deflate can't reach, a folder without a name, names `..` and with a `\`, folders nested 33 deep (32 opens); opened but its compressed file refused, named: a bad zlib header, a changed byte (the Adler-32), a reserved block type, an unpacked size one more and one less than the stream's; the game's files from an install (`Bond/Assets.007` in capitals), a loose file winning over the archive's of the same name in another case, the archive's own and a loose one alone read, the archive itself among the loose files, the loose files alone without the archive, and a damaged archive or no `bond` folder failing with nothing left open; and 300 damaged copies refused or read without harm |
| `nightfire.unit.detection` | Recognising the game's releases: the engine registered; nothing in an empty folder; the four key files with made-up contents found as an unknown release, not as 1.0; nothing found with any one of the four left out, `Bond.exe` there; nothing found a folder down, or with `bond/`'s files laid out at the top; names in any letter case, folders' too; its icon candidates, `Bond.exe` then `engine.dll`, and none for another game |
| `nightfire.unit.host` | The host, on made-up DLLs (the emulator's test DLL at the bases the game's modules ask for): the placement rule, the first room at or above a base in 64 KB steps, a base off a boundary taken to the next, no room before the end; the launcher's seven modules mapped in its order, `engine.dll` at 0x43000000, `RenderD3D.dll` moved past its image to 0x44bb0000, the three that share 0x10000000 with `Platform.dll` one after another from 0x10010000, `GUI.dll` at its own base, in a 2 GiB space; the start stopping, as the made-up `Platform.dll` has no memory bank, with the engine's heap at 0x20000000; a module missing from the install refused, naming it; the registry's region, `EN` as text, and the six display values as DWORDs, the size given, vertical sync off from Reluva's setting and on without it, and the region read as the engine reads it; files written to the install's `bond/`, the current folder and the drive's root, and to the per-user folder, all in the save folder and none in the install, the current folder the drive's root, an install's file read in another letter case, and a copy written over it read back first, the install's own unchanged; Winsock started as the engine starts it (version 1.1), a socket made, bound and set not to block, a datagram sent and lost, nothing to receive, the machine's own name found at 127.0.0.1 and another name not, a connection refused, the sockets closed and Winsock stopped; and the offline network itself: a port taken, an address no interface has, a port given for port 0, the bytes lost counted, a closed socket refused |
| `nightfire.unit.import` | Import Game from an install (the files kept and left out, the readme kept, the copy recognised again); with a copy of CD 2's files; with an image of CD 2 built in the test, with 8.3 names in its primary tree and the long ones in its Joliet tree, as the disc has (its movies taken by their long names, its bytes read off it, an install's own spelling of its movies folder kept, the image given as the file); an install named `Nightfire` beside CD 2's image; CD 2 alone incomplete, then completed by the install; a copy of CD 1's files, from it and from the folder it's in (only its `Nightfire/` and the readme planned, not the setup, `Support/`'s other files, the autorun and SafeDisc files or any other folder; the mission movies noted; the copy recognised again, with its readme); an image of CD 1 built the same way, as the file and beside CD 2's (the same taken off it); an image shaped like CD 1's but without `engine.dll` taken for neither CD, so its front-end movie isn't planned beside an install; CD 1 and CD 2 together complete; CD 1 and its image each added to CD 2's plan, and CD 2 to CD 1's, and either added twice refused; a copy of CD 2's own `Nightfire`, `Nightfire/bond` or `Nightfire/bond/movies` folder, in any letter case, and the last also with a trailing separator, taken for CD 2, alone and added to an install's plan, but not another folder of CD 2's copy, a `bond` folder at its top among them, nor another folder's `bond/movies`; the release the first part's, an install added to CD 1's plan leaving it as it was; the notes claiming no more than the plan holds (a disc's movies folder with no mission movie not said to hold CD 2's, and a plan with `engine.dll` but nothing of `bond/` saying the game's `bond` folder couldn't be read); unrelated folders and a part added twice refused; an `.mds` and `.mdf` pair not taken; Missing Content with none, one (said in the singular, as in the plan's note) and all of the mission movies missing; a path that isn't there, beside an install or inside it, planned as nothing, and refused when added to CD 2's plan, and CD 2's own `Nightfire` folder named in another case planned as nothing where the file system tells cases apart; the readme in an added and an imported install; the files the import leaves out |

### The basic engine test

`nightfire.engine` (`tests/engines/nightfire/engine.cpp`), without the
game's files, on a small install of its own, the four key files with
made-up contents, the archive a whole one of two made-up files, one of
them compressed:

- **play through:** the install recognised as an unknown release, against
  its record (`data/engine-record.txt`);
- **verify game files:** Verify Game Files passes on that install; fails
  without `engine.dll` and with the archive overwritten, naming both but
  not `bond/dlls/game.dll`; and, on another copy with a byte of the
  archive's compressed file changed, names that file.

### The launcher's shared tests

`gui.unit.library_maintenance` lists Nightfire with every other game, so
it checks, without the game's files: its details record and its
known-differences page, its name with no files, its icon candidates, as
relative paths, the readme under Manual and Documents, its own controls
as *Not reviewed*, and a reason given for each of Continue Game, pausing
by hand and the frame cap.

### The game-files test

`tests/engines/nightfire/gamedata.cmake`, on a retail install: set
`RELUVA_NIGHTFIRE` to the folder it was installed to, the one holding
`engine.dll` and `bond/`, and run `ctest -L gamedata -R nightfire`.
Without it the steps are skipped. Each step's record, in
`tests/engines/nightfire/data/gamedata/<release>/`, holds only counts
and checksums; so far `english-1.0`, a retail 1.0 install's, made on
Linux.

| Step | What it checks |
|---|---|
| `nightfire.gamedata.release` | The install recognised as the 1.0 release (`reluva-tool detect`) |
| `nightfire.gamedata.archive` | Every file in `bond/assets.007` read and inflated (`reluva-tool nightfire archive-check`): the directory's MD5, as the trailer has it, the 126 folders, 4 deep, the 8,395 files, the 916,139,456 bytes they unpack to and the 2,888 compressed, and a checksum of the output, its counts by extension among them, and one of every file's contents |
| `nightfire.gamedata.host` | The game's modules loaded and its engine started in the x86 emulator (`reluva-tool nightfire host`), on an instruction clock, 100,000 to the millisecond, with a save folder made afresh: the 7 modules and their bases, in order, where it stopped as a short code (`renderer`), and the instructions run, in all and a checksum of them by module ([systems/hosting.md](systems/hosting.md#in-reluva)) |

A record that differs fails the step; if the change is meant, run it
again with `RELUVA_GAMEDATA_UPDATE=1` and review the record's diff.

### What the automated checks don't cover

- The game itself: Reluva doesn't run it past the engine's start yet,
  which stops when it first asks for the renderer.
- Winsock's start-up in the game: the engine starts it after the point
  it stops at, so only the unit test checks it.
- The placement of DLLs the engine loads itself (the sound and Vorbis
  DLLs, `game.dll`, `client.dll`): it doesn't load them before it stops.
- The archive's files, beyond being whole: what's in them isn't read
  yet.
- The launcher's panels as a player sees them, with a real install:
  Missing Content's line, Manual and Documents, the icon.
- Importing from the discs' own images, rather than ones built in the
  test, and from a real install: checked by hand
  ([Last checked](#last-checked)).

## A playthrough by hand

With a retail install, both CDs or their images:

1. Add the folder the game was installed to: it's listed as James Bond
   007: Nightfire, version 1.0, English, with `Bond.exe`'s icon.
2. Its details: compatibility *Detection only*, no Missing Content for a
   full install; Manual and Documents offers Readme, which opens.
3. Verify Game Files passes, in a few seconds, as it reads every file in
   `bond/assets.007`. With `bond/dlls/game.dll` moved away, it fails and
   names it; put it back.
4. Import Game from the install's folder: the plan leaves out SafeDisc's
   files, `UNWISE.EXE`, `INSTALL.LOG` and `EA Support/` but its readme.
   The imported copy is listed as the 1.0 release.
5. A copy of the install with its mission movies taken out: Missing
   Content says all 35 are missing. Import it with CD 2 added (*Add
   CD 2...*, its files or an `.iso` of it): the imported copy has them,
   and no Missing Content.
6. Import Game from CD 1 (its files or an `.iso` of it): the plan is
   CD 1's `Nightfire/` and the readme alone, noting the mission movies;
   add CD 2 and import. The imported copy is listed as the 1.0 release,
   with `engine.dll`'s icon, Readme under Manual and Documents, and no
   Missing Content.
7. Run: an empty screen; Escape returns to the launcher.
8. `reluva-tool nightfire host <the install> -count`: the seven modules
   at the bases in [systems/hosting.md](systems/hosting.md#the-memory-layout),
   and a stop at the renderer, `renderer object +0xc slot 0x1c`; the
   install unchanged, and the save folder holding only the per-user
   folder the engine makes.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English 1.0 | Linux | Detection on a retail 1.0 install: `reluva --hash` gave the four files' signatures in detection, and `reluva --detect` found the 1.0 release, opening only those four files; nothing was found in disc 2's files or in the folder the install is in |
| 2026-12-25 | English 1.0 | Linux | The library's details on a retail 1.0 install, through Reluva's own code: the name with version 1.0 and English; Verify Game Files passing on it, and failing on disc 2's files and an empty folder, naming the four files; the icon read from `Bond.exe` (32×32) and from `engine.dll` (48×48) |
| 2026-12-25 | English 1.0 | Linux | Import planned from a retail 1.0 install, alone and with its mission movies taken out, then with disc 2's files and with its image read as an `.iso`: SafeDisc's, Wise's and EA's files left out but the readme, the 35 movies added, byte for byte from the image; Missing Content and the readme on both installs |
| 2026-12-25 | English 1.0 | Linux | Import planned from a copy of disc 1's files and from an image of it read as an `.iso`, each as the 1.0 release: alone, 76 files (the 75 of its `Nightfire/` and the readme) with the mission movies noted; with disc 2's files or its image, 111, the 35 movies added; disc 2 alone with disc 1 added, the same 111; disc 1 added again, and to the install's plan, refused as copied already |
| 2026-12-25 | English 1.0 | Linux | Import planned from inside a copy of disc 2's files, its `Nightfire/`, `Nightfire/bond/` and `Nightfire/bond/movies/`: alone, its 35 movies, with the note asking for CD 1 or the install; added to a copy of disc 1's files, the same 111 as from disc 2's top. From a path that isn't there, beside the install or inside it: nothing to import |
| 2026-12-30 | English 1.0 | Linux | The archive on a retail 1.0 install: `reluva-tool nightfire archive-check` read and inflated all 8,395 files, 916,139,456 bytes, in 126 folders 4 deep, every count by extension as in [research/archive.md](research/archive.md), and the directory's MD5 the trailer's; `archive-extract` wrote every file as the survey script had, byte for byte; no loose file in its `bond/` sharing a name with an archived one; Verify Game Files passing on it; and the game-files test's two steps made and then passing against their records |
| 2026-12-31 | English 1.0 | Linux | The host on a retail 1.0 install: `reluva-tool nightfire host` loaded the seven modules the launcher loads, at the bases in [systems/hosting.md](systems/hosting.md#the-memory-layout), ran each DllMain, the memory bank's and the GUI's start, `Sys_EngineAPI` and the engine's start, which opened `bond/assets.007` and made the per-user folder in the save folder, and stopped at the renderer's slot 0x1c, after 205,757,623 instructions on the instruction clock, the same three times; without the memory bank, the first allocation failed with 0x4303000c and stopped at `Platform.dll`'s breakpoint; and the game-files test's `host` step made and then passing against its record |
