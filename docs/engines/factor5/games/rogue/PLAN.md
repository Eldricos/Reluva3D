# Rogue Squadron 3D: plan

## Goal

The English retail release, version 1.3, played from the player's own CD
or install: the pilots' roster, the sixteen missions and the bonus ones,
every craft, the medals and high scores, saves, the settings, and the
controls by keyboard, mouse or controller.

The copy studied, and what its files hold, is in the
[README](README.md#the-install-and-the-cd).

### Two ways to play the game

**A. Native.** Rebuild the engine in Reluva: its landscape and models,
flight, the missions' scripts, the computer's craft, the front end, and a
synthesizer for its music and effects.

- For: portable, and a renderer of Reluva's own.
- Against: the whole game's behaviour is in 1.8 MB of code, each part to
  be matched by reading it and watching the game. The missions' scripts
  are in a language not worked out yet.

**B. Hosted.** Run the retail `Rogue Squadron.EXE` in the x86 emulator
([docs/common/x86/](../../../../common/x86/README.md)), as Jedi Knight,
Need for Speed III and LEGO Island are.

- For: the game exactly, sooner. Its music, speech and scripts run by its
  own code, none needing a decoder of Reluva's.
- Against: it's tied to this release of the program, and what the
  emulator lacks has to be added.

**Recommendation: B**, with readers for the game's files and a data
viewer beside it: the reference to check the hosted game against, and
the start of A if it's ever wanted.

### The gate

House practice is a hosting trial before choosing. It was done first
here, in December 2026, with a small host outside the repository, on four
processors with no graphics card, window or loudspeaker. In the emulator,
the retail program, drawing through Direct3D at 640 by 480:

| Part | What was seen |
|---|---|
| Start | Loads, reads its data, and passes its CD check with the CD's files in the drive |
| Opening | The LucasArts and Factor 5 scenes, in 3D, at 80 to 350 frames a second |
| Front end | The title, the roster, a pilot made and saved, and loaded by a second run; mission and craft chosen; up to 290 frames a second |
| First mission | *Ambush at Mos Eisley*: the title and crawl, the opening scene, then over four minutes of flight and firing without a fault, 24 to 76 frames a second |
| Controls | The arrow keys steer and Ctrl fires, once the game's mouse control is off (Ctrl-M) |
| Sound | A steady signal through the opening, the menus and flight; nobody has listened to it |
| Speed | 100 to 180 million instructions a second in flight, 600 to 700 in the front end |

What it needed is small, and all but the last is shared code of use to
other games:

- **Sets the emulator already has:** the Windows XP calls
  (`provideXpCalls()`), the older GDI (`useEraGdi()`), threads of the
  host's, and a time-stamp counter that follows the clock
  (`timeStampFromClock()`). Without the last the game measures a 0 MHz
  processor, and hangs in the first scene.
- **Two calls it makes that are missing:** `SearchPathA`, and
  DirectSound's second export, `DirectSoundEnumerateA` by number.
- **Nine it imports and wasn't seen to call:** `ReadConsoleInputA`,
  `SetConsoleMode`, `SetEnvironmentVariableW`, `SetWindowWord`,
  `GetWindowWord`, `DefMDIChildProcA`, `SetScrollPos`, `ShowScrollBar`
  and `SetScrollInfo`.
- **`IFORCE2.DLL`**, the force feedback library, answered for by four
  functions that do nothing.

**Glide**, tried too, isn't the way in: through the Voodoo 2 stand-in the
game reaches flight, but textures meant to be mirrored are drawn wrong,
and red and blue are swapped in the menus.

**What the trial didn't show**, and the phases have to:

- **A controller.** The game finds one and polls it, but the stick didn't
  steer, with Ctrl-J (joystick control) or without.
- **The mouse.** With mouse control on, the ship banks hard to the left
  though nothing has moved; in the menus the pointer leaves the screen.
- **A mission's end**, its medals, going on to the next, and any mission
  but the first.
- **The settings**, quitting, screens larger than 640 by 480, and drawing
  on a graphics card.
- **Anything as heard**, the speech above all.
- **The original beside it:** nothing has been compared yet.

## Phases

1. **Skeleton, detection and import** (done): the engine from the
   template, the release recognised, *Import Game...* from the CD or its
   image, which keeps `ROGUE/DATA`'s two bundles beside the install's
   files, and *Discs Needed* for an install without them
   ([README.md](README.md#using-it)). An install made from the image is
   recognised, and every file the game has in the retail one is the same.
2. **The emulator's gaps** (done): the calls above, each with a unit test.
   A `host` command in `reluva-tool` repeats the trial from the
   repository's code alone ([systems/hosting.md](systems/hosting.md)).
   The other hosted games' unit tests pass; their game-files tests are
   still to be run with these changes.
3. **The first playable game** (built, to be played by a person): Reluva's
   window and sound; a CD drive that answers the game's check from the
   imported files; the registry's settings, and the players' folder, kept
   with Reluva's saves ([systems/hosting.md](systems/hosting.md)). The
   mouse, a controller and the keyboard each steer, and the pointer works
   in the menus ([systems/controls.md](systems/controls.md)). Scripted
   runs show all that; none wins a mission.
   *Done when* a person has made a pilot, flown the first mission with
   each of keyboard, mouse and controller, heard it, finished it, quit,
   and gone on to the second from the save.
4. **Files and the data viewer** (done): the two containers, whose layouts are
   known, first; then pictures, fonts and text, models and their
   materials, the landscape and levels, the sound banks and songs; then
   what isn't worked out yet, the speech, the scripts and the movies.
   Each with its page in `formats/`, read on every retail file: 940 are,
   and [other-files.md](formats/other-files.md) says why the other 71
   aren't. The scripts' instructions aren't worked out
   ([gvm.md](formats/gvm.md)).
   *Done when* the game-files test reads every file of every kind, or a
   page says why not.
5. **The launcher's checklist** (done, to be checked by a person)
   ([docs/launcher-integration.md](../../../../launcher-integration.md#checklist)):

   | Item | State |
   |---|---|
   | Details, icon, name, documents | Done |
   | Verify Game Files, Discs Needed, import | Done, in phase 1 |
   | Saves and backups | Everything the game writes is in the save folder |
   | Remapping controls | Every command of the flight ([controls.md](systems/controls.md#in-reluva)) |
   | The game's own controls | Limited: they're each pilot's, and the pilot is chosen in the game |
   | Continue Game | No: the game starts at its own list of pilots, and goes on from there |
   | Pause | Manual, anywhere; and on losing focus |
   | Frame rate | Flight's, by the engine's own option ([widescreen.md](systems/widescreen.md#in-reluva)); no shared cap |
   | Options | The picture's, from phase 6; the game's own menus have its settings, kept by pilot |
   | Missing content, patches, expansions | None known: the release is the last one, 1.3 |
   | Players, driving | One player, no wheel |
   | F12 | Reluva's screenshot ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#additions-outside-the-game)) |

   The game-files test plays the program too ([TESTING.md](TESTING.md)).
   *Done when* each item is done or explained.
6. **Enhanced graphics** (built, to be flown by a person): the 3D on the
   graphics card, larger and smoothed; widescreen; and flight at 30 to 144
   frames a second, one path having come out the same at each
   ([widescreen.md](systems/widescreen.md)). Scripted runs flew the first
   mission with each. Glide's faults, only if someone wants it.
   *Done when* the card's drawing matches software's at 640 by 480, and
   each option has been flown.
7. **Force feedback** (built, to be felt by a person): a stand-in for `IFORCE2.DLL` that plays
   `BUNDLE.003`'s effects as a controller's rumble, as Need for Speed's
   are ([force-feedback.md](systems/force-feedback.md)). Scripted runs had
   the guns, the ground and a crash play.
   *Done when* a person has felt a hit and the guns.
8. **A full playthrough** by a person, every mission and the bonus ones,
   against the original or a recording of it.
   *Done when* what differs is fixed or on
   [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md).

The largest risks are the missions past the first, which nothing has
tried; and other versions of the program, which a player may well have
and which hosting has to be fitted to one by one.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Way B, hosting `Rogue Squadron.EXE`; readers and a viewer beside it | The trial flew the first mission with two missing calls and the emulator's own settings, where A's cost is the whole engine ([The gate](#the-gate)) |
| December 2026 | Direct3D, not Glide | It drew everything seen right to the eye, where Glide's textures and colours were wrong |
| December 2026 | Engine id `factor5`, game id `rogue`, the layout for a family of games | Battle for Naboo is the natural next one; moving to that layout later means moving every page |
| December 2026 | Published write-ups of the formats are used for facts only, each checked on the game's files | Allowed by CONTRIBUTING.md, and done so for Jedi Knight |
| December 2026 | Decompilations of the game or of its sound library, and the code of mods that patch its program, aren't read, for facts or code | It's an account of the program function for function; reading it would make copying hard to rule out. The same choice as Jedi Knight's. One of this game is public, so it's named in [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources) to be avoided |
| December 2026 | Only version 1.3 is supported at first | It's the only one seen. Hosting reaches into the program at fixed addresses, so another version is work of its own |
| December 2026 | An import holds the CD's two bundles, under the CD's own paths | The game reads them from the CD, and a player then needs no CD in the drive |
