# Knights of the Old Republic: plan

Written from a survey of the US retail release (images of its four CDs
and a folder installed from them), before any code. The survey used
throwaway scripts, a disassembler and Reluva's own readers.

## Goal

The US Windows release, version 1.0 (BioWare, LucasArts, 2003), imported
once from its CDs or their images, or added from an install, and played
from its own files with no CD: the logos and menus, character creation,
every planet and the Ebon Hawk, conversations with their voices, combat,
the party, levelling up, the shops, the journal and the galaxy map, the
three minigames (pazaak, swoop racing, the Ebon Hawk's turrets), saving
and loading, and both endings. It's a native engine: the game's own
program isn't run. Knights of the Old Republic II is on the same engine
(Wikipedia), and Jade Empire on a changed form of it (Gamepressure;
SteamDB says Aurora) *(published)*. They come after it.

### What the install holds

3.7 GB in 15,459 files, the whole of the setup's one game group. Nothing
is left on the CDs.

| Where | What |
|---|---|
| `swkotor.exe` (5,513,216 bytes, 7 November 2003, version 1.0) | The program: Visual C++ .NET 2002, OpenGL, Miles Sound System 6.5e, Bink 1.5v, DirectInput 8 for the keyboard and mouse; inside SecuROM's wrapper |
| `chitin.key`, `data/*.bif` | The key to 26 archives of 25,836 resources: models and their walkmeshes, lightmaps, the rooms' layouts, the rules' tables, scripts, sounds, templates, the menus' layouts |
| `dialog.tlk` | 49,138 strings, English |
| `modules/` | 117 areas, each a pair of RIM archives: one with the area, its objects and the module's details, the other with its scripts, templates and conversations |
| `lips/` | Each area's lip-sync, in MOD archives |
| `rims/` | What every area shares, the main menu's and character creation's |
| `TexturePacks/` | The textures, in four ERF archives: the interface's, and three of the world's for 128, 64 and 32 MB cards, most textures halving in width from one to the next. The Texture Quality option chooses between the three *(inferred)* |
| `Override/` | 75 textures, the player's female heads, under names the world packs have too |
| `movies/` | 63 Bink films, about 30 minutes |
| `streamwaves/`, `streammusic/`, `streamsounds/` | 13,799 voice lines; 119 pieces of music and ambient loops; 970 sounds, mostly the characters' battle cries, hits and deaths |
| `docs/` | The manual (PDF), the readme, a troubleshooting guide and the licence |
| `launcher.exe`, `swconfig.exe`, `swupdate.exe` | The front window, the settings program, the online patcher |

### What the survey found

Each reader below was run over every file of its kind, and read each to
its end. Each fact is on its page, where it was checked again over every
file; this is a summary.

- **The containers are simple and published.** The key, the BIF and ERF
  archives, the GFF structures and the string table are as BioWare's
  documents for its Aurora engine, which Odyssey grew from, describe
  them *(published)*. RIM archives, and the binary form of the 2DA
  tables, which BioWare documents only as text, were worked out from the
  files. 78,004 resources are in the key and the archives, and 15,026
  more lie loose in Override, the stream folders and the films' folder ([key.md](formats/key.md),
  [erf.md](formats/erf.md), [rim.md](formats/rim.md),
  [resources.md](formats/resources.md), [tlk.md](formats/tlk.md)).
- **Areas, their objects and conversations are GFF data**: 11,136
  structures (areas, their objects, creatures, items, doors, placeables,
  triggers, conversations, journals, factions, paths, the menus'
  layouts), all of one version. They use two field types BioWare's
  documents don't have, of 3 and 4 floats ([gff.md](formats/gff.md)).
- **The rules are tables**: 209 binary 2DA tables (classes, feats,
  skills, Force powers, items, appearances, combat animations, pazaak
  decks, experience, the key bindings, the tutorial's windows, which
  areas are saved). 13 of them, in both global archives, part their
  headings with NULs instead of tabs ([2da.md](formats/2da.md)).
- **Much of the game's logic is scripts**: 13,137 compiled NCS scripts,
  which decode from their first instruction to their last. The game's
  own `nwscript.nss` declares the 772 routines they call into the
  program, with its constants and four structures; the scripts call 465
  of them. 1,774 sources ship beside them, 1,754 of them for compiled
  scripts ([ncs.md](formats/ncs.md)).
- **Conversations** are 1,167 DLG trees, their voices MP3 files and their
  lip-sync 18,206 LIP files ([lip.md](formats/lip.md)); each creature's
  cries are a sound set ([ssf.md](formats/ssf.md)), and random names
  come from letter tables ([ltr.md](formats/ltr.md)).
- **The interface** is 84 `.gui` layouts, some in versions for 640x480
  to 1600x1200, all 4:3; its fonts are textures with glyph tables.
- **Textures** are 11,527 TPC files (DXT1, DXT5 and raw, with mipmaps;
  189 cube maps; 121 animated sheets) and 5,601 TGA pictures, 5,586 of
  them lightmaps. TXI text with many of them says how they're drawn:
  bump maps, environment maps, water, blending, flipbooks
  ([tpc.md](formats/tpc.md), [txi.md](formats/txi.md)).
- **Models** are 3,071 binary MDL files with their vertices in MDX:
  meshes, skinned meshes, dangling meshes, walkmeshes, lightsaber
  blades, lights, emitters and references; 7,137 animations, many shared
  through 43 supermodels. Every model's tree was walked, and every
  kind's header mapped as far as the files show
  ([mdl.md](formats/mdl.md)).
- **Walkmeshes** are 1,554 BWM files, for areas, doors and placeables,
  with their AABB trees, adjacency and edges ([bwm.md](formats/bwm.md)).
  Rooms are placed by 124 LYT layouts and seen through 112 VIS lists
  ([lyt.md](formats/lyt.md), [vis.md](formats/vis.md)).
- **Sound:** the 13,799 voices and 68 of the 119 pieces of music are MP3
  behind a WAV header that claims 8-bit PCM and no data. The other 51
  pieces and the 970 streamed sounds are WAV (PCM, or IMA ADPCM for 47
  pieces) behind 470 bytes that are three MP3 frames. The archives'
  sounds are plain PCM or IMA ADPCM WAV ([sounds.md](formats/sounds.md)).
- **Films** are Bink revision `i`, 640 wide, 62 of them with one stereo
  DCT track: what [Reluva's decoder](../../../../common/video/bink.md)
  reads. Their headers, frame indexes and audio packets were read
  ([movies.md](formats/movies.md)); the decoder hasn't been tried on them
  yet.
- **There's no network play.**

### The program and its copy protection

`swkotor.exe` is wrapped by SecuROM: two sections with random names
(`.wmfgm`, `.bheo`), the entry point in the first, and SecuROM's
libraries, two drivers (one for Windows NT, one for Windows 9x, each
stored twice) and a reader of CD sectors inside them. Redump lists SecuROM 4.87.02.0030 on
the Play Disc *(published)*.

- **The game's own code is readable as it is in the file.** Its 3.4 MB
  of code (`.text`) has the entropy of ordinary code but for five pages
  (20 KB, 0.6%), which are encrypted and hold the C runtime's commonest
  functions *(inferred)*. Strings, tables and the C++ classes' tables of
  methods are plain. The game's own classes have no RTTI; 42 strings
  name 19 of them, and the layers inherited from Neverwinter Nights
  show.
- **Most of its calls to Windows and its libraries go through the
  protection:** none by a direct call through the program's own import
  table, 1,544 through 35 slots that the wrapper fills as it runs, and
  91 through three dispatchers in `.wmfgm`. What each calls has to be
  worked out from the code around it. Another 538 loads and 34 jumps
  still take their address from the program's own table, and say what
  they call: 101 of its 344 imports, 54 of them OpenGL
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-program)).
- **It isn't bypassed.** The code is read as it lies in the file. The
  program isn't unpacked, patched or run past its check. No copy with
  the protection removed is used, as Midtown Madness 2's
  [REVERSE_ENGINEERING.md](../../../age/games/mm2/REVERSE_ENGINEERING.md#ground-rules)
  also rules.
- **So it can't be hosted.** The wrapper checks the Play Disc through
  drivers it installs, and these images hold only the sectors' data, not
  the subchannel or timing it measures *(inferred)*. The 1.03 patch
  keeps SecuROM (WineHQ bugs 6953 and 30080) *(published)*.
- **Its drawing is a reference.** It draws with OpenGL 1.1 and tests 29
  extensions, to choose between plain drawing and NVIDIA's or ATI's
  programmable paths. Its 44 vertex programs (18 ARB, 26 NVIDIA), in its
  data, say how it skins, bumps, shines, fogs and shadows. It never asks
  for an OpenGL version; the settings program's checks ask for 1.4 (1.3
  on ATI's cards) and cards from GeForce2 and Radeon 8500 on.

### The CDs

The four images match the US set Redump lists, byte for byte. The setup
is InstallShield 6.31 (InstallScript): five cabinet volumes over the
four discs, three files split between discs, and one game group, all of
it installed. Disc 1 is the Play Disc, which SecuROM's check asks for;
the troubleshooting guide says the game doesn't read the CD as it plays.
Disc 4 also holds DirectX 9.0b ([files.md](formats/files.md)).

Reluva reads the images' ISO 9660 and Joliet trees
([cd-images.md](../../../../common/cd-images.md)). Its InstallShield
reader ([installshield.md](../../../../common/installshield.md)) takes
version 7's cabinets only. These say version 6 but are laid out as
version 7's: with that one check widened, the reader unpacked all 15,459
of the game's files from the five volumes copied off the images, each
matching the install's MD5.

### Sources that may be used

- **The game's files**: its data, `nwscript.nss` and the other scripts'
  sources, the manual and the troubleshooting guide; and its program, as
  [the program](#the-program-and-its-copy-protection) says.
- **The original running** on a Windows PC with its Play Disc, and
  recordings of it.
- **Published documentation**, each fact checked against the game's
  files and marked *published*: BioWare's Aurora engine documents (the
  key and BIF, ERF, GFF, the string table, localised strings, 2DA,
  conversations, creatures, items, areas, doors and placeables,
  triggers, waypoints, encounters, stores, sounds, factions, journals,
  sound sets, palettes); Torlack's notes on the BIF, the key, ERF, NCS and
  Neverwinter Nights' models; "mdl info", a write-up of this game's
  models; the xoreos and OpenKotOR wikis; the NWN
  Lexicon, for what the routines KotOR shares with Neverwinter Nights do;
  MultimediaWiki, for Bink; published guides to the game's rules.
- **Tools run as checks**, on the user's files, never read: xoreos-tools
  and the community's script compilers, as Crystal Key's plan uses
  FFmpeg.
- **Not used:**
  - the code of any reimplementation or tool for these files, whatever
    its licence: xoreos, reone, KotOR.js, kjk, PyKotor, the Holocron
    Toolset, MDLOps, kotorblender, mdledit, KotOR Tool and the
    machine-readable format descriptions built from them;
  - decompilations of the game, for facts or code: the reconstruction of
    the GOG program (swkotor1-reconstruction), the decompilation of the
    Android ports (kotor-sourceport), the Ghidra project naming the GOG
    program's functions and the address databases built on it, PyKotor's
    reverse-engineering pages, and the Rakata book, whose pages are
    written from a decompilation;
  - names taken from the Mac build's symbols;
  - the game's scripts as decompiled and published by others: the
    game's own compiled scripts, and its sources, are read instead;
  - no-CD programs and patches, and any leaked source of BioWare's or
    Obsidian's (none is known).

### What Reluva has, and what's missing

| Need | There now | To add |
|---|---|---|
| CD import | ISO 9660 and Joliet from `.cue` images; InstallShield 6's and 7's cabinets in folders; the four discs' plan (phase 3) | A larger limit for `data1.hdr` (1.6 MiB) when it's read from an image; cabinets read inside images, and a file unpacked a piece at a time (both on the Battlefront branch) |
| Archives | The key and BIF, ERF, RIM; GFF, 2DA and the string table; the game's order of search (phase 2) | Saves' archives; the menus' RIMs |
| Pictures | TGA; TPC and TXI; one DXT decoder, shared by the DirectX stand-in and TPC; the Unreal engine's own (phase 4) | Nothing |
| 3D | `src/graphics/gfx3d.h` on Vulkan and Metal: lightmaps by a second pass, fog, stencil, lights; draws of several textures with bump maps (on a branch); the viewer's models, skinned on the processor (phase 4) | Cube maps; the game's materials; skinning on the graphics card, dangling meshes, emitters |
| Films | Bink revisions f to i, with sound: all 63 films decode (phase 4) | Nothing |
| Sound | The mixer; PCM and ADPCM WAV; MP3; the game's two wrappings passed over, all 17,193 sounds decoded (phase 4); EAX 2's environments, used only by the DirectSound stand-in | Environments in the mixer |
| Scripts | Other engines' machines, as patterns | An NCS machine, with deferred actions; the routines |
| Interface | 2D drawn over 3D; the fonts' glyph tables read (phase 4) | The `.gui` layouts; text drawn in the game's fonts |
| World | Collision and paths in other engines, as patterns; walkmeshes, layouts and visibility read (phase 4) | Moving on walkmeshes, paths, the d20 rules, AI, the party |

## Phases

Each phase ends with something that runs, is tested, documented and
committed. The Endar Spire (`end_m01aa`), where the game begins, is the
area to begin with.

1. **The engine's start** (done): the template (engine `odyssey`,
   "Odyssey"), in the family layout with this game as `kotor`, marked
   as an engine for several games; the engine's README and the game's
   other standard pages; the row in the main README's table; the
   survey's facts on [their own pages](README.md#this-folder). Gate: it
   builds, its tests pass and `tools/check-docs.py` finds nothing.
2. **Archives, tables and strings** (done): the key and BIF, ERF and
   MOD, RIM; the resource types; GFF read and written; 2DA; the string table;
   the game's order of search between Override, the area's archives, the
   global ones, the world texture pack that Texture Quality picks
   (`texpacks.2da`), the interface's pack and the key, found in the
   program; and commands that check every file, and dump a GFF or a
   table. Gate: every resource and every GFF read, their counts the
   first steps of the game-files test (`RELUVA_KOTOR`). Done: the readers
   in `src/engines/odyssey/formats/`; the order of search in
   `src/engines/odyssey/kotor/`, the game's first code; `reluva-tool
   odyssey` commands for each; the game-files test's steps `release`,
   `archives`, `formats` and `resources`, with US 1.0's records
   ([TESTING.md](TESTING.md#the-game-files-test)).
3. **Detection and import**, with the game's code in its `kotor`
   folder: the 1.0 release recognised by its program, key and string
   table, and others (the 1.03 patch, the digital releases) found as
   unknown releases; the details, icon and title; the 1.03 patch named
   as one Reluva can't add yet; the manual and readme as documents;
   import from the four CDs or their images, with the shared
   InstallShield additions; Verify Game Files. Gate: an import from the discs' files
   matches the install, file for file; from the images too, once the
   Battlefront branch's reader is merged. Done: detection, Verify Game
   Files and the import in `src/engines/odyssey/kotor/`; InstallShield
   6's version word in the shared reader; the details, icon, title and
   documents; the game-files test's steps `verify` and `import`, the
   release named by detection. All 15,459 files of an import from the
   CDs' files are the install's. Left for the image reader: the import
   from the images, and a file unpacked a piece at a time
   ([README.md](README.md#using-it)).
4. **Pictures, models and areas in the data viewer** (done): TPC, TGA and TXI,
   the fonts; models of every kind with their animations and
   supermodels; walkmeshes; an area's rooms with their lightmaps and its
   objects in place; GFF, tables, strings and conversations as text; the
   sounds and films. Gate: every texture, model, walkmesh and area opens;
   every sound and film decodes. Done: the readers of TPC, TXI, MDL and
   MDX, walkmeshes, layouts and visibility, and the game's sounds, in
   `src/engines/odyssey/formats/`; one DXT decoder shared with the
   Direct3D stand-in (`src/image/dxt.h`); the data viewer's nine pages in
   `src/engines/odyssey/pages/`, with skinning done on the processor;
   `reluva-tool odyssey` commands for a texture, a model, every area,
   the sounds and films, and a page of the viewer as a picture; the
   game-files test's `formats` step widened, and its steps `areas` and
   `media`. Every one of the 11,527 textures, 5,601 TGA, 3,071 models,
   1,554 walkmeshes, 124 layouts and 112 visibility files reads; every
   one of the 117 modules' areas loads, with all 2,953 of the models it
   names; and all 17,193 sounds and 63 films decode.
5. **Drawing as the game does** (done; what's left differing is in
   [drawing.md](systems/drawing.md#compared-with-the-original)): the additions to
   `src/graphics/gfx3d.h` as a `common/` branch of their own, with the
   render check (cube maps, bump and shine, skinning); then the game's
   materials: lightmapped rooms, skinned and dangling meshes, emitters,
   grass, water, fog, shadows, lightsaber blades. Gate: the Endar
   Spire's first rooms drawn and compared with pictures of the original.
6. **Areas and the script machine** (done: scripts read, disassembled
   and run, [scripts.md](systems/scripts.md#in-reluva); a module's
   objects loaded, [objects.md](systems/objects.md#in-reluva); 87
   routines written and every module started,
   [routines.md](systems/routines.md#in-reluva). No script's source ships
   but `nwscript.nss`, so the scripts were checked by running them):
   areas loaded with their objects, as their GIT places them; NCS run as
   the program runs it, with the
   deferred actions that `DelayCommand`, `AssignCommand` and
   `ActionDoCommand` keep, each written and read back as a save holds it
   (its stack, its pointers and its code); each object's queue of
   actions, which `ActionDoCommand` and the `Action` routines fill; the
   routines from `nwscript.nss`; a command that disassembles every
   script and counts the routines not written. Checked with the sources
   that ship beside their scripts. Gate: every script disassembled; the
   Endar Spire's start-up scripts run on its objects with a made-up
   player, each routine not yet written logged.
7. **The main menu and character creation:** the `.gui` layouts drawn,
   and the main menu's screens and character creation working; which
   layout each window size takes, and what fills a wide window; the
   fonts and pointers; the main menu with its model and music; the
   options, as `swkotor.ini` holds them; the controls, from
   `keymap.2da` and `bindablekeys.2da`, changed in the game's own menu
   and kept in `swkotor.ini`, and how they meet the launcher's Game
   Controls (synced or limited), decided here; the logos' films, loading
   screens and hints; the rules character creation needs, from the
   tables (abilities, skill points, feats, Force powers), which
   levelling up in phase 10 uses too; the tutorial's windows for
   character creation ([tutorials.md](systems/tutorials.md)). Gate: from the logos through the main menu's
   screens and character creation to the Endar Spire's loading screen.
   Done so far: the layouts read and drawn, in the data viewer's Menus
   page and a game-files step; the main menu's layout by width and a
   panel's place in a bigger window, from the program
   ([gui.md](formats/gui.md)); the window's size, the logos and the
   main menu with its model, music and pointer, run with no window in
   a game-files step ([menus.md](systems/menus.md)); the controls from
   `keymap.2da`, kept in `swkotor.ini`'s `[Keymapping]`, and the
   launcher's Game Controls decided as Synced, to be turned on with play
   ([controls.md](systems/controls.md)); the options as the ini keeps
   them, and the Options menu's Gameplay, Feedback, Auto-Pause,
   Graphics, Sound, Mouse, Screen Resolution and Advanced screens
   setting them
   ([options.md](systems/options.md)),
   and the Key Mapping screen changing the controls in the game's own
   menu; character creation's classes and the abilities' points from
   the program, and the skills' points guessed, as the encrypted pages
   hold them, the feats from their tables, random names from the LTR
   files ([names.md](systems/names.md)), and its screens from New
   Game to Play
   ([chargen.md](systems/chargen.md)); and the Endar Spire's loading
   screen after Play, with its picture and hints, which is the gate
   ([loading.md](systems/loading.md)).
8. **Walking an area** (done; the quick slots moved to phase 10, as
   what fills them and their use are the rules', and encounters to
   phase 12, as the Endar Spire has none): creatures with their
   appearances and animations;
   the camera; moving on the walkmesh, and paths; doors, placeables,
   triggers, waypoints, encounters, sound objects, ambient sound and
   music; moving between areas, each area left kept as `modulesave.2da`
   says; the party following; the in-game interface (the main interface
   with its portraits, quick slots and minimap, the map, messages,
   containers, party selection); the tutorial's windows as each screen
   and event comes. Gate: every room of the Endar Spire reached, its
   plot doors opened by a tool command where a conversation or a fight
   would open them, and its triggers running their scripts.
   Done: the area played after the loading screen, drawn as the
   data viewer draws it, the camera behind the player by the area's
   camera style and panned by its keys ([camera.md](systems/camera.md));
   creatures' bodies, textures and heads as the program builds them, and
   the player by their portrait and class
   ([creatures.md](systems/creatures.md)); the player running on the
   walkmesh by the movement keys, stopped by closed doors and placeables
   ([moving.md](systems/moving.md)); doors opened by a click
   ([doors.md](systems/doors.md)); the module's scripts run in play, and
   triggers' as the player crosses them ([triggers.md](systems/triggers.md));
   the area's music, ambient loop and placed sounds
   ([sounds.md](systems/sounds.md)); every room of the Endar Spire's two
   modules reached with their doors opened, and plot doors opened by
   the render tool's `open:<tag>` ([moving.md](systems/moving.md),
   [doors.md](systems/doors.md)); `end_m01aa`'s door to `end_m01ab`
   taking the player there by its link ([doors.md](systems/doors.md));
   Trask joining the party by his conversation's script, run by the
   render tool's `run:<script>@<tag>`, chosen on the party selection
   screen, and following the player ([party.md](systems/party.md));
   the main interface's layout by the window, with the party's
   portraits, the menus' buttons and the minimap
   ([interface.md](systems/interface.md)); the party and globals kept
   from one module to the next ([party.md](systems/party.md)); the
   footlocker used, its items listed with their icons and taken
   ([items.md](systems/items.md)); the tutorial windows asked for in
   play ([tutorials.md](systems/tutorials.md)); each module left kept
   as `modulesave.2da` says ([modules.md](systems/modules.md)); runs
   planned by the area's path points, and the floor clicked run to
   ([moving.md](systems/moving.md#path-points)); the map, opened from the
   interface, with its notes, and the inventory
   ([menus.md](systems/menus.md)); the equipment, the footlocker's
   clothing put on and worn ([equipment.md](systems/equipment.md)); doors
   locked, unlocked, opened and closed by scripts
   ([doors.md](systems/doors.md)); items made, found and equipped by
   scripts, and the footlocker filled by class
   ([items.md](systems/items.md)); creatures' and placeables' animations
   played by scripts ([animations.md](systems/animations.md)); the
   placeables' rests, and a container's lid lifting as it's used
   ([placeables.md](systems/placeables.md)); creatures' races, factions,
   Force powers and facing to scripts
   ([routines.md](systems/routines.md)); creatures walked where scripts
   send them ([moving.md](systems/moving.md#in-reluva)); scripts' fades
   and films, the Endar Spire opening with `01A` and its fade in
   ([routines.md](systems/routines.md)); and the messages screen with
   the game's feedback ([menus.md](systems/menus.md)). The gate's
   checks are the game-files test's `reach` step for every room with
   the doors opened, the render tool's `open:<tag>` for the plot doors,
   and its `enter` step and `odyssey.unit.scripts` for the triggers'
   scripts ([TESTING.md](TESTING.md)).
9. **Conversations and cut scenes:** DLG trees with their conditions
   and actions, voices, lip-sync, the cameras and animations, the
   computers' screen for conversations marked as a computer's, the
   cut-scene areas, subtitles, the journal. Gate: the Endar Spire's
   conversations play as a recording of the original shows.
   Done so far: the DLG files read ([dlg.md](formats/dlg.md));
   conversations played in the world, the Endar Spire's opening started
   on Trask's line for the player's class and gender
   ([conversations.md](systems/conversations.md)); the conversation
   screen, its bars, line and replies placed as the original's, the
   replies given by clicks and keys
   ([conversations.md](systems/conversations.md#the-screen)); the
   entries' voices played ([dlg.md](formats/dlg.md#the-voice)); the
   placed cameras, the shots between speakers and listeners, and pauses
   ([conversations.md](systems/conversations.md#cameras)); the
   journal's quests read and their states kept
   ([journal.md](systems/journal.md)); the lines' animations played
   ([dlg.md](formats/dlg.md#animations)); the computers' screens
   ([conversations.md](systems/conversations.md#computers));
   lip-sync ([lip.md](formats/lip.md#in-reluva)); the journal's
   screen ([journal.md](systems/journal.md#the-screen)); and animated
   cut-scenes, their cameras and stunts
   ([conversations.md](systems/conversations.md#animated-cut-scenes));
   and subtitles ([conversations.md](systems/conversations.md#subtitles)).
10. **Rules and combat:** the d20 rules from the tables and the program
    (attacks, defence, saves, skills, feats, Force powers, effects), the
    combat round and its animations, the combat actions queued from the
    main interface and its quick slots, the AI (its scripts and the
    program's part), the party, experience and levelling up, inventory,
    equipment and upgrades, shops, mines, stealth, death. Gate: the Endar Spire played
    to its escape pod, its fights included.
11. **Saves:** the game's own save format, kept under the save folder,
    with the scripts' globals, the party, each area's state, the event
    queue, every object's queued actions and every stored script; quick
    saves, autosaves (on entering the areas `modulesave.2da` marks) and
    named saves; Continue Game. Gate: saves made by Reluva loaded back
    anywhere on the Endar Spire; once the original can be run, a save
    made by it loads too.
12. **Taris, the minigames and the Ebon Hawk:** Taris played through,
    its encounters spawning;
    pazaak, swoop racing and the Ebon Hawk's turrets; the Ebon Hawk
    itself and the galaxy map. Gate: from the Endar Spire to Taris left
    on the Ebon Hawk, its turrets fought; each minigame won and lost;
    Dantooine reached, as Bastila's conversation on the Ebon Hawk takes
    the ship there.
13. **The whole game:** every planet, the Leviathan, the Star Forge and
    both endings; the difficulty levels. Gate: every area's scripts run
    with every routine they call; every planet reached by the galaxy
    map; both endings reached; the Endar Spire's fights played at each
    difficulty level (`difficultyopt.2da`).
14. **The launcher checklist and a playthrough:** every item of the
    [launcher checklist](../../../../launcher-integration.md#checklist)
    not done on the way; the game-files test's play steps; a whole
    playthrough by a person to each ending, compared with the original.
    Gate: each ending reached by a person, in `TESTING.md`'s last
    checked; every checklist item done or explained in the game's pages.

Afterwards: the 1.03 patch and the digital releases, once a copy of each
is to hand; then Knights of the Old Republic II, and Jade Empire.

### Risks

- **The rules, the AI and the menus' behaviour are compiled code**, in
  3.4 MB of code with no symbols, where most calls to Windows and its
  libraries (about 1,635) are hidden and 20 KB is encrypted. They're the
  largest part of the work, and the likeliest to differ from the
  original.
- **The original has to be seen running,** for timings, rolls and feel.
  The retail copy needs its Play Disc in a drive and a Windows that
  still runs SecuROM; without them, recordings only, and more stays in
  `UNCONFIRMED.md`.
- **No save made by the original is to hand.** The install has none.
  Until the original runs, the save format comes from the program and
  published pages only.
- **The engine is large.** 465 routines are called, 84 menu layouts, 117
  areas and three minigames: guessed at 90,000 to 150,000 lines, two or
  three times The Fallen's.
- **Drawing is shared code.** What phase 5 adds must leave the other
  engines' pictures as they are. The original drew differently on
  NVIDIA's and ATI's cards, and on neither has a picture been taken yet.
- **Two pieces this plan needs are on unmerged branches:** reading
  cabinets inside disc images (the Battlefront engine's branch), and
  draws of several textures with bump maps (a branch of the shared 3D
  code's). They're used once merged, not copied.
- **Other releases differ.** The 1.03 patch and the digital releases
  change the program and some data; only 1.0 is planned for until
  another is to hand.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `odyssey`, in the family layout, with this game as `kotor` | Odyssey is the engine's published name, and Knights of the Old Republic II uses it too (Wikipedia); most sources say Jade Empire does *(published)* |
| December 2026 | The game's code in a `kotor` folder of the engine's, not `games/kotor` | `games/` folders are ignored by git outside `docs/` |
| December 2026 | The containers and tables (the key and BIF, ERF, RIM, GFF, 2DA, the string table) read by the engine's own code; their pages, like every other, in this game's folder until another game's files are checked | BioWare documents most of them for Aurora, which Odyssey grew from *(published)*. So the code is the family's; but they were checked on this game's files alone, and the standard keeps such pages in the game's folder |
| December 2026 | Reimplement the game natively, rather than host its program | Hosting would mean running or defeating SecuROM. To draw as on the cards BioWare supported, it would also need NVIDIA's or ATI's programmable extensions, which the emulator lacks; without them the game takes a plain path that may never have shipped *(guessed)*. And it asks for a 1 GHz processor (its readme), several times what any hosted game has *(inferred)*. The rules' tables, the scripts, the conversations and the menus' layouts are data, so a native engine has much to go on |
| December 2026 | Read the program only as it lies in its file | See [the program](#the-program-and-its-copy-protection) |
| December 2026 | A digital release with no copy protection (GOG's; Steam's if it has no wrapper of its own) may be recognised and its program read too, once a copy is to hand; it isn't hosted | GOG's calls are probably not hidden *(inferred)*. Whether Steam's are isn't known. So it may say more than the retail program; but hosting it would serve only that release, and the native engine plays every release from its files |
| December 2026 | Run the game's own scripts, with no rule of theirs rewritten in C++; the NCS machine is Reluva's own | They hold the game's rules; every other NCS machine is another project's code, which isn't used, and the sources shipped beside the scripts check Reluva's |
| December 2026 | Saves in the game's own format | A save made by the original can then be loaded to check a state, as The Fallen's are |
| December 2026 | No CD check | The Play Disc check is SecuROM's; the game reads nothing else from the CDs |
| December 2026 | `launcher.exe`, `swconfig.exe` and `swupdate.exe` aren't run; `swkotor.ini` is kept in the save folder | As LEGO Island's `CONFIG.EXE`; the patcher would change the user's files; what the game writes goes under the save folder, so Backup and Restore takes it |
| December 2026 | Full screen and V-Sync are the launcher's, written into `swkotor.ini` as the game starts. The window is the launcher's too, and the game's own resolution sets only the size it draws at. The launcher's master volume goes on the mixer, over the game's four volumes; the game's own options change the rest | The display and sound settings are the backend's for every game ([launcher integration](../../../../launcher-integration.md#display-mouse-sound-and-screenshots)); `swkotor.ini` has no master volume of its own; `KNOWN_DIFFERENCES.md` will say which of the game's options differ |
| December 2026 | Sources as [Sources that may be used](#sources-that-may-be-used) says; none of the decompilations, nor any reimplementation's code | CONTRIBUTING.md, and the Jedi Knight and LEGO Island decisions on decompilations |
| December 2026 | A resource is named `<resref>.<extension>` in every archive, `<resref>.<number>` for a type the program's table has no extension for, matched with case ignored | So the archives are `Archive`s, as the other engines' are; the number keeps two unknown types apart, and an extension of digits reads back as its number |
| December 2026 | GFF written in one layout, the walk down the tree that 9,891 of the game's 11,136 files use, not each file's own | The engine needs the tree, not the layout; the rest differ only in their numbering, where their indices lie, or gaps, and read back as the same tree. The program's own order, for its saves, is still to be found |
| December 2026 | The GFF reader turns away a struct or field reached twice, data shared between fields, and nesting deeper than 1,024 | No file of the game has any of them; a shared struct would be copied, a cycle would never end, shared data would let a file of a megabyte have the reader copy gigabytes, and the tree is read, written and freed by recursion |
| December 2026 | The text 2DA form read as the program's loader reads it, by BioWare's document where the loader doesn't settle it | The program's check and loader take it (0x41d410, 0x4140a0), and a modder's table may be in it; none of the game's is, so only unit tests try it |
| December 2026 | A module's own RIM read from `modules/`, at the place the game's copy in `currentgame/` has, and nothing copied | It's the same file in the same place in the order; copying would write into the install, or need a copy for each save. [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice) says so |
| December 2026 | Until Reluva recognises the game, the game-files test names the release by `chitin.key`'s MD5 | Detection is phase 3's, and the records need a release's name before then |
| December 2026 | From phase 3, the game-files test names the release as detection does | As the other engines' tests do |
| December 2026 | The import reads the CDs' files only until the Battlefront branch's image reader is merged; it isn't copied here | The plan uses unmerged pieces once merged, never copied. Copying the CDs' files out of their images is a step the player can take now |
| December 2026 | Other releases are recognised by their files' names, as an unknown release, and the 1.03 patch is named as one Reluva can't add | No copy of any is to hand; the same three files are taken to be there ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)) |
| December 2026 | One DXT decoder in `src/image/`, which TPC and the Direct3D stand-in use; the Unreal engine's left as it is | TPC needed one, and two copies of the same blocks is one too many; the Unreal engine's reads its own textures' layout as it goes, and changing it would change its tested pictures for nothing |
| December 2026 | Of a keyword written twice in a TXI, the last is taken | Which the program takes isn't traced; no texture's two lines differ in what the viewer uses *(guessed)* |
| December 2026 | The data viewer plays a supermodel's animation by matching nodes by name | A supermodel numbers its own nodes, not the model's ([mdl.md](formats/mdl.md#animations)) |
| December 2026 | The viewer's creatures are drawn with `appearance.2da`'s model for their body variation, the head from `heads.2da` on `headhook`, facing their orientation's way, playing `pause1` | How the game picks a creature's body and head and turns it isn't traced; it's enough to see an area by *(guessed)* |
| December 2026 | The viewer draws every face from both sides, and skins on the processor | The game's culling isn't traced; phase 5 draws as the game does, and the viewer only has to show what's there |
| December 2026 | The gate's area check (`odyssey areas`) loads every area through the page's own code, with a renderer that only counts | So the game-files test needs no window or graphics card, and checks what the page shows |
| December 2026 | The renderer's cube maps, their reflection and lightmapped shaded draws are on `common/gfx3d-odyssey`, made on top of `common/gfx3d-shading` | Bumpy-shiny textures need the shading branch's normal maps; stacked, it's merged after that branch, and nothing is copied ([drawing.md](systems/drawing.md)) |
| December 2026 | Skins stay on the processor, though the game does them on the card | The renderer replaces a mesh's vertices already (`setMeshVertices`); four weights a vertex as the game's programs take them give the same places either way ([drawing.md](systems/drawing.md#the-gpu-programs)) |
| December 2026 | The gate's pictures of the original are screenshots a person takes of the running game, at places the viewer's pictures are taken from too | The original can't run here (SecuROM and the Play Disc); the screenshots are compared with, not committed |
