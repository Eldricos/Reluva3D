# The Mystery of the Mummy: plan

## Goal

The English Windows release, found in an installed folder or imported
from its CD, played from its own files as the original plays: the logos
and intro, the main menu and its load, save and options screens, the five
levels with their puzzles, inventory, letters and notes, movies, sound and
music, saving and loading, and the credits.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, these pages, the plan.
2. **Detection and import** (done, [systems/game-files.md](systems/game-files.md)): `kVariants` for the English release,
   keyed on `game.exe` and the top folder's `Script.lst`; *Import Game...*
   copying the CD's game folder, which holds the game as loose files (its
   installer, `SHSetup.exe`, only copies them). Other Phoenix VR folders
   found by their files, as "(unknown release)".
3. **The plain readers and a data viewer** (done, [script.md](formats/script.md), [tst.md](formats/tst.md), [text.md](formats/text.md), [tga-wav.md](formats/tga-wav.md); the viewer in `src/engines/phoenixvr/pages/`): the Targa pictures (24- and
   32-bit), the WAV sounds, the hot spot files (`.tst`), the text files
   (`data/EN/*.txt`) and a parser for the scripts (`.lst`) that reads
   every one in the game without an error; `reluva-tool phoenixvr`
   commands to list and dump them; viewer pages for each.
4. **4X Movie** (`.4xm`) (done, [4xm.md](formats/4xm.md)): a shared decoder in `src/video/`, with a page
   in `docs/common/video/`, for its intra, predicted and pieced frames
   and its ADPCM sound, checked on all 36 of the game's movies against
   `game.exe`'s own decoders run under an emulator.
5. **The VR pictures** (`.vr`) (done ahead of 4, [vr.md](formats/vr.md)): stills (`STPC`) and panoramas (`STWP`),
   coded by 4X's own DCT codec, worked out from the files and from
   `game.exe`'s decoder. The gate: every `.vr` decodes, and a panorama
   looks right in the viewer.
6. **The panorama view** (in progress: drawn as the game's software drawer draws it, pixel for pixel, its filter too, and looked round with the pointer's three modes, [panorama.md](systems/panorama.md), the game's own pointers drawn over it, [pointers.md](systems/pointers.md)): a warp drawn as the original draws it, looked
   around with the mouse, its hot spots under the pointer, the game's
   own pointers.
7. **The script interpreter** (in progress: values, conditions, the counting commands, when a test runs, level 1 walked warp to warp, and the sprites, their `[stest]`s, `Event` and the picture's animations ([sprites.md](systems/sprites.md)), the messages and their voices ([messages.md](systems/messages.md)), the sounds and music ([sound.md](systems/sound.md)), the inventory and its panels ([inventory.md](systems/inventory.md)), the movies ([movies.md](systems/movies.md)), the notebook and the menus, their buttons' pictures, tips, boxes that ask and the filter's slider ([notebook.md](systems/notebook.md), [menus.md](systems/menus.md)), [interpreter.md](systems/interpreter.md)): variables, conditions, the blocks run on
   entering, leaving and clicking, and the commands the game uses;
   inventory, sprites, sounds, music, movies, messages; the menus.
8. **Saves and the whole game**: saving and loading (in progress: the
   file read and written whole, the context, the menus, a load into its
   level; [saves.md](systems/saves.md), [save.md](formats/save.md); the
   puzzles, the gauge and the timers, [puzzles.md](systems/puzzles.md),
   [timers.md](systems/timers.md); the special items,
   [items.md](systems/items.md); level 5's picture grid,
   [puzzles.md](systems/puzzles.md#the-griddlers); level 4's letters' board,
   [puzzles.md](systems/puzzles.md#the-letters-board)), the five levels
   played through (all five played to the game's end without a window, by
   [TESTING.md](TESTING.md#a-playthrough-by-hand)'s moves, and in the
   window from a new game to the credits by the same moves) and checked against recordings of the original, by the
   checklist in [TESTING.md](TESTING.md#a-playthrough-by-hand) (in
   progress: the screens, close-ups, menus, messages' times and movies'
   rates compared, the recordings being of another release; each
   level's first view on the recordings' at the game's zoom; the sounds
   compared, their delays the recording's own); the clicks taken as the
   game takes them; the
   game-files test (done: [TESTING.md](TESTING.md#the-game-files-test)).
9. **Other Phoenix VR games**, as copies are available to check.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | A native engine, not the game's program hosted in the x86 interpreter | The game is in its plain-text scripts; `game.exe` is a small player of them (456 KB of code). Hosting it would first need an OpenGL stand-in, which Reluva doesn't have, for little gain |
| December 2026 | An engine for a family of games, `phoenixvr`, with this game as `shmummy` | `game.exe` names its engine "Phoenix VR 1.8p - (c) 2002 4X Technologies", middleware that ran several other adventures of its time ([README.md](../../README.md#games)) |
| December 2026 | ScummVM's PhoenixVR engine, OpenFVR and FFmpeg's 4X Movie decoder: their written notes (wiki pages, format descriptions) may be read as published sources, every fact checked against the game's files; their source code isn't read | CONTRIBUTING.md allows public write-ups. Reading another project's reconstruction of the code and writing it again would be translating it, the line LEGO Island's engine drew with its decompilation |
| December 2026 | The English release first | It's the copy at hand; others once a copy is checked |
