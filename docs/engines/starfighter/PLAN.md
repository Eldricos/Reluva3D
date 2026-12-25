# Star Wars: Starfighter: plan

## Goal

The English retail release, version 1.0, played from the player's own CD
or install: the 14 campaign missions and the bonus ones, the movies and
cut scenes, speech and music, saves, and the keyboard, mouse and joystick.
The game is for one player on this release's menus; the multiplayer
scripts left in its files aren't part of the goal.

The copy studied, and what its files hold, is in the
[README](README.md#the-install-and-the-cd).

### Two ways to play the game

**A. Native.** Rebuild the engine in Reluva: missions and their scripts,
flight, weapons, the computer pilots, the 3D, the Flash menus.

- For: portable, with a renderer of Reluva's own. The files help: missions,
  scripts, flight models, AI and materials are all text.
- Against: the behaviour is in 2.7 MB of code, each part to be matched by
  reading it and watching the game, and the menus need a Flash 5 player.

**B. Hosted.** Run the retail `Europa.exe` and its DLLs in the x86 emulator
([docs/common/x86/](../../common/x86/README.md)), as Jedi Knight, Need for
Speed III and LEGO Island are.

- For: the game exactly, sooner. The Flash menus, the Bink movies and the
  sound play by its own code.
- Against: it's tied to this release, and it's the first engine to rely on
  the emulator's Direct3D 8 and DirectInput 8.

**Recommendation: B**, with readers for the game's files and a data viewer
beside it. It doesn't close the door on A: the DLLs export thousands of
functions by their full C++ names, and the renderer is a DLL chosen in the
registry, so one part at a time could be replaced later.

### The gate

House practice is a hosting trial before choosing. It was done first
here, in December 2026, with a small host outside the repository, on a
4-processor machine with no graphics card, window or loudspeaker. In the
emulator, the retail program:

| Part | What was seen |
|---|---|
| Start | Loads its DLLs and packfiles, shows its loading screen, with no CD in the drive |
| Movies | The LucasArts and Secret Level logos played to their end, 30 frames a second; the opening began, and was skipped |
| Menus | The title, the save screens, the main menu and the difficulty choice drawn and used by keyboard, 24 to 29 frames a second |
| Saves | A game named and saved, then found and loaded by a second run |
| Mission 1 | The briefing, the opening scene and flight with its instruments at about 30 frames a second; the ship, left alone, crashed, and the game showed Mission Failed and offered Retry |
| Sound | The menus, the opening scene and flight gave a signal; nobody has listened to it |
| 1024 by 768 | The menus, which stay at 640 by 480, at 23 to 29 frames a second; the same mission's opening scene and flight, right to the eye, at 15 to 18 |

At 640 by 480 flight took about 18 million instructions a second and the
menus about 90 million, small loads for an emulator that ran 300 million in
the movies. At 1024 by 768 flight took no more, and was slower: the time
goes on drawing, not on the program.

What it needed, most of it shared code of use to other games:

- **The C runtime.** The stand-in for `MSVCRT.dll` lacks `__RTDynamicCast`
  (the one for `MSVCR71.dll` has it), `acos`, `asin`, `frexp`, `puts`,
  `rewind` and `_chsize`.
- **Windows calls:** `LocalLock`, `LocalUnlock`, `LocalSize`, `mouse_event`
  and `GetFileInformationByHandle`; the last seemed only to be there to load, but
  the saves' dates come from it. `GetOpenFileNameA` and `GetTabbedTextExtentA` are missing
  too, and weren't reached.
- **Load order.** Every DLL of the game's asks for the same address, so the
  place for `Europa.exe`, which can't move, has to be kept from them.
- **The registry**, filled as the installer's script does. Without it the
  engine has no renderer, sound or input to load.

**What the trial didn't show**, and the phases have to:

- **Steering, shooting and winning.** No key was seen to turn the ship, and
  a joystick wasn't tried.
- **Any mission but the first**, and the end of one that goes on to the
  next.
- **Speech in a mission.** Most of the 3,471 dialogue files weren't in the
  trial's folder, and the game played its default sound instead.
- **The OpenGL renderer** stopped on a read of address 0 after about 11
  seconds. The game's installer chooses Direct3D, so it can wait.
- **The date of a save**, shown as 12/31/8904: the missing
  `GetFileInformationByHandle`, since settled
  ([UNCONFIRMED.md](UNCONFIRMED.md#settled)).
- **Drawing on a graphics card.**
- **Correctness.** No recording of the original was compared.

## Phases

1. **Skeleton, detection and import** (done, December 2026): the engine
   from the template, the release recognised, and *Import Game...* from the
   CD or its image ([game-files.md](systems/game-files.md)). An install made
   from the image has the same files as the retail one, and is recognised.
2. **The emulator's gaps** (done, December 2026): the calls above, but for
   the two that weren't reached, each with a unit test, and the registry
   filled by the engine. `reluva-tool starfighter host` repeats the trial
   from the repository's code alone
   ([running.md](systems/running.md#sources-and-checks)). Of the player's
   settings, only the size to draw at is in the registry so far.
3. **The first playable game** (built, December 2026; to be played by a
   person): Reluva's window and sound, keyboard, mouse and joystick, the
   save folder, the size to draw at, and the settings the game writes
   itself ([running.md](systems/running.md)).
   *Done when* a person has flown mission 1 to its end, heard its music,
   effects and speech, saved, quit, and gone on into mission 2.
4. **Files and the data viewer** (done, December 2026): packfiles, pictures, text and sounds,
   models and their animations, scenes and missions, movies; each with its
   page in `formats/`, read on every retail file. It needs nothing from
   phases 2 and 3, so it can go side by side with them.
   *Done when* the game-files test reads every file of every kind. It does
   ([TESTING.md](TESTING.md)), but for the menus' Flash file and the
   PlayStation 2's icon, one of each, which have no reader; the game's
   scripts are shown, not worked out.
5. **Drawing at speed** (built, December 2026; its speed to be measured on
   a graphics card): the emulator's GPU drawing
   ([directx.md](../../common/x86/directx.md#drawing-on-the-gpu)) with
   Direct3D 8, the menus' pixel shader included.
   *Done when* 1024 by 768 keeps to 30 frames a second in three missions,
   and to the game's own 28.6 in the menus
   ([running.md](systems/running.md#drawing)), and matches the processor's
   drawing. It matches, but for rounding; what's left is a run on a
   graphics card ([TESTING.md](TESTING.md#a-playthrough-by-hand)).
6. **The launcher's checklist** (done, December 2026)
   ([docs/launcher-integration.md](../../launcher-integration.md#checklist)):
   metadata, icon, controls, saves, options, documents, pause, files
   verified; and the game-files test's runs of the program.
   *Done when* each item is done or explained. They are, in
   [README.md](README.md#in-the-launcher).
7. **Enhanced graphics** (done, December 2026;
   [graphics.md](systems/graphics.md)): larger pictures, smoothing, then widescreen, with
   the instruments and the Flash menus kept in shape. Whether the game's
   timing allows more than 30 frames a second is looked at here, not
   promised. It does: a mission goes as fast as it's drawn, and up to 60 are
   shown.
   *Done when* each option has been flown in three missions. Each has, for
   some seconds without steering; playing with them is left to phase 8.
8. **A full playthrough** by a person, the 14 missions and the bonus ones,
   against the original or a recording of it.
   *Done when* what differs is fixed or on
   [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md).

The largest risks are drawing speed above 640 by 480 on machines whose
graphics card can't be used, faults in Direct3D 8 that only later missions
show, and a real controller, which nobody has flown with yet.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Way B, hosting `Europa.exe`; readers and a viewer beside it | The trial flew a mission with a handful of small additions to shared code, where A's cost is the whole engine ([The gate](#the-gate)) |
| December 2026 | Engine id `starfighter`, the layout for a single game | No other Windows game on this engine is known |
| December 2026 | Direct3D first, the OpenGL renderer left | The installer's choice, and it works |
| December 2026 | Published write-ups of the formats are used for facts only, each checked on the game's files | Allowed by CONTRIBUTING.md, and done so for Jedi Knight |
| December 2026 | Other tools' code, and the code of mods that patch the program, isn't read or copied | Reluva's code has to be its own, and that is hardest to show after reading another's |
| December 2026 | Only the English 1.0 is supported at first | It's the only one seen. Hosting reaches into the program at fixed addresses, so another version is work of its own |
