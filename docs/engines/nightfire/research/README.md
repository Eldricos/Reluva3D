# James Bond 007: Nightfire: research notes

Working notes, kept as they were written: they don't follow the page
templates, and they may hold guesses since settled or corrected. What the
engine relies on goes on its pages in `formats/` and `systems/` as they
are written, each with its source. How the notes were made is in
[REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md), and the scripts that
made their counts are in
[tools/nightfire-re/](../../../../tools/nightfire-re/README.md).

They come from a retail 1.0 English install, an image of each disc and
both discs' descriptors: the plain modules read in their disassembly, and every
file of each kind surveyed. **Nothing of the game had been run** when
they were written, but for [launcher.md](launcher.md), which also
reads the demo's own launcher and says what the retail modules did in
Reluva's emulator, and [texture-blocks.md](texture-blocks.md), checked
against the routines as they ran there; no installer was run, and nothing under Windows.
The notes rest on no more
of `Bond.exe`, which SafeDisc wraps, than its PE headers, its icon, its
`.rdata` and its import table, which lies in `stxt371` and is read there
only as far as its descriptors, thunks and names; nothing else of
`stxt371` and nothing of `stxt774`. SafeDisc's own files are known by
name, size and hash only.

**Addresses** are virtual addresses at each module's preferred base:

| Module | Base |
|---|---|
| `client.dll` | 0x41000000 |
| `game.dll` | 0x42000000 |
| `engine.dll` | 0x43000000 |
| `RenderD3D.dll` | 0x44000000 |
| `GUI.dll` | 0x45000000 |
| `Platform.dll`, `Streams.dll`, `Audio.dll` and the other small DLLs | 0x10000000 each |
| `Bond.exe` | 0x400000; in its `.rdata`, address = 0x400000 + file offset |

A note says which module an address is in when it isn't plain from the
context.

**Confidence** uses the standard's words. *From the code*: read in a
module's code. *Inferred*: only a string or constant was found, or it
follows from other facts. *Confirmed*: checked on every retail file of the
kind (every map, every PNG, and so on). *Guessed* and *published* as the
standard has them. *Seen running*: in Reluva's emulator (launcher.md
and texture-blocks.md only).

Names come from the modules' own exports, RTTI and strings, or are the
notes' own words; no name or layout is taken from any SDK or other
engine's source.

| File | Contents |
|---|---|
| [launcher.md](launcher.md) | The demo's launcher, step by step: the memory bank, the renderer opened, the window, the engine's and the GUI's host blocks, the `+` commands, the frame loop; the retail renderer where it differs; what running a map showed, the CD key gating single player |
| [modules.md](modules.md) | The modules and who loads whom; what `Bond.exe`'s `.rdata` shows; `Sys_EngineAPI`'s entries, the engine's start and its host block; the game, client, renderer, GUI and audio interfaces; where the engine writes; versions and protection |
| [archive.md](archive.md) | `bond/assets.007`: where the engine opens it, its layout, compression, names and lookup, and what it holds |
| [bsp.md](bsp.md) | The BSP version 42 maps: header, lumps and records, the lightmap size rule, visibility, the entity lump, and what the maps name |
| [formats.md](formats.md) | Every other format: models (what is known), PNG, sprites, materials and shaders, sounds and lip-sync marks, music, the text files, node graphs and waypoints, movies |
| [emulator-imports.md](emulator-imports.md) | Every import checked against Reluva's x86 stand-ins, and what else the game needs of the emulator |
| [texture-blocks.md](texture-blocks.md) | The renderer's two routines that fit a block's alphas and colours as it compresses its textures: their arguments, how they work, what they leave, the native stand-ins and how they were checked |
| [discs-and-install.md](discs-and-install.md) | The install's parts, the signatures, the discs' descriptors and file systems, later releases |
