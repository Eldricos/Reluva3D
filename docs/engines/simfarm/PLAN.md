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
3. **The Windows 3.1 host, shared** (next): the parts of SimAnt's engine that
   aren't about SimAnt move to shared code, SimAnt playing as before: the
   program's pump, input, picture and pointer, the player's folder read and
   Reluva's written, the help over the game, and the scripted player. Ends
   with SimAnt's own tests passing, its game-files test among them.
4. **Windows 3.1 for an MFC program**: what `WSIMFARM.EXE` imports and
   [win16.md](../../common/x86/win16.md) doesn't have yet, 152 functions,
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
5. **The whole game**: each window, menu and dialog in turn; saving,
   loading and the scenarios; music and sound effects; each disaster; a
   year of farming run by a script.
6. **The launcher's checklist**: the help (its 61 topics, by the menu, F1
   and Alt+F1), the readme, the controls, the options, pausing, and the
   rest of
   [launcher-integration.md](../../launcher-integration.md#checklist).
7. **Checked against the original**: the game-files test, then played by
   hand by [TESTING.md](TESTING.md), beside recordings of the original.
8. **Extras**, if wanted: the CD's on-screen manual (`SIMFARM.MVB`), and a
   data viewer for the tiles, crops and scenarios.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for this one game, `simfarm` | The program is the game: no other game is known to run on it |
| December 2026 | Run the game's own program on Reluva's Windows 3.1, as SimAnt is, with a gate after phase 4 | The game's own part is about 417 KB of compiled code with no names. Hosted, it plays as the original by construction, and what's missing is shared Windows code that other MFC games of the time need too. Written again natively, every rule of crops, weather, prices and pests would have to be worked out and confirmed first. If the gate isn't passed, this is looked at again |
| December 2026 | The shared Windows work goes in before the engine that needs it, on its own branches | A pull request is one engine or topic; and SimAnt has to be checked again after each |
| December 2026 | Printing and MDI windows are left out until something calls them | MFC names them in every program; the game isn't known to use them |
| December 2026 | `WSIMFARM.INI` is made by Reluva, as the CD's installer writes it | It's in the Windows folder, so a copy of the game's folder doesn't have it, and without it the program takes music and sound effects as off and plays each sound to its end before going on |
| December 2026 | An import leaves out the CD's manual, its viewer, its registration and the DOS tools | The program never opens them, and Reluva has nothing that shows the manual (phase 8) |
| December 2026 | Published pages about SimFarm's files are read as references, each fact checked against the files; no extractor's code is read | [CONTRIBUTING.md](../../../CONTRIBUTING.md): every line is Reluva's own |
