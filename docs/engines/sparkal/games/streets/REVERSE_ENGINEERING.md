# Streets of SimCity: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English retail CD of 1997, and an install
  made from it: [PLAN.md](PLAN.md#what-the-files-are) says what's on
  them.
- **The executable:** `Streets.exe` (3,400,192 bytes, MD5 of the whole
  file `df473d94fb4d6741628d58c251224c02`): its PE headers, import
  table, strings and the class names its run-time type information
  keeps; its disassembly where a page gives an address; and the program
  itself run in Reluva's emulator, with `SMACKW32.DLL`, whose export
  names give the functions `Streets.exe` imports from it by ordinal.
- **The readme** on the CD (`readme.txt`, "Last Minute Info: October
  21, 1997"): its command line options, and that the 3D engine is "a
  derivative of the SimCopter engine".
- **A published write-up** of SimCity 2000's city files, David Moews's
  of 1995 ([formats/sc2.md](formats/sc2.md#sources-and-checks)): as a
  guide only, no code from it or anyone's, and each fact checked
  against the CD's cities where they can show it.
- **Published notes** on SimCopter's model files, Cahoots Malone's
  "Maxis Mesh Format" ([formats/max.md](formats/max.md#sources-and-checks)):
  as a guide to what the faces' types are, each field checked against
  the CD's three files. The notes also give field names from a
  prerelease SimCopter's debugging symbols: those aren't used here, nor
  anything known only from them.

## Methods

- **The import table** (`objdump -p`) says which parts of Windows and
  DirectX the program calls, and so which stand-ins it needs.
- **Strings and class names** (`strings`): the file names the program
  opens and the names of its classes, which say how it's built; each
  string's address worked out from its place in the file and the
  program's section headers.
- **The game's files read with scripts** of one's own (Python, not part
  of Reluva) to try a layout on all of them at once, before the reader
  is written: the cities' chunks and their sizes, unpacked, on all 54.
- **Running the program** in the emulator (`reluva-tool sparkal host`):
  the files it opens and the stand-ins it calls, in order, and its
  frames written out, to see what it does and what it needs
  ([systems/hosting.md](systems/hosting.md)). A disassembly
  (`objdump -d -M intel`), with the import table's names put beside the
  calls through it by a script, is read where the run alone doesn't say.
- **Listings of the CD and an install,** every file's MD5 compared, to
  find which files the installer copies and where
  ([systems/game-files.md](systems/game-files.md#the-install-and-the-cd)).

## The tools

`reluva-tool help sparkal` lists the engine's commands
(`src/engines/sparkal/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool sparkal files <game folder>` | Every file in a game's folder, with its size |
| `reluva-tool sparkal verify <game folder>` | Verify Game Files, as the launcher runs it: each file checked whole, or each at fault |
| `reluva-tool sparkal keys <save folder> <game folder> [action=key:A+key:B]...` | The Controls page's keys in the game's `input.cfg`, as sync reads them; and setting them as sync does ([formats/input-cfg.md](formats/input-cfg.md)) |
| `reluva-tool sparkal city <file.sc2>` | A city's chunks, heights, water and labels; given a folder, every city in it, and whether each reads |
| `reluva-tool sparkal host <game folder> [-seconds N] [-files] [-calls] [-trace count] [-shots folder] [-every frames] [-args "..."] [-save folder] [-input "s:what,..."] [-after frames] [-choose name]... [-wav file] [-hold seconds]...` | Runs `Streets.exe` in the emulator: the modules, what nothing stands in for, where it stopped and why; the files it opens, the stand-ins it calls, its frames as PNGs; keys and clicks at their times, the file dialogs' answers, and its sound recorded; held for 2 seconds at each `-hold`, as by the launcher's pause, with the frames shown meanwhile ([systems/playing.md](systems/playing.md#in-reluva)) |
| `reluva-tool sparkal font <file.DEF>` | A bitmap font's keys and its characters' rectangles |
| `reluva-tool sparkal miff <file.scn or file.car>` | A MIFF file's chunks, and a scenario's or a car's fields as read |
| `reluva-tool sparkal models <file.MAX>` | A model file's models (number, names, points, faces), and its faces by type |
| `reluva-tool sparkal textures <file.BMP> [<model file.MAX> <folder>]` | A texture file's pictures; with a model file's palette, each written as a PNG |
| `reluva-tool sparkal tiles <TILES.DB> [<WINSCURK.EXE> <folder>]` | SCURK's tiles: each one's number, size and rows; with WinSCURK's palette, each written as a PNG |

## Working files not included

<!-- What the notes mention but the repository leaves out (disassembly
dumps, extracted assets), and how to make each again from your own copy. -->
