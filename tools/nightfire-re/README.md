# James Bond 007: Nightfire reverse-engineering tools

The survey scripts that James Bond 007: Nightfire's files and modules
were worked out with, kept so the findings in
[docs/engines/nightfire/](../../docs/engines/nightfire/) can be checked
and extended. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/nightfire/REVERSE_ENGINEERING.md).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They read (never write) a copy of the game you own, and take
every path as an argument; nothing of the game is in this folder, and
nothing they write (listings, string lists, extracted files, reports)
belongs in the repository.

Two of the game's rules are built into them:

- **`Bond.exe` is read no further than its headers, its import table and
  its `.rdata`.** It is wrapped by SafeDisc 2. The two scripts that open
  programs treat it so by its name, and any other program whose section
  table has SafeDisc's sections:
  - `pe_summary.py` reads its headers to the end of the section table,
    its `.rdata`, and its import table, which lies in `stxt371` and is
    read there only as far as its descriptors, thunks and names; nothing
    else of `stxt371` and nothing of `stxt774`;
  - `signatures.py` gives only its size, never a hash, reading at most
    the headers: its encrypted `.text` starts at file offset 0x1000,
    right after them, so even a signature's first 5000 bytes would reach
    into it.

  Neither reads its code or its overlay.
- **SafeDisc's own files are known by name, size and hash only.**
  `pe_summary.py` refuses `DrvMgt.dll`, `Secdrv.sys`, `00000000.016`,
  `00000000.256` and the discs' `.TMP` files, and `signatures.py`, by the
  same names, gives only their size and hashes, with nothing in them
  parsed.

No script runs, decrypts or patches anything of the game.

## Setting up

Python 3.8 or later, with nothing but its standard library. Run them with
`-I` (`python3 -I nf_archive.py list ...`), from a folder of their own,
never from inside the game's; `--help` shows each one's options. The
surveys of the archive's contents read the folder `nf_archive.py extract`
writes.

## The scripts

| Script | What it does |
|---|---|
| `nf_archive.py` | `bond/assets.007`: `list` its layout and entries (`--csv`), `verify` it (every entry unpacked and checked, the directory's MD5, and with `--against` the sizes of an extracted folder), `summary` (counts by extension and folder, names and their order; `--content` adds identical files and first bytes), `extract` it into a folder |
| `pe_summary.py` | The modules: `summary` (headers, sections with their entropy, data directories, imports, exports), `imports` (one a line, `<module> <dll> <name>`, for an import check), `exports` (one name a line), `strings` (ASCII and UTF-16, each with its address) |
| `signatures.py` | Detection signatures as Reluva makes them (MD5 of the first 5000 bytes, and the size), as `kVariants` lines, with each file's whole MD5; for SafeDisc's own files, the same as a comment, with nothing in them parsed; for `Bond.exe` and any other program with SafeDisc's sections, the size alone |
| `mds_dump.py` | An Alcohol 120% `.mds` disc descriptor's fields, with their offsets |
| `iso_list.py` | The ISO 9660 and Joliet trees of a disc image: an `.iso`, or either disc's `.mdf` |
| `bsp_survey.py` | The BSP version 42 maps: `lumps` (header, order, padding, record counts), `check` (every record and cross-index), `lightmaps` (the size rule against every lit face), `vis` (the rows' layout), `entities` (classes, worldspawn keys, and with `--names` the classes a module doesn't export), `refs` (textures, materials, sky models, models and sounds named, and each map's other files) |
| `png_survey.py` | The PNG textures: colour types, sizes, chunks and CRCs; `--odd` lists every file that isn't a sound PNG |
| `wav_survey.py` | The WAVE sounds (`--ext .lwv` for the lip-sync ones): formats, chunks, cue points and sampler loops |
| `lwv_survey.py` | The `.lwv` sounds' mark lists: their shape, language ids, and how many marks lie inside the sound |

Not here:

- **A survey of the models' header.** Its fields are to be worked out
  from `engine.dll`'s loader, not named after another game's published
  model header, which the project doesn't use.
- **The import check's harness.** It is a small C++ program built against
  Reluva's own library, not a script;
  [REVERSE_ENGINEERING.md](../../docs/engines/nightfire/REVERSE_ENGINEERING.md)
  says how to make it again.
