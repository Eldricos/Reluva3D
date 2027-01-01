# Launcher integration: a guide for each game

Everything the launcher can do for a game, and what an engine does to give
it: the hook to implement, what happens if it doesn't, when to opt in, and
how to test it. It applies to every new game, including one added to an
engine that already has others, and to engines still in development.

The hooks are `MetaEngine`'s in `src/engines/engine.h`; each has a default
that offers nothing, so a game gets only what its engine has said it can
do. The rules and the record of how each feature came to be are in
[gameplay-integration.md](gameplay-integration.md); this page says what to
do, and links there for why. What the backend already does for every
game (pacing, pause, calibration, screenshots) is never written again in
an engine.

## Checklist

This is the one checklist for adding a game, to a new engine or one that
has others. Go through every item for each game: do it, or leave what
happens without it and say why in the game's docs, where the launcher
doesn't say it already.

**Always:** every game needs these.

- [ ] [Game details](#game-details): `metadata/<game-id>.ini`, every fact
  with its source. Without it, facts show as *Unknown* and compatibility
  as *Not assessed*.
- [ ] [Icon](#icon): `iconCandidates`. Without it, a generated icon.
- [ ] [Name and window title](#name-and-window-title): `titleInfo`.
  Without it, the detection description.
- [ ] [Verify Game Files](#verify-game-files): `verifyGameFiles`, tested on
  the made-up install. Without an override, detection's check only.
- [ ] [Saves and backups](#saves-and-backups): everything the game writes
  under `GameTarget::savePath`.
- [ ] [Remapping controls](#remapping-controls): `inputActions` and
  `actionBindings`, for every control, to any input. Without them, no Game
  Controls.
- [ ] [The game's own controls](#the-games-own-controls): `nativeControls`.
  Without it, *Not reviewed*.
- [ ] [Tests that list every game](#tests-that-list-every-game): the game
  added to `tests/gui/library_maintenance.cpp`.
- [ ] [Checking by hand](#checking-by-hand): done with the game's own
  files, and what isn't supported written in the game's docs.

**If it applies:** only some games need these.

- [ ] [Several games](#several-games): `runsSeveralGames`, for an engine
  made to run more than one. Without it, it runs one.
- [ ] [Discs Needed](#discs-needed): `missingParts`, for a game that can't
  be played, or finished, without files on its CDs. Without it, any folder
  the game is found in is added.
- [ ] [Missing content](#missing-content): `missingContent`, for a game that
  can be played, with less, without files on its CDs. Without it, nothing
  is said to be missing.
- [ ] [Import, patches and expansions](#import-patches-and-expansions):
  `planImport`, `addToImport` and `addons`, for a game with an installer,
  a CD to copy, a patch or an expansion. Without them, none is offered.
- [ ] [Options](#options): `options` and `engineOptions`, where the game or
  its engine has choices to offer; the machine's (`hostedMachineOptions`)
  where its host runs the game's program on Reluva's Windows, unless the
  host answers `GetVersion` or the processor's calls itself, as NFS's
  and Yahtzee's do
  ([processor profiles](common/x86/cpu-profiles.md#used-by)).
- [ ] [Documents](#documents): `documents`, where a manual or readme is
  known.
- [ ] [Players and driving devices](#players-and-driving-devices):
  `localPlayers` and `drivingControls`, for two players at one computer,
  and driving games. Without them, one player and no wheel devices.
- [ ] [Joystick events](#joystick-events): `joystickEventMode`, for a game
  that reads them. Without it, raw events, and the launcher warns of
  possible overlaps.

**Offer or explain:** support these, or give the reason the player is
shown. There's no reason by default, and a test fails without one.

- [ ] [Continue Game](#continue-game): `savedGames` and `resume`, or
  `resumeRestriction`.
- [ ] [Manual pause](#pause-and-focus): `manualPause`, or
  `pauseRestriction`. Pausing when the window loses focus works without
  it.
- [ ] [Frame rate](#frame-rate): `maximumSafeFps` and `minimumSafeFps`, or
  `fpsRestriction`.

**Check only:** Reluva does these already; check they work with the game.

- [ ] [Pause on losing focus](#pause-and-focus): the game stops and goes on
  cleanly, and never pauses where it can't.
- [ ] [Display, mouse, sound and
  screenshots](#display-mouse-sound-and-screenshots).

## The library

### Game details

`src/engines/<engine>/metadata/<game-id>.ini`, by the stable detection game
ID, not the install's target name; CMake embeds it. Developer, publisher,
release year, genre, theme, ESRB rating, game modes, maximum players,
input devices, languages, original platforms, franchise, an original
description, Reluva's compatibility status and notes, and the game's
KNOWN_DIFFERENCES.md as `known_issues`. The format is in
[GAME_METADATA.md](../src/gui/GAME_METADATA.md).

- Cite a source beside each fact; a value without one stays blank.
- Compatibility follows the game's docs: no game is `complete` until they
  record a whole playthrough by a person in Reluva.
- Tested by `gui.unit.library_maintenance`'s *compiled game metadata*,
  which needs the game added to its list of known-issues pages.

### Icon

`iconCandidates(gameId)`: relative paths, best first, to the game's
executable, ICO or PNG. It is the only place the launcher looks: it
extracts and caches the first that holds an icon, and draws a generated
icon when none does. Tested by *icon candidates*.

- Prefer the game's own icon to its setup's or uninstaller's.
- Check both an install added as it is and an imported one; if an import
  leaves the executable behind, name where it is in the source.
- Never commit an extracted icon.

### Name and window title

`titleInfo(gameId, dir)`: a `GameTitleInfo` with the game's plain name,
the installed expansion, and the version and language where known.

- Keep version and language out of the name: the library list shows the
  name and expansion only, beside its own Version and Language columns,
  and the player chooses which the window title shows.
- Return the name from `gameId` even when `dir` has none of the game's
  files: the list still shows a game whose folder has gone.
- Elite Force (`src/engines/idtech3/idtech3.cpp`) is an example, with its
  expansion's status from `addons`.
- Tested by *list titles* in `gui.unit.library_maintenance`.

### Several games

`runsSeveralGames()` returns true for an engine made to run more than one
game, whether Reluva has the others yet or not (id Tech 3, Unreal Engine
1). Only then does Settings' *Settings For* list offer *All <engine>
Games*; an engine named for its one game leaves it false. *engines with
several games* fails an engine with two games' metadata that says it runs
one.

### Files left on the CD

Many games leave files on the CD and read them as they run, so an
installed folder can be recognised and still be incomplete. Ask: **can the
player play the game without those files?**

| | [Discs Needed](#discs-needed) | [Missing content](#missing-content) |
|---|---|---|
| Can it be played without them? | No, or not to the end | Yes, with less |
| What Reluva does | Doesn't add the folder; asks for the discs and imports the game with them | Adds the game and says what's missing |
| Hook | `missingParts` | `missingContent` |
| Example | Star Trek: Generations: its story and space combat are on the CDs | Clue: its music is on the CD |

Either way, the engine returns a sentence or two for the player, or
nothing when the files are all there. Look for the files wherever the
game itself looks as it starts.

**Known gaps**, still to be brought up to this:

| Game | What's missing |
|---|---|
| Star Trek: Deep Space Nine - The Fallen | Discs Needed: its compact install leaves its levels, textures and sounds on the CD, but Add Game takes it and it fails when a level starts; importing from the CD needs InstallShield 6's cabinets read |

### Discs Needed

`missingParts(gameId, dir, settings)` stops the player adding a game that
would fail later, and leads them to a copy that works.

- **What the player sees:** Add Game, Scan for Games and Locate Game don't
  take the folder. *Discs Needed* gives the engine's reason and offers
  *Add Disc...*, which opens Import Game.
- **What the engine does:** says why the game can't be played from `dir`,
  looking also where the library entry's `settings` say. `planImport` and
  `addToImport` have to be able to import the game with its discs, or *Add
  Disc...* leads nowhere, so write the import first.
  `ImportPlan::incomplete` holds the reason until every disc needed has
  been added.
- **Not for every game with a CD:** only one whose missing files stop it
  being played, or finished: Harbinger starts from disc 1, but reads its
  later scenes from disc 2.
- **Developer Mode** can still add the folder as it is.
- **Used by** Star Trek: Generations, LEGO Island, Harbinger, Jedi Knight,
  Mysteries of the Sith and Need for Speed II SE. The rules
  are in
  [Discs Needed](gameplay-integration.md#discs-needed-games-not-added-without-their-cds).

### Missing content

`missingContent(gameId, dir)` tells the player that what's absent is on
the CD, not broken, and how to get it.

- **What the player sees:** the game is added as usual. *Missing Content*
  is shown under Installation in its details, and goes once the files are
  there; Add Game's status line says to look there.
- **What the engine does:** says what's missing (music, movies, modes only
  the CD has) and how to add it.
- **Used by** Birth of the Federation (music and movies), Clue (music),
  Jedi Knight and Mysteries of the Sith (music), Midtown Madness 2 (all
  but one of each city's announcers) and Ultimate Yahtzee (movies, and
  every mode but Classic). The rules are in
  [Missing content](gameplay-integration.md#missing-content-what-a-game-plays-without).

### Import, patches and expansions

- `planImport(source)`: the games in an installer or CD that can be copied
  into a folder of their own. For several install languages, one plan
  each, the default first: the same engine, game ID and platform, a
  language code of its own, and every file needed to play in it, the shared
  ones too. The launcher offers a choice when there are two or more. A
  game sold under another name in another country has a game ID of its
  own: its plans share an `ImportPlan::languageGroup`, and are offered as
  languages of one game (Clue's CD, with Clue and Cluedo). While
  something the game can't play without is missing,
  `ImportPlan::incomplete` says what, as a sentence for the player, and
  Import Game waits for it; empty, the import can go ahead.
- `addToImport(plan, file, message)`: adds a patch, an expansion or a disc
  to a plan, or says why the file isn't one the engine knows. Import Game
  uses it, and so do *Apply Patch...* and *Add Expansion...* on a game
  already in the library.
- `addFolderToImport(plan, from, to, skip, take)` (`common/detection.h`)
  adds a folder's files, keeping the spelling of folders the plan has
  already, for an install and its CD merged into one folder. The games
  using it are in
  [Import for more games](gameplay-integration.md#import-for-more-games).
- `addons(gameId, dir)` only reports; `addToImport` does the applying. It
  says whether the latest official patch and the expansion are
  `kUnsupported` (Reluva can't add it), `kAvailable` (it can, and it isn't
  there) or `kInstalled`, from the files' signatures, never from settings
  or descriptions, and checked again after an import, patch or expansion.
  Discs that complete the base game are not expansions.
- An import or patch that fails or is stopped puts the game back as it
  was; that is the launcher's, not the engine's.

### Options

- `options(gameId, dir)`: choices for one game that depend on its folder
  (an expansion, a mod). They make Game Settings' *Game* tab.
- `engineOptions()`: settings for all the engine's games that each can
  also set for itself (developer options, a setting of the engine's own).
  The sound volumes and surround are every game's already. They make the
  engine's tab in Settings, and join the game's in Game Settings.
- A `GameOption` is a checkbox (`defaultOn`), a list (`choices`, the
  first the default) or a line typed in (`text`, empty by default); with
  `fileTypes`, that line is a file, and has a *Browse...* button. In
  `engineOptions` and the shared settings, it can be a slider instead
  (`slider`: its ends, step, default and unit; kept as the whole number
  chosen, saved once the slider is let go), as *Master Volume* is.
  Labels in Title Case; `tools/check-labels.py` checks them.
  - **`advanced`** puts a row under its page's *Advanced* heading,
    closed until opened, after the rest, as the machine's rows are.
  - **`requirement`** draws a row off while another setting (`key`,
    taken as `whenUnset` where no level sets it) is one of `offWhen`,
    and its tooltip starts with the `reason`, as Jedi Knight's
    *Processor Clock (MHz)* is without a processor profile.
  - **`choiceTooltips`** says what a choice does, by its value, when
    it's pointed at in the list, as each processor's family, model and
    features are.
  - `gui.unit.labels` checks every engine's rows: a slider's default
    one of its steps, each choice tooltip for a choice the row has, and
    each requirement naming a row of the same settings, with that
    row's values and default. A game's own rows (`options`) have no
    sliders.
- An engine whose games have MIDI music sets
  `GameplayCapabilities::midiSynth` to its own choice, so Game Settings
  offers *MIDI Synthesizer* and *Music Instruments*, and plays on
  `audio::midi_choice::instruments` of the game's settings, as SimAnt, the
  DOS machine and the windows engine do.
- An engine that hosts Glide offers `settings::kGlideBoard` and those of
  the other `glide_` keys that change something for its games, and applies
  `glide::playerOptions` to its board, as NFS does (it leaves
  `glide_lod_bias` to `reluva.ini`:
  [the player's overrides](common/graphics/glide.md#the-players-overrides)).
- An engine whose hosted game chooses its own resolution from the modes
  it's offered can offer `settings::kDisplayModes`, and give
  `MediaLibraries::Machine::displayModes` the desktop's mode
  (`System::desktopMode`) with it, as LEGO Alpha Team's does
  ([display modes](common/x86/windows.md#display-modes)).
- An engine whose host runs the game's whole program on Reluva's Windows
  stand-ins offers the machine's rows in its `engineOptions`:
  `hostedMachineOptions` (`src/engines/hosted_machine.h`) gives
  *Processor* (`settings::kCpu`), *Processor Clock (MHz)*
  (`settings::kCpuMhz`, typed in), *Windows Version*
  (`settings::kWindowsVersion`) and *Memory* (`settings::kMemory`), each
  first with Reluva's usual, under
  the page's *Advanced* heading, and their tooltips say what the clock
  reaches by how the host's `RDTSC` counts (`TimeStampCount`); where it
  counts instructions, the clock is drawn off without a processor
  profile, as it reaches nothing then. The engine reads them with `hostedMachine`
  and gives them to `setCpuProfile`, `setWindowsVersion` and
  `setMemoryProfile` as soon as it makes the process, leaving each call
  out where it's unset, and makes its `Cpu` with `x86::memorySizeFor`,
  which gives a memory profile's process its 2 GB
  ([memory under a profile](common/x86/windows.md#memory-under-a-profile));
  its tool takes them as `-cpu`, `-mhz`, `-windows` and `-ram`
  (`hostedMachineArgument`). A host that answers `GetVersion` or the
  processor's calls itself offers none of them, as the four come
  together and one would reach
  only part of what it names; its game's docs say so, as NFS III's and
  Ultimate Yahtzee's do. LEGO Island, LEGO Alpha Team, Scooby-Doo and
  Sith offer them. `common.unit.hosted_machine` checks the rows, how the
  settings and the tools' arguments are read, and `gui.unit.labels` that
  those engines, and only those, have the shared rows, all four or none
  ([processor profiles](common/x86/cpu-profiles.md#used-by),
  [Windows versions](common/x86/windows.md#windows-versions)).
- The engine reads every setting from `GameTarget::settings`, already
  merged: the game's, then the engine's, then every game's.

### Documents

`documents(gameId)`: the manuals, tutorials and readmes an install may
hold, as files relative to it. Name only files recorded in the game's
docs or reported from a real install. `reader` is empty for the platform's
viewer, or says where the game shows the document itself. Tested by
*game documents*.

- A Windows Write one (`.wri`) opens as a web page made of it
  ([winwrite.md](common/winwrite.md)).
- An entry whose file isn't in the install isn't shown, so a document
  some installs lack does no harm; anything about it that's only
  inferred is marked so in the game's UNCONFIRMED.md.
- Offered now: Midtown Madness 2, both Agatha Christie games, Birth of the
  Federation, Elite Force, Jedi Knight, LEGO Alpha Team, LEGO Island,
  Mysteries of the Sith, Need for Speed III, New Worlds, SimAnt, Star Trek:
  Generations, Harbinger, The Fallen and Ultimate Yahtzee. What other
  games ship and why it isn't offered is in
  [Manuals](gameplay-integration.md#manuals-the-games-ship).

## Files and saves

### Verify Game Files

`verifyGameFiles(gameId, dir)` defaults to detection. Override it with the
helpers in `src/common/verify.h` to check every file the game needs: its
size and hash where detection knows the release whole, and archives that
open and read back. Name each file at fault. Keep it read-only and safe on
a worker thread; it also checks a copy when a game is moved.

Test it on the engine's made-up install with `test::checkVerifyGameFiles`
([DEVELOPMENT.md](DEVELOPMENT.md#adding-them-to-a-new-engine)): a whole
install passes, and a missing file and a damaged archive are each named.
*verify an empty folder* checks it finds nothing in an empty one. Three
engines have tests of their own instead: `sith`'s checks the same, but
`yahtzee`'s and `newworlds`' don't yet check that a whole install passes.

### Saves and backups

Keep saves and anything the game writes under `GameTarget::savePath`, so
Backup and Restore takes them with the game.
Document any save the original game keeps elsewhere.

## Capabilities

`gameplayCapabilities(gameId)` returns what a game has been checked to do,
for that game, not its engine: a new game inherits nothing. Every feature
it doesn't offer gets a reason (`resumeRestriction`, `pauseRestriction`,
`fpsRestriction`), a fact about the game, which the details panel shows.
*capability reasons* holds every game to that. The rules are in
[Stage 5](gameplay-integration.md#stage-5-engine-capabilities-rules-and-decisions).

### Continue Game

`savedGames(target)` lists the game's own valid saves, read-only: an ID
only the engine understands, a label and a time. Set `resume` only once the
engine loads `GameTarget::resumeSave` at start-up and reports a failed
load. Never write to a save to resume it. See
[Resume support](gameplay-integration.md#resume-support).

### Pause and focus

- Time the game with `System::getMillis()` and poll events often: focus
  pause, on by default, works through them.
- `System::setFocusPauseScreen(FocusPauseScreen::kBlack)` where seeing a
  frozen frame would help the player (a timed puzzle); `kDimmed`, the
  default, or `kNormal` afterwards.
- `System::setFocusPauseAllowed(false)` in live multiplayer and anything
  else that can't pause; true again after.
- Set `manualPause` (Pause/Break) only after checking audio, held
  controls, timers, animation, physics, and quitting while paused. See
  [Pause and timing](gameplay-integration.md#pause-and-timing).
- Where it's offered only in some modes, `pauseRestriction` says which:
  the details panel shows it beside *Available in eligible modes* (Jedi
  Knight and Mysteries of the Sith: only with *Network Play* Off).

### Frame rate

`maximumSafeFps` and `minimumSafeFps`: the range the shared frame cap may
use, only where the game's simulation and input stay right at every rate
in it. A `maximumSafeFps` of zero, the default, offers no cap;
`minimumSafeFps` is 30 unless set. A cap doesn't fix physics tied to the
frame rate; test both VSync settings, low rates and the maximum.

## Controls

### Remapping controls

The player can remap any of a game's controls to any key, mouse or
controller input Reluva knows, even one the game never supported: a
controller in a game made for the keyboard, say. They do it in the
launcher's *Game Controls* window.

The engine:

1. Lists every control the game has in `inputActions(gameId)`
   ([Declaring actions](#declaring-actions)).
2. Sets `actionBindings`, which turns on Game Controls.
3. Makes each action work from whatever input it's bound to
   ([Reading actions](#reading-actions)). Game Controls accepts any input
   for any action, so one the engine ignores leaves the player with a
   control that does nothing.

A hosted game (its own program, run in the emulator) reads its keys
itself, so the engine sends it the key it expects when the player uses the
input they chose. `input::NativeKeyTranslation` does this for keys only:
mouse and controller inputs need the engine to send the key as well, as
Jedi Knight and Mysteries of the Sith do (`sith::ActionKeys`), and Need
for Speed III (`nfs3::KeyActions`).

**Known gaps**, still to be brought up to this:

| Game | What's missing |
|---|---|
| Need for Speed II SE | Its *Keyboard* actions are sent as the game's own keys, which Reluva reads but doesn't change (Limited): a key changed in the game's menu counts once the game has been left, as it saves its keys only then. In split screen they are still the one player's, some of them player two's keys there |
| Star Trek: Deep Space Nine - The Fallen | The left mouse button drags to look in play, so an action bound to it alone does nothing |
| LEGO Island, Ultimate Yahtzee | No Game Controls: their controls are fixed |
| LEGO Alpha Team | Enter, Escape, Space and Tab are listed, the keys seen to work; the others its code reads (Y, and a camera set nothing in Mission One reaches) go to it unchanged and can't be remapped |

### The game's own controls

A game with a controls menu of its own has a second list of keys beside
Reluva's. The player chooses how the two relate:

| | Sync off (the default) | Sync on |
|---|---|---|
| Controls are changed in | Reluva | Reluva or the game |
| Inputs allowed | Any Reluva knows | Only those the game's menu takes |
| The game's own keys | Overridden for each action set in Reluva; the rest still work | The same as Reluva's |
| The game's menu | May still show the keys it had | Matches Reluva's list |

With sync on:

- The player starts it with *Import Native Controls...* (take the game's)
  or *Export Launcher Controls...* (take Reluva's).
- The lists are matched as the game starts and after it ends without an
  error, not as each key is changed.
- If both lists changed the same action, the player is asked which to keep.
- An input the game can't take, such as a controller button in a keyboard
  menu, refuses the whole sync, and the launcher names the action.
- An action the game's menu doesn't have isn't synced, and stays Reluva's.

`nativeControls` says which kind of game it is, not whether sync is on:

| Value | The game | Sync | What the engine adds |
|---|---|---|---|
| `kSynced` | Has a controls menu whose keys Reluva can read and write without loss | Offered | A `NativeBindingAdapter` (`src/common/input_actions.h`), and a sentence on what's synced in `src/gui/launcher_input.cpp` |
| `kLimited` | Has a controls menu Reluva can't keep in step | Not offered | `nativeControlsNotice`: what that menu still changes |
| `kLauncherOnly` | Has no controls menu | Not needed | Nothing |
| `kUnreviewed` | Hasn't been looked at, or can't be played yet | Not offered | |

How sync keeps both lists safe is in
[Stage 4 native binding synchronization](gameplay-integration.md#stage-4-native-binding-synchronization),
and why each game has its value in
[Stage 4 native controls](gameplay-integration.md#stage-4-native-controls-groups-rules-and-decisions).
*native controls groups* pins each game's.

### Declaring actions

`inputActions(gameId)` returns an `input::Action`
(`src/common/input_actions.h`) for each control:

- **`context` and `id`:** ASCII, no dots or INI delimiters, the ID unique
  in its context and stable across releases: it names the saved setting
  `binding.<context>.<id>`. Contexts are what's active at once (`away`
  and `starship` in Generations); Game Controls gives each a heading,
  from the context with each word capitalised, so choose a name that
  reads as one.
- **`label`:** in Title Case, as the player knows the action.
- **`defaultBindings`:** the game's own defaults, as tokens (below). Empty
  leaves the action to the game's own controls.
- **`analogue`:** for steering and pointers; an action whose defaults take
  a whole axis (`axis:0`) gets a whole axis from Add Binding, one with a
  direction (`axis:0-`) the direction moved.
- **`oneBinding`:** the game takes one input for it; a new one replaces the
  old.
- **`boundTogether`:** inputs the game can't tell apart (an arrow and its
  keypad digit), bound and removed together.
- **`exclusive`, `conflictContext`, `conflictGroup`:** which actions may
  not share an input, and which may on purpose.

Tokens are `key:W`, `key:Ctrl+F`, `mouse:left`, `wheel:up`, `motion:x`,
`pad:GamepadFaceDown`, `axis:0-`, `axis:5+`, `clutch:1`, `physical:N`,
`physicalaxis:N+`, the pedal and shifter tokens, and `2` after the prefix
for player 2 (`pad2:`, `axis2:`); the full list is in
[Shared action resolver](gameplay-integration.md#shared-action-resolver).
Add Binding produces only polled tokens; the joystick event tokens
(`joyaxis:`, `joybutton:`, `hat:`) come from Developer Mode's Choose Input.

### Reading actions

The engine reads them through `input::Resolver`, not a parser of its own:
configure it from the declarations and `GameTarget::settings`, set the
active context, call `beginFrame` each tick, feed it events and
`System::readGamepad` samples (null for a missing controller), and read
`value(id)`. Don't feed it during text entry or while unfocused.
F11/F12, Ctrl+F5 and Alt+Enter are the launcher's.

### Players and driving devices

- `localPlayers = 2` only where two people at one computer each have their
  own controls, not where they take turns on one set. The launcher then
  offers Player 2's controller and profile, and Game Controls a *Bindings
  For* choice. Read player 2 with `System::readGamepad(1, ...)`.
- `drivingControls` for a game that uses pedals, a shifter and a
  transmission: the launcher offers those devices and names the triggers
  Brake and Accelerator. A calibrated pedal arrives as the axis it drives
  (`axis:4`, `axis:5`) and the clutch as `GamepadState::clutch`; forces go
  to `System::setGamepadForce`.
- The transmission settings (`settings::transmissionProfile` in
  `src/common/settings.h`) are read by the engine: `nfs` and `age`
  (Midtown Madness 2) do, for player 1. Another driving engine reads them
  itself, and is added to the engines `src/gui/launcher_settings.cpp`
  names; until then the launcher says it doesn't use them.
- See [Controller assignments](gameplay-integration.md#controller-assignments-players-and-driving-devices).

### Joystick events

`joystickEventMode` tells the launcher which joystick events the game
takes, so Game Controls can tell when two bindings are the same input.
Left at `kUnspecified`, it can only warn of a *possible* overlap. Set
`kRaw` for a game reading SDL's joystick events as they come;
`kNormalized` once it calls `System::setRawJoystickEvents(false)` and
takes calibrated events instead (with `joystickEventPlayers` and
`System::setJoystickEventPlayers(2)` for two). Don't calibrate them again.
See [Action bindings and controller
profiles](gameplay-integration.md#action-bindings-and-controller-profiles).

## Display, mouse, sound and screenshots

These are the backend's; the engine checks them rather than writing its
own ([Mouse, window and sound](gameplay-integration.md#mouse-window-and-sound),
[Screenshots](gameplay-integration.md#screenshots)).

- **Display:** keep the game's rendering resolution apart from its window;
  the display settings are applied before `run()`. Check fullscreen,
  resizing and returning to the launcher.
- **Mouse:** `System::setMouseConfinementAllowed(false)` while a menu needs
  a free cursor, true again for play.
- **Sound:** start it with `audio::GameAudio sound(sys, target.settings)`
  ([the mixer](common/audio/mixer.md)): the player's master, music, speech
  and effects volumes and surround, the output started and stopped as it
  goes. Give the game `sound.heard()`, null without an audio device. A
  game's own menu volumes go to `Mixer::setTypeVolume`, under the
  player's.
- **Screenshots:** taken from what's presented, F12 by default; check a
  game with its own way of presenting frames, and that a paused frame
  isn't captured.

## Tests that list every game

`tests/gui/library_maintenance.cpp` keeps one list of every game,
`everyGame()`, with the name the library lists it by; *every game listed*
fails a game whose metadata is compiled in but that the list lacks. Most
of the tests below go through that list, so a new game is added there,
to *native controls groups* with its group, and to *game documents* and
*compiled game metadata* where it has documents or a known-issues page:

| Test | What it checks |
|---|---|
| *every game listed* | `everyGame()` holds every game with metadata |
| *compiled game metadata* | The metadata record is valid and its known-issues page exists |
| *native controls groups* | The game's `nativeControls`, and a notice only for Limited; every game has an entry |
| *capability reasons* | Continue Game, manual pause and the frame cap, each offered or explained |
| *game documents* | Documents are relative to the install and labelled |
| *verify an empty folder* | Verify Game Files finds nothing in an empty folder |
| *list titles* | `titleInfo` gives the plain name without the game's files |
| *icon candidates* | `iconCandidates` names at least one file, relative to the install |
| *engines with several games* | `runsSeveralGames` matches the engine's metadata |

The engine's own tests add the Verify Game Files case on its made-up
install ([DEVELOPMENT.md](DEVELOPMENT.md#adding-them-to-a-new-engine)).

## Checking by hand

With the game's own files, never committed:

- Missing and restored game files, Locate Game, and Discs Needed where it
  applies.
- The icon, and the generated one without it; the details panel; the
  window title's options.
- Patches and expansions offered and recognised once installed.
- Focus loss and return: timers, audio, and a hidden frame where it
  should be.
- Each control in Game Controls with keyboard, mouse and controller, and
  the controller monitor's Live Action Preview.
- Continue Game, manual pause and the frame range, where offered.
- Play statistics after a session.

Record what was checked, and what isn't supported, in the game's own docs
(`TESTING.md`, `KNOWN_DIFFERENCES.md`).
