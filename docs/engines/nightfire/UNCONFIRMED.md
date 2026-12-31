# James Bond 007: Nightfire: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The saves are outside the install.** engine.dll keeps its saves,
  `config.cfg` and the menus' settings in the user's local application
  data, under `Gearbox Software\Nightfire\` (engine.dll
  0x43040ee0–0x430410c5, 0x4305a900), so an install holds none, and the
  import brings none
  ([systems/game-files.md](systems/game-files.md#where-the-game-writes)).
  Settled by finding the saves of the original, run on Windows.
- **The CD key.** The engine asks its launcher for a CD key at every
  start, into a 256-byte buffer (engine.dll 0x430316f7), hashes it with
  MD5 and sends the hash to the server, its own in single player, which
  may refuse it. Reluva passes only the key the player enters, and
  doesn't start the game without one ([PLAN.md](PLAN.md#decisions)).
  What network servers check of it isn't known. Settled by watching the
  original's network play with a key; what a dedicated server does with
  no key, by trying one.

## Seen running, not traced in the code

None yet.

## Inferred

- **Disc 1's layout.** It comes from one image of disc 1. The folders the
  import reads, `Nightfire/` and `Support/EA Support/`, and `setup.exe`
  beside them are taken to be the pressed disc's, as the 75 files of its
  `Nightfire/` and the 8 of its `Support/EA Support/` are byte for byte a
  retail 1.0 install's. The import from CD 1 rests on it: the game from
  `Nightfire/` and the readme from `Support/EA Support/`
  ([systems/game-files.md](systems/game-files.md#cd-1)). Settled by
  another copy of disc 1, or the disc itself.
- **An install that left the mission movies on CD 2.** The readme's
  minimum disc space, 675 MB, is too little for the 35 movies, 629 MB,
  beside the rest of a full install, 569 MB; no such install has been
  seen. Missing Content says so for one, and the import adds them from
  CD 2 ([README.md](README.md#using-it)).
- **The region.** engine.dll reads `region` from
  `HKLM\SOFTWARE\GEARBOX\NIGHTFIRE` and tests it for `EN` (0x4309ffe0),
  keeping the answer (0x430a0070), but where the answer is used hasn't
  been followed, so what another value changes isn't known. Reluva
  seeds the registry with `EN` alone, taking it as the English release's
  own, since the code tests for it and the release is English
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-supported)). Settled by
  following the uses of what 0x430a0070 keeps.
- **US or European English.** Patch 1.1's published notes treat the US
  and the European copies differently (an ammunition limit for the US
  one: [MI6-HQ](https://www.mi6-hq.com/sections/articles/gaming_nightfire_patch1?id=0110)),
  so the two English releases differ. Which of the two the retail 1.0
  install studied here is isn't known: its EA help file is named for US
  English (`en-us_eahelp.hlp`), which points to the US one. Reluva
  calls it English 1.0, either way. Settled by the other English
  release's files: if their signatures differ, it gets its own entry in
  detection ([systems/game-files.md](systems/game-files.md#recognising-it)).
- **The display settings.** No plain module reads the `Display*` values
  the video menu writes to `HKCU\Software\Gearbox Software\Nightfire`;
  `Bond.exe`'s readable data names them, so the launcher reads them and
  opens the display with them. Reluva, in the launcher's place, seeds
  them from its own settings as DWORDs, as the engine writes them, and is
  to open the display with them
  ([systems/hosting.md](systems/hosting.md#in-reluva)).
  Settled by changing them in the original and seeing the display
  change.

- **The launcher's order and its host blocks.** `Platform.dll` first, as
  the launcher imports it, and its memory bank set up before the other
  modules start; then the engine's and the GUI's tables, the renderer
  opened, the GUI started and the engine started, the engine's and the
  GUI's host blocks filled as the demo's launcher fills them. It comes
  from the demo's plain `Bond.exe`, an earlier build, checked against
  what the retail DLLs expect of their caller; the retail launcher's own
  code isn't read. Reluva follows it
  ([systems/hosting.md](systems/hosting.md#what-the-launcher-does)).
  Settled by a recording of the original's calls into the DLLs.

## Guessed

- **How many draw lists the renderer keeps.** The launcher tells
  `RenderD3D.dll` how many lists to draw a frame from, once its device
  is open; the demo's launcher gives 5 (0x401b36–0x401b4b), and the
  retail one's number is in its encrypted code. Reluva gives 6, the
  fewest that hold every list the retail modules were seen to use, the
  GUI's list 5 among them
  ([systems/hosting.md](systems/hosting.md#the-renderers-draw-lists)).
  A list beyond 6 would be refused, and what's in it not drawn. Settled
  by a recording of the original's calls into the renderer.

- **The memory bank's and the engine's heap's sizes.** The launcher
  gives `Platform.dll`'s memory bank a size, and the engine a heap and
  its size, but how much is in its encrypted code. The demo's launcher
  gives 128 MiB and 28 MiB unless its `-hunk` and `-heap` switches say
  otherwise ([research/launcher.md](research/launcher.md)); the retail
  one has the same switches. Reluva gives the bank 128 MiB and the heap
  64 MiB, half and a quarter of the 256 MB the readme recommends;
  `m1_austria01` loads with them
  ([systems/hosting.md](systems/hosting.md#the-memory-layout)). Settled
  by the original's memory report, `MemHunkReport.txt`, from a run on
  Windows.

- **Played without the mission movies.** Reluva adds an install without
  them and says what it lacks, rather than asking for CD 2 first (Discs
  Needed), as the movies are cut scenes. Whether the game plays on
  without them, or stops to ask for CD 2, isn't known: the launcher,
  `Bond.exe`, plays them, and only its readable data, which names a CD 2
  prompt, has been looked at. Settled by running the original with the
  movies taken out of an install; if it stops, Discs Needed takes Missing
  Content's place.

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- **What engine.dll does with no CD key** (2026-12-31, from the code
  and by running it): it sends an empty certificate (0x430317c3), which
  its own server refuses, turning the local player away as it would
  anyone (0x43084390–0x43084474), so a
  single-player game isn't joined either
  ([systems/hosting.md](systems/hosting.md#what-the-launcher-does)).
  The maintainer has since decided that the player's own key is needed
  for single player too, as in the original
  ([PLAN.md](PLAN.md#decisions)).
