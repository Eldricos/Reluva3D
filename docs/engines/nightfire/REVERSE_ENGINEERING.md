# James Bond 007: Nightfire: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** a retail 1.0 English install, an image of each
  disc, and both discs' Alcohol 120% descriptors.
  Nothing else is used for research, checksums or tests: no cracked,
  no-CD or rebuilt `Bond.exe`, no unofficial patch, no community rebuild of
  the modules. Only the official patch 1.1 may join it, once a player
  supplies it.
- **The plain modules:** `engine.dll`, `game.dll`, `client.dll`,
  `RenderD3D.dll`, `GUI.dll`, `Platform.dll`, `Streams.dll`, `Audio.dll`
  and the rest, read in their disassembly, for interoperability. None of
  them is packed or encrypted, and none checks for a debugger.
- **`Bond.exe`:** wrapped by SafeDisc 2. Only its PE headers, its icon
  and the strings of its unencrypted `.rdata` (file offsets 0x14000 to
  0x19000) are read, and its import table, which lies in `stxt371` and is
  read there only as far as its descriptors, thunks and names; nothing
  else of `stxt371` and nothing of `stxt774`. Its `.text`, its `.data` and
  its overlay are never read, and nothing of it is dumped, disassembled,
  decrypted or run. Each fact that rests on its `.rdata` says
  so, and is to be checked from the side of the modules it calls where it
  can be. It is never hashed, whole or in part: its `.text` starts at
  file offset 0x1000, so even a signature's first 5000 bytes would reach
  into its encrypted code. Only its name and size are recorded.
- **SafeDisc's own files** (`Secdrv.sys`, `DrvMgt.dll`, `00000000.016`,
  `00000000.256`, and the discs' `.TMP` files) are known by name, size and
  hash only.
- **The Half-Life SDK is not used.** `game.dll` descends from its game
  code, as its exported class names show, but it is licensed only for
  Half-Life mods. Nothing is read from it or recalled of it: not its
  headers, its identifiers, its layouts or its slot orders. The same holds
  for code that carries it: Xash3D, hlsdk-portable and other ports,
  PrimeXT, OpenAG, nightfire-open/Afterburner, ReHLDS, and any write-up
  that copies its headers. Names come from the modules' exports, RTTI and
  strings, or are Reluva's own; each slot's meaning comes from its call
  sites, with the address recorded.
- **Quake:** id's own GPL releases of Quake and Quake II may be read as
  documentation of the lineage, and are never copied; a name taken from
  them is cited.
- **Published write-ups,** as guides only, each fact checked against the
  code or every retail file, all read in December 2026:
  - the Valve Developer Community's prose pages
    ["BSP (GoldSrc)"](https://developer.valvesoftware.com/wiki/BSP_(GoldSrc))
    and ["MDL (GoldSrc)"](https://developer.valvesoftware.com/wiki/MDL_(GoldSrc)),
    for the maps' and the models' version numbers. The site refuses
    direct reads, so only search engines' extracts of them were seen, of
    no known revision. No licence for their text was found, the site's
    terms of use being seen only in extracts too, so nothing of them is
    copied;
  - Wikipedia's article "BSP (file format)", for the maps' version and
    lump count, in its
    [last revision as an article](https://en.wikipedia.org/w/index.php?title=BSP_(file_format)&oldid=740814162),
    of 23 September 2016; the title has redirected elsewhere since
    December 2016. Its text is under CC BY-SA 3.0, Wikipedia's licence
    then; one fact is used, and nothing is copied;
  - the iso9660-forensic crate, version 0.4.0 (MIT), its file
    [src/mds.rs](https://docs.rs/crate/iso9660-forensic/0.4.0/source/src/mds.rs),
    for the `.mds` layout. Its comments restate libmirage's image-mds
    (GPL-2.0-or-later); libmirage and Aaru weren't read directly. From
    0.6.1 on, the crate is under Apache-2.0;
  - Microsoft's documentation of Microsoft Agent's Linguistic Information
    Sound Editing Tool, for what the `.lwv` marks are:
    ["Saving a Sound File"](https://learn.microsoft.com/en-us/windows/win32/lwef/saving-a-sound-file),
    under CC BY 4.0, as Microsoft's `win32` documentation repository has
    it.

  Other write-ups of the maps were seen only as summaries; nothing of them
  is used until their own text or code has been read. Patch 1.1, not a
  format, is known from MI6-HQ's
  ["NightFire Patch V1.1"](https://www.mi6-hq.com/sections/articles/gaming_nightfire_patch1?id=0110),
  of 13 February 2003.
- **The original running:** not used yet. SafeDisc 2 won't run on current
  Windows, so recordings need an older machine or a Windows XP virtual
  machine where it still does.
- **Privacy:** these pages say "a retail 1.0 install", "an image of disc
  1" and "disc 2's image"; they never name the owner's files, storage or
  account, and never quote the installer's log.

## Methods

- **Interfaces from the code:** each export's contract read at its entry:
  the version and size it checks, the table it copies, and what each entry
  does from its code and its callers. The host blocks the engine and GUI
  are handed are laid out from every read of them, by offset; a callback's
  role comes from where it's called and the strings beside it, and is
  marked *inferred*.
- **What the launcher must do,** from the callee side: what `engine.dll`,
  `GUI.dll` and `RenderD3D.dll` need from their caller, with `Bond.exe`'s
  `.rdata` strings only as pointers to check.
- **Formats from the loaders and every file:** each loader's checks give
  the record sizes and fields; then a survey reads every retail file of the
  kind and checks every size, count and index. The archive's layout is
  checked by unpacking every entry and comparing the directory's MD5; the
  maps' lightmap size rule by working out every lit face's size and
  comparing it with where the next one starts.
- **Imports against Reluva's stand-ins,** by name, with Reluva's own
  library, without loading any game code
  ([research/emulator-imports.md](research/emulator-imports.md)).
- **Signatures** with Reluva's own rule, the MD5 of the first 5000 bytes
  and the size, of every file but `Bond.exe`.
- **Running the modules:** `reluva-tool nightfire host` runs the game's
  plain modules in the emulator, never `Bond.exe` or SafeDisc's files,
  to see how far the engine's start goes and what it asks for first.
- **Where the emulated time goes, by page:** the emulator counts
  instructions by area, pages of memory given an area each
  (`Cpu::setArea`), which `-count` uses for its modules. With one's own
  build giving each of a module's code pages an area of its own, the
  pages the time goes to are found, then read; so the loads' hot code in
  `RenderD3D.dll` ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container-after-the-remedies)).
- **Native stand-ins for hot routines, checked against them:** a routine
  read in its disassembly is done again in C++, an x87 operation at a
  time as the emulator does them, and matched by a hash of its bytes, no
  byte of it kept. A compare mode runs the routine, from a copy, on every
  call and checks its results, registers, x87 state and instructions
  against the stand-in's
  ([research/texture-blocks.md](research/texture-blocks.md)).
- **Confidence:** facts are *from the code*, *inferred* or, when a
  survey checked every retail file of a kind, *confirmed*. What the
  modules do in the emulator is seen running, but in the launcher's
  place Reluva takes, not the original's, so it confirms what the code
  does there, not what the launcher does. The working notes are in [research/](research/README.md).

## The tools

`reluva-tool help nightfire` lists the engine's commands
(`src/engines/nightfire/tools/`):

| Command | What it does |
|---|---|
| `files <game folder>` | Every file in the game's folder, with its size |
| `archive-list <install \| assets.007>` | Each file in the game's archive, with its size, its stored size and whether it's compressed |
| `archive-extract <install \| assets.007> <output folder>` | The archive's files written to a folder, in its folders |
| `archive-check <install \| assets.007>` | Every file in the archive read and inflated; the directory's MD5, the folders, the counts by extension and a checksum of all the files' contents |
| `host <install> [-count]` | The game's modules loaded and its engine started in the x86 emulator, in the launcher's place: the modules and their bases, where it stopped and why, and with `-count` the instructions run in each module ([systems/hosting.md](systems/hosting.md#in-reluva)) |

The survey scripts are in
[tools/nightfire-re/](../../../tools/nightfire-re/README.md) (Python 3.8+,
standard library only), run with `python3 -I` on your own copy:

| Script | What it makes |
|---|---|
| `nf_archive.py` | The archive's listing and check, its contents by kind, and its files extracted |
| `pe_summary.py` | Each module's headers, sections, imports and exports, its import list, and its strings |
| `signatures.py` | Detection signatures, and only the size of `Bond.exe` or any other program with SafeDisc's sections |
| `mds_dump.py` | A disc descriptor's fields |
| `iso_list.py` | A disc image's file system |
| `bsp_survey.py` | The maps' lumps, cross-index check, lightmap rule, visibility, entities and references |
| `png_survey.py`, `wav_survey.py`, `lwv_survey.py` | The images', sounds' and lip-sync marks' surveys |

## Working files not included

None of the scripts' outputs is in the repository: extracted files,
listings, string lists, disassembly. Each is made again from your own copy,
into a folder of your own, outside the game's:

- **The archive's files:** `python3 -I nf_archive.py extract
  <install>/bond/assets.007 <folder>`; the surveys of the maps, images and
  sounds read that folder.
- **The PE summary:** `python3 -I pe_summary.py summary` on the install's
  modules, `Bond.exe` included (the script reads no more of it than its
  headers, imports and `.rdata`).
- **String lists,** of the plain modules: `python3 -I pe_summary.py strings
  <module>`, which gives each string's address.
- **Disassembly listings,** of the plain modules only, never of `Bond.exe`
  or SafeDisc's files: GNU objdump, one module at a time, for example
  `objdump -d -M intel --no-show-raw-insn engine.dll > engine.asm`, and the
  same for `game.dll`, `client.dll`, `RenderD3D.dll`, `GUI.dll`,
  `Platform.dll`, `Containers.dll`, `Streams.dll`, `Audio.dll`,
  `AudioFilterOgg.dll` and `AudioFilterWav.dll`. Addresses are at each
  module's preferred base, as in the notes.
- **The import check:** `python3 -I pe_summary.py imports` on the modules
  writes one import a line, `<module> <dll> <name>`. A small C++ program
  linked against Reluva's library reads that list, makes a
  `Win32Process`, gives it the stand-ins (the C runtime, the media
  libraries with Direct3D 8 and DirectSound 8, Winsock), and prints whether
  `provides(dll, name)` holds for each line; it is run four times, adding
  host threads, a drive and Windows XP's calls in turn. It isn't kept,
  being a one-off against the library of the day.
