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
- **The CD key.** For network play the engine asks its launcher for a CD
  key, into a 256-byte buffer (engine.dll 0x430316f7), hashes it with
  MD5 and sends the hash to the server, which may refuse it. Reluva is to
  pass it only the key the player enters, and to offer network play only
  with one ([PLAN.md](PLAN.md#decisions)), so nothing rests on what the
  engine does with an empty answer; that hasn't been followed from the
  request. Settled by watching the original's network play with a key;
  what an empty answer does, by following the request and by trying a
  listen server and a dedicated one with no key.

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

- **The launcher's order.** `Platform.dll` first, as the launcher
  imports it; its memory bank set up before the other modules start, as
  they allocate from it; then `RenderD3D.dll`, `GUI.dll` with
  `GUI_api` and Init, and `engine.dll` with `Sys_EngineAPI`, the start
  and its second stage. It comes from what the DLLs expect of their
  caller and from the names in `Bond.exe`'s readable data, whose code
  isn't read; Reluva follows it
  ([systems/hosting.md](systems/hosting.md#what-the-launcher-does)).
  Settled by a recording of the original's calls into the DLLs, or by
  the demo's plain `Bond.exe`.

## Guessed

- **The memory bank's and the engine's heap's sizes.** The launcher
  gives `Platform.dll`'s memory bank a size, and the engine a heap and
  its size, but how much is in its encrypted code; its readable data's
  `-hunk` and `-heap` switches may set them. Reluva gives the bank 128 MiB and
  the heap 64 MiB, half and a quarter of the 256 MB the readme
  recommends; the start runs as far as the renderer with either
  ([systems/hosting.md](systems/hosting.md#the-memory-layout)). Settled
  by the demo's plain `Bond.exe`, or by the original's memory report,
  `MemHunkReport.txt`, from a run on Windows.
- **What GUI.dll's host block holds** past its first two dwords: Reluva
  gives functions that stop the run, as nothing in it is called before
  the engine asks for the renderer. Settled in Phase 4.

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
None yet.
