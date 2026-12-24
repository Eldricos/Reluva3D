# Star Trek: Starfleet Academy: plan

## Goal

The English five-CD release (1.00, Interplay, 1997), imported from its
CDs or added from an install, and played as the original plays it: the
opening, the menus, the campaign's story scenes and missions to the
credits, Create Mission, the settings, saving and loading, and network
play between copies of Reluva. No CD is asked for once it's imported.

What the discs and programs hold, and how far the retail programs ran in
a trial, is in [research/first-survey.md](research/first-survey.md).

### Two ways to play the game

**A. Native.** Read the data and write the game in Reluva: the script
interpreter and the functions it calls, the renderer, flight, combat, AI,
the bridge, dialogue and movies.

- For: portable, and open to higher resolutions and changes. More of this
  game is data than in most: 77 scripts hold the missions, menus and
  story, and text files describe the ships and screens.
- Against: the scripts call into the program for everything that happens
  in space. Flight, weapons, damage, the AI (which reads learned tactics
  from `.LRN` and `.ATK` files) and each function the scripts call would have to be
  worked out and checked one by one.

**B. Hosted.** Run the retail program in the
[x86 emulator](../../common/x86/README.md), as `sith`, `nfs`,
`legoisland`, `scoobydoo` and `simant` do.

- For: it plays as the original does by construction. In the trial it
  already reached a battle, with the stand-ins Reluva has.
- Against: held to what the original can do (640x480), unless its drawing
  is taken over on the GPU.

**The choice: B, with the file readers written natively.** The
readers are needed for the data viewer, Verify Game Files and the import,
and they keep A open: parts can go native later, one at a time, each
checked against the hosted original.

## Phases

Each phase ends with something that runs, is tested, has its pages
written, and is committed.

1. **The engine's start** (done): the template, these pages, the survey
   and this plan.
2. **Detection and import** (done): an install or an import recognised;
   the five CDs, copies, images or an install imported into one folder,
   each CD's movies and sounds kept apart; Discs Needed; Verify Game Files;
   the metadata, icon and title
   ([systems/game-files.md](systems/game-files.md)).
3. **Hosting it** (written; its gate still to be passed): `host/`, from what `sith`'s and `scoobydoo`'s have in
   common: the program on its thread, its frames, DirectInput's mouse and
   keyboard, joysticks, DirectSound on the mixer. The CD changed when the
   program asks for another. Its settings and saves under
   `GameTarget::savePath`. The frames it draws held to a sensible rate.
   A `reluva-tool` command, `run`, for scripted runs. *Gate: from the launcher
   to the end of the first mission, by hand, with sound.*
   ([systems/running.md](systems/running.md))
4. **The Direct3D program** (done): ships were drawn without their
   textures because the shared Direct3D 1 stand-in forgot the blend after a
   draw with none; fixed, with a test there. `sfa.exe` stays the default and
   `sfad3d.exe` is an option. Drawing its scenes on the GPU was left out
   ([Decisions](#decisions)).
5. **Readers and the data viewer.** *Done, December 2026:* a page in
   `formats/` for each of
   - [the archives](formats/dat.md), as an `Archive`;
   - [the sounds](formats/sounds.md), Interplay's ACM behind a header, and
     the films, both as shared code
     ([ACM](../../common/audio/interplay-acm.md),
     [MVE](../../common/video/interplay-mve.md)), and the films'
     [masks](formats/mra.md);
   - [models](formats/lwo.md) and [scenes](formats/lws.md),
     [palettes](formats/palettes.md), [fonts](formats/fonts.md),
     [strings](formats/sdb.md), [star systems](formats/sys.md),
     [ships, objects and screens](formats/definitions.md);
   - [the scripts](formats/int.md), as a disassembly.

   Every file of those kinds is read. Left: the computer players' binary
   files (`.ATK`, `.LRN`, `.SLD`), and what many script instructions and
   definitions mean, which a native engine would need and hosting doesn't.
6. **The launcher's integration.** *Done, December 2026:* the rest of the
   [checklist](../../launcher-integration.md#checklist): every command in
   Game Controls and kept in step with the game's Keyboard page
   ([systems/controls.md](systems/controls.md)), Continue Game
   ([systems/running.md](systems/running.md#continuing-a-saved-game)), pause
   and the frame limit.
7. **Network play.** *Done over IPX, December 2026:* `nfs`'s WSOCK32 became
   [shared code](../../common/x86/winsock.md), and all six of the menu's
   kinds of game start and are joined
   ([systems/network.md](systems/network.md)). None was played to its end,
   or between two real machines. Modem and direct play were left out: a
   local network, or a VPN, does what they did.
8. **A full playthrough** by a person, against
   [TESTING.md](TESTING.md)'s checklist, and a game-files test of scripted
   runs. *The second is done, December 2026:* every node of the story and
   every mission starts, and none crashed being played by a program
   ([systems/missions.md](systems/missions.md)). *The first is left;* only
   then is the game called complete.

After that, if wanted: the official patch
([said](https://gaming.trekcore.com/starfleetacademy/support.html) to add
external views), *Chekov's Lost Missions*, the DVD edition with its MPEG-2 movies,
widescreen, and native parts. Each needs a copy to study.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for one game, `stacademy` | Named as `stgenerations` and `stharbinger` are. Its archives, scripts and movies are of kinds other Interplay games use, but its program is its own; what's shared goes in `src/common/` and `src/video/`. *Chekov's Lost Missions* adds to this game |
| December 2026 | Host the retail program, with native readers | [Two ways to play the game](#two-ways-to-play-the-game), and the trial's results |
| December 2026 | Discs kept apart in the import, not merged | The program checks the disc's label (`SFACD_1` to `SFACD_5`) in the drive its movies come from; changing the drive under it is all it needs, as with Jedi Knight's CDs |
| December 2026 | Published descriptions used for facts only | The archive, the scripts and MVE are documented by fans of Interplay's other games. No code is copied. Rebuilt or decompiled sources of those games aren't read at all: their licence and origin don't fit [CONTRIBUTING.md](../../../CONTRIBUTING.md) |
| December 2026 | `sfa.exe` is the default, `sfad3d.exe` an option (*3D Drawing*) | They play the same. `sfa.exe` is the lighter, and the one tried furthest, to the first mission's end; `sfad3d.exe` shades more smoothly |
| December 2026 | The Direct3D scenes aren't kept for the GPU (`DirectX::sceneCapture`) | That takes what's drawn in 2D after a scene's clear to be on top of it. This program clears only the 16 by 16 pieces that changed, then writes to the screen's memory, then draws its 3D, so its stars would show through the ships. In software it's quicker than it needs to be |
