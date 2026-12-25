# LEGO Island: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English 1.0 CD and a full install made from
  it by the game's own installer.
- **The executables:** `ISLE.EXE` and `LEGO1.DLL`, their headers, import
  and export tables and version resources. `LEGO1.DLL` exports its classes
  by their C++ names, which these pages use.
- **Published write-ups:** the [legoisland.org wiki](https://legoisland.org/wiki/)
  (the SI format, the releases, and what `WORLD.WDB` holds, without its
  layout) and the notes of the SI editor
  [SIEdit](https://github.com/itsmattkc/SIEdit), for file layouts only:
  each fact is checked against the game's files before it's used. The
  public decompilation of the game's code isn't read
  ([PLAN.md](PLAN.md#decisions)).

## Methods

- **The executables' tables** read with a PE reader (Python's `pefile`):
  which DLLs and functions the game calls, which tells the stand-ins it
  needs.
- **The game's own code, run:** `reluva-tool legoisland run` shows how far
  it gets, the calls it makes and where it stops; where it stops on its
  own fault, `reluva-tool pe-disasm` shows `LEGO1.DLL`'s code there and
  `run -at` the registers and text when it gets there, to find what it
  was looking for.
- **File layouts** worked out by reading every record of a kind side by
  side with short scripts, tabulating the values each field takes, and
  comparing a file with its source where one is known (`JUKEBOXW.SS`, on
  the wiki). A reader is then written in Reluva, run over every file on
  the CD, and its counts compared with the script's.
- **Media checked** by rebuilding each as a standard file and checking it
  against its own format's rules (a WAV's length, a FLIC's frames, a
  Smacker file's frame sizes).
- **Animations checked by playing them** in the data viewer: a wrong
  order of move and turn, a wrong reading of a turn's quaternion, a
  wrong actor for a node, each breaks a scene apart (a character's arms
  off its body, a donut stack in the air), and a camera read wrongly
  looks at nothing.
- **A layout without a source script** (`WORLD.WDB`) taken as known once
  every offset the file gives is met exactly: each ROI's end, each
  part's and model's textures, each part's and model's size. Meanings
  then from how the values fall (which materials have which values) and
  from drawing the models: a wrong reading of the points, the
  placements or the texture coordinates shows at once.

## The tools

`reluva-tool help legoisland` lists the engine's commands
(`src/engines/legoisland/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool legoisland files <game folder>` | Every file in a game's folder, with its size |
| `reluva-tool legoisland si-info <file.si>` | An SI file's header, and how many objects and chunks it has |
| `reluva-tool legoisland si-list <file.si>` | Its objects, as a tree |
| `reluva-tool legoisland si-chunks <file.si> <object id>` | One object's chunks |
| `reluva-tool legoisland si-extract <file.si> <out folder> [object id]` | Its media and 3D objects as the files they were made from |
| `reluva-tool legoisland si-events <file.si>` | Its events: each one's setting and value |
| `reluva-tool legoisland si-objects <file.si> [object id]` | Its 3D objects read, and what each holds |
| `reluva-tool legoisland dta-list <file.dta>` | A world's animation list: its animations and their models |
| `reluva-tool legoisland dta-check <game folder>` | Every `*INF.DTA` read, and each one's animations found in the SI files |
| `reluva-tool legoisland wdb-info <WORLD.WDB>` | The world database's worlds, and every part and model read, with counts |
| `reluva-tool legoisland wdb-list <WORLD.WDB>` | Each world's parts and models, and where it puts the models |
| `reluva-tool legoisland wdb-show <WORLD.WDB> <part or model\|shared>` | A part's or model's ROIs, LODs, meshes, animation and textures |
| `reluva-tool legoisland wdb-textures <WORLD.WDB> <out folder>` | Every texture, as PNG files |
| `reluva-tool legoisland play-files <game folder>` | The files fair play checks, and the release they are ([systems/achievements.md](systems/achievements.md#the-files-that-decide-how-the-game-plays)) |
| `reluva-tool legoisland run <game folder>` | The game's own code run in the x86 interpreter, and how far it gets |

<!-- A table: command, what it does. Research scripts that aren't part of
Reluva go in tools/legoisland-re/, with a README. -->

## Working files not included

<!-- What the notes mention but the repository leaves out (disassembly
dumps, extracted assets), and how to make each again from your own copy. -->
