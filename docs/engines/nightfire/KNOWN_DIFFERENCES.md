# James Bond 007: Nightfire: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No SafeDisc, no CD check, no CD 2 prompt.** The original's launcher,
  `Bond.exe`, is wrapped by SafeDisc 2, which won't start the game
  without its CD and SafeDisc's driver; and the launcher asks for CD 2
  when the mission movies aren't installed *(inferred)*. Reluva never runs
  `Bond.exe`: it is to start the game's own unprotected DLLs itself, and
  it reads every file from the game's folder. An install without the
  mission movies is added all the same, and Missing Content says how many
  are missing, where the original would ask for CD 2
  ([systems/game-files.md](systems/game-files.md#cd-2),
  [PLAN.md](PLAN.md#decisions)).
- **No setup.** Import Game takes the game from CD 1 without running its
  setup: CD 1's `Nightfire/` folder is the install's own files, and the
  readme is copied where the setup puts it. So a copy from CD 1 has no
  `Bond.exe`, which only the setup holds and Reluva never runs, and the
  library shows `engine.dll`'s icon for it
  ([systems/game-files.md](systems/game-files.md#cd-1)).

- **Where the modules go.** `engine.dll` keeps its own base, and
  `RenderD3D.dll`, whose base its image covers, is moved; the launcher
  loads the renderer first *(inferred)*, so on Windows `engine.dll` would
  be the one moved. A DLL whose base is taken goes in the first room
  above it, where Windows would put it in the first room it finds. The
  game's own code doesn't depend on where its modules are, as every one
  has relocations; it's so that the engine's addresses in these pages are
  where it runs ([systems/hosting.md](systems/hosting.md#the-memory-layout)).
- **The install at the root of drive C,** and the current folder `C:\`,
  where the original is installed in a folder of its own: the engine
  takes the current folder as its base folder either way. Everything the
  game writes, in the install or in the user's folders, goes to the save
  folder Reluva keeps for it, and the install isn't changed
  ([systems/hosting.md](systems/hosting.md#in-reluva)).
- **The registry is seeded from Reluva's settings** each time: the
  region, and the display the engine's video settings keep. What the
  engine writes there isn't kept between runs
  ([systems/hosting.md](systems/hosting.md#in-reluva)).
- **The music is decoded by Reluva** on the wall clock, with the stb_vorbis
  decoder Reluva has, in place of the game's `vorbisfile.dll`,
  `vorbis.dll` and `ogg.dll`, which took about a million instructions a
  frame and 24 million more in the frame the music starts
  ([systems/hosting.md](systems/hosting.md#in-reluva)). Over the 49
  music files of a retail 1.0 install, decoded both ways by
  `reluva-tool nightfire vorbis-compare`, every one has the same
  channels, rate and length, to the sample, and of 284 million samples
  0.08% differ, each by 1 in 32768 (RMS 0.03) *(confirmed)*: too little
  to be heard. On the instruction clock the game's own DLLs decode it,
  so the checksums and records are of their samples; `-vorbis emulated`
  has them on the wall clock too.

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

- **Reluva doesn't run the game yet:** it recognises and imports it, and
  Run shows an empty screen until Escape ([PLAN.md](PLAN.md#phases)).
  Run needs the player's CD key first (Game Settings, *CD Key*), and
  says so without one. `reluva-tool nightfire host` loads its modules,
  opens the renderer, starts its engine with a CD key and a map, and
  runs frames, the level drawn
  ([systems/hosting.md](systems/hosting.md#in-reluva)). There, movies
  are skipped, the sound is silent and there's no input.
  So Continue Game, pausing by hand and the shared frame cap aren't
  offered, each with the reason that Reluva doesn't run the game's own
  program yet. There are no Game Controls, and the game's own controls
  are *Not reviewed*.
- **Verify Game Files** checks the four files the release is recognised
  by, and every file inside `bond/assets.007`, but not the game's other
  files: its other modules, movies and music. A missing key file is
  named, but one that isn't 1.0's isn't: it makes the copy count as an
  unknown release, whose files are checked by name alone. The archive is
  read whole in any release.

### Not supported

What the original had, or the launcher offers other games, that
Nightfire doesn't have in Reluva, and why:

- **Releases but English 1.0:** the other English release (US or
  European, whichever this one isn't), other languages, 1.1 until its
  files have been recorded, and installs changed
  by community patches (the unofficial 5.9x patch, community sites'
  rebuilt programs) are found by their files' names, as an unknown
  release, and are to be run as the player's own copy, with no claim.
  Verify Game Files checks their files by name alone, but reads their
  archive whole, and their modules aren't read
  ([systems/game-files.md](systems/game-files.md#recognising-it)).
- **Either CD's image as an `.mds` and `.mdf`:** Reluva doesn't read
  that pair yet, so the import doesn't take it, from its folder or as the
  file. A copy of the CD's files, an `.iso` or a cue sheet is taken
  instead: disc 1 is imported from any of those, as disc 2 is
  ([systems/game-files.md](systems/game-files.md#importing-it)).
- **Patches:** the import offers none; the 1.1 patch hasn't been seen.
- **Saves from the original on Windows** aren't imported: the game keeps
  them in the user's local application data, not in its install
  ([systems/game-files.md](systems/game-files.md#where-the-game-writes)).
- **EA's support programs** (`EA Support/` but its readme) aren't copied
  or offered: they're EA's registration, system information and help,
  not the game's.
- **Playing without a CD key:** the player must enter a valid CD key,
  their own copy's, once, in a Reluva option, for single player as for
  network play, as the original needs it for both; without one the game
  doesn't start, and the reason is stated. Reluva passes the engine only the key the player
  enters, never makes one up or shares one, and never works around the
  engine's or a server's check of it. It doesn't judge whether a key is
  valid, which would need the key algorithm: the engine and the servers
  check keys. Play against copies of the original isn't promised until
  it has been tried with a real key ([PLAN.md](PLAN.md#decisions)).
- **GameSpy's server list:** the game's Internet listing went with
  GameSpy's servers; only network play by the LAN browser and by direct
  connection is planned.
- **Multicast spectating:** Reluva's Winsock refuses the socket option
  that joins a multicast group
  ([winsock.md](../../common/x86/winsock.md)); the game is to go on
  without it.
- **The dedicated server's console run by another program,** by the
  launcher's `-HFILE`, `-HPARENT` and `-HCHILD` switches *(inferred)*.
- **Pasting into the game's console:** Reluva's stand-in is to answer
  its clipboard calls with an empty clipboard.
- **Antialiasing:** the display's probe for it is to answer "none".
- **A `region` other than `EN`:** the registry is seeded with `EN`
  alone ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)).
- **A network, for now:** the host's Winsock has none, so the engine's
  start-up of it succeeds and nothing it sends goes anywhere; network
  play is Phase 6's ([PLAN.md](PLAN.md#phases)).
- **macOS and ARM,** where only Reluva's x86 interpreter runs: the game
  isn't expected to run there at speed
  ([jit.md](../../common/x86/jit.md)).

## Additions outside the game

<!-- What Reluva adds around the game: viewers, tools, settings. -->
None yet.
