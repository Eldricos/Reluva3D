# Star Trek: Away Team: plan

## Goal

The US English retail release of Star Trek: Away Team (Reflexive
Entertainment / Activision, 2001), played from the player's own install:
the front end (main menu, team selection, briefing and debriefing,
options, key setup, load and save),
all 18 missions with their scripts, AI, dialogue, voice and music, and
the two-player cooperative LAN game. Rebuilt in C++ from the game's data
and from reading `Star Trek.exe`; the original program isn't run.

## Phases

Each phase ends with something that runs and is committed.

1. **Engine start** (done): the engine from the template, its pages, a
   row in the games table, and a first survey of the files
   ([research/file-survey.md](research/file-survey.md)). Detection on
   `Star Trek.exe` and `DATA.dat`, with an "(unknown release)" fallback
   by the files' names; *Import Game...* from the CD's loose `Setup/`
   files (the CD holds the install uncompressed as well as in
   `data1.cab`).
2. **The archive** (done, [formats/data-dat.md](formats/data-dat.md)): `DATA.dat` is a ZIP of 6,949 stored files whose
   end-of-central-directory record is signed `RE\5\6`, not `PK\5\6`.
   `src/common/zip.cpp` takes that signature, as the game's own reader
   does; `reluva-tool stawayteam data-list` and `data-extract` read it.
3. **The object text format** (done,
   [formats/text-object.md](formats/text-object.md),
   [formats/rds.md](formats/rds.md)): most data (`Rules.txt`, `.zax` maps,
   `.MDS` missions, `.STY`, roster, items, damage and death types) is a
   tree of `ClassName { Key=Value ... }` blocks with `Array`s. One reader
   for all of them, a page `formats/object-text.md`, and a check that it
   reads every such file in the archive. `.RDS` (`:Label` then text, with
   `$trigger` and `{Inventory ...}` substitutions) gets its own reader.
4. **Pictures and the data viewer**, in two parts:
   - **Frames and palettes** (done): `.frm16` pictures, every one of the
     671 decoded ([formats/frm16.md](formats/frm16.md)); the palette and
     colour tables described, not read, as nothing 8-bit is drawn
     ([formats/pal.md](formats/pal.md)); the data viewer's Pictures page.
   - **Objects saved in binary** (done,
     [formats/binary-object.md](formats/binary-object.md)): `.seq16`
     (animated textures and fonts), `.mdl16` (models: their entities,
     animations, directions, frames; 3,738 of them, 130 MB) and the
     maps' `.way`, the same objects as the text files saved with no
     names. Every class's properties are read out of the executable
     ([research/classes.txt](research/classes.txt)), and with them Reluva
     reads every such file to its last byte.
   - **The viewer's other pages** (done): sequences, models by animation
     and direction, fonts, sounds and the objects.
5. **Sound and movies** (done, [systems/startup.md](systems/startup.md)):
   Ogg Vorbis for 1,484 files (music, effects, 711 character barks, 403
   voice-overs) through libvorbis ([Decisions](#decisions)); Bink movies
   (all revision `i`) through the shared `video::MoviePlayer`. The game
   plays its opening movies (Activision, Paramount, Reflexive, then
   `Intro.bik`), then the main menu's screen with its movies and the
   startup song, without the menu.
6. **Front end** (done, [systems/menus.md](systems/menus.md),
   [systems/briefing.md](systems/briefing.md),
   [systems/team-selection.md](systems/team-selection.md)): the main
   menu over `Main Screen Background.bik`, the credits, the difficulty
   window, the confirm dialog, the settings, sound and keyboard screens,
   the briefing, the team selection, the debriefing, and the load and
   save screens, from `Interface/Screens` and the menu definitions in
   `Rules.txt`, matched against a recording of the original.
7. **Maps** (done, [systems/maps.md](systems/maps.md),
   [systems/objectives.md](systems/objectives.md),
   [systems/items.md](systems/items.md),
   [systems/particles.md](systems/particles.md)): a `.zax` level drawn
   (layers, placed models, textures, water warp effects, ground blending,
   the minimap, particles), scrolled and zoomed within the camera's
   bounds, the interface around it, the team walking by the `.way`
   waypoints, a mission's other maps, its objectives and its end.
8. **Rules** (done, the same pages): the team's attributes, orders and
   paths, stealth and noise, sight, fighting and damage, items and
   gadgets, the enemies' AI, and the missions' triggers, actions, camera
   scripts, dialogue and voices, read from the executable. All 18
   missions play through on the game's data, and each was compared with
   a recording of the original, the differences fixed
   ([research/walkthrough-recording.md](research/walkthrough-recording.md)).
9. **Saves** (done in part, [systems/menus.md](systems/menus.md#the-originals-saves)):
   Reluva's own saves, with the game's written beside each; the
   original's saves read (a game's comes back in part) and written. What
   isn't yet as the original is in
   [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-yet-as-the-original),
   and what's inferred in [UNCONFIRMED.md](UNCONFIRMED.md).
10. **Multiplayer** (done, [systems/network.md](systems/network.md)):
    the two-player cooperative game, its screens and lobby, and a mission
    played with the host running it, over Reluva's own network code
    (`src/common/net.h`) between copies of Reluva, not the original's
    DirectPlay.

What's left is in [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) and
[UNCONFIRMED.md](UNCONFIRMED.md).

## Decisions

| Date | Decision | Why |
|---|---|---|
| November 2026 | Engine id `stawayteam`, one game, no `games/` folder | Follows `stgenerations` and `stharbinger`; no other game on this engine is planned yet. Moves to the family layout if one is added |
| November 2026 | A native rebuild, not running `Star Trek.exe` under `src/emulation/x86/`, from the start | The game is data-driven (rules, maps, missions as readable object trees), 2D (DirectDraw only, no Direct3D), and its executable has no copy protection, so it can be read statically. Hosting it first would reach a first run sooner, but little of that work would carry over to the rebuild, and its DirectPlay and DirectSound needs would go into stand-ins for a route then left. To compare with the original, it's run on Windows (a virtual machine) instead |
| November 2026 | Ogg Vorbis through Xiph's libvorbis, downloaded and built by CMake ([Ogg Vorbis](../../common/audio/vorbis.md)) | The game's sounds use floor 0, from before Vorbis 1.0, which stb_vorbis refuses ([research/file-survey.md](research/file-survey.md#sound)). The reference decoder takes them, is BSD-licensed, and was far less work than a decoder of Reluva's own |
| November 2026 | The CD check isn't kept | Reluva never needs the CD in the drive; goes in `KNOWN_DIFFERENCES.md` |
| November 2026 | The classes' properties read out of the executable by a script, kept as a data file in `research/`, and a C++ table generated from it | The binary files can't be read without them, and there are 553 classes; a script makes them again from any copy, and the files' versions check them. A model's entity can be of any of some 150 classes, so the engine needs them all, not a few written by hand |
