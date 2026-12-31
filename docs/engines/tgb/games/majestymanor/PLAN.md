# The Haunting of Majesty Manor: plan

What's known of the game is on [its pages](README.md#this-folder); this
page is what to do with it, and in what order.

## Goal

*G.H.O.S.T. Hunters: The Haunting of Majesty Manor* (Aisle 5 Games,
eGames, 2007, Windows, one CD), imported from its CD and played from its
own files as the original plays it: the logos and letters, naming an
investigator, the 15 days of rooms to search, the hints, timer and
batteries, the suspects, the attic, the bonus rounds, saving, the ending
and the credits. No emulator, no Windows and nothing to install.

It runs on [an engine](../../README.md) for a family of games: other games
made with Torque Game Builder could follow on the same code.

The game's logic is all in compiled scripts ([dso.md](formats/dso.md)),
which a general program plays. Reluva plays them in that program's place.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, in the layout for a family
   of games; the standard pages, and what's known of the game on pages of
   its own.
2. **Shared readers** (done), each in `src/` with a page in
   `docs/common/` and unit tests on data made in code. Each is on a
   `common/` branch of its own, as other engines can use them, and is
   merged here.
   - **LZMA and NSIS 2 installers** (`common/nsis-installer`), beside
     [the other installers' readers](../../../../README.md#shared-common).
     All 2,171 files come out as 7-Zip's do
     ([setup.md](formats/setup.md#sources-and-checks)).
   - **AES-256 and SHA-256** (`common/aes-sha256`) in
     `src/common/crypto.h`, from FIPS 197 and FIPS 180-4, with their
     published test values. All 1,928 pictures decrypt.
   - **Ogg Vorbis with floor type 0** (`common/vorbis-floor0`), from
     Xiph's Vorbis I specification. All 43 sounds decode, as Xiph's own
     decoder has them
     ([sound.md](systems/sound.md#sources-and-checks)).
3. **Detection and import** (done): the CD release recognised; *Add
   Game...* on an install; *Import Game...* from the CD, a copy or its
   image, taking the game and leaving the installer's browser toolbar and
   uninstaller; Verify Game Files, on every file
   ([setup.md](formats/setup.md#in-reluva)).
4. **Readers and the data viewer** (done): scripts, pictures, fonts and the
   particle effect; commands to list a script's code, to read every file,
   and to list what the scripts use of the program; and
   [viewer pages](../../README.md#the-data-viewer) for rooms, pictures,
   fonts, sounds and scripts. Every file of the game reads.
5. **The script machine** (done): values, variables, objects, namespaces and
   packages, `schedule`, and the string functions; and a compiler for
   scripts that are text, which `main.cs`, the settings, the buttons'
   commands and our own test scripts all need
   ([scripts.md](systems/scripts.md)). The same test scripts log the same
   lines in Reluva and the original, but for
   [what's known to differ](KNOWN_DIFFERENCES.md).
6. **The interface** (done): the canvas and its dialogs, bitmaps, buttons,
   text and `GuiMLTextCtrl`'s markup, lists, sliders, the text box, fades
   and cursors ([interface.md](systems/interface.md)). From the logos to
   the choice of rooms, the scripts load in the original's order and each
   screen matches its screenshot.
7. **The rooms** (done): scenes, layers, flips, rotation, mounting, which
   item a click hits, the flashlight's darkness and the orbs
   ([rooms.md](systems/rooms.md)). All 19 rooms match the original's, and
   a click on every item gives the same one. A room can be entered and its
   things found.
8. **The whole game** (done): the sounds, hints, timer, batteries, days,
   suspects, the attic, bonus rounds, saves, the ending and the credits
   ([days.md](systems/days.md), [sound.md](systems/sound.md)). A script
   plays it to the credits without a window, in 20 seconds. Played whole
   in both, the screens say the same, and
   [saves](formats/xav.md#sources-and-checks) pass both ways.
9. **The launcher checklist and a playthrough** (next): every item of the
   [checklist](../../../../launcher-integration.md#checklist); the basic engine test
   on a small made-up game; the game-files test (`RELUVA_MAJESTYMANOR`)
   with the scripted route; a whole playthrough by a person.

### The launcher checklist, at first sight

| Item | For this game |
|---|---|
| Game details, name | Done: facts from the files and the ESRB's listing; the title is the screen's, not the CD label's |
| Icon | Done: from `GHOST Hunters.exe`, which holds one |
| Verify Game Files | Done: every file by its size and CRC-32 |
| Saves and backups | The original writes in its own folder (`savefiles`, `preferences`): Reluva sends both to the saves folder |
| Remapping controls | Mouse only, but for typing a name; the game binds no keys |
| The game's own controls | No controls menu: `kLauncherOnly` |
| Discs Needed, missing content | Not needed: the CD isn't read after installing |
| Documents | None shipped |
| Continue Game | The game saves for each player: to be offered if the scripts can be started on one, or explained |
| Pause | The original pauses itself when it loses focus, by a script: to be matched with Reluva's |
| Frame rate | The scripts' timing is by the clock (`schedule`), and the one that runs each frame only moves the flashlight to the pointer: a range to be tested in phase 9 |

### Risks

- **Fonts hold only some letters** ([uft.md](formats/uft.md#overview)). A
  player's name could need others. Reluva has TrueType drawing, but not
  the fonts the game asks Windows for.
- **Edges.** Matching the original to the pixel depends on how OpenGL
  filtered pictures at half pixels. On another graphics card than the one
  measured, the original's may be a level or two off
  ([rooms.md](systems/rooms.md#sources-and-checks)).
- **What's remembered of Torque.** Its source has been passed around for
  years, and an AI tool may have seen it. Each rule needs its own source
  before its code is written: an address in the program, a file, or a
  test script's log.
- **The family is unproven.** Only this game has been checked. Later
  versions of Torque Game Builder may have another script format, so
  another game is work of its own.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | A native engine that runs the game's own scripts, not the program hosted in the x86 emulator | The game is its scripts; the program is a general player of them, and this game uses a sixth of its classes. As with `idtech3`'s QVMs and `phoenixvr`'s scripts, playing them gives the original's behaviour with nothing written in C++ for one puzzle. Hosting stays possible, as the emulator has OpenGL, but would carry 3 MB of engine for a 2D game |
| December 2026 | One engine, `tgb`, in the family layout, with this game as `majestymanor` | Named for the middleware, as `phoenixvr` and `ishell` are. Pages stay in the game's folder until another game shares them |
| December 2026 | The game's scripts in `common/` are run too | They hold the canvas's dialogs and the start-up; running them keeps the original's order |
| December 2026 | Drawn by the processor at 1024 x 768, not on the GPU | The game is about 85 flat pictures a frame at one fixed size. It then plays without a graphics driver, and each frame can be checked by its checksum. A room takes about 10 ms a frame |
| December 2026 | The picture key is read from the player's own program, not written in Reluva | It's part of the game's files, and the copy that needs it has it |
| December 2026 | The Torque Game Builder and Torque Game Engine source is never read | It was sold under a licence, and the copies online are not licensed ([CONTRIBUTING.md](../../../../../CONTRIBUTING.md)). The same goes for tools and notes made from it |
| December 2026 | GarageGames' own later release, Torque 2D, under the MIT licence, and its manuals may be read for facts, never copied | As `idtech3` does with id's released source. It's a later version, so each fact is checked against this game's program before it's used, and marked *published* until then |
| December 2026 | FFmpeg and Wine are used only as programs, to check against | As in the `ishell` engine: their code isn't read |
| December 2026 | Names for the program's parts are our own, taken from what each was read to do | Those that come to mind for Torque's may be from its source. Only names in the game's files or its program are used as they are |
| December 2026 | Text scripts are compiled into the operations that the compiled ones hold, and one machine runs both | `main.cs` has functions, a package and `switch$`, more than reading it a line at a time can do. Our test scripts then run in Reluva as in the original |
