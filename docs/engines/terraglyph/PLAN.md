# TerraGlyph: plan

## Goal

The English GSP CD of Scooby-Doo! Phantom of the Knight, imported from
the CD and played from its own files, as the original plays it, from its
logos to its ending.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, these pages, and a first
   look at the CD's files and the program.
2. **Detection and import** (done): `kVariants` keyed on `Scooby.exe`
   and `object.ini`; *Import Game...* from the CD, its image or an
   install with the CD ([systems/game-files.md](systems/game-files.md)).
3. **The program hosted** (next): `Scooby.exe` run in the x86
   interpreter, with Bink's own library loaded beside it and `cd/` as its
   CD drive. The x86 host lacks stand-ins for 35 of the functions it
   imports (printing, the input method, fonts' metrics, locales, icons,
   `WritePrivateProfileStringA`, `ShellExecuteA`) and 6 of Bink's
   library's (`waveOutPause`, `waveOutRestart`, `GetPixel`, `SetPixel`,
   `GetClassLongA`, `UnregisterClassA`).
4. **The launcher's checklist**: every item of
   [launcher-integration.md](../../launcher-integration.md#checklist)
   done or explained.
5. **The formats**: the `.dat` files, the art file, `object.ini` and the
   strings, each with a page in `formats/`, for a data viewer.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-23 | A new engine, `terraglyph`, not a second game in `scoobydoo` | The program shares nothing with Jinx at the Sphinx's MMFW but the series; engines are named for what they rebuild, and this one names TerraGlyph as its maker |
| 2026-12-23 | The game's id is `phantom` | Short, like `jinx`, from the game's own name and its CD's marker file |
| 2026-12-23 | Hosted, as Jinx is | The program is a Win32 one on DirectDraw, DirectSound, DirectInput and Bink, all of which the x86 host has or can load |
