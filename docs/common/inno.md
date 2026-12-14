# Inno Setup installers

## What it is

The installers Inno Setup makes: Inno Setup's own program (its loader
and Setup) with the installer's data after it, which holds its entries
(what to install, and where) and the files' bytes. Many game mods came
as one. `common/inno.cpp` (`InnoInstaller`) reads them without running
them. It shares `common/lzma_raw.cpp` (LZMA and LZMA2) with the NSIS
reader, and uses `common/bzip2.cpp` (`decodeBzip2`, bzip2 as bzip2 itself
writes it) and `common/sha1.cpp`.

## What Reluva supports

- Installers from Inno Setup 5.5.0 to 7.1.1, ANSI (to 5.6) or Unicode,
  with their files stored or compressed with zlib, bzip2, LZMA or LZMA2,
  solid or not. Older installers, and the 7.2 previews, are refused with
  their version (their layouts differ, and no compiler of the older ones
  could be had to check them on).
- The entries are followed as Setup would on Windows 10, choosing as it
  does when it starts (see [Following the entries](#following-the-entries)).
  An installer that only puts files in the folder it installs to is read
  as a package of those files. Any other is refused with each thing it
  does that Reluva can't do.
- A file's date, attributes and overwrite choice are not kept: Reluva
  places its files itself.

## The format

### Where it starts

Inno Setup's loader keeps an **offset table** in its own resources
(RCDATA 11111), so it is inside the program's sections. Reluva looks for
its ID there and takes the first that a CRC proves:

| Version 1 (to 6.4) | Version 2 (6.5 on) | Field |
|---|---|---|
| 0, 12 | 0, 12 | ID: `rDlPtS` and CD E6 D7 7B 0B 2A |
| 12, 4 | 12, 4 | the table's version, 1 or 2 |
| 32, 4 | 40, 8 | Offset0: where the setup data starts |
| 36, 4 | 48, 8 | Offset1: where the files' chunks start; 0 when they're in other files (disk spanning) |
| 40, 4 | 60, 4 | CRC-32 (zip's) of every byte before it |

The other fields (the program's size and CRC) aren't read.

### The setup data

At Offset0:

1. **SetupID**, 64 bytes: `Inno Setup Setup Data (5.5.0)`, padded with
   NULs. The version names the record layouts (below). 5.5 to 6.2 add
   ` (u)` for a Unicode build; 6.0 on are only Unicode, and 6.3 on stop
   saying so.
2. From 6.5: a CRC-32, then 49 bytes of encryption settings, the first
   saying what is encrypted: 0 nothing, 1 the files' chunks, 2 the
   blocks too.
3. **Two blocks.** Each is a CRC-32 of its header, the stored size (32-bit
   to 6.6, 64-bit from 6.7), a byte saying whether it's compressed, then
   its bytes in pieces of up to 4,096, each after its own CRC-32.
   Compressed, the pieces joined are LZMA: 5 property bytes, then the
   stream, with no end marker. The first block holds the header and the
   entries, then data Reluva doesn't read (the wizard's images, a
   decompressor DLL). The second holds only the file locations.

### Records

Each record is its Strings (a 32-bit byte count, then the bytes:
UTF-16LE in a Unicode build, the code page in an ANSI one, read as
Windows-1252), then its AnsiStrings the same way, then a fixed part of
raw fields with no padding. Sets of flags take as many bytes as their
flags need, except that 3 bytes are 4; from 6.7 the header's and a file's
are 8. A **version pair** is 20 bytes: MinVersion then OnlyBelowVersion,
each a Windows 9x version (4), an NT version (4: major, minor and build,
the major in the top byte) and an NT service pack (2).

In the header, these are read:

- Its counts, at the start of the fixed part (after 32 bytes of lead
  bytes in an ANSI build): languages, custom messages, permissions,
  types, components, tasks, folders, ISSig keys (from 6.5), files, file
  locations, icons, INI entries, registry entries, install deletes,
  uninstall deletes, runs and uninstall runs.
- CompressMethod (0 stored, 1 zlib, 2 bzip2, 3 LZMA, 4 LZMA2) and Options.
- Its fourth AnsiString, CompiledCodeText: the [Code] section compiled.

| Layout | Strings | Fixed | CompressMethod | Options | Password bit | Encryption bit |
|---|---|---|---|---|---|---|
| 5.5.0 | 27 | 160 | 141 | 154 | 10 | 37 |
| 5.5.6 | 28 | 160 | 141 | 154 | 10 | 37 |
| 5.5.7 | 28 | 157 | 138 | 151 | 10 | 37 |
| 6.0.0, 6.1.0 | 30 | 167 | 148 | 161 | 10 | 36 |
| 6.3.0 | 32 | 166 | 148 | 159 | 10 | 36 |
| 6.4.0.1 | 32 | 177 | 160 | 171 | 6 | 31 |
| 6.4.2, 6.4.3 | 33 | 177 | 160 | 171 | 6 | 31 |
| 6.5.0 | 34 | 133 | 116 | 127 | 6 | (header) |
| 6.5.2 | 34 | 141 | 124 | 135 | 6 | (header) |
| 6.6.0 | 34 | 149 | 132 | 143 | 6 | (header) |
| 6.6.1 | 34 | 150 | 133 | 144 | 6 | (header) |
| 6.7.0, 7.0.0.1 | 39 | 162 | 143 | 154 | 6 | (header) |
| 7.0.0.3 | 39 | 166 | 147 | 158 | 6 | (header) |
| 7.1.1 | 38 | 166 | 147 | 158 | 6 | (header) |

Every header has 4 AnsiStrings. An ANSI build's offsets are 32 more.
Its bit numbers are the same for these two flags.

The entries, in their counts' order but with the file locations in the
second block (S Strings, A AnsiStrings, F the fixed part):

| Record | S / A / F | Changes | Read |
|---|---|---|---|
| Language | 6 / 4 / 21 | ANSI: F 25. 6.6.0: 4 / 4 / 19 | its name (String 0) |
| Custom message | 2 / 0 / 4 | | |
| Permission | 0 / 1 / 0 | | |
| Type | 4 / 0 / 30 | | its name |
| Component | 5 / 0 / 42 | 6.7.0: F 39 | name, Types (String 2, comma-separated), Languages (3); versions at 13, from 6.7.0 at 10 |
| Task | 6 / 0 / 26 | 6.7.0: F 23 | name, Components (3), Languages (4); Level at 0 (32-bit, a byte from 6.7.0); versions at 5 (2); Options at 25 (22), bit 1 unchecked |
| Folder | 7 / 0 / 27 | | |
| ISSig key | 3 / 0 / 0 | from 6.5.0 | |
| File | 10 / 0 / 43 | 6.5.0: 15 / 1 / 77; 6.7.0: F 80; 7.0.0.3: F 81 | below |
| Icon | 13 / 0 / 32 | 6.1.0: F 48 | |
| INI | 10 / 0 / 21 | | Components (4) |
| Registry | 9 / 0 / 29 | 7.0.0.3: F 30 | Components (3) |
| Delete | 7 / 0 / 21 | | Components (1) |
| Run | 13 / 0 / 27 | 7.0.0.1: S 14; 7.0.0.3: F 28 | Components (7) |

An INI, registry, delete or run entry has its versions at 0 and Tasks and
Languages right after Components; its first String (the file, key or
program) is what a refusal names.

A **file** entry's Strings start with its source, its destination,
then two more, then Components (4), Tasks (5) and Languages (6). Its fixed
part:

| Field | to 6.4.3 | 6.5.0 | 6.7.0 | 7.0.0.3 |
|---|---|---|---|---|
| versions | 0 | 33 | 33 | 33 |
| location (32-bit; −1 none) | 20 | 53 | 53 | 53 |
| Options | 38 (4) | 71 (5) | 71 (8) | 72 (8) |
| type (0 a file, 1 the uninstaller) | 42 | 76 | 79 | 80 |

Options bits: 3 delete after installing, 4 register as a server, 5 register
a type library, 19 don't copy (for [Code] alone), 31 install in the GAC.
From 6.5.0, 32 download and 33 unpack an archive; 7.0.0.3 drops two
flags before them, making them 29, 30 and 31.

A **file location**:

| Field | to 6.4.2 | 6.4.3, 6.5.0 | 6.5.2 on |
|---|---|---|---|
| the chunk's start, from Offset1 | 8 (32-bit) | 8 (32-bit) | 8 (64-bit) |
| the file's offset in the chunk, its size, the chunk's size (64-bit each) | 12 | 12 | 16 |
| SHA-1 (to 6.3) or SHA-256 (6.4.0.1 on) | 36 | 36 | 40 |
| flags | 72 (2 bytes; 84 from 6.4.0.1) | 84 (1 byte) | 88 (1 byte) |
| size | 74 (75 in 6.3.0, 87 in 6.4.0.1–6.4.2) | 85 | 89 |

The flag bits are: the call transform 4, encrypted 6, compressed 7; from
6.4.3, 2, 3 and 4.

### The files' chunks

At Offset1 plus a chunk's start: `zlb` and 0x1A, then the chunk's bytes,
compressed with the header's method if the flag says so: zlib with its
2-byte header (not raw deflate), bzip2 as bzip2 writes it, LZMA with 5
property bytes and no end marker, LZMA2 with its one property byte. A
solid installer has one chunk of every file. A file is its size from its
offset in the unpacked chunk, checked against its hash. Reluva unpacks a
chunk as far as the last file it wants from it, so a solid installer is
refused as too large when that point is past the limit on one file.

The **call transform** (Inno Setup's version 3, used for .exe and .dll
files) is undone on each 64 KiB as Setup reads it: after each E8 or E9
byte, a 32-bit field whose top byte is 00 or FF had the file offset just
past it added to its low 24 bits, and its top byte flipped where bit 23 of
the target was set; the 4 bytes are then skipped. A field across the end
of 64 KiB is left alone.

## Following the entries

Setup's own rules, as it starts on Windows 10 (22H2, build 19045, no
service pack) with nothing from an earlier install:

- **Components:** those whose Types list holds the first type's name
  (Setup's default type). With components but no types, the compiler adds
  types that hold none, so none is chosen.
- **Tasks:** those not marked unchecked. A task is shown only if its
  level is at most one deeper than the last shown task's, its versions
  allow Windows 10, and its Components hold; one not shown hides its
  children.
- **Languages:** an entry for any of the installer's languages counts,
  so files for different languages in one place are refused.
- **Versions:** an NT MinVersion of 0 (9x only), or above Windows 10, or
  the same major and minor with a service pack, isn't processed. An
  OnlyBelowVersion of Windows 10 or below isn't either; a build of 0
  matches any build, and one with a service pack below which ours (none)
  is lower lets it through.
- **Expressions** (Components, Tasks, Languages): `or` over `and` over
  `not`, brackets, `true`, `false` and names (letters, digits, `_` and `\`,
  case ignored). A name where an `or` could be counts as one, so a list of
  names is any of them. One that can't be read is damage: the compiler
  checks them.

A file is installed when its conditions hold, unless it's the
uninstaller, marked "don't copy", or deleted after installing. Its
destination decides where:

- `{app}\...` is in the package, named from there; `{{` is a `{`.
- `{tmp}\...` is Setup's own, for while it runs, and is passed over.
- Any other constant, a drive, or `..` is outside the game's folder.
- A constant with a parameter (`{code:...}`, `{reg:...}`) anywhere is
  worked out as it runs.

**Refused**, each with what it names: [Code]; a password; encryption (the
header's flag to 6.4, the encryption settings from 6.5, a file
location's flag); disk spanning; registry, INI, install delete and run
entries that would be processed; files registered with Windows,
downloaded, unpacked from archives, copied from outside the installer
(no location), put outside the game's folder or where it works out as it
runs; two different files (two locations) in one place. Icons, folders,
uninstall deletes and uninstall runs change nothing in the game's folder
and are left alone.

## Sources and checks

- **Where the facts come from:** Inno Setup's source code (the Inno Setup
  License), read as documentation at tags is-5_5_5 to is-7_1_1:
  `Struct.pas` (later `Shared.Struct.pas`) for the records,
  `Shared.SetupEntFunc.pas` and `SetupEnt.pas` for how they're read, the
  compressed block reader and `Setup.MainFunc.pas`,
  `Setup.WizardForm.pas` for what Setup chooses and processes.
  innoextract's source (zlib licence) for the layouts it reads (to
  6.4). The layouts were worked out per SetupID and checked as below.
- **How it was checked:** installers made under Wine by 26 builds of the
  compiler, whose installers carry every SetupID but the 7.0.0.1
  prerelease's: 6.0.5 to 7.1.1 from their releases, and 5.5 to 6.3
  builds from npm's `innosetup-compiler` packages (5.5.0 ANSI and
  Unicode, 5.5.6, three of 5.5.7, 6.0.0, 6.1.0, 6.3.0). The scripts
  cover every compressor, solid and not, a program of calls past 64 KiB,
  a renamed copy, an empty file, files for `{tmp}` and deleted after
  installing, components, tasks and languages, one script for each
  refusal and one for each kind of entry left alone. Each was read by
  Reluva: the file lists were what the scripts install, every file
  matched its hash and its source byte for byte, and each refusal was
  the one its script was for. Installers from 6.4 and older were also
  listed with innoextract, which agreed. The suite `common.unit.inno`
  builds installers of every layout itself, as the compiler's licence
  asks that copies of its output keep its notices.
- **Mutation:** each check was shown to fail with the code it guards
  broken (the mutated file built with AddressSanitizer, so a read out of
  bounds fails too), but for these, which no test can show:
  - two in the scan for the offset table, looking past a step's end and
    stopping at a short read: the next step finds the same table, and
    the scan ends at the sections' end anyway;
  - two that a later check makes for them: the setup data's start past
    the file's end, which its read fails on, and a count below 0, which
    is more entries than the block holds;
  - a block's stored size over 256 MiB, which a test would have to
    write;
  - a block's last piece too short for its CRC, which `crc32()` (not
    built with AddressSanitizer) would read past, and then refuse anyway;
  - each chunk unpacked once for all its files, in chunk order: unpacked
    again for each file, or out of order, it's only slower.
- **Confidence:** published (the source), and confirmed on the installers
  named above. The 7.0.0.1 layout (two previews) is from the source alone.

## Used by

The content system, which imports a mod's installer as a package
([content-system.md](content-system.md#phase-6-status)).
