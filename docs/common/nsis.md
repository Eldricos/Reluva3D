# NSIS installers

## What it is

The installers the Nullsoft Scriptable Install System (NSIS) makes: a
small Windows program with the installer's data after it, which holds a
compiled script and the files it unpacks. Many game mods came as one.
`common/nsis.cpp` (`NsisInstaller`) reads them without running them,
`common/bzip2.cpp` decodes the form of bzip2 they use, and
`common/lzma_raw.cpp` their LZMA.

## What Reluva supports

- NSIS 2 and 3 installers, ANSI or Unicode, compressed with zlib, bzip2
  or LZMA, solid or not, with or without a CRC. The installers of 64-bit
  NSIS builds (whose blocks hold 8-byte fields) are refused, with the
  size of section they have.
- The script is followed, not run (see [Following the script](#following-the-script)).
  An installer whose script does only what Reluva can do for it, putting
  files in the game's folder, is read as a package of those files. Any
  other is refused with each thing it does that Reluva can't do.
- A file's date, attributes and overwrite choice are not kept: Reluva
  places its files itself.

## The format

### Where it starts

The program is NSIS's own stub. The data starts with a **firstheader**
at a multiple of 512 bytes from the file's start, after the program's
sections: NSIS's stub reads the file 512 bytes at a time and looks for it
at the start of each. It is 28 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | flags: 1 uninstaller, 2 silent, 4 no CRC, 8 CRC checked whatever the command line says; no others |
| 4 | 4 | 0xDEADBEEF |
| 8 | 12 | `NullsoftInst` |
| 20 | 4 | the header's size, unpacked |
| 24 | 4 | the size of everything from the firstheader on, the CRC included |

Unless the flags say "no CRC" (makensis then writes none), the last 4 bytes are a CRC-32 (zip's) of
the file from its 513th byte up to them. The first 512 bytes are left out,
so a signature's checksum in the program's header can change. Every test
installer and real one Reluva was checked on matched this.

### Solid or not

- **Not solid:** after the firstheader come blocks, each a 4-byte length
  and its bytes, its top bit set when compressed. The first block is the
  header; the files' blocks follow, and the script names a file by its
  block's offset from the end of the header's.
- **Solid:** everything after the firstheader is one compressed stream.
  Unpacked, it is the header's length and the header, then each file's
  length and bytes, named by its offset after the header.

Which compressor was used isn't recorded. NSIS's LZMA always starts with
the property byte 0x5D, and its bzip2 with 0x31, so Reluva tries the one
the first byte suggests, then the others. A header block that unpacks to
the size the firstheader gives is not solid; otherwise the whole is tried
as solid, its first 4 bytes unpacked being the header's size.

- **zlib:** raw deflate (RFC 1951), no zlib wrapper.
- **LZMA:** 5 property bytes, then the stream (LZMA1, with an end marker),
  decoded with xz's liblzma (`decodeLzma`, shared with Inno Setup's
  reader).
- **bzip2:** NSIS's own bzlib, writing the standard blocks with less
  around them. There is no `BZh` stream header, and a block starts with
  the byte 0x31 rather than the 6-byte block magic. There is no block or
  stream CRC, no "randomised" bit, and a 0x17 byte where the stream's
  end mark would be. Blocks are at most 900,000 bytes, level 9's.

### The header

A 32-bit flags word, then eight blocks, each a 32-bit offset into the
header and a count. In order: pages, sections, entries (the script),
strings, language tables, control colours, the background font and the
data. The rest of the header is settings Reluva doesn't read.

- **A section** is 6 32-bit fields: name, install types, flags (bit 0:
  chosen when the installer starts), its first instruction, how many, and
  its size in KiB. Then its name buffer, 1,024 characters of one byte
  (ANSI) or two (Unicode): 1,048 or 2,072 bytes in all. The difference
  tells Unicode from ANSI.
- **An entry** (instruction) is 7 32-bit values: its number and 6
  parameters.
- **Strings** are counted in characters from the strings block, and end
  with a 0. A special code is followed by two bytes, each holding 7 bits
  of a number (the low ones first). After code 1 the number is a language
  string, after 2 a Windows folder, after 3 a variable. Code 4 takes the
  next character as it is. NSIS 2's ANSI installers use 255, 254, 253 and
  252 for the same; Reluva tells which by which of them comes before two
  bytes with their top bits set more often.
- **Variables:** 0–9 are `$0`–`$9`, 10–19 `$R0`–`$R9`, 20 `$CMDLINE`,
  21 `$INSTDIR`, 22 `$OUTDIR`, 23 `$EXEDIR`, 24 `$LANGUAGE`, 25 `$TEMP`,
  26 `$PLUGINSDIR`, ... 31 `$_OUTDIR`.

The instructions Reluva looks at, with their numbers, the same in NSIS 2
and 3. A "where" is an instruction's place plus 1, or 0 for the next
instruction; one below 0 is a place read from a variable as it runs
(`exec.c` `resolveaddr`). A section's code ends with a return its size
leaves out.

| Number | Instruction | Parameters that matter |
|---|---|---|
| 1 | return | |
| 2 | go to (Goto) | 0: where |
| 3, 4 | abort, quit | |
| 5 | call | 0: where |
| 11 | create a folder | 0: path; 1: also make it `$OUTDIR` (SetOutPath) |
| 12 | if a file exists | 1, 2: where, if it does and if not |
| 14 | if a flag is set | 0, 1: where, if it is and if not |
| 16 | rename | 0: from |
| 19 | name a temporary file | 0: variable |
| 20 | unpack a file | 1: path; 2: the file's offset in the data |
| 21 | delete | 0: path |
| 22 | message box | 3, 5: where, for each of two answers |
| 23 | remove a folder | 0: path |
| 25 | set a variable | 0: variable; 1: value; 2: most characters; 3: start |
| 26 | compare strings | 2, 3: where, if equal and if not |
| 28 | compare numbers | 2, 3, 4: where, if equal, less and more |
| 34 | if a window exists | 1, 2: where, if it does and if not |
| 40 | open a file with its program | 1: file |
| 41 | run a program | 0: command |
| 44 | call a DLL (also a plugin) | 0: the DLL |
| 46 | copy files | 1: to |
| 48 | write to an .ini file | 3: file |
| 55 | open a file | 1: access (0x40000000: for writing); 3: path |

### Following the script

Each section chosen when the installer starts is followed from its first
instruction to its return, every way through it: each test's every
outcome, into each function called and back. What no way reaches doesn't
count; what one way reaches does, whichever way the installer would take.
Each way carries where files go along with it, and the sections run one
after another, each from wherever the one before can leave `$OUTDIR`.
Abort and Quit end a way through. Callbacks such as `.onInit` aren't
followed, nor are sections the user would have to choose.

- **Where files go:** NSIS sets no `$OUTDIR` before its sections, so
  until a SetOutPath it is somewhere Reluva can't know; then it follows
  each SetOutPath. A file unpacked under `$INSTDIR` is one of the package's,
  named from there. A file in `$TEMP` or `$PLUGINSDIR` is the installer's
  own, for while it runs, and is passed over. `File /r` keeps `$OUTDIR`
  in `$_OUTDIR` while it makes the folders it unpacks to, which is
  followed when it is set to `$OUTDIR` whole.
- **Refused**, each with what it names:
  - running a program or a DLL;
  - a plugin, unless it is one of NSIS's own for an installer's pages
    and settings: nsDialogs, System, LangDLL, InstallOptions, StartMenu,
    UserInfo, Banner, BgImage, AdvSplash, Splash and Math;
  - deleting, renaming, copying or writing to files, or removing folders,
    anywhere but `$TEMP` and `$PLUGINSDIR`. The one exception is the
    temporary file NSIS's own start for `$PLUGINSDIR` names, deletes
    and makes a folder of: a delete of exactly the variable the
    instruction just before named a temporary file in is let be;
  - a file put outside the game's folder (a Windows folder, a drive, a
    network folder, `..`);
  - a file put where a variable or a language string decides;
  - two different files put in one place (an `If` choosing between
    them, say);
  - calls more than 64 deep; a call or jump to a place it works out as it
    runs, or outside the script;
  - more ways through than a million steps follow (each choice that
    changes where files go doubling them).
- Writing to the registry, an uninstaller, shortcuts and the installer's
  pages aren't followed: they change nothing in the game's folder, and
  Reluva keeps its own record of what it installed.

## Sources and checks

- **Where the facts come from:** the NSIS source code (zlib licence),
  read as documentation: `Source/exehead/fileform.h` and `fileform.c` for
  the layout, `exec.c` for what each instruction does, `build.cpp` and
  `script.cpp` for what makensis writes (`File /r`, the `$PLUGINSDIR`
  start), and `Source/bzip2/` for its bzip2. Read at NSIS 3.11's source
  and NSIS 2.46's. The bzip2 block layout otherwise follows the
  published bzip2 format.
- **How it was checked:** installers made with makensis (NSIS 3.09 as
  Ubuntu packages it, and 2.46 built from its source). Each was unpacked
  by Reluva and compared with what went in: every compressor, solid and
  not, ANSI and Unicode; a script with 10 MB of random, repetitive and empty
  files, a function and an optional section; `File /r`; plugins; and one
  script for each refusal. NSIS's own installers, 3.10 (441 files, solid
  LZMA) and 2.46 (378), were read with refusals turned off. Their file
  lists matched 7-Zip's listing and every file matched 7-Zip's
  unpacking byte for byte. As they are, they and Notepad++ 8.7.1's
  installer are refused, for deleting and renaming files in `$INSTDIR`
  among other things. The suite `common.unit.nsis` embeds eight of
  makensis's installers and builds scripts of its own.
- **Mutation:** each check was shown to fail with the code it guards
  broken (the mutated file built with AddressSanitizer, so a read out of
  bounds fails too), but for these, which no test here can show:
  - a solid stream that unpacks with a header length other than the
    firstheader's is refused as damaged with the check or without it;
  - six bzip2 checks against data no encoder writes: a block using no
    bytes, a code length of 0, a run past 900,000 bytes, a block past it
    (checked twice, for runs and for single bytes), and a code below its
    length's first. Each needs a bzip2 stream made by hand that decodes
    that far;
  - LZMA data under its 5 property bytes, which only liblzma (not built
    with AddressSanitizer) would read past.
- **Confidence:** published, and confirmed on the installers named above.

## Used by

The content system, which imports a mod's installer as a package
([content-system.md](content-system.md#phase-6-status)).
