# Adding an engine

An engine is a folder in `src/engines/` with a line in `engines.cfg`. The
build, the launcher, `reluva-tool`, `reluva-tests` and CI find it from
there; nothing outside its own folders names it. This page goes from an
empty engine to one that runs a game.

## 1. Start it from the template

From the top of the repository:

```sh
cmake -DENGINE=<name> -DTITLE="<Name shown>" -P cmake/NewEngine.cmake
```

- **`<name>`** is lower case letters, digits and `_`. It's the engine's
  folder, its id, and its name on the command line
  (`reluva-tool <name> ...`, `reluva-tests <name>`).
- **`TITLE`** is what the launcher shows (by default, the name in
  CamelCase: `my_game` becomes `MyGame`).

It makes:

| File | What it is |
|---|---|
| `src/engines/<name>/CMakeLists.txt` | The engine's sources, tools and tests, for the build |
| `src/engines/<name>/<name>.cpp` | Its `MetaEngine` (name, detection table, making an `Engine`) and an `Engine` that shows an empty screen |
| `src/engines/<name>/tools/files.cpp` | A first `reluva-tool` command: `reluva-tool <name> files <game folder>` |
| `tests/engines/<name>/unit/detection.cpp` | Unit tests: `<name>.unit.detection` |
| `tests/engines/<name>/engine.cpp` | The basic engine test, `<name>.engine`, with its record in `data/engine-record.txt` |
| `docs/engines/<name>/README.md` | Its docs, to fill in |

and adds `<name>=enabled` to `engines.cfg`. Build it: it compiles, and
`reluva-tests <name>` passes. Commit that as the engine's start.

## 2. Recognise the game

- **Find files that tell its releases apart:** an executable, a data
  archive, files a patch changes.
- **`reluva --hash <files...>`** prints each file's signature: the MD5 of
  its start and its size.
- **Fill in `kVariants`** in `<name>.cpp`, one entry per release (language,
  platform, patch level). The launcher's *Add Game...* then finds it.
- **Releases not in the table** are allowed but not supported. An engine
  may find them by their files alone (a fallback entry described as
  "(unknown release)") and play them, but never promises they work: it
  may warn that the release isn't supported, and never refuses it for
  that alone. Supporting one means adding it to `kVariants` once it's
  been checked.
- **Copying from a CD or an installer** (*Import Game...*) is the
  `MetaEngine`'s `planImport`. See `src/engines/engine.h`.
  Set `ImportPlan::incomplete` while the plan lacks something the game
  can't be played without (a CD it reads as it runs): the launcher won't
  import it until `addToImport` has added it.
- **A game that can't be played from where it's found** (an install whose
  CDs hold data it reads as it runs): implement `missingParts(gameId, dir)`
  by the same search the game makes when it starts, and the entry's
  settings where Locate Game gives them. Add Game, Scan for Games and
  Locate Game won't take such a folder; the launcher asks for the discs (*Discs
  Needed*) and imports the game with them, from `planImport(dir)` and
  `addToImport`. Star Trek: Generations is the example.
  If the same source offers multiple install languages, return a separate
  plan for each language with the same engine, game ID, and platform
  and a distinct language code. Put the default first. The launcher
  shows a language selector when it receives two or more such plans.
  Each plan should include the selected language's files and all shared
  files needed to play.
- **Settings.** A game's choices that depend on what's in its folder (an
  expansion, a mod) are the `MetaEngine`'s `options`. Settings for all its
  games, which each game can also set for itself (the engine's sound
  volumes, say, or its developer options), are its `engineOptions`: the
  launcher shows them under **Settings...** and **Game Settings...**. The engine
  reads every setting from `GameTarget::settings`, already merged.
- **The settings every engine has** (`src/common/settings.h`): the display
  ones are applied for it before `run()`; the master volume it applies to
  its mixer itself:
  `mixer.setMasterVolume(settings::volume(target.settings, settings::kMasterVolume))`.

### Launcher integration checklist (every new game)

This applies to new games in existing engines as well as new engines.
Use the stable detection game ID, not the installation's target name.

- **Game details (required):** create
  `src/engines/<engine-id>/metadata/<game-id>.ini` with developer,
  publisher, release year, genre, theme, ESRB rating, game modes, maximum
  players, input devices, languages, original platforms, franchise, an original
  description, Reluva compatibility status/notes and the game's
  KNOWN_DIFFERENCES.md as `known_issues`. Follow the
  [metadata format](../src/gui/GAME_METADATA.md), cite factual sources,
  and leave unverified fields empty. CMake embeds the records automatically.
- **Icon discovery:** implement `MetaEngine::iconCandidates(gameId)`
  with ordered relative paths to the original game's executable, ICO or
  PNG. Prefer the actual game's icon over setup or uninstaller icons.
  Shared extraction and local caching are handled by the launcher.
  Check both direct installs and imports; if the executable isn't retained
  during import, identify its location in the source folder. Never commit
  extracted icons or original assets. A generated fallback is available
  when no usable icon is found.
- **Patches and expansions:** implement `MetaEngine::addons(gameId, dir)`
  and the corresponding `addToImport` support for games with supported
  official add-ons. Report patch and expansion independently as
  `AddonStatus::kUnsupported`, `kAvailable` or `kInstalled`.
  Identify the latest official patch and installed expansions from actual
  file signatures; don't infer installation from settings or description
  strings. Recheck after imports, patches and expansions. Additional discs
  needed to complete a base game are not expansions. The default is
  unsupported, so unimplemented actions stay disabled.
- **Several games:** override `MetaEngine::runsSeveralGames()` to return
  true when the engine is made to run more than one game, Reluva's yet or
  not (id Tech 3, Unreal Engine 1). Only then does Settings offer *All
  <engine> Games*; an engine named for its one game leaves it false.
  gui.unit.library_maintenance fails an engine with two games' metadata
  that says it runs one.
- **Window title and list name:** implement `MetaEngine::titleInfo(gameId, dir)`
  returning a `GameTitleInfo` with a plain game name, installed expansion
  name, detected version and language where known. Keep version and
  language out of the name so the player's optional title fields work,
  and so the library list, which shows the name and expansion, doesn't
  repeat its Version and Language columns. Return the name by `gameId`
  even when `dir` has none of the game's files: the list still shows a
  game whose folder is gone. Without `titleInfo` the list shows the
  detection description. Unknown fields stay empty. FPS is measured by the backend, not by
  individual games.
- **Focus pause:** use `System::getMillis()` for game timing and poll
  events regularly. The shared setting defaults to Yes. Use
  `System::setFocusPauseScreen(FocusPauseScreen::kBlack)` during timed
  puzzles or other events where seeing a frozen frame would confer an
  advantage; restore `kDimmed` (default) or `kNormal` afterwards.
  Use `System::setFocusPauseAllowed(false)` during live multiplayer
  where pausing is inappropriate, and restore true on exit.
- **Game file verification:** the shared `MetaEngine::verifyGameFiles(gameId, dir)`
  defaults to detection. Override it when a game can check additional required
  files or archive integrity, returning a useful error identifying missing,
  corrupt or unsupported data. Keep it read-only and safe to call on a worker
  thread; name each file at fault (`common/verify.h` does). Test it on
  the engine test's made-up install with `test::checkVerifyGameFiles`
  ([DEVELOPMENT.md](DEVELOPMENT.md#adding-them-to-a-new-engine)). Store saves and game-specific mutable state under
  `GameTarget::savePath` so the shared backup and restore tools can include
  them; document any original-game saves stored elsewhere.
- **Gameplay capabilities:** consult [Gameplay integration](gameplay-integration.md)
  before opting into direct resume, action bindings, manual pause or frame rate
  overrides. Implement `MetaEngine::gameplayCapabilities(gameId)` only for
  verified capabilities; its default deliberately advertises none.
  Enumerate native saved games through `savedGames(target)`, consume
  `GameTarget::resumeSave` on startup, and expose contextual actions through
  `inputActions(gameId)` when the corresponding engine input handling exists.
  Set `localPlayers` to 2 only for a game where two people at one computer
  each have their own controls (not one that takes turns on one set), and
  `drivingControls` for one that uses pedals, a shifter and a transmission:
  the launcher offers Player 2 and those devices only where they're set.
  Shared backend features must not be reimplemented in engines.
- **Verify launcher behaviour:** check missing/restored game files,
  icon extraction and fallback, metadata, title options, supported and
  already-installed add-ons, focus loss/resume (including timers, audio
  and concealed frames), and play statistics. Document unsupported or
  unverified cases in the game's docs.

The shared interfaces are in [engine.h](../src/engines/engine.h) and
[system.h](../src/common/system.h). Elite Force provides an example of
structured title and add-on reporting in
[idtech3.cpp](../src/engines/idtech3/idtech3.cpp).

## 3. Make it run

- **The engine** gets a `System` (`src/common/system.h`): graphics (2D,
  or 3D through `src/graphics/gfx3d.h`), input events, sound, timing. Never
  include SDL. Use the shared code, and add there what another engine
  could use too: `src/common/` (files, archives, streams, settings),
  `src/audio/`, `src/video/`, `src/graphics/` (drawing, palettes, fonts,
  cursors, 3D), `src/image/`, and `src/emulation/x86/` to run a game's
  own Windows code.
- **When the game can't go on**, `run()` returns the reason as an
  `Error`: the launcher shows it in a message box
  (`System::showError`) and on its status line, in words a player can
  act on. A game the player left or that ended by itself returns
  success.
- **A mouse pointer of the game's own** goes to `System::setMouseCursor`
  (a `Cursor` from `src/graphics/cursor.h`, made from the game's palette
  indices with `cursor::fromIndexed`). The backend shows it as the
  system's pointer, scaled as the picture is, so it moves as smoothly as
  any; the engine needn't draw it into its frames.
- **Code layout.** Every engine has the same inside, so anyone who knows
  one can find their way around another:

  ```text
  src/engines/<name>/
    CMakeLists.txt
    <name>.cpp        the MetaEngine: registration, options, importing
    detection.cpp/.h  recognising the game's folders, if it's more than a table
    metadata/         one factual INI record per supported game
    formats/          reading (and writing) the game's files
    game/             the game's logic and state: rules, AI, scripts, the world
    render/           drawing: models, scenes, sprites, effects, movies
    audio/            the game's sound and music
    ui/               menus, dialogs, the HUD, the front end
    pages/            the data viewer (reluva-viewer's, never the game's)
    tools/            reluva-tool commands
    <game>/           code for one game of an engine that runs several
  ```

  Make a folder when the engine has several files of its kind; one file
  of a kind may stay at the top, as may engine-wide glue (`platform.cpp`,
  `debug.cpp`, a game-data helper). An engine whose original had modules
  of its own may keep them as folders (idtech3: `client/`, `server/`,
  `botlib/`, `wire/`, `vm/`). List each file, with its folder, in the
  engine's `CMakeLists.txt`.
- **Developer commands** for studying the game's files go in its `tools/`
  folder, by topic: a function and a line in the table at the end of the
  file. See [DEVELOPMENT.md](DEVELOPMENT.md#reluva-tool).
- **A data viewer**, pages showing what the game's files hold, goes in its
  `pages/` folder, built into `reluva-viewer` and never into the game: see
  [DEVELOPMENT.md](DEVELOPMENT.md#the-data-viewer). The game itself
  never opens it, and a game whose files are missing or can't be read
  says so, rather than falling back to the viewer.

## 4. Test it

- **Unit tests** in `tests/engines/<name>/unit/`, a file per topic, each
  registering a suite `<name>.unit.<topic>`; list the file and the topic in
  the engine's `CMakeLists.txt` (`reluva_add_engine_tests`).
  `tests.coverage` fails if a suite isn't listed. Build test data in code;
  never commit a game's own files.
- **The basic engine test** (`tests/engines/<name>/engine.cpp`) grows with
  the engine: make a small install of its own, take it through what
  playing does, and add what happens to the record (`test::Record`,
  `test::Hash`). Then `reluva-tests <name>.engine --update`, and review the
  record's diff.
- **The game-files test**, once it runs the real game: a CMake script,
  `tests/engines/<name>/gamedata.cmake`, using the shared helpers
  (`cmake/ReluvaGamedata.cmake`), registered with
  `reluva_add_gamedata_test` (the template's `CMakeLists.txt` has it,
  commented out).

[DEVELOPMENT.md](DEVELOPMENT.md#engine-tests) has both engine tests in
full.

## 5. Document it

The template made `docs/engines/<name>/` with its five pages: `README.md`,
`KNOWN_DIFFERENCES.md`, `UNCONFIRMED.md`, `TESTING.md` and
`REVERSE_ENGINEERING.md`, from [docs/templates/engine/](templates/README.md).
Every engine's docs follow the same layout, described in
[DOCUMENTATION_STANDARD.md](DOCUMENTATION_STANDARD.md), and every other page starts from a
template there too: [format.md](templates/format.md) for a file format,
[system.md](templates/system.md) for part of how the game behaves, and
[plan.md](templates/plan.md) for an optional plan.

- **`README.md`:** what it runs, which releases, where it stands, how to
  use it.
- **A page per file format** in `formats/`, and **a page per part of how
  the game behaves** in `systems/`, as each is worked out, with where each
  fact came from. Working notes go in `research/`.
- **An engine meant for several games** keeps each game's pages in
  `games/<game id>/` from the start, and only what every game shares in
  its own folder ([DOCUMENTATION_STANDARD.md](DOCUMENTATION_STANDARD.md)).
- **Read [CONTRIBUTING.md](../CONTRIBUTING.md) first:** only clean-room
  work is accepted.
- **Add a row** for it to the engines tables in the main
  [README](../README.md#games) and [docs/README.md](README.md).

## If it doesn't build

Set it to `<name>=disabled` in `engines.cfg` (or in `engines.local.cfg`, for
your machine only), and the rest builds without it. CI builds each engine
named in `engines.cfg` alone, enabled or not, so no engine comes to rely
on another's code.
