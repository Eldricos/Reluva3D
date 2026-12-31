# Torque Game Builder and Majesty Manor: plan

A plan to review before the engine is started. Phase 1 moves this page to
the game's own folder as its `PLAN.md`
([DOCUMENTATION_STANDARD.md](DOCUMENTATION_STANDARD.md#an-engines-folder)),
and moves each fact below to a page of its own, with its source.

## Goal

*G.H.O.S.T. Hunters: The Haunting of Majesty Manor* (Aisle 5 Games,
eGames, 2007, Windows, one CD), imported from its CD and played from its
own files as the original plays it: the logos and letters, naming an
investigator, the 15 days of rooms to search, the hints, timer and
batteries, the suspects, the attic, the bonus rounds, saving, the ending
and the credits. No emulator, no Windows and nothing to install.

It runs on an engine for a family of games: other games made with Torque
Game Builder could follow on the same code.

## What the files show

Read from the CD's image, a folder it was installed to, and the original
running. Everything here is confirmed unless marked.

### The game is a Torque Game Builder title

- `GHOST Hunters.exe` (3,207,168 bytes, 2007) names itself "Torque Game
  Builder 1.1.0 (TGE 1.4.2)", and answers `v1.1.3` when a script asks for
  its version. It's GarageGames' general program for playing a project's
  scripts.
- **The game's logic is all in scripts.** 138 TorqueScript files (`.dso`)
  hold it: 94 of the game's own, and Torque's stock ones in `common/`.
  Nothing in the program has been seen to be written for this game alone,
  but for the trial check below *(inferred)*.
- **The scripts are compiled**, all in version 36 of the format. A
  prototype reads every one to its last byte: 603,070 codes, every jump,
  line and name landing on an instruction. The format has 81 operations;
  the game's scripts use 62 of them, all the scripts 67.

### What the scripts ask of the engine

Counted over the game's own scripts:

| | Used | The main ones |
|---|---|---|
| Classes | 30 | `t2dStaticSprite` (1,687 of them), `t2dImageMapDatablock` (1,649), bitmaps, buttons, text, `t2dSceneGraph`, `t2dParticleEffect`, `AudioProfile`, `FileObject`, `Cipher` |
| The engine's functions | 31 | `schedule`, `isObject`, `alxPlay`, `exec`, `getRandom`, `getWord` |
| Objects' methods | 63 | `addText`, `setVisible`, `setActive`, `setText`, `setBitmap`, `writeLine`, `readLine` |

The scripts in `common/` add more of each, mostly for a console, an
options screen and network play this game never opens. The original has
181 classes; this game needs no tile maps, animated sprites, physics,
video or network.

### The files

| Files | What | State |
|---|---|---|
| `setup.exe` | The CD's only program: an NSIS 2 installer, each file packed on its own with LZMA | Unpacked: it holds every file the game needs, 2,166 in `common/` and `ghost_hunter/` and 5 beside them. The scripts, fonts and programs are the same as an installed folder's, byte for byte; the pictures and sounds were matched by name only |
| `.dso` (138) | Compiled scripts, and the screens (`.gui.dso`) and level (`.t2d.dso`) as scripts | Read by the prototype |
| `.xpng` (1,928) | Encrypted PNG pictures: AES-256 in CBC mode, no initial vector, the key the SHA-256 of a constant in the program (0x580ba6) | All 1,928 decrypted and read |
| `.png` (31) | Torque's stock interface pictures, and two of the game's | Plain |
| `.ogg` (43) | Music and sounds, Ogg Vorbis | **None plays in Reluva's decoder** ([Risks](#risks)) |
| `.uft` (21) | Fonts: a table of glyphs and a PNG of them, for Arial, Lucida Console, Grumble and RulyRG | Seen, to be read |
| `.eff` (1) | A particle effect, the orbs | Seen, to be read |
| `.xav` | Saves: text lines, encrypted as the pictures are | The players' list decrypted |

### The original runs here

The original plays under Wine on a Linux machine with no graphics card,
from its logos into a room. That makes it a reference to test against:

- **It logs what it does** in `console.log`: each script as it loads, each
  item as it's picked.
- **It runs scripts of ours.** The game's top `main.cs` is plain text, so
  a copy of the folder with another `main.cs` runs any test and logs the
  answers. It also lists its own classes and functions, with their
  arguments.
- **What that has settled already:**
  - `getRandom` is the Park-Miller generator (multiplier 16807), a range
    taken by remainder: from seed 1, 1 to 100 gives 8, 50, 74, 59. The
    items can be picked as the original picks them.
  - Large numbers print as `1e+006`, with three digits of exponent, as the
    C library of the time did.
- **The drawing model holds.** One room, the bathroom, put together from
  its script's 84 sprites (sorted by layer, at their own positions and
  sizes) matches the original's screen: 92% of the pixels within 16 levels
  of 255. The rest is a battery the game places at random and the
  filtering of edges.

### The trial check

The scripts can end a trial after a time. The program decides by
`RegisteredVersion` (0x424e3d), which looks for a variable that a trial's
wrapper sets. Without the wrapper, as on the CD, it answers that the game
is registered. Reluva gives the same answer, so there's no protection to
get past.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template
   (`cmake/NewEngine.cmake`, engine `tgb`, "Torque Game Builder"), in the
   family layout with this game as `majestymanor`; the standard pages; the
   rows in the READMEs' tables; the facts above on their own pages.
2. **Shared readers**, each in `src/` with a page in `docs/common/` and
   unit tests on data made in code. Each is a pull request of its own, on
   a `common/` branch, as other engines can use them:
   - **LZMA and NSIS 2 installers**, beside
     [the other installers' readers](README.md#shared-common). Gate: all
     2,171 files taken out, the same as the installed folder's.
   - **AES-256 and SHA-256** in `src/common/crypto.h`, from FIPS 197 and
     FIPS 180-4, with their published test values.
   - **Ogg Vorbis with floor type 0**, from Xiph's Vorbis I
     specification. Gate: every sound decodes, and matches FFmpeg's output
     to within rounding, `thunder09.ogg` explained.
3. **Detection and import:** `kVariants` for the CD release. *Add
   Game...* on an install; *Import Game...* from the CD, its image or
   `setup.exe`, taking the game and leaving the installer's browser
   toolbar and uninstaller. Verify Game Files.
4. **Readers and the data viewer:** scripts, pictures, fonts and the
   particle effect. Commands to list a script's code, to check that every
   file reads and to list every class, function and method the scripts use
   that Reluva lacks. Viewer pages for scripts, pictures, fonts, sounds
   and rooms. Gate: every file of the game reads.
5. **The script machine:** values, variables, objects, namespaces and
   packages, `schedule`, and the string functions; the text commands
   buttons hold (`load_room(attic);`). What each operation does is read
   from the program's own interpreter and checked by test scripts run in
   both. Gate: the same test scripts log the same lines in Reluva and the
   original.
6. **The interface:** the canvas and its dialogs, bitmaps, buttons, text
   and `GuiMLTextCtrl`'s markup, lists, sliders, the text box, fades and
   cursors. Gate: from the logos to the choice of rooms, the scripts load
   in the original's order and each screen matches its screenshot.
7. **The rooms:** scenes, layers, flips, rotation, mounting, which item a
   click hits (166 have an outline), the flashlight's darkness and the
   orbs. Gate: all 19 rooms match the original's, and a click on every
   item gives the same one.
8. **The whole game:** the sounds, hints, timer, batteries, days,
   suspects, the attic, bonus rounds, saves, the ending and the credits.
   Gate: played to the credits without a window by a scripted route, and
   saves pass both ways between Reluva and the original.
9. **The launcher checklist and a playthrough:** every item of the
   [checklist](launcher-integration.md#checklist); the basic engine test
   on a small made-up game; the game-files test (`RELUVA_MAJESTYMANOR`)
   with the scripted route; a whole playthrough by a person.

### The launcher checklist, at first sight

| Item | For this game |
|---|---|
| Game details, name | Facts from the files and the ESRB's listing; the title is the screen's, not the CD label's |
| Icon | From `GHOST Hunters.exe`, which holds one |
| Verify Game Files | Every file by size and hash |
| Saves and backups | The original writes in its own folder (`savefiles`, `preferences`): Reluva sends both to the saves folder |
| Remapping controls | Mouse only, but for typing a name; the game binds no keys |
| The game's own controls | No controls menu: `kLauncherOnly` |
| Discs Needed, missing content | Not needed: the CD isn't read after installing |
| Documents | None shipped |
| Continue Game | The game saves for each player: to be offered if the scripts can be started on one, or explained |
| Pause | The original pauses itself when it loses focus, by a script: to be matched with Reluva's |
| Frame rate | Most timing is by the clock (`schedule`), but the flashlight works once a frame (`onUpdateScene`): what it does at other rates is to be tested before a range is offered |

### Risks

- **The sound.** Every `.ogg` was made by a year 2000 "Beta 3" encoder,
  with floor type 0. `third_party/stb` has only type 1 and refuses them
  all, so without a decoder of our own the game is silent. The format is
  published and FFmpeg decodes 42 of the 43 with no complaint, so the work
  is known, but it can't be left out. It reports an error in
  `thunder09.ogg`; what the original does with that one is to be heard.
- **Fonts hold only some glyphs.** A `.uft` has those the makers used.
  The original takes others from Windows' fonts, which a player's name
  could need. Reluva has TrueType drawing, but not those fonts.
- **Edges.** Matching the original to the pixel depends on how OpenGL
  filtered pictures at half pixels. Phase 7 measures it; a small
  difference would go in `KNOWN_DIFFERENCES.md`.
- **What's remembered of Torque.** Its source has been passed around for
  years, and an AI tool may have seen it. Each rule needs its own source
  before its code is written: an address in the program, a file, or a
  test script's log.
- **The family is unproven.** Only this game has been checked. Later
  versions of Torque Game Builder change the script format, so another
  game is work of its own.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | A native engine that runs the game's own scripts, not the program hosted in the x86 emulator | The game is its scripts; the program is a general player of them, and this game uses a sixth of its classes. As with `idtech3`'s QVMs and `phoenixvr`'s scripts, playing them gives the original's behaviour with nothing written in C++ for one puzzle. Hosting stays possible, as the emulator has OpenGL, but would carry 3 MB of engine for a 2D game |
| December 2026 | One engine, `tgb`, in the family layout, with this game as `majestymanor` | Named for the middleware, as `phoenixvr` and `ishell` are. Pages stay in the game's folder until another game shares them |
| December 2026 | The game's scripts in `common/` are run too | They hold the canvas's dialogs and the start-up; running them keeps the original's order |
| December 2026 | Drawn by the processor at 1024 x 768, not on the GPU | The game is about 85 flat pictures a frame at one fixed size. It then plays without a graphics driver, and each frame can be checked by its checksum. To be measured in phase 7, the darkness above all |
| December 2026 | The picture key is read from the player's own program, not written in Reluva | It's part of the game's files, and the copy that needs it has it |
| December 2026 | The Torque Game Builder and Torque Game Engine source is never read | It was sold under a licence, and the copies online are not licensed ([CONTRIBUTING.md](../CONTRIBUTING.md)). The same goes for tools and notes made from it |
| December 2026 | GarageGames' own later release, Torque 2D, under the MIT licence, and its manuals may be read for facts, never copied | As `idtech3` does with id's released source. It's a later version, so each fact is checked against this game's program before it's used, and marked *published* until then |
| December 2026 | FFmpeg and Wine are used only as programs, to check against | As in the `ishell` engine: their code isn't read |
