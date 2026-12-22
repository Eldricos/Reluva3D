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
  launcher shows them under **Settings...** and **Game Settings...**, each
  a checkbox, a list (`choices`) or a line typed in (`text`, empty by
  default). The engine reads every setting from `GameTarget::settings`,
  already merged.
- **The settings every engine has** (`src/common/settings.h`): the display
  ones are applied for it before `run()`; the master volume it applies to
  its mixer itself:
  `mixer.setMasterVolume(settings::volume(target.settings, settings::kMasterVolume))`.

### Launcher integration checklist (every new game)

This applies to new games in existing engines as well as new engines. Each
item is in [launcher-integration.md](launcher-integration.md), with its
hook, its default, when to opt in and how it's tested:

- [ ] [Game details](launcher-integration.md#game-details): `metadata/<game-id>.ini`, every fact with its source
- [ ] [Icon](launcher-integration.md#icon): `iconCandidates`
- [ ] [Name and window title](launcher-integration.md#name-and-window-title): `titleInfo`
- [ ] [Several games](launcher-integration.md#several-games): `runsSeveralGames`, for an engine made for more than one
- [ ] [Discs Needed](launcher-integration.md#discs-needed): `missingParts`, for a game that reads from its CDs
- [ ] [Missing content](launcher-integration.md#missing-content): `missingContent`, for a game that plays without some of its CD's content
- [ ] [Import, patches and expansions](launcher-integration.md#import-patches-and-expansions): `planImport`, `addToImport`, `addons`
- [ ] [Options](launcher-integration.md#options) and [documents](launcher-integration.md#documents)
- [ ] [Verify Game Files](launcher-integration.md#verify-game-files), tested on the made-up install
- [ ] [Saves](launcher-integration.md#saves-and-backups) under `GameTarget::savePath`
- [ ] [Capabilities](launcher-integration.md#capabilities): Continue Game, pause, frame rate, each offered or explained
- [ ] [Controls](launcher-integration.md#controls): actions, players, driving devices, joystick events, the game's own controls
- [ ] [Display, mouse, sound and screenshots](launcher-integration.md#display-mouse-sound-and-screenshots) checked
- [ ] [The tests that list every game](launcher-integration.md#tests-that-list-every-game) given the new one
- [ ] [Checked by hand](launcher-integration.md#checking-by-hand), and what isn't supported written in the game's docs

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
