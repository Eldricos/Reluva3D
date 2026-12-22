# Scooby-Doo! Jinx at the Sphinx: plan

## Goal

The English GSP CD, imported from the CD and played from its own files,
as the original plays it: the logos and intro, signing in, the main menu,
every location, the puzzles, the inventory and diary, the suspects and
clues, saving and loading, the ending and the credits.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, in the family layout
   ([DOCUMENTATION_STANDARD.md](../../../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)),
   these pages, the plan, and a first look at the CD's files
   ([research/files.md](research/files.md)).
2. **Detection and import** (done): `kVariants` keyed on `Scooby.exe` and
   `Mummy.mms`. *Add Game...* on an install or on the CD. *Import
   Game...* from the CD, or an image of it, into one folder: the `Jinx`
   folder, plus the CD root's resource files and logos, so the game runs
   with no CD ([systems/game-files.md](systems/game-files.md)).
3. **Readers and the data viewer** (done: the resource files'
   header and tables, the pictures unpacked and drawn, the scripts'
   classes, entries and animations, the sounds' entries and lips, their
   SoundBytes and EPAC samples ([formats/epac.md](formats/epac.md)), the
   films' frames and sound, and a scene
   drawn and played from them with its sequences,
   [formats/mmfw.md](formats/mmfw.md), a page for each kind's table and
   entries ([mmp.md](formats/mmp.md), [mma.md](formats/mma.md),
   [mmf.md](formats/mmf.md), [mms.md](formats/mms.md)),
   [systems/scripts.md](systems/scripts.md#running-a-sequence); the
   viewer's pages, [README.md](README.md#using-it)): one reader for the MMFW resource
   file, shared by its four kinds (the header, the offsets, the names,
   the checksum), then what each kind holds. For pictures, the palette
   and the compressed pixels. For sounds, raw and compressed samples. For
   films, the `.flm` frames. For scripts, the object store and its
   classes. Each gets a page in `formats/`, worked out from the files
   (sizes, tables, entries compared) and, where that isn't enough, from
   `Scooby.exe`'s own reading code, with addresses. `reluva-tool
   scoobydoo` commands list, extract and dump them. A `reluva-viewer`
   page shows pictures, plays sounds and films, and browses the scripts'
   objects.
4. **A hosted spike, with a gate** (the gate met: the logos, the title
   and the Sign In screen drawn, [systems/running.md](systems/running.md)): `Scooby.exe`
   runs in the x86 interpreter, and `reluva-tool scoobydoo run` says how
   far it gets. The Windows stand-ins it lacks are added to the shared
   code. Gate: the title screen drawn at the game's own speed.
5. **Pictures, sound, movies and input** (done,
   [systems/running.md](systems/running.md#playing-it)): GDI and
   `DrawDib` frames shown by the `System`, with palettes. The game's
   cursor through `System::setMouseCursor`. DirectSound on the mixer.
   `MCIWnd`'s AVI playback, with a Microsoft Video 1 decoder in
   `src/video/` ([mciwnd.md](../../../../common/x86/mciwnd.md),
   [msvideo1.md](../../../../common/video/msvideo1.md)). Mouse and keys.
   Done: the program's windows shown, the mouse and keys passed on, its
   sound and films played through the mixer. The game draws its own
   pointer into its pictures, over the toolbar too, and sets no Windows
   cursor, so the host's pointer is hidden while it plays. Palettes
   aren't needed: it asks for 32 bits, and uses one only below 16. The
   speech plays clearly enough for a speech-to-text program to write it
   down, and a person listening to it heard nothing wrong.
6. **The CD check, settings and saves** (done): the CD check met
   by the imported files, `Scooby.ini`, the save folder, and the game's
   choices as the engine's settings. Done: the CD found by its label,
   the save folder (My Documents, from `SHGetFolderPathA`), and a game
   saved at its quit and loaded back
   ([systems/running.md](systems/running.md#the-first-scene-and-a-game-saved-and-loaded)).
   Then `Scooby.ini`, a file of the developers' choices, read and given
   from the launcher's settings (the culprit; where to start, in
   developer builds); the Sound screen's volumes found to be kept in
   each player's save and to reach DirectSound; and the saves' layout
   read, with what their flags and variables hold: the flags are the
   scripts', numbered the same ([formats/sav.md](formats/sav.md)), each
   traced to what sets it (one, 53, set by nothing), and the marked
   flagstone's numbers matched with the maps and flagstones.
7. **A full playthrough** (done at all three levels, and the game-files
   test's runs),
   by a checklist in [TESTING.md](TESTING.md),
   checked against recordings of the original. A game-files test runs
   scripted routes.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `scoobydoo`, in the family layout, with this game as `jinx` | The three Scooby-Doo mysteries were sold as one series (*Scooby-Doo! Mystery Adventures*). `Scooby.exe`'s build path (`C:\Projects\SCOOBY\mummy\Mmfw\`) suggests a Scooby project with a framework shared between games. Pages stay in this folder until another game is found to share them. A game that turns out not to be MMFW goes to an engine of its own |
| December 2026 | Run the game's own code in the x86 interpreter, as LEGO Island and Ultimate Yahtzee do, after a gate (phase 4) | The game is 2D, drawn with GDI and `DrawDib`, and needs few stand-ins: those it lacks are shared code, written from Microsoft's published documentation. Rewriting the framework natively would take far longer, and hosting plays as the original does by construction. The readers of phase 3 are needed either way and keep a native engine possible |
| December 2026 | The formats worked out from the game's files and `Scooby.exe` alone | No public write-up of MMFW's files was found. Anything published later is read only as a reference, each fact checked against the files ([CONTRIBUTING.md](../../../../../CONTRIBUTING.md)) |
| December 2026 | An import keeps the game's files at the top of its folder, and the CD root's in `cd/` | The game reads both its install and its CD, which the hosted program needs as two places, the CD a drive of its own. One folder with both would hide which file the game took from where |
| December 2026 | The game's folder is drive C:, with the program at its root, and the CD drive D: | The program asks for no folder of its own: it finds its files by searching the drives, and its CD by its label. Drives (`addDrive`) give it folders, labels and writes kept apart, as Jedi Knight's and Ultimate Yahtzee's hosts have |
| December 2026 | The CD's DirectX, QuickTime and Acrobat setups, `Smackw32.dll`, `BINKW32.DLL`, `Play.exe` and the installer aren't imported or run | `Scooby.exe` doesn't use them ([research/files.md](research/files.md)). Reluva stands in for DirectX itself, and the launcher replaces the autorun menu |
