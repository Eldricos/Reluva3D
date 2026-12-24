# Streets of SimCity: testing

## Automated checks

### Unit tests

`tests/engines/sparkal/unit/`, a file per topic, each a suite
`sparkal.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `sparkal.unit.controls` | The controls: the commands as launcher actions, with the game's keys; virtual keys and the launcher's names; `input.cfg` written and read as the game does, the records its reader keeps; the file in the save folder before the install's; sync: the defaults with no file, a change written as the page writes it (keys moving between commands, the joysticks' records kept), and what the page refuses |
| `sparkal.unit.detection` | Recognising the game's releases: an unknown release by its program's name, in any case; the program without the CD's data needing its CD (Discs Needed) until the models and movie are there; Verify Game Files on a made-up install: whole, a file missing, a model damaged |
| `sparkal.unit.sc2` | The cities, from one built in the test: its name, labels, heights, water and buildings; runs of each kind unpacked; damaged files refused (a wrong header or length, a chunk cut short or of the wrong size, a run of 0, a needed chunk missing), and a chunk it doesn't know kept |
| `sparkal.unit.max` | The models, from a file built in the test: its palette, each model's names, number, points and faces, a face's fields; damaged files refused (a wrong header or length, a face on point 0 or past the model's points, a face of the wrong length, a model past the end) |
| `sparkal.unit.miff` | The scenarios and cars, from ones built in the test: a MIFF file's tags, numbers and texts (in Windows-1252); a scenario's title, city, start, checkpoints and events, an event's area with its corners ordered; a car's plate, worth, fuel and weapons; damaged ones refused (not MIFF, a wrong length, a chunk too short or past the end, an event of an unknown kind or too short for its kind, its texts' length wrong, its sound cut off, a checkpoint of the wrong size), and each kind refused as the other |
| `sparkal.unit.textures` | The texture files, from ones built in the test: each picture's size and pixels, rows in order and stored bottom first; damaged files refused (a wrong length, counts that differ, a size that isn't the list's, a row past its pixels, a picture cut short, bytes after the last) |
| `sparkal.unit.host` | The hosted program's set-up, without the game's files: `acmMetrics` and Glide's board count as it answers them, with the software renderer, with the 3dfx one (a board found, Glide's screen opened and closed, what draws its pixels said) and with the OpenGL one (`-o2` first on the command line, OpenGL and its pixel formats served, no GPU backend for Glide), the 8-bit display modes, DirectPlay's TCP/IP offered only with a network and the scheduler's turn for a starved thread set, and the error when the program isn't there; the player's thread ending with it, saying why; the drive's rear-view mirror turned on once its view is made, only once and only in a view of this release's class; F1's help offered to the engine once, the game's thread waiting until it's closed |
| `sparkal.unit.chooser` | Reluva's box for the game's file dialogs: choosing with the arrows, a letter, the mouse and its wheel; Esc and Cancel; nothing to open; a name typed to save under, without what Windows won't have in one; drawn over a frame |
| `sparkal.unit.font` | The bitmap fonts, from one built in the test: its keys, in any case and with a section twice, each character's rectangle and a line's width, its bitmap found beside it; damaged ones refused (no `[Detail 1]`, a number short, an empty rectangle, a key not a number, characters past 255, a character past the bitmap's edge) |
| `sparkal.unit.tiles` | SCURK's tile set, from one built in the test: each tile's number, size and pixels, with either end mark and an empty row; damaged ones refused (bytes after the last tile, tables past the end, a row wider than its tile, a row or run of an unknown kind, a tile without its end mark or past the file's end); the palette from a program built in the test, by its bitmap's number |
| `sparkal.unit.import` | Importing: from the CD, from an install with the CD added after (the install's files kept, the import waiting for the CD till then), from both side by side, what each note says is missing, and a folder with neither |

### The basic engine test

`sparkal.engine` (`tests/engines/sparkal/engine.cpp`), without the
game's files: a small CD of its own, imported and recognised, then the
data viewer on it (a city that doesn't read, one that does with the
mouse on a tile, each layer; then a model file of its own, a pyramid
filled, in wires and turned, and a square with its texture and without;
then the pictures, one that doesn't read, a texture file's first two
and a Windows bitmap; then a font, with its rectangles and without;
then SCURK's tiles, two of its own, each picked in turn; then a
scenario on its city, and a car), then the game played, its program a
stand-in that can't load, which the engine says; its screens' hashes
and results against its record (`data/engine-record.txt`).

### The game-files test

With your own copy, `RELUVA_STREETS=<a folder Reluva imported the game
into> ctest --test-dir build -L gamedata`. Without the variable, the
launcher's entry for the game is used.
`tests/engines/sparkal/gamedata.cmake` runs `reluva-tool sparkal`
commands on the game, one step each:

| Step | What it runs |
|---|---|
| `release` | What the game is (`reluva-tool detect`), the files of the import (`files`), as a checksum, and Verify Game Files (`verify`) |
| `cities` | Every city in `cities\` read (`city`): their names, sizes and what they hold, as a checksum, and how many read |
| `models` | Each of `geo\`'s model files read (`models`), as a checksum each |
| `textures` | The five texture files read with the models' palette (`textures`), and their pictures written out, as checksums |
| `fonts` | Each of `fonts\`'s fonts read (`font`), as a checksum each |
| `tiles` | `TILES.DB` read with WinSCURK's palette (`tiles`), and its tiles written out, as checksums |
| `scenarios` | Every scenario and car read (`miff`), as a checksum each |
| `start` | The game run until the intro's end, Esc pressed (`host`, 25 seconds): the files opened up to a sound it looks for after it (`dis097.wav`), as a checksum |
| `drive` | Player's Choice in `Arena.sc2`, its garage and a drive (50 seconds): the files opened up to the drive's money gauge (`moneygge.def`), as a checksum; and the drive held for 2 seconds at 40, as by the launcher's pause, with no frame shown meanwhile |
| `career` | New Game, a name, a career, its garage, a drive, Leave City and Yes (80 seconds): the files opened up to the drive, as a checksum, and the career written |
| `glide` | The drive of `drive` with the 3dfx renderer (`-glide`): its files, and the Glide functions it called, as a checksum and a count |
| `opengl` | The drive of `drive` with the OpenGL renderer (`-opengl`): its files, and the OpenGL, GLU and pixel-format functions it called, as a checksum and a count |
| `controls` | Fire Active Weapon set to F by sync's adapter (`reluva-tool sparkal keys`), then in a drive's settings panel, Controls, Q added and OK: the page's keys as the game wrote them, Fire's F and Q |

The game runs on the machine's clock, so the hosted steps keep only what
the run decides itself: each file opened once, in the order first
opened, up to a file any machine that plays the game reaches in time.
The drive opens other files by night than by day
([systems/driving.md](systems/driving.md#day-and-night)), so the steps
that drive run with `TZ` set to a zone where it is near noon.
The game opens some files again at every frame, so how many times
depends on the machine. A machine busy with other work can run the
game too slowly to get there in time, and the step then fails: run
them on a machine left idle. The records, in
`tests/engines/sparkal/data/gamedata/<release>/`, hold only counts,
names of the game's files and checksums. They were made on Linux with
the English CD, imported (`english-1.0`).

### What the automated checks don't cover

<!-- What only a person playing can check. -->
- The game's own program run: nothing runs it without the game's files,
  so its start-up, the intro, the menus and driving are checked by hand
  with `reluva-tool sparkal host -shots`, and `-input` to take it
  through them
  ([systems/hosting.md](systems/hosting.md#sources-and-checks),
  [systems/playing.md](systems/playing.md#sources-and-checks)).
- Network play: two copies of the program, one hosting and one
  joining, run by hand with `reluva-tool sparkal host -net`
  ([systems/network.md](systems/network.md#sources-and-checks)).
- The engine in a window, with a person's keyboard, mouse and
  controller, and the sound heard; and with the 3dfx and OpenGL
  renderers, their frames shown in a drive and the software renderer's
  in its menus.
- The Glide stand-in's frame buffer writes are checked by
  `common.unit.glide_more`, and on a GPU by `common.unit.glide_gpu`
  ([common/graphics/glide.md](../../../../common/graphics/glide.md#tests)).
- The OpenGL stand-in is checked by `common.unit.opengl`
  ([common/graphics/opengl.md](../../../../common/graphics/opengl.md#sources-and-checks)).

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->
1. Start it: the intro movie in the television, with its music; Esc
   ends it.
2. The main menu: the mouse pointer moves, the items take a click and
   Enter.
3. New Game: type a name, OK; a career from the list; its movie; the
   garage; Exit; drive with the arrows.
4. Player's Choice: a city from the list Reluva shows, a difficulty,
   the garage, its Car Lot, Done; Exit, and a song on the radio a few
   seconds into the drive.
5. In a drive: F1 (the help, then Esc), F3, F4, C, T and F10; Esc's panel, its Graphics,
   Sound and Controls pages, Continue; Leave City, Yes.
6. Car Factory: its parts, Save, Exit.
7. Exit in the main menu, and `streets.cfg` read at the next start.
8. New Game, then in the next run Load Game: the career in the list,
   and chosen, its screen. An episode finished, then the same.
9. Close the window while playing: asked first, and `streets.cfg` in
   the save folder after.
10. With the Renderer setting on 3dfx: a drive in Glide, fogged, with
    the dashboard and the roof's edge drawn; Esc's panel in software,
    and Continue back in Glide. With *3dfx Drawn* on *On the GPU*,
    the same, the game's output saying it's drawn by the GPU, and
    `-glidegpucompare` near no difference from the processor's frames.
    With it on OpenGL: a drive drawn with OpenGL, without fog, the
    dashboard and the mirror drawn; Esc's panel in software, and
    Continue back in OpenGL.
11. Network play, two copies: one's Network, New Game, a city, OK, the
    garage and Exit; the other's Network, Join Game, a name, TCP/IP and
    the host's game, "Connecting To Server" until the host drives, then
    a drive in the same city with the other's car. A city the joiner
    hasn't, offered for download and sent.

In the runs of 2026-12-16 every item was reached with
`reluva-tool sparkal host -input` but item 8's episode finished, which
takes playing a career's tasks through, more than scripted input does;
the recordings of the original show its end. Compared against them,
keep in mind that the game draws its cities by day or night by the
machine's clock ([systems/driving.md](systems/driving.md#day-and-night)):
run with `TZ` set to a daytime zone to compare with recordings made by
day.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-15 | English 1.0 | Linux | Recognised; imported from the CD, and from the CD with an install: 978 files each, every one the CD's |
| 2026-12-15 | English 1.0 | Linux | Every city read by `reluva-tool sparkal city`; the viewer's cities page drawn on them, headless, and looked at |
| 2026-12-15 | English 1.0 | Linux | All 531 models read by `reluva-tool sparkal models`; the viewer's models page drawn on some of each kind (buildings, cars, a plane), headless, and looked at |
| 2026-12-15 | English 1.0 | Linux | The five texture files read by `reluva-tool sparkal textures` and their pictures looked at; the models drawn with their textures, and the pictures page on the Windows bitmaps, headless, and looked at |
| 2026-12-15 | English 1.0 | Linux | The eight fonts read by `reluva-tool sparkal font`, their rectangles drawn over their bitmaps and lines set in each by the viewer, headless, and looked at |
| 2026-12-15 | English 1.0 | Linux | `TILES.DB`'s 1,500 tiles read and written out by `reluva-tool sparkal tiles` with WinSCURK's palette; the viewer's tiles page, headless, and looked at |
| 2026-12-16 | English 1.0 | Linux | The CD menus' 4 `.DAP` and 29 `.DAW` files read by the shared bitmap and WAV readers |
| 2026-12-16 | English 1.0 | Linux | The 36 scenarios and 15 cars read by `reluva-tool sparkal miff`; the viewer's scenarios and cars page on them, headless, and looked at, the races' checkpoints on their courses |
| 2026-12-16 | English 1.0 | Linux | `Streets.exe` run by `reluva-tool sparkal host` for 130 seconds: the intro movie in its television, in colour, the title, a driver's screen and the main menu, its frames written out and looked at |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -input`: the intro ended with Esc; New Game, a name, a career, its movie, the garage and a drive; Player's Choice with `Arena.sc2`, its garage and car lot; the Car Factory; the sound recorded through the menus and a drive. Frames written out and looked at; the engine's chooser drawn over a frame |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -wav`: a drive in Player's Choice with `Arena.sc2`, the radio's KMIX playing Techno's `t5.WAV`, the recording matched against the file, in step with it |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -input`: drives in Player's Choice with `Arena.sc2` and in the Apocalypse career; F1, F3, F4, C and T; the settings panel's pages, Leave City and Yes; Load Game's dialog; Exit in the main menu writing `streets.cfg`, read at the next start. Frames written out and looked at |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -input`: F10 and the map's - and = in a drive; a career written by New Game in `games\careers\`, then chosen in Load Game's dialog in another run and its screen shown |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -input`: in the Apocalypse career, T and Shift-T; Leave City writing the career again; the mission's clock over 40 seconds, in step with this machine's |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -glide -input`: a drive in Player's Choice with `Arena.sc2` on a Voodoo Graphics, its Glide frames written out and looked at against the software renderer's (the dashboard see-through where it should be, the roof drawn, fog); its Glide calls counted, locks and unlocks equal; Esc and Continue closing and opening Glide's screen |
| 2026-12-16 | English 1.0 | Linux | `reluva-tool sparkal host -net -input`, two copies on one machine: New Game with `Arena.sc2` hosted, Join Game finding it; the city found by the joiner, and in another run downloaded from the host byte for byte; both driving in Arena with the other's car on the road. Their DirectPlay calls and frames looked at |
| 2026-12-16 | English 1.0 | Linux | The game-files test, all eleven steps against their records, run twice |
| 2026-12-16 | English 1.0 | Linux | The checklist above with `reluva-tool sparkal host -input`, but for an episode finished: the Car Factory's parts bought, Save refused without an engine and then writing the car, read back by `reluva-tool sparkal miff`, and Exit; the window closed in a drive (`close`), the game asking, Yes writing `streets.cfg`; the parts' text in Windows-1252, its right quote drawn; network play again, both driving in Arena. Frames written out and looked at |
| 2026-12-17 | English 1.0 | Linux | Against recordings of the original, a player's Apocalypse career in eight parts on YouTube: the careers' list, the garage, the drive's start (the city's name, the white-out), the settings panel's pages, the views from behind and the dashboard, frame by frame; the same buildings in the same places. The sky and windows by night where the recordings' were by day, from the clock, and by day with `TZ` at noon; the mirror off where the recordings' was on, M turning it on; the episode's end seen only in the recordings. The game-files test passed with the clock by day too |
| 2026-12-17 | English 1.0 | Linux | The rear-view mirror on from a drive's first frame, in a career and in Player's Choice, with the software renderer and with Glide; M turning it off and on again. The game-files test's `drive`, `career` and `glide` steps at night, with the clock set to noon by the test; `glide`'s record made again, for `grClipWindow`, which the mirror's view calls |
| 2026-12-17 | English 1.0 | Linux | F1 at the main menu and in a career's drive, the whole engine run on a scripted window and its screens written out: `STREETS.HLP`'s 137 topics read where 5 were, its Contents, a topic with its picture, Esc back and Esc to close; the game going on at the menu and in the drive, whose clock stood still while the help was open. `reluva-tool sparkal host -input` saying the help asked for, `C:\help\English\streets.hlp` with `HELP_INDEX`. SCURK's `SCURK.HLP` read too: 126 topics where 5 were |
| 2026-12-17 | English 1.0 | Linux | The text in `Hatten.ttf` and Liberation Sans for Arial, against part 1 of the recordings: the careers' list and the garage's lists, plates and headings at the same sizes, the same widths to a pixel or two, "FULL SERVICE" on one line and `$` with its stroke; the main menu in Haettenschweiler, the name box, and Player's Choice, "City File: Arena.sc2" clear of the box's edge. Frames written out and looked at. The game-files test passed |
| 2026-12-17 | English 1.0 | Linux | The game's pointer: its cursor 104 read from `Streets.exe`, the engine run headless on the import giving the window that picture (32 by 32, hotspot 11, 7), once, shown, through the menus; `reluva-tool sparkal host` saying it shown through New Game, a career, the garage, a drive and Esc's panel. Its picture against the recordings' arrow over the radio in a drive: the same. The game-files test passed |
| 2026-12-17 | English 1.0 | Linux | `reluva-tool sparkal host -opengl -input`: a drive in Player's Choice with `Arena.sc2` on the OpenGL stand-in, its frames written out and looked at against the Glide renderer's (the city, cars, mirror and dashboard drawn; no fog, the text on black, the map screen without its map); its OpenGL calls counted; Esc and Continue deleting the context and making another. The game-files test passed, twelve steps with `opengl` |
| 2026-12-18 | English 1.0 | Linux | `reluva-tool sparkal host -glidegpucompare -input`: the drive in Player's Choice with `Arena.sc2` on the Glide stand-in's GPU backend, on lavapipe (Mesa's Vulkan on the processor), against the processor's frames: 149 frames, a mean difference of 0.0004 of 255, at most 9 a channel; its frames looked at. `-glidegpu` alone through the same drive |
| 2026-12-19 | English 1.0 | Windows | `reluva-tool sparkal host` on a GeForce RTX 2080 through Vulkan, the same drive: `-glide` 229 Glide frames in 70 seconds, `-glidegpu` 242; `-glidegpucompare` 166 frames against the processor's, a mean difference of 0.0003 of 255, at most 9 a channel. The tool's first runs on Windows, once it no longer asked for a line buffer of size 0 |
| 2026-12-19 | English 1.0 | Windows | `-glidetimes` on the same drive, on the RTX 2080 and on the processor: 91.6 and 96.0 ms a frame, the GPU's unlocks 34.0 ms and locks 10.8 where the processor's polygons were 41.2 |
| 2026-12-19 | English 1.0 | Windows | `-glidegpu -glidetimes` on the RTX 2080 again, a lock's pixels sent a tile at a time: 68.7 ms a frame against 91.6, the unlocks 15.1 ms against 34.0, 303 Glide frames in 70 seconds |
| 2026-12-20 | English 1.0 | Windows | `-glidegpu -glidetimes` on the RTX 2080, the unlocks' pixels set up with less work: 65.7 ms a frame against 68.7, the unlocks 10.1 ms against 15.1 and the locks 15.3 against 9.9, 317 Glide frames in 70 seconds |
| 2026-12-21 | English 1.0 | Windows | `-glidegpu -glidetimes` on the RTX 2080 with the GPU's waits timed: 6.1 read-backs a frame waiting 17.5 ms for the work before them, the copies 3.9 ms, a wait for nothing 0.17 ms; 74.3 ms a frame with the timers |
| 2026-12-21 | English 1.0 | Windows | `-glidegpu -glidetimes` on the RTX 2080 with the batches counted: 7.1 a frame of 291 primitives over 224 tiles, 5.7 a tile, the busiest 22.5; 11.1 uploads of 2.8 MB a frame; the work waited for 16.8 ms a frame |
| 2026-12-22 | English 1.0 | Windows | `glidebench` on the RTX 2080 before and after the uploads shared a transfer buffer: batches of a changing size 0.35 and 0.38 ms of the GPU's work, like the rest; a call with nothing sent 0.20 and 0.08 ms in all |
| 2026-12-22 | English 1.0 | Linux | `host -glidebatches` through the drive on lavapipe, 549 MB, and `glidebench -replay` twice: 1,154 read-backs, all the same as the drive's, 5.5 to 6.9 ms of work each |
| 2026-12-21 | English 1.0 | Windows | `reluva-tool sparkal glidebench` on the RTX 2080: one pixel 0.04 ms of the GPU's work, 300 flat triangles 0.32, as a drive draws them 0.37, the screen 0.21, a lock's 44,000 pixels 0.17, an upload of 1,200 KB 0.20; the same with 10 ms gaps |
| 2026-12-21 | English 1.0 | Linux | `reluva-tool sparkal glidebench -times 20` on lavapipe: one pixel 0.1 ms of work, 300 flat triangles 7.6, as a drive draws them 11.2, the screen 8.3, a lock's 44,000 pixels 1.9, an upload of 1,200 KB 0.2 |
| 2026-12-21 | English 1.0 | Linux | `-glidegpu -glidetimes` on lavapipe with the batches counted: 7.1 a frame of 293 primitives over 224 tiles, 5.5 a tile, the busiest 25.1; 11.1 uploads of 2.8 MB a frame |
| 2026-12-20 | English 1.0 | Linux | `-glidegpu -glidetimes` on lavapipe with the GPU's waits timed: 6.2 read-backs a frame waiting 25.5 ms for the work before them, the copies 1.4 ms, a wait for nothing 0.08 ms |
| 2026-12-20 | English 1.0 | Linux | `-glidegpu -glidetimes` on lavapipe, the same drive, with an unlock's pixels set up with their shared values loaded once: the unlocks 7.4 ms a frame against 11.1, 315 Glide frames in 70 seconds against 281 |
| 2026-12-24 | English 1.0 | Linux | `reluva-tool sparkal verify` on the import: its 870 files there and whole; the game-data steps all passing after main's launcher checklist and shared mmio were merged in; `-hold` at 6 s (the menus) and 45 s (a drive): held each time, no frame shown meanwhile |
| 2026-12-24 | English 1.0 | Linux | The Controls page: the game wrote `input.cfg` with Q added to Fire Active Weapon, and opened its page with an `input.cfg` Reluva wrote, Fire on F alone, F green; `GetKeyState` called in a drive (238 times in seven seconds), not in the menus nor the settings panel |
