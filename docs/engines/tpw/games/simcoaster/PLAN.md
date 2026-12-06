# SimCoaster: plan

## Goal

The US release played from its own installed files, as the original
plays it: its menus, the three worlds and their missions and challenges,
building and running a park, designing coasters and riding them, with
its sound and speech. Then Theme Park Inc and Theme Park World on the
same code.

## Phases

The program can't be run or read ([executable.md](formats/executable.md)),
so the game is rebuilt from its data, published write-ups and recordings
of the original. Readers and a data viewer first, then the game's
screens, then its rules. Each phase ends with something visible in
Reluva, unit tests on data built in the tests, and a page for each
format or system worked out.

1. **Detection** (done): the US release by its data files; any other as
   "unknown release" ([README.md](README.md#releases)).
2. **Importing from the CD** (done): the CD's InstallShield 6 cabinet,
   read by the shared InstallShield code
   ([installshield.md](../../../../common/installshield.md)), and its
   language's folders, laid out as setup lays them ([cd.md](formats/cd.md)).
3. **The archives and text** (done: [wad.md](formats/wad.md),
   [sam.md](formats/sam.md), [str.md](formats/str.md),
   [bf4.md](formats/bf4.md), the postcard font's packed glyphs too):
   the `DWFB` archives (`.wad`), the settings
   files (`.sam`), the string tables (`BFST`, `.str`) and the fonts
   (`F4FB`, `.bf4`); every archive mounted, loose files over them.
   `reluva-tool tpw` commands to list and extract them.
4. **Shared EA formats** (done): RefPack, the pictures and the sound
   streams, first read for Need for Speed III, moved to the shared code
   ([refpack.md](../../../../common/refpack.md),
   [fsh.md](../../../../common/image/fsh.md),
   [ea-streams.md](../../../../common/audio/ea-streams.md)), and taught
   SimCoaster's compressed pictures ([fsh.md](formats/fsh.md)). The logo
   movies' sound (`Data/movies/*.tgq`) reads and decodes with the shared
   stream reader: 3.24 seconds of stereo EA-XA each.
5. **The data viewer** (done): `reluva-viewer`'s pages for the pictures,
   fonts, text, settings, sounds ([sdt.md](formats/sdt.md),
   [sound-maps.md](formats/sound-maps.md)), movies
   ([tgq.md](formats/tgq.md)) and files; the opening as a recording shows
   it ([opening.md](systems/opening.md)).
6. **Models and the park** (done; the exact rules of the ground's
   painting and of the sky left open): the models (`.MD2`, Bullfrog's
   own: read and drawn in the
   viewer, [md2.md](formats/md2.md); their animations' moves of whole
   parts, vertices and texture coordinates played, [md2-animation.md](formats/md2-animation.md)) and their
   height maps (`.hmp`: read,
   [hmp.md](formats/hmp.md)); the worlds' terrain (the surroundings, the
   park's ground and attribute maps: read and drawn,
   [lnd.md](formats/lnd.md), the ground painted by a rule fitted to the
   recordings); the placed
   objects (`scape.omp`, the world's ambient sounds and particles: read
   and drawn as markers, [omp.md](formats/omp.md)); and the skies (drawn by
   a guess set beside the recordings, [sky.md](systems/sky.md)): an empty park drawn in 3D in the
   viewer.
7. **The ride scripts** (done; the ride commands' numbers and the order
   the game runs scripts' turns in wait for the park, phase 9):
   the rides' and shops' behaviour is
   in compiled scripts (`RSSE`, `.rse`, 288 of them): read and written
   out as source, checked against the five sources the game ships
   ([rse.md](formats/rse.md)); run on a script machine against a
   stand-in for the park, every script for a minute
   ([scripts.md](systems/scripts.md)), waiting as long as their
   animations take; and a ride run by its script in the viewer, its
   model playing the animations the script plays (the Models page, R);
   every instruction the scripts use worked out as far as their uses
   show ([script-instructions.md](systems/script-instructions.md)), the
   stand-in keeping guests, timers and animations by them.
8. **The front end** (done but for the open questions of its pages: the
   particles' units, what the music follows, the
   opening's splash and the movie's colours): the start-up screens (`Data/Init/`:
   the loading screen put together as the recording shows it,
   [loading-screen.md](systems/loading-screen.md)); the front end's 3D
   opening, the Intro World's camera path model seen through its camera
   ([front-end.md](systems/front-end.md)), the advisor's portrait and the
   skip button over it, the advisor's lines, the music, and the sounds
   its script starts
   ([sound-maps.md](formats/sound-maps.md)); the Personnel File, from the
   interface's flat models ([personnel-file.md](systems/personnel-file.md));
   keeping the players ([players.md](systems/players.md)); choosing a
   world on the globe ([globe.md](systems/globe.md)); the opening's
   effects; the options ([options.md](systems/options.md)); saving and
   loading parks ([saving.md](systems/saving.md)).
9. **The park running** (under way): building, paths, the go-kart and
   water tracks, guests, staff, money, research, the advisor, missions
   and challenges (`missions/*.sam`, `Challenges.sam`), each world's
   park kept. By far the largest part: from the settings files,
   recordings, and saves (`.TPWS`) taken a step apart. Every system
   runs, its windows laid out as the recordings show them
   ([park.md](systems/park.md), [paths.md](systems/paths.md),
   [building.md](systems/building.md), [tracks.md](systems/tracks.md),
   [visitors.md](systems/visitors.md), [staff.md](systems/staff.md),
   [finance.md](systems/finance.md), [research.md](systems/research.md),
   [missions.md](systems/missions.md),
   [challenges.md](systems/challenges.md)); left are their many guessed
   rules (visitors' arrivals and ratings, staff's tiring and learning,
   research rates, the money's rules, six of the park awards), the
   windows no recording shows, the fence's drawing, a ride's view, the
   advisor's other lines and the saves' remaining fields
   ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-yet-as-the-original)).
10. **Coasters:** the designer, riding them, the coaster files (`.cos`)
    and importing them.
11. **Sound and the rest:** the parks' music, following their state; the
    rides' and the park's sounds, the placed objects' among them; the
    advisor's lip-sync (`lips.wad`); QSound's 3D sound on Reluva's
    mixer, placed in the park; the park's particles (`.plb`); the
    postcards. Done already: the front end's music, speech and sounds
    (phase 8), the advisor's speech in the park, the weather by guessed
    rolls ([weather.md](systems/weather.md)) and the postcard font
    (phase 3).

## Decisions

| Date | Decision | Why |
|---|---|---|
| November 2026 | An engine for the family (`tpw`), with SimCoaster in `games/simcoaster/` | SimCoaster is Theme Park World's engine and formats (its settings files still name it); Theme Park Inc and Theme Park World are to follow on the same code |
| November 2026 | Rebuilt from the data, not run in the x86 emulator | `Game.exe` is under SafeDisc 2.05, its code and data encrypted ([executable.md](formats/executable.md)) |
| November 2026 | No decrypted or "no-CD" executable is used, to run the game or to read its code | Getting round the protection is a legal question for each contributor; the data, the manual, recordings and published write-ups are enough, as for Birth of the Federation and Midtown Madness 2 |
| November 2026 | Detection keys on the data files (`Data/ui.wad` and the American string tables), not on `Game.exe` | A replaced executable shouldn't stop a copy being recognised; the string tables' folder tells the US release from the European ones |
| November 2026 | The OpenTPW project's format notes are read for file layouts only, every field checked against the data | They're public documentation of Theme Park World's formats; no code is copied |
| November 2026 | The online services (`wea*.dll`: chat, mail, uploads, voting) are left out | Their servers have been shut down |
| November 2026 | Importing from the CD takes the game's data, movie and `Game.exe`, not its DLLs, SafeDisc's files or EA's registration program | Reluva doesn't run the game's program, so nothing it loads is needed; `Game.exe` is kept for detection and for anyone who wants to run the original from the folder |
