# SimFarm: plan

## Goal

SimFarm for Windows 1.0c, English, played from its own files as the
original plays: a new farm and the eight scenarios, every window, the
crops, animals, weather and disasters, the town, saving and loading, the
music and sound effects, and its help.

The DOS version is another program, and isn't part of this.

## Phases

Each phase ends with something that runs, is tested and is committed. The
Windows 3.1 work is shared code, on its own `common/` branches and in its
own pull requests; the engine's work is on `engine/simfarm-start`.

1. **The engine's start** (done): the template, its pages, this plan, and
   what the game's files show ([the archive](formats/megadata.md),
   [the crops](formats/crp.md), [the files and settings](systems/game-files.md)).
2. **Detection and import** (done): the 1.0c release recognised from
   `WSIMFARM.EXE` and its archive; *Import Game...* from an install, the
   CD, or an image of it (`.cue`, `.iso`), whose `SIMFARM` folder holds the
   game unpacked; *Verify Game Files*, the metadata and the icon. Ends with
   the game in the library.
3. **The Windows 3.1 host, shared** (done, but for SimAnt's game-files
   test, which needs a copy of SimAnt): the parts of SimAnt's engine that
   aren't about SimAnt move to shared code, SimAnt playing as before: the
   program's pump, input, picture and pointer, the player's folder read and
   Reluva's written, the help over the game, and the scripted player. Ends
   with SimAnt's own tests passing, its game-files test among them.
   Its records hold the times of a run too, which may be a millisecond
   off since a button's event is no longer told as a move as well.
4. **Windows 3.1 for an MFC program** (done): what `WSIMFARM.EXE` imports and
   [win16.md](../../common/x86/win16.md) didn't have, 152 functions,
   in this order, each part with its tests:
   1. KERNEL: resources, private `.INI` files, `DOS3Call`, and `Catch` and
      `Throw`.
   2. GDI: bitmaps and contexts in memory, and the copies between them and
      the screen; mapping modes; the rest of text.
   3. USER: hooks, windows given another procedure, `CreateWindowEx`,
      strings, menus and bitmaps from resources, and dialogs without a mode.
   4. MMSYSTEM by number, KEYBOARD and SHELL.
   5. COMMDLG: the windows that open and save files.

   A function that only MFC names is written once it's seen called;
   until then a call to it stops the program with its name. **The gate:**
   the title, the main window, then a farm running at the *Ultra* speed
   without falling behind.
5. **The whole game** (done): each window, menu and dialog in turn; saving,
   loading and the scenarios; music and sound effects; each disaster; a
   year of farming run by a script.
6. **The launcher's checklist** (done): the help (its 61 topics, by the menu, F1
   and Alt+F1), the readme, the controls, the options, pausing, and the
   rest of
   [launcher-integration.md](../../launcher-integration.md#checklist).
7. **Checked against the original** (done, but for a person's play): every
   window compared with pictures of the original, as no recording was
   to hand, and the printed manual read for its rules
   ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources)). Left for a
   person, by [TESTING.md](TESTING.md#what-needs-a-person): the sound, the
   pace, a controller, Windows and macOS, and a whole year played.
8. **Extras** (done): the CD's on-screen manual
   ([help.md](systems/help.md#the-users-manual)), and a
   [data viewer](README.md#the-data-viewer) for the farms, crops, pictures
   and texts.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for this one game, `simfarm` | The program is the game: no other game is known to run on it |
| December 2026 | Run the game's own program on Reluva's Windows 3.1, as SimAnt is, with a gate after phase 4 | The game's own part is about 417 KB of compiled code with no names. Hosted, it plays as the original by construction, and what's missing is shared Windows code that other MFC games of the time need too. Written again natively, every rule of crops, weather, prices and pests would have to be worked out and confirmed first. If the gate isn't passed, this is looked at again |
| December 2026 | The shared Windows work goes in before the engine that needs it, on its own branches | A pull request is one engine or topic; and SimAnt has to be checked again after each |
| December 2026 | Printing is left out until something calls it | MFC names it in every program; the game isn't known to use it. Its windows are MDI ones, so those are in |
| December 2026 | The gate after phase 4 is passed: the game stays hosted | A farm runs at *Ultra* without falling behind |
| December 2026 | The game's own faults (three sounds, a damaged instruction) are left as they are | It plays as the original does; fixing them would be an option of its own, for later |
| December 2026 | `WSIMFARM.INI` is made by Reluva, as the CD's installer writes it | It's in the Windows folder, so a copy of the game's folder doesn't have it, and without it the program takes music and sound effects as off and plays each sound to its end before going on |
| December 2026 | An import leaves out the CD's manual's viewer, its registration and the DOS tools | The program never opens them, and Reluva shows the manual itself |
| December 2026 | `SIMFARM.VTI`, the manual's pictures, is left locked | It has a password its makers put there; the manual's text reads without them |
| December 2026 | Published pages about SimFarm's files are read as references, each fact checked against the files; no extractor's code is read | [CONTRIBUTING.md](../../../CONTRIBUTING.md): every line is Reluva's own |
