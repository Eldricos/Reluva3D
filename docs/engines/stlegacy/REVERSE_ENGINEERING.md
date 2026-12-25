# Star Trek: Legacy: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files,** the English PC retail release 1.0: the DVD's
  image, and an install made from it. The program, `Legacy.exe`, its
  network library, `NetworkManager.dll`, and the 38 mission DLLs (19
  `*S.dsl` scripts and 19 `*R.drl` rule sets) were read as files;
  addresses are virtual addresses in the file named, at the base it
  states.
- **The official patches 1.1 and 1.2,** as their publisher released them
  ([disc-and-install.md](research/disc-and-install.md#releases)): their
  cabinets were unpacked for their file lists and the signatures of the
  files they replace.
- **Published write-ups,** for what the game's own files can't say:
  release dates, the patches' notes, the game's lineage, the controls and
  rules as the manual and reviews give them. They are listed, each with
  its URL, in [public-sources.md](research/public-sources.md).
- **Bethesda's Legacy Mission Editor** (2007): its file listing and its
  licence; before it was decided to leave it unread, also one project
  file and a count of the keywords in two of its sources. Nothing from
  inside it is used
  ([public-sources.md](research/public-sources.md#the-mission-editor),
  [PLAN.md](PLAN.md#decisions)).
- **Not yet:** the original running. Nothing was run, the game, its setup
  or the patches, on any machine.

## Methods

- **Program files:** headers, sections, imports, exports, resources and
  the C++ classes' run-time type information, with `reluva-tool pe-info`
  and Python's `pefile`; a linear disassembly with Capstone, and
  `reluva-tool pe-disasm` for single routines. The calls the missions
  make into the game were counted by the offset of the virtual function
  each one calls.
- **Data files:** a reader written for each format (M3D, DDS, `db.pak`,
  `.sol`, WAV, Ogg, Bink, the MSI database and the cabinets) and run over
  every file of the kind, the results counted. A format is called
  *confirmed* only once its reader reads every file to its end, or the
  exceptions are listed ([research/README.md](research/README.md)).
- **The install against the DVD:** the cabinets unpacked from the DVD's
  image and compared with the install, file by file and byte for byte;
  `db.pak`'s entries rebuilt from the loose files they come from.
- **A second look:** each fact the plan leans on was worked out again,
  independently, from the files. Where the second count differed, the
  notes give the second, and say so.
- **Signatures** for the table of releases, with `reluva --hash`: on the
  install, and on folders made of it with each patch's files laid over it
  (each file put where the patch's setup database's File, Component and
  Directory tables put it; the files first checked against the database's
  sizes and hashes).
- **Detection and import,** with `reluva --detect` (what *Add Game...*
  finds) and `reluva-tool import` (what *Import Game...* copies, and with a
  destination, the copy) on the install, those folders, the DVD's files
  and its image; a copy compared with the install by its files' sizes and
  a sample of their MD5s
  ([systems/game-files.md](systems/game-files.md#sources-and-checks)).
- `reluva-tool media-needs` on the install, for what of DirectX and
  Windows the program asks for that the x86 emulator has.

## The tools

`reluva-tool help stlegacy` lists the engine's commands
(`src/engines/stlegacy/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `verify` | Verify Game Files, as the launcher runs it: whether the files detection knows the game by are there |

`reluva-tool detect <folder>` and
`reluva-tool import <folder> [destination]` are every engine's: what the
launcher finds in a folder, and what it would import from one.

## Working files not included

- **The readers written for the first look**, in Python. Each becomes a
  `reluva-tool stlegacy` command as its format's reader is written
  ([PLAN.md](PLAN.md#phases), phase 5), so none is kept apart.
- **The disassembly**, made again from your own copy with Capstone or
  `reluva-tool pe-disasm`.
- **The unpacked cabinets and patches**, made again from your own DVD and
  patches with 7-Zip until Reluva's import can do it (phase 6).
